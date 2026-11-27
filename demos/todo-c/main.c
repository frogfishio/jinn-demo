/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * A todo list in C against the jinn C ABI (jinn.h only).
 *
 * The loop: load document, render, feed input, poll events, patch document,
 * re-render. There is no window: input is scripted, every frame is written to
 * <out-dir>/step-N.ppm, and the run checks the final document. Exit 0 = pass.
 *
 * Usage: todo-c <todo.xhtml> <font.ttf> <out-dir>
 *
 * The font is any TrueType face; the build script passes the SDK's
 * sdk/share/jinn/fonts/NotoSans-Regular.ttf.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "jinn.h"
#include "jinn_sdk.h"

#define WIDTH 480
#define HEIGHT 640
#define MAX_ITEMS 32
#define TEXT_MAX 128

/* ---- small helpers ------------------------------------------------------ */

static void die(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  fprintf(stderr, "todo: ");
  vfprintf(stderr, fmt, ap);
  fprintf(stderr, "\n");
  va_end(ap);
  exit(1);
}

/* Print the last error JSON and exit non-zero unless `s` is OK. */
static void check(JinnStatus s, const char *what) {
  const uint8_t *err = NULL;
  size_t len = 0;
  if (s == JINN_STATUS_OK) return;
  jinn_last_error_json(&err, &len);
  die("%s failed (status %u): %.*s", what, (unsigned)s, (int)len, (const char *)err);
}

static char *read_file(const char *path, size_t *out_len) {
  FILE *f = fopen(path, "rb");
  char *buf;
  long n = 0;
  if (!f) die("cannot open %s: %s", path, strerror(errno));
  if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0)
    die("cannot size %s", path);
  buf = malloc((size_t)n + 1);
  if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) die("cannot read %s", path);
  fclose(f);
  buf[n] = '\0';
  *out_len = (size_t)n;
  return buf;
}

/* Growable string builder for patch JSON. */
typedef struct {
  char *p;
  size_t len, cap;
} Buf;

static void buf_printf(Buf *b, const char *fmt, ...) {
  for (;;) {
    va_list ap;
    int n;
    size_t room = b->cap - b->len;
    va_start(ap, fmt);
    n = vsnprintf(b->p ? b->p + b->len : NULL, room, fmt, ap);
    va_end(ap);
    if (n < 0) die("vsnprintf failed");
    if ((size_t)n < room) {
      b->len += (size_t)n;
      return;
    }
    b->cap = (b->cap + (size_t)n + 1) * 2;
    b->p = realloc(b->p, b->cap);
    if (!b->p) die("out of memory");
  }
}

/* Append `s` as a JSON string literal. */
static void buf_json_string(Buf *b, const char *s) {
  buf_printf(b, "\"");
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') buf_printf(b, "\\%c", c);
    else if (c < 0x20) buf_printf(b, "\\u%04x", c);
    else buf_printf(b, "%c", c);
  }
  buf_printf(b, "\"");
}

/*
 * Minimal readers for the flat event JSON jinn emits
 * ({"revision":3,"target":7,"type":"input","value":"..."}). Not a JSON
 * parser: enough for the engine's own, known output.
 */
static int json_u64(const char *json, const char *key, uint64_t *out) {
  char pat[64];
  const char *p;
  snprintf(pat, sizeof pat, "\"%s\":", key);
  if (!(p = strstr(json, pat))) return 0;
  *out = strtoull(p + strlen(pat), NULL, 10);
  return 1;
}

/* Decode the JSON string body starting at `p` (just after its opening quote)
 * into `out`. */
static void json_unescape(const char *p, char *out, size_t cap) {
  size_t n = 0;
  for (; *p && *p != '"' && n + 1 < cap; p++) {
    if (*p == '\\' && p[1]) {
      p++;
      if (*p == 'u') { /* jinn only escapes control chars this way */
        out[n++] = (char)strtoul((char[5]){p[1], p[2], p[3], p[4], 0}, NULL, 16);
        p += 4;
        continue;
      }
      out[n++] = *p == 'n' ? '\n' : *p == 't' ? '\t' : *p;
    } else {
      out[n++] = *p;
    }
  }
  out[n] = '\0';
}

static int json_str(const char *json, const char *key, char *out, size_t cap) {
  char pat[64];
  const char *p;
  snprintf(pat, sizeof pat, "\"%s\":\"", key);
  if (!(p = strstr(json, pat))) return 0;
  json_unescape(p + strlen(pat), out, cap);
  return 1;
}

/* The value of form field `name` in a `submit` event's
 * "values":[["name","value"],...] (the first pair with that name). */
static int submit_value(const char *json, const char *name, char *out, size_t cap) {
  char pat[64];
  const char *values = strstr(json, "\"values\":["), *p;
  snprintf(pat, sizeof pat, "[\"%s\",\"", name);
  if (!values || !(p = strstr(values, pat))) return 0;
  json_unescape(p + strlen(pat), out, cap);
  return 1;
}

/* ---- the app ------------------------------------------------------------ */

typedef struct {
  uint64_t li, button, button_text;
  int done;
  char text[TEXT_MAX];
} Item;

typedef struct {
  JinnDocument *doc;
  JinnRenderer *r;
  /* Ids looked up from the loaded XML. */
  uint64_t form, input, add, list, status_text;
  /* App state. The field's text is not mirrored: `submit` carries it. */
  Item items[MAX_ITEMS];
  int n_items;
  int step;
  int diagnostics; /* renders that reported style diagnostics */
  const char *out;
} App;

static uint64_t find(App *a, const char *name, const char *value) {
  uint64_t id = 0;
  JinnStatus s = jinn_document_find_by_attribute(a->doc, (const uint8_t *)name, strlen(name),
                                                 (const uint8_t *)value, strlen(value), &id);
  if (s == JINN_STATUS_NOT_FOUND) die("no element with %s=\"%s\" in todo.xhtml", name, value);
  check(s, "find_by_attribute");
  return id;
}

/* The id of an element's first child, read out of its node JSON
 * ({"id":7,"tag":"p","attrs":[...],"children":[{"id":8,"text":"..."}]}).
 * Returned buffers are NUL-terminated, so it is searched in place. */
static uint64_t first_child(App *a, uint64_t id) {
  const uint8_t *p = NULL;
  size_t len = 0;
  const char *c;
  uint64_t child = 0;
  check(jinn_document_node_json(a->doc, id, &p, &len), "node_json");
  c = strstr((const char *)p, "\"children\":[{");
  if (!c || !json_u64(c, "id", &child)) die("node %llu has no children", (unsigned long long)id);
  return child;
}

static void apply(App *a, const Buf *patch) {
  uint64_t base = jinn_document_revision(a->doc), rev = 0;
  JinnStatus s = jinn_document_apply(a->doc, base, (const uint8_t *)patch->p, patch->len, &rev);
  if (s == JINN_STATUS_STALE_REVISION || s == JINN_STATUS_PATCH_REJECTED) {
    fprintf(stderr, "patch was: %.*s\n", (int)patch->len, patch->p);
    check(s, "apply");
  }
  check(s, "apply");
  printf("  applied patch at revision %llu -> %llu (%zu bytes)\n", (unsigned long long)base,
         (unsigned long long)rev, patch->len);
}

static void status_text(App *a, char *out, size_t cap) {
  int i, done = 0;
  for (i = 0; i < a->n_items; i++) done += a->items[i].done;
  snprintf(out, cap, "%d item%s, %d done", a->n_items, a->n_items == 1 ? "" : "s", done);
}

static void add_item(App *a, const char *text) {
  Buf b = {0};
  char status[64];
  /* Fresh ids from the document's high-water mark; ids are never reused. */
  uint64_t id = jinn_document_next_id(a->doc);
  uint64_t li = id, span = id + 1, span_text = id + 2, button = id + 3, button_text = id + 4;
  Item *it;
  if (a->n_items == MAX_ITEMS) die("too many items");
  it = &a->items[a->n_items++];
  it->li = li;
  it->button = button;
  it->button_text = button_text;
  it->done = 0;
  snprintf(it->text, sizeof it->text, "%s", text);
  status_text(a, status, sizeof status);

  buf_printf(&b, "[{\"op\":\"create_element\",\"id\":%llu,\"tag\":\"li\"},", (unsigned long long)li);
  buf_printf(&b, "{\"op\":\"set_attribute\",\"id\":%llu,\"name\":\"class\",\"value\":\"item\"},",
             (unsigned long long)li);
  buf_printf(&b, "{\"op\":\"create_element\",\"id\":%llu,\"tag\":\"span\"},",
             (unsigned long long)span);
  buf_printf(&b, "{\"op\":\"create_text\",\"id\":%llu,\"text\":", (unsigned long long)span_text);
  buf_json_string(&b, text);
  buf_printf(&b, "},{\"op\":\"insert\",\"parent\":%llu,\"id\":%llu,\"before\":null},",
             (unsigned long long)span, (unsigned long long)span_text);
  buf_printf(&b, "{\"op\":\"insert\",\"parent\":%llu,\"id\":%llu,\"before\":null},",
             (unsigned long long)li, (unsigned long long)span);
  buf_printf(&b, "{\"op\":\"create_element\",\"id\":%llu,\"tag\":\"button\"},",
             (unsigned long long)button);
  buf_printf(&b, "{\"op\":\"set_attribute\",\"id\":%llu,\"name\":\"type\",\"value\":\"button\"},",
             (unsigned long long)button);
  buf_printf(&b, "{\"op\":\"create_text\",\"id\":%llu,\"text\":\"done\"},",
             (unsigned long long)button_text);
  buf_printf(&b, "{\"op\":\"insert\",\"parent\":%llu,\"id\":%llu,\"before\":null},",
             (unsigned long long)button, (unsigned long long)button_text);
  buf_printf(&b, "{\"op\":\"insert\",\"parent\":%llu,\"id\":%llu,\"before\":null},",
             (unsigned long long)li, (unsigned long long)button);
  buf_printf(&b, "{\"op\":\"insert\",\"parent\":%llu,\"id\":%llu,\"before\":null},",
             (unsigned long long)a->list, (unsigned long long)li);
  buf_printf(&b, "{\"op\":\"set_text\",\"id\":%llu,\"text\":", (unsigned long long)a->status_text);
  buf_json_string(&b, status);
  /* Clear the field: every write of `value` (even the same "" as last
   * time) is adopted by the renderer's edit buffer at the next render. */
  buf_printf(&b, "},{\"op\":\"set_attribute\",\"id\":%llu,\"name\":\"value\",\"value\":\"\"}]",
             (unsigned long long)a->input);
  printf("  add \"%s\" as li %llu\n", text, (unsigned long long)li);
  apply(a, &b);
  free(b.p);
}

static void toggle_item(App *a, Item *it) {
  Buf b = {0};
  char status[64];
  it->done = !it->done;
  status_text(a, status, sizeof status);
  buf_printf(&b, "[{\"op\":\"set_attribute\",\"id\":%llu,\"name\":\"class\",\"value\":\"%s\"},",
             (unsigned long long)it->li, it->done ? "item done" : "item");
  buf_printf(&b, "{\"op\":\"set_text\",\"id\":%llu,\"text\":\"%s\"},",
             (unsigned long long)it->button_text, it->done ? "undo" : "done");
  buf_printf(&b, "{\"op\":\"set_text\",\"id\":%llu,\"text\":", (unsigned long long)a->status_text);
  buf_json_string(&b, status);
  buf_printf(&b, "}]");
  printf("  toggle \"%s\" -> %s\n", it->text, it->done ? "done" : "open");
  apply(a, &b);
  free(b.p);
}

/* Drain every queued event and respond to the ones the app cares about. */
static void poll_events(App *a) {
  const uint8_t *p = NULL;
  size_t len = 0;
  JinnStatus s;
  while ((s = jinn_renderer_poll_event_json(a->r, &p, &len)) == JINN_STATUS_OK) {
    /* NUL-terminated and valid until the next call passed the renderer; the
     * handlers below only touch the document, so it is used in place. */
    const char *ev = (const char *)p;
    char type[32], value[TEXT_MAX];
    uint64_t target = 0, rev = 0;
    int i;
    printf("  event %s\n", ev);
    if (!json_str(ev, "type", type, sizeof type) || !json_u64(ev, "target", &target) ||
        !json_u64(ev, "revision", &rev))
      die("malformed event %s", ev);
    if (rev != jinn_document_revision(a->doc))
      printf("  (event was interpreted against revision %llu; document is at %llu)\n",
             (unsigned long long)rev, (unsigned long long)jinn_document_revision(a->doc));

    if (strcmp(type, "submit") == 0 && target == a->form) {
      /* Enter in the field and a click on "Add" both submit the form, with
       * the field's text in `values`. The click also sends `activate` to the
       * button first: a form app acts on `submit` only. */
      if (!submit_value(ev, "title", value, sizeof value)) die("submit without title: %s", ev);
      if (value[0]) add_item(a, value);
    } else if (strcmp(type, "activate") == 0) {
      for (i = 0; i < a->n_items; i++)
        if (a->items[i].button == target) toggle_item(a, &a->items[i]);
    }
  }
  /* EMPTY ends the drain; it is not an error. */
  if (s != JINN_STATUS_EMPTY) check(s, "poll_event_json");
}

static void write_ppm(const JinnFrame *f, const char *path) {
  FILE *out = fopen(path, "wb");
  uint32_t x, y;
  if (!out) die("cannot write %s: %s", path, strerror(errno));
  fprintf(out, "P6\n%u %u\n255\n", f->width, f->height);
  for (y = 0; y < f->height; y++) {
    for (x = 0; x < f->width; x++) {
      uint32_t px = f->pixels[(size_t)y * f->stride_pixels + x];
      unsigned char rgb[3];
      rgb[0] = (unsigned char)(px >> 16);
      rgb[1] = (unsigned char)(px >> 8);
      rgb[2] = (unsigned char)px;
      fwrite(rgb, 1, 3, out);
    }
  }
  if (fclose(out) != 0) die("cannot write %s", path);
}

/* Render, report style diagnostics (the stylesheet must have none), and save
 * the frame. */
static void render(App *a, const char *what) {
  JinnFrame f;
  char path[1100];
  const uint8_t *d = NULL;
  size_t dlen = 0;
  check(jinn_renderer_render(a->r, a->doc, WIDTH, HEIGHT, &f), "render");
  check(jinn_renderer_diagnostics_json(a->r, &d, &dlen), "diagnostics");
  if (!(dlen == 2 && memcmp(d, "[]", 2) == 0)) {
    printf("  style diagnostics: %.*s\n", (int)dlen, (const char *)d);
    a->diagnostics++;
  }
  snprintf(path, sizeof path, "%s/step-%d.ppm", a->out, a->step);
  write_ppm(&f, path);
  printf("[step %d] %s -> %s (revision %llu)\n", a->step, what, path,
         (unsigned long long)jinn_document_revision(a->doc));
  a->step++;
}

/* Run the app's half of the loop until nothing changes: poll, patch,
 * render again (a render can itself queue events, e.g. blur). */
static void settle(App *a, const char *what) {
  for (;;) {
    uint64_t before = jinn_document_revision(a->doc);
    poll_events(a);
    if (jinn_document_revision(a->doc) == before && !jinn_renderer_needs_redraw(a->r)) break;
    render(a, what);
  }
}

/* ---- scripted input ----------------------------------------------------- */

static void click(App *a, uint64_t id) {
  JinnRect rc;
  float x, y;
  check(jinn_renderer_node_rect(a->r, id, &rc), "node_rect");
  x = rc.x + rc.w / 2;
  y = rc.y + rc.h / 2;
  printf("> click node %llu at (%.0f, %.0f)\n", (unsigned long long)id, x, y);
  check(jinn_renderer_feed_pointer(a->r, x, y, -1, JINN_POINTER_PHASE_MOVE), "move");
  check(jinn_renderer_feed_pointer(a->r, x, y, 0, JINN_POINTER_PHASE_DOWN), "down");
  check(jinn_renderer_feed_pointer(a->r, x, y, 0, JINN_POINTER_PHASE_UP), "up");
}

static void type_text(App *a, const char *text) {
  printf("> type \"%s\"\n", text);
  check(jinn_renderer_feed_text(a->r, (const uint8_t *)text, strlen(text)), "feed_text");
}

static void press(App *a, const char *key) {
  JinnModifiers none = {false, false, false, false};
  printf("> press %s\n", key);
  check(jinn_renderer_feed_key(a->r, (const uint8_t *)key, strlen(key), JINN_KEY_PHASE_DOWN, none),
        "key down");
  check(jinn_renderer_feed_key(a->r, (const uint8_t *)key, strlen(key), JINN_KEY_PHASE_UP, none),
        "key up");
}

/* ---- final check -------------------------------------------------------- */

/* A node's JSON as a C string, valid until the next call passed the
 * document (returned buffers are NUL-terminated). */
static const char *node_json(App *a, uint64_t id) {
  const uint8_t *p = NULL;
  size_t len = 0;
  check(jinn_document_node_json(a->doc, id, &p, &len), "node_json");
  return (const char *)p;
}

static int count(const char *hay, const char *needle) {
  int n = 0;
  for (; (hay = strstr(hay, needle)) != NULL; hay += strlen(needle)) n++;
  return n;
}

static int verify(App *a) {
  const char *list = node_json(a, a->list), *status;
  const char *milk = strstr(list, "\"text\":\"Buy milk\"");
  const char *dog = strstr(list, "\"text\":\"Walk dog\"");
  const char *done = strstr(list, "[\"class\",\"item done\"]");
  const char *open = strstr(list, "[\"class\",\"item\"]");
  int ok = 1;
  if (count(list, "\"tag\":\"li\"") != 2) ok = 0, fprintf(stderr, "FAIL: expected 2 <li>\n");
  if (!milk || !dog || milk > dog) ok = 0, fprintf(stderr, "FAIL: expected Buy milk, Walk dog\n");
  if (!done || !open || done > milk || open < milk || open > dog)
    ok = 0, fprintf(stderr, "FAIL: expected Buy milk done, Walk dog open\n");
  status = node_json(a, a->status_text); /* `list` is invalid from here */
  if (!strstr(status, "\"text\":\"2 items, 1 done\""))
    ok = 0, fprintf(stderr, "FAIL: status is %s\n", status);
  if (a->diagnostics)
    ok = 0, fprintf(stderr, "FAIL: %d renders reported style diagnostics\n", a->diagnostics);
  return ok;
}

/* Whether the library is from the same SDK build as the headers: the public
 * version, the build id and every ABI number of the identity (jinn_sdk.h). */
#define IDENTITY_STR2(x) #x
#define IDENTITY_STR(x) IDENTITY_STR2(x)
static int sdk_identity_matches(void) {
  const char *id = jinn_sdk_identity_json();
  int abi = 0;
  if (!strstr(id, "\"build_id\":\"" JINN_SDK_BUILD_ID "\"") ||
      !strstr(id, "\"public_version\":\"" JINN_SDK_VERSION "\""))
    return 0;
#define IDENTITY_ABI(NAME)                                                    \
  if (strstr(id, "\"" #NAME "\":" IDENTITY_STR(NAME) ",") ||                  \
      strstr(id, "\"" #NAME "\":" IDENTITY_STR(NAME) "}"))                    \
    abi++;
  JINN_SDK_FOR_EACH_ABI(IDENTITY_ABI)
#undef IDENTITY_ABI
  return abi == JINN_SDK_ABI_COUNT;
}

int main(int argc, char **argv) {
  App app;
  App *a = &app;
  char *src, *font;
  size_t src_len, font_len;
  uint64_t rev = 0, status_p;
  uint32_t font_id = 0;
  const uint8_t *p = NULL;
  size_t len = 0;

  if (argc != 4) die("usage: todo-c <todo.xhtml> <font.ttf> <out-dir>");
  memset(a, 0, sizeof *a);
  a->out = argv[3];
  if (jinn_abi_version() != JINN_ABI_VERSION)
    die("ABI mismatch: header %d, library %u", JINN_ABI_VERSION, jinn_abi_version());
  /* Header and library must come from the same SDK build (jinn_sdk.h). */
  if (!sdk_identity_matches())
    die("SDK identity mismatch: library is %s", jinn_sdk_identity_json());
  printf("jinn SDK %s (build %.12s)\n", JINN_SDK_VERSION, JINN_SDK_BUILD_ID);
  printf("jinn %s (ABI %u)\n", jinn_version_string(), jinn_abi_version());

  /* The host reads files; jinn never touches the filesystem. */
  src = read_file(argv[1], &src_len);
  font = read_file(argv[2], &font_len);
  if (mkdir(a->out, 0755) != 0 && errno != EEXIST) die("cannot create %s", a->out);

  a->doc = jinn_document_new();
  a->r = jinn_renderer_new();
  if (!a->doc || !a->r) die("cannot create handles");
  check(jinn_renderer_add_font(a->r, (const uint8_t *)font, font_len, &font_id), "add_font");
  free(font);
  check(jinn_document_load_xml(a->doc, (const uint8_t *)src, src_len, &rev), "load_xml");
  free(src);

  /* The loader allocated ids in document order and we don't know them:
   * find_by_attribute is the only query the engine offers. */
  a->form = find(a, "id", "add-form");
  a->input = find(a, "id", "new-item");
  a->add = find(a, "id", "add");
  a->list = find(a, "id", "list");
  status_p = find(a, "id", "status");
  a->status_text = first_child(a, status_p); /* set_text needs the text node */
  printf("ids: form %llu, input %llu, add %llu, list %llu, status text %llu; next free %llu\n",
         (unsigned long long)a->form, (unsigned long long)a->input, (unsigned long long)a->add,
         (unsigned long long)a->list, (unsigned long long)a->status_text,
         (unsigned long long)jinn_document_next_id(a->doc));

  render(a, "loaded");

  click(a, a->input);
  settle(a, "input focused");

  type_text(a, "Buy milk");
  settle(a, "typed Buy milk");

  press(a, "Enter"); /* Enter in a text input inside a form -> submit */
  settle(a, "submitted with Enter");

  type_text(a, "Walk dog"); /* the field was cleared, so it holds just "Walk dog" */
  settle(a, "typed Walk dog");

  click(a, a->add); /* activate on the button, then submit on its form */
  settle(a, "clicked Add");

  click(a, a->items[0].button);
  settle(a, "toggled first item");

  printf("\nfinal list: %s\n", node_json(a, a->list));
  check(jinn_document_to_xml(a->doc, &p, &len), "to_xml");
  printf("\nfinal document (%zu bytes):\n%s\n", len, (const char *)p);

  if (!verify(a)) {
    fprintf(stderr, "todo: final document is wrong\n");
    return 1;
  }
  jinn_renderer_free(a->r);
  jinn_document_free(a->doc);
  printf("\nok: 2 items, 1 done, %d frames in %s\n", a->step, a->out);
  return 0;
}
