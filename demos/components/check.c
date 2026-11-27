/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * Checks jinnc's static output for app.xhtml and renders it.
 *
 * `jinnc build app.xhtml --out build` folds the include, the two components
 * and every literal prop into one plain document (build/app.xhtml) and a
 * manifest (build/app.manifest.json). This program loads that document into
 * jinn, renders it offscreen, and checks the points the README describes:
 * nothing of the template language is left, instance roots are numbered in
 * document order, a bool prop became a flag, escaped props stay escaped,
 * page slot content is not stamped with the component, fallbacks appear when
 * no slot content is given. Exit status 0 means every check passed.
 *
 * Usage: components-check <build-dir> <fonts-dir> <frame.ppm>
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "jinn.h"
#include "jinn_kit.h" /* jinn_kit_load_fonts, jinn_kit_write_ppm */
#include "jinn_sdk.h" /* SDK version and build identity */
#include "jinn_rt.h"  /* jinn_json_parse and friends, jinn_buf */

#define WIDTH 400
#define HEIGHT 600

static int failures;

static void die(const char *what) {
  const uint8_t *err = NULL;
  size_t len = 0;
  jinn_last_error_json(&err, &len);
  fprintf(stderr, "components-check: %s", what);
  if (err && len) fprintf(stderr, ": %.*s", (int)len, (const char *)err);
  fprintf(stderr, "\n");
  exit(1);
}

static void ok(JinnStatus s, const char *what) {
  if (s != JINN_STATUS_OK) die(what);
}

static void expect(int cond, const char *what) {
  printf("  %s %s\n", cond ? "ok  " : "FAIL", what);
  if (!cond) failures++;
}

static uint8_t *read_file(const char *path, size_t *len) {
  FILE *f = fopen(path, "rb");
  long n = 0;
  uint8_t *buf;
  if (f == NULL) {
    fprintf(stderr, "components-check: cannot open %s: %s\n", path, strerror(errno));
    exit(1);
  }
  if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0) die("size");
  buf = malloc((size_t)n + 1);
  if (buf == NULL || fread(buf, 1, (size_t)n, f) != (size_t)n) die("read");
  fclose(f);
  buf[n] = '\0';
  *len = (size_t)n;
  return buf;
}

/* ---- reading node JSON: {"id","tag","attrs":[[k,v],...],"children":[...]} ---- */

static const char *attr(const jinn_json *n, const char *name) {
  const jinn_json *attrs = jinn_json_get(n, "attrs");
  size_t i;
  for (i = 0; attrs != NULL && i < attrs->length; i++) {
    const jinn_json *pair = jinn_json_at(attrs, i);
    if (strcmp(jinn_json_at(pair, 0)->string, name) == 0) return jinn_json_at(pair, 1)->string;
  }
  return NULL;
}

static void text_of(const jinn_json *n, jinn_buf *out) {
  const jinn_json *t = jinn_json_get(n, "text"), *kids = jinn_json_get(n, "children");
  size_t i;
  if (t != NULL) jinn_buf_puts(out, t->string);
  for (i = 0; kids != NULL && i < kids->length; i++) text_of(jinn_json_at(kids, i), out);
}

/* The first descendant (or the node itself) whose `name` attribute is `value`. */
static const jinn_json *find(const jinn_json *n, const char *name, const char *value) {
  const jinn_json *kids = jinn_json_get(n, "children");
  const char *v = attr(n, name);
  size_t i;
  if (v != NULL && strcmp(v, value) == 0) return n;
  for (i = 0; kids != NULL && i < kids->length; i++) {
    const jinn_json *hit = find(jinn_json_at(kids, i), name, value);
    if (hit != NULL) return hit;
  }
  return NULL;
}

/* An instance root by its data-ji number, parsed into `d`. */
static int instance(JinnDocument *doc, const char *ji, jinn_json_doc *d) {
  uint64_t id = 0;
  const uint8_t *p = NULL;
  size_t len = 0;
  if (jinn_document_find_by_attribute(doc, (const uint8_t *)"data-ji", 7, (const uint8_t *)ji,
                                      strlen(ji), &id) != JINN_STATUS_OK)
    return 0;
  ok(jinn_document_node_json(doc, id, &p, &len), "node_json");
  if (jinn_json_parse(d, p, len) != JINN_STATUS_OK) die("node_json is not JSON");
  return 1;
}

static int text_has(const jinn_json *n, const char *needle) {
  jinn_buf b;
  int has;
  jinn_buf_init(&b);
  text_of(n, &b);
  has = b.p != NULL && strstr(b.p, needle) != NULL;
  jinn_buf_free(&b);
  return has;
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
  char path[1024];
  uint8_t *src, *manifest;
  size_t src_len, manifest_len;
  JinnDocument *doc;
  JinnRenderer *r;
  JinnFrame frame;
  jinn_json_doc d;
  const jinn_json *n;
  const uint8_t *diag = NULL;
  size_t diag_len = 0;
  uint64_t rev = 0;
  const char *s;

  if (argc != 4) {
    fprintf(stderr, "usage: components-check <build-dir> <fonts-dir> <frame.ppm>\n");
    return 2;
  }
  /* Header and library must come from the same SDK build (jinn_sdk.h). */
  if (!sdk_identity_matches())
    die("library and header are from different SDK builds");
  printf("jinn SDK %s (build %.12s)\n", JINN_SDK_VERSION, JINN_SDK_BUILD_ID);
  snprintf(path, sizeof path, "%s/app.xhtml", argv[1]);
  src = read_file(path, &src_len);
  snprintf(path, sizeof path, "%s/app.manifest.json", argv[1]);
  manifest = read_file(path, &manifest_len);

  printf("the template language is gone:\n");
  expect(strstr((char *)src, "{{") == NULL, "no {{ }} left");
  expect(strstr((char *)src, "@prop") == NULL && strstr((char *)src, "@if") == NULL &&
             strstr((char *)src, "@include") == NULL,
         "no @prop, @if or @include left");
  expect(strstr((char *)src, "jinn:build:1") == NULL, "no build namespace left");
  expect(strstr((char *)src, "<todo-item") == NULL && strstr((char *)src, "<icon-button") == NULL,
         "component tags were replaced by their templates");

  doc = jinn_document_new();
  r = jinn_renderer_new();
  if (doc == NULL || r == NULL) die("out of memory");
  ok(jinn_kit_load_fonts(r, argv[2]), "load fonts");
  ok(jinn_document_load_xml(doc, src, src_len, &rev), "load the static output");
  ok(jinn_renderer_render(r, doc, WIDTH, HEIGHT, &frame), "render");
  ok(jinn_renderer_diagnostics_json(r, &diag, &diag_len), "diagnostics");
  printf("the document loads and renders:\n");
  expect(diag_len == 2 && memcmp(diag, "[]", 2) == 0, "no style diagnostics");

  printf("instances are numbered in document order:\n");
  expect(instance(doc, "6", &d) && (jinn_json_free(&d), 1), "data-ji 1..6 exist");
  expect(!instance(doc, "7", &d), "no data-ji 7");

  printf("first item (done=\"true\", class=\"first\", slot content):\n");
  if (!instance(doc, "1", &d)) die("no data-ji 1");
  n = &d.root;
  expect(strcmp(jinn_json_get(n, "tag")->string, "li") == 0, "root is the template's <li>");
  expect(attr(n, "data-done") != NULL, "bool prop became the flag data-done");
  s = attr(n, "class");
  expect(s != NULL && strstr(s, "first") != NULL, "class=\"first\" was added to the root");
  expect(text_has(n, "Buy milk") && text_has(n, "2 litres, semi-skimmed"), "title and slot text");
  expect(find(n, "class", "hint") != NULL && text_has(n, "done"), "@if (done) branch kept");
  jinn_json_free(&d);

  printf("second item (escaped title, named slot):\n");
  if (!instance(doc, "3", &d)) die("no data-ji 3");
  n = &d.root;
  expect(attr(n, "data-done") == NULL, "no data-done flag");
  expect(text_has(n, "Fish & chips <tonight>"), "escaped title is text");
  n = find(&d.root, "data-ji", "4");
  s = n ? attr(n, "aria-label") : NULL;
  expect(s != NULL && strcmp(s, "Toggle Fish & chips <tonight>") == 0,
         "nested icon-button got the title in aria-label");
  n = find(&d.root, "class", "note");
  expect(n != NULL && strcmp(jinn_json_get(n, "tag")->string, "em") == 0 &&
             attr(n, "data-jc") == NULL,
         "page slot content is not stamped with the component");
  expect(text_has(&d.root, "urgent") && !text_has(&d.root, "{none}"), "named slot filled");
  jinn_json_free(&d);

  printf("third item (no slot content):\n");
  if (!instance(doc, "5", &d)) die("no data-ji 5");
  expect(text_has(&d.root, "Walk {dog}"), "single braces are text");
  expect(text_has(&d.root, "no details") && text_has(&d.root, "{none}"), "slot fallbacks shown");
  jinn_json_free(&d);

  printf("the manifest:\n");
  if (jinn_json_parse(&d, manifest, manifest_len) != JINN_STATUS_OK) die("manifest is not JSON");
  n = jinn_json_get(&d.root, "components");
  expect(n != NULL && n->length == 2, "two components");
  if (n != NULL && n->length == 2) {
    size_t i;
    for (i = 0; i < 2; i++) {
      const jinn_json *c = jinn_json_at(n, i);
      const jinn_json *inst = jinn_json_get(c, "instances");
      const jinn_json *code = jinn_json_get(c, "code");
      const char *name = jinn_json_get(c, "name")->string;
      char what[96];
      snprintf(what, sizeof what, "%s has 3 instances", name);
      expect(inst != NULL && inst->length == 3, what);
      if (strcmp(name, "icon-button") == 0)
        expect(code != NULL && code->length == 1, "icon-button lists its code file");
    }
  }
  jinn_json_free(&d);

  ok(jinn_kit_write_ppm(&frame, argv[3]), "write frame");
  printf("frame: %ux%u written to %s\n", frame.width, frame.height, argv[3]);
  printf("%s\n", failures ? "FAILED" : "all checks passed");

  free(src);
  free(manifest);
  jinn_renderer_free(r);
  jinn_document_free(doc);
  return failures ? 1 : 0;
}
