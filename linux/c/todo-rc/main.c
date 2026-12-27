/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * The todo app as compiled components, in C. The page (todo.xhtml) and its
 * components (components/app-header, components/todo-row) are compiled by
 * `jinnc build --target c` into todo.{h,c} and todo_row.{h,c}. This file
 * supplies the two handlers the page declares and a headless session feeding
 * the same scripted input as ../todo-c: every frame to <out-dir>/step-N.ppm,
 * every applied patch as one JSON line to <out-dir>/patches.jsonl, the
 * transcript to <out-dir>/session.log.
 *
 * Usage: todo-rc <out-dir> <font.ttf>
 * Exit 0 = the list holds "Buy milk" (done) and "Walk dog" (open), the status
 * line reads "2 items, 1 done" and no render reported style diagnostics.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "jinn.h"
#include "jinn_rt.h"
#include "jinn_sdk.h"
#include "todo.h"

#define WIDTH 480
#define HEIGHT 640

static void die(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  fprintf(stderr, "todo-rc: ");
  vfprintf(stderr, fmt, ap);
  fprintf(stderr, "\n");
  va_end(ap);
  exit(1);
}

static void check(JinnStatus s, const char *what) {
  const uint8_t *err = NULL;
  size_t len = 0;
  if (s == JINN_STATUS_OK) return;
  jinn_last_error_json(&err, &len);
  die("%s failed (status %u): %.*s", what, (unsigned)s, (int)len, err ? (const char *)err : "");
}

/* ---- the handlers: what the template leaves to host code -------------------- */

typedef struct App {
  unsigned long next; /* ids handed out */
} App;

static bool is_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }

/* `add` (submit): `draft` follows the field through j:bind-value. */
void todo_on_add(todo *c, void *user, const jinn_submit *ev) {
  App *app = user;
  const char *draft = todo_draft(c);
  size_t start = 0, end = strlen(draft);
  char id[32];
  char *title;
  todo_item item;
  (void)ev;
  while (start < end && is_space(draft[start])) start++;
  while (end > start && is_space(draft[end - 1])) end--;
  if (start == end) return;
  title = malloc(end - start + 1);
  if (title == NULL) die("out of memory");
  memcpy(title, draft + start, end - start);
  title[end - start] = '\0';
  app->next++;
  snprintf(id, sizeof id, "t%lu", app->next);
  item = todo_item_new(id, title);
  if (!todo_items_push(c, &item)) die("out of memory");
  free(title);
  /* Writing the field clears it (the engine adopts every write). */
  if (!todo_set_draft(c, "")) die("out of memory");
}

/* `toggle` (a row's emit): flip the item, count it. */
void todo_on_toggle(todo *c, void *user, const todo_row_toggle *ev, const char *id) {
  size_t i, n = todo_items_len(c);
  bool done;
  (void)user;
  (void)ev;
  for (i = 0; i < n; i++) {
    if (strcmp(todo_items_get(c, i)->id, id) == 0) break;
  }
  if (i == n) return;
  done = !todo_items_get(c, i)->done;
  todo_items_set_done(c, i, done);
  todo_set_done_count(c, todo_done_count(c) + (done ? 1 : -1));
}

/* ---- a headless session ------------------------------------------------------ */

typedef struct Session {
  JinnDocument *doc;
  JinnRenderer *r;
  jinn_ids ids;
  todo *todo;
  App app;
  FILE *patches;
  FILE *log;
  const char *out;
  int step;
  int diagnostics; /* renders that reported style diagnostics */
} Session;

static void logf_(Session *s, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vfprintf(s->log, fmt, ap);
  va_end(ap);
  va_start(ap, fmt);
  vfprintf(stdout, fmt, ap);
  va_end(ap);
}

/* One JSON line per applied patch, keys sorted:
 * {"after","base","ops","revision","step"}. Each flush sends at most one
 * patch, so the log shows exactly what every step changed. */
static void flush(Session *s, const char *why) {
  uint64_t base = jinn_document_revision(s->doc), rev = 0;
  const uint8_t *ops;
  size_t len;
  JinnStatus st = todo_flush(s->todo, s->doc, &rev);
  if (st != JINN_STATUS_OK) {
    if (st >= JINN_RT_DUPLICATE_KEY) die("flush failed: %s", todo_flush_error(s->todo));
    check(st, "flush");
  }
  ops = todo_last_patch(s->todo, &len);
  if (ops != NULL) {
    jinn_buf line;
    size_t n;
    jinn_buf_init(&line);
    jinn_buf_puts(&line, "{\"after\":");
    jinn_buf_json_str(&line, why);
    jinn_buf_puts(&line, ",\"base\":");
    jinn_buf_u64(&line, base);
    jinn_buf_puts(&line, ",\"ops\":");
    jinn_buf_put(&line, (const char *)ops, len);
    jinn_buf_puts(&line, ",\"revision\":");
    jinn_buf_u64(&line, rev);
    jinn_buf_puts(&line, ",\"step\":");
    jinn_buf_u64(&line, (uint64_t)s->step);
    jinn_buf_puts(&line, "}\n");
    if (line.oom) die("out of memory");
    fwrite(line.p, 1, line.len, s->patches);
    jinn_buf_free(&line);
    {
      jinn_json_doc d;
      if (jinn_json_parse(&d, ops, len) != JINN_STATUS_OK) die("the patch is not JSON");
      n = d.root.length;
      jinn_json_free(&d);
    }
    logf_(s, "  patch %llu -> %llu (%zu ops)\n", (unsigned long long)base, (unsigned long long)rev, n);
  }
}

static void render(Session *s, const char *what) {
  JinnFrame f;
  char path[1024];
  FILE *out;
  uint32_t x, y;
  const uint8_t *d = NULL;
  size_t dlen = 0;
  check(jinn_renderer_render(s->r, s->doc, WIDTH, HEIGHT, &f), "render");
  check(jinn_renderer_diagnostics_json(s->r, &d, &dlen), "diagnostics");
  if (!(dlen == 2 && memcmp(d, "[]", 2) == 0)) {
    logf_(s, "  style diagnostics: %.*s\n", (int)dlen, (const char *)d);
    s->diagnostics++;
  }
  snprintf(path, sizeof path, "%s/step-%d.ppm", s->out, s->step);
  out = fopen(path, "wb");
  if (out == NULL) die("cannot write %s: %s", path, strerror(errno));
  fprintf(out, "P6\n%u %u\n255\n", f.width, f.height);
  for (y = 0; y < f.height; y++) {
    for (x = 0; x < f.width; x++) {
      uint32_t px = f.pixels[(size_t)y * f.stride_pixels + x];
      unsigned char rgb[3];
      rgb[0] = (unsigned char)(px >> 16);
      rgb[1] = (unsigned char)(px >> 8);
      rgb[2] = (unsigned char)px;
      fwrite(rgb, 1, 3, out);
    }
  }
  fclose(out);
  logf_(s, "[step %d] %s (revision %llu)\n", s->step, what,
        (unsigned long long)jinn_document_revision(s->doc));
  s->step++;
}

/* Dispatch every queued event, flush once, render; until quiet. */
static void settle(Session *s, const char *what) {
  for (;;) {
    uint64_t before = jinn_document_revision(s->doc);
    const uint8_t *p;
    size_t len;
    JinnStatus st;
    while ((st = jinn_renderer_poll_event_json(s->r, &p, &len)) == JINN_STATUS_OK) {
      /* Valid until the next call passed the renderer; dispatch does not. */
      int handled = todo_dispatch(s->todo, p, len);
      logf_(s, "  event %.*s%s\n", (int)len, (const char *)p, handled ? "" : " (unrouted)");
    }
    if (st != JINN_STATUS_EMPTY) check(st, "poll_event_json");
    flush(s, what);
    if (jinn_document_revision(s->doc) == before && !jinn_renderer_needs_redraw(s->r)) break;
    render(s, what);
  }
}

static void click(Session *s, uint64_t id) {
  JinnRect r;
  float x, y;
  check(jinn_renderer_node_rect(s->r, id, &r), "node_rect");
  x = r.x + r.w / 2.0f;
  y = r.y + r.h / 2.0f;
  logf_(s, "> click node %llu at (%.0f, %.0f)\n", (unsigned long long)id, x, y);
  check(jinn_renderer_feed_pointer(s->r, x, y, -1, JINN_POINTER_PHASE_MOVE), "feed_pointer");
  check(jinn_renderer_feed_pointer(s->r, x, y, 0, JINN_POINTER_PHASE_DOWN), "feed_pointer");
  check(jinn_renderer_feed_pointer(s->r, x, y, 0, JINN_POINTER_PHASE_UP), "feed_pointer");
}

static void type_text(Session *s, const char *text) {
  logf_(s, "> type \"%s\"\n", text);
  check(jinn_renderer_feed_text(s->r, (const uint8_t *)text, strlen(text)), "feed_text");
}

static void press(Session *s, const char *key) {
  JinnModifiers none = {false, false, false, false};
  logf_(s, "> press %s\n", key);
  check(jinn_renderer_feed_key(s->r, (const uint8_t *)key, strlen(key), JINN_KEY_PHASE_DOWN, none), "feed_key");
  check(jinn_renderer_feed_key(s->r, (const uint8_t *)key, strlen(key), JINN_KEY_PHASE_UP, none), "feed_key");
}

static uint64_t by_id(Session *s, const char *id) {
  uint64_t node = 0;
  JinnStatus st = jinn_document_find_by_attribute(s->doc, (const uint8_t *)"id", 2, (const uint8_t *)id,
                                                  strlen(id), &node);
  if (st == JINN_STATUS_NOT_FOUND) die("no element with id \"%s\"", id);
  check(st, "find_by_attribute");
  return node;
}

/* A node's subtree as parsed JSON (the conformance snapshot shape). */
static void node_json(Session *s, uint64_t id, jinn_json_doc *d) {
  const uint8_t *p;
  size_t len;
  check(jinn_document_node_json(s->doc, id, &p, &len), "node_json");
  if (jinn_json_parse(d, p, len) != JINN_STATUS_OK) die("node_json is not JSON");
}

/* The first element with tag `tag` in document order (the node included). */
static uint64_t find_tag(const jinn_json *n, const char *tag) {
  const jinn_json *t = jinn_json_get(n, "tag"), *kids = jinn_json_get(n, "children");
  size_t i;
  if (t != NULL && strcmp(t->string, tag) == 0) return jinn_json_get(n, "id")->uint;
  for (i = 0; kids != NULL && i < kids->length; i++) {
    uint64_t found = find_tag(jinn_json_at(kids, i), tag);
    if (found != 0) return found;
  }
  return 0;
}

/* The `n`th item's button. */
static uint64_t item_button(Session *s, size_t n) {
  jinn_json_doc d;
  const jinn_json *li;
  uint64_t button;
  node_json(s, by_id(s, "list"), &d);
  li = jinn_json_at(jinn_json_get(&d.root, "children"), n);
  if (li == NULL) die("no item %zu", n);
  button = find_tag(li, "button");
  if (button == 0) die("row has no button");
  jinn_json_free(&d);
  return button;
}

static void text_of(const jinn_json *n, jinn_buf *out) {
  const jinn_json *t = jinn_json_get(n, "text"), *kids = jinn_json_get(n, "children");
  size_t i;
  if (t != NULL) jinn_buf_puts(out, t->string);
  for (i = 0; kids != NULL && i < kids->length; i++) text_of(jinn_json_at(kids, i), out);
}

static const char *attr_of(const jinn_json *n, const char *name) {
  const jinn_json *attrs = jinn_json_get(n, "attrs");
  size_t i;
  for (i = 0; attrs != NULL && i < attrs->length; i++) {
    const jinn_json *pair = jinn_json_at(attrs, i);
    if (strcmp(jinn_json_at(pair, 0)->string, name) == 0) return jinn_json_at(pair, 1)->string;
  }
  return NULL;
}

/* Row `i` of the rendered list: its title text and whether it is styled done. */
static int row_is(const jinn_json *list, size_t i, const char *title, bool done) {
  const jinn_json *li = jinn_json_at(jinn_json_get(list, "children"), i);
  const char *cls;
  jinn_buf text;
  int ok;
  if (li == NULL) return 0;
  cls = attr_of(li, "class");
  jinn_buf_init(&text);
  text_of(li, &text);
  ok = text.p != NULL && strncmp(text.p, title, strlen(title)) == 0 && cls != NULL &&
       (strstr(cls, "done") != NULL) == done;
  jinn_buf_free(&text);
  return ok;
}

/* The final state, both as the app holds it and as the document shows it. */
static int verify(Session *s) {
  jinn_json_doc d;
  jinn_buf status;
  int ok = 1;
  const jinn_json *kids;

  if (todo_items_len(s->todo) != 2 || !todo_items_get(s->todo, 0)->done ||
      todo_items_get(s->todo, 1)->done || todo_done_count(s->todo) != 1 ||
      todo_draft(s->todo)[0] != '\0')
    ok = 0, fprintf(stderr, "FAIL: app state is not [Buy milk (done), Walk dog], 1 done\n");

  node_json(s, by_id(s, "list"), &d);
  kids = jinn_json_get(&d.root, "children");
  if (kids == NULL || kids->length != 2) ok = 0, fprintf(stderr, "FAIL: expected 2 rows\n");
  if (!row_is(&d.root, 0, "Buy milk", true)) ok = 0, fprintf(stderr, "FAIL: row 0 is not Buy milk, done\n");
  if (!row_is(&d.root, 1, "Walk dog", false)) ok = 0, fprintf(stderr, "FAIL: row 1 is not Walk dog, open\n");
  jinn_json_free(&d);

  node_json(s, by_id(s, "status"), &d);
  jinn_buf_init(&status);
  text_of(&d.root, &status);
  jinn_json_free(&d);
  printf("\n%d frames in %s; status: \"%s\"\n", s->step, s->out, status.p ? status.p : "");
  if (status.p == NULL || strcmp(status.p, "2 items, 1 done") != 0)
    ok = 0, fprintf(stderr, "FAIL: status is not \"2 items, 1 done\"\n");
  jinn_buf_free(&status);

  if (s->diagnostics)
    ok = 0, fprintf(stderr, "FAIL: %d renders reported style diagnostics\n", s->diagnostics);
  return ok;
}

/* The scripted input, the same as ../todo-c's. */
static void run_script(Session *s) {
  click(s, by_id(s, "new-item"));
  settle(s, "input focused");
  type_text(s, "Buy milk");
  settle(s, "typed Buy milk");
  press(s, "Enter"); /* Enter in a text input inside a form submits */
  settle(s, "submitted with Enter");
  type_text(s, "Walk dog"); /* the field was cleared */
  settle(s, "typed Walk dog");
  click(s, by_id(s, "add")); /* activate on the button (unrouted), then submit */
  settle(s, "clicked Add");
  click(s, item_button(s, 0));
  settle(s, "toggled first item");
}

static uint8_t *read_file(const char *path, size_t *len) {
  FILE *f = fopen(path, "rb");
  long n = 0;
  uint8_t *buf;
  if (f == NULL) die("cannot open %s: %s", path, strerror(errno));
  if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0) die("cannot size %s", path);
  buf = malloc((size_t)n + 1);
  if (buf == NULL || fread(buf, 1, (size_t)n, f) != (size_t)n) die("cannot read %s", path);
  fclose(f);
  *len = (size_t)n;
  return buf;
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
  Session s;
  uint8_t *font;
  size_t font_len;
  uint32_t font_id;
  char path[1024];
  int ok;
  if (argc != 3) die("usage: todo-rc <out-dir> <font.ttf>");
  if (jinn_abi_version() != JINN_ABI_VERSION) die("ABI mismatch");
  /* Header and library must come from the same SDK build (jinn_sdk.h). */
  if (!sdk_identity_matches())
    die("library and header are from different SDK builds");
  printf("jinn SDK %s (build %.12s)\n", JINN_SDK_VERSION, JINN_SDK_BUILD_ID);
  memset(&s, 0, sizeof s);
  s.out = argv[1];
  mkdir(s.out, 0777);
  snprintf(path, sizeof path, "%s/patches.jsonl", s.out);
  if ((s.patches = fopen(path, "wb")) == NULL) die("cannot write %s", path);
  snprintf(path, sizeof path, "%s/session.log", s.out);
  if ((s.log = fopen(path, "wb")) == NULL) die("cannot write %s", path);

  s.r = jinn_renderer_new();
  s.doc = jinn_document_new();
  if (s.r == NULL || s.doc == NULL) die("cannot create the renderer or document");
  font = read_file(argv[2], &font_len);
  check(jinn_renderer_add_font(s.r, font, font_len, &font_id), "add_font");
  free(font);

  /* Mount into the empty document (ids from 1). */
  check(jinn_ids_after(&s.ids, s.doc), "ids_after");
  s.todo = todo_new(&s.ids, NULL, &s.app);
  if (s.todo == NULL) die("out of memory");
  todo_mount(s.todo, 0, 0);
  flush(&s, "mount");
  render(&s, "loaded");

  run_script(&s);

  ok = verify(&s);
  printf("%s\n", ok ? "all checks passed" : "FAILED");

  fclose(s.patches);
  fclose(s.log);
  todo_free(s.todo);
  jinn_document_free(s.doc);
  jinn_renderer_free(s.r);
  return ok ? 0 : 1;
}
