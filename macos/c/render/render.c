/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * render: load one jinn document, render it once on the CPU and write the
 * frame as a binary PPM, printing what the renderer had to say about it.
 *
 *   render <document> [--width W] [--height H] [--scale S] [--out frame.ppm]
 *          [--fonts DIR] [--kit] [--theme NAME] [--scheme NAME] [--strict]
 *
 * <document> is a jinn document (XML with xmlns="jinn:document:1"). That
 * includes the flat document `jinnc build page.xhtml --out dir` writes for a
 * compiled page (its initial state, components expanded, styles merged);
 * add --kit to give such a page the Kit stylesheet and theme it expects.
 *
 * Exit status: 0 the frame was written (diagnostics, if any, were printed);
 * 1 the document could not be loaded or the frame not written; 2 a usage
 * error; 3 --strict and the render reported diagnostics.
 */
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "jinn.h"
#include "jinn_kit.h"
#include "jinn_rt.h"  /* jinn_ids and the small JSON reader */
#include "jinn_sdk.h" /* SDK version and build identity */

#define PROG "render"

typedef struct {
  const char *document;
  const char *out;
  const char *fonts;
  const char *theme;
  const char *scheme;
  uint32_t width, height; /* CSS px */
  float scale;
  int kit, strict;
} Options;

static void usage(FILE *to) {
  fprintf(to,
          "usage: %s <document> [--width W] [--height H] [--scale S] [--out frame.ppm]\n"
          "              [--fonts DIR] [--kit] [--theme NAME] [--scheme NAME] [--strict]\n"
          "  --width, --height  viewport in CSS px (default 480 x 640)\n"
          "  --scale            device pixels per CSS px (default 1); the frame is\n"
          "                     width*scale by height*scale pixels\n"
          "  --out              the PPM to write (default frame.ppm)\n"
          "  --fonts            directory holding NotoSans-Regular.ttf and NotoSans-Bold.ttf\n"
          "                     (default: $JINN_SDK_DIR/sdk/share/jinn/fonts)\n"
          "  --kit              install the Kit icons and stylesheet and apply a theme\n"
          "  --theme, --scheme  Kit theme and scheme (imply --kit; default auto, auto)\n"
          "  --strict           exit with status 3 when the render reported diagnostics\n",
          PROG);
}

/* Report the library's last error and give up. */
static void die(const char *what) {
  const uint8_t *err = NULL;
  size_t len = 0;
  jinn_last_error_json(&err, &len);
  fprintf(stderr, "%s: %s", PROG, what);
  if (err != NULL && len != 0) fprintf(stderr, ": %.*s", (int)len, (const char *)err);
  fprintf(stderr, "\n");
  exit(1);
}

static int parse_uint(const char *text, uint32_t *out) {
  char *end = NULL;
  unsigned long v;
  errno = 0;
  v = strtoul(text, &end, 10);
  if (errno != 0 || end == text || *end != '\0' || v == 0 || v > JINN_MAX_FRAME_DIMENSION) return 0;
  *out = (uint32_t)v;
  return 1;
}

static int parse_options(int argc, char **argv, Options *o) {
  int i;
  memset(o, 0, sizeof *o);
  o->out = "frame.ppm";
  o->width = 480;
  o->height = 640;
  o->scale = 1.0f;
  o->fonts = NULL;
  for (i = 1; i < argc; i++) {
    const char *a = argv[i];
    const char *v = (i + 1 < argc) ? argv[i + 1] : NULL;
    if (strcmp(a, "--kit") == 0) {
      o->kit = 1;
    } else if (strcmp(a, "--strict") == 0) {
      o->strict = 1;
    } else if (strcmp(a, "--width") == 0 || strcmp(a, "--height") == 0) {
      uint32_t n;
      if (v == NULL || !parse_uint(v, &n)) {
        fprintf(stderr, "%s: %s needs a whole number from 1 to %d\n", PROG, a, JINN_MAX_FRAME_DIMENSION);
        return 0;
      }
      if (a[2] == 'w') o->width = n; else o->height = n;
      i++;
    } else if (strcmp(a, "--scale") == 0) {
      char *end = NULL;
      double s;
      if (v == NULL) { fprintf(stderr, "%s: --scale needs a number\n", PROG); return 0; }
      s = strtod(v, &end);
      if (end == v || *end != '\0' || !(s > 0.0) || s > 16.0) {
        fprintf(stderr, "%s: --scale needs a number above 0 and at most 16\n", PROG);
        return 0;
      }
      o->scale = (float)s;
      i++;
    } else if (strcmp(a, "--out") == 0 || strcmp(a, "--fonts") == 0 || strcmp(a, "--theme") == 0 ||
               strcmp(a, "--scheme") == 0) {
      if (v == NULL) { fprintf(stderr, "%s: %s needs a value\n", PROG, a); return 0; }
      if (strcmp(a, "--out") == 0) o->out = v;
      else if (strcmp(a, "--fonts") == 0) o->fonts = v;
      else if (strcmp(a, "--theme") == 0) { o->theme = v; o->kit = 1; }
      else { o->scheme = v; o->kit = 1; }
      i++;
    } else if (a[0] == '-' && a[1] == '-') {
      fprintf(stderr, "%s: unknown option %s\n", PROG, a);
      return 0;
    } else if (o->document == NULL) {
      o->document = a;
    } else {
      fprintf(stderr, "%s: more than one document given (%s)\n", PROG, a);
      return 0;
    }
  }
  if (o->document == NULL) {
    fprintf(stderr, "%s: no document given\n", PROG);
    return 0;
  }
  if (o->theme == NULL) o->theme = "auto";
  if (o->scheme == NULL) o->scheme = "auto";
  if (o->fonts == NULL) {
    static char dir[4096];
    const char *sdk = getenv("JINN_SDK_DIR");
    if (sdk == NULL || *sdk == '\0') {
      fprintf(stderr, "%s: give --fonts DIR or set JINN_SDK_DIR to the SDK\n", PROG);
      return 0;
    }
    if (snprintf(dir, sizeof dir, "%s/sdk/share/jinn/fonts", sdk) >= (int)sizeof dir) {
      fprintf(stderr, "%s: JINN_SDK_DIR is too long\n", PROG);
      return 0;
    }
    o->fonts = dir;
  }
  return 1;
}

/* The whole file, with a NUL after it. */
static uint8_t *read_file(const char *path, size_t *len) {
  FILE *f = fopen(path, "rb");
  uint8_t *buf = NULL;
  size_t cap = 0, n = 0;
  if (f == NULL) {
    fprintf(stderr, "%s: cannot read %s: %s\n", PROG, path, strerror(errno));
    return NULL;
  }
  for (;;) {
    size_t got;
    if (n + 4096 + 1 > cap) {
      uint8_t *bigger;
      cap = cap ? cap * 2 : 8192;
      bigger = (uint8_t *)realloc(buf, cap);
      if (bigger == NULL) { free(buf); fclose(f); fprintf(stderr, "%s: out of memory\n", PROG); return NULL; }
      buf = bigger;
    }
    got = fread(buf + n, 1, cap - n - 1, f);
    n += got;
    if (got == 0) break;
  }
  if (ferror(f)) {
    fprintf(stderr, "%s: cannot read %s\n", PROG, path);
    free(buf);
    fclose(f);
    return NULL;
  }
  fclose(f);
  buf[n] = '\0';
  *len = n;
  return buf;
}

/* A load failure in words: "line 3, column 9: unknown_entity", then the
 * library's own JSON, which also carries the detail some codes have. */
static void explain_parse_error(void) {
  const uint8_t *err = NULL;
  size_t len = 0;
  jinn_json_doc d;
  const jinn_json *code, *line, *col;
  jinn_last_error_json(&err, &len);
  if (jinn_json_parse(&d, err, len) == JINN_STATUS_OK) {
    code = jinn_json_get(&d.root, "code");
    line = jinn_json_get(&d.root, "line");
    col = jinn_json_get(&d.root, "col");
    if (code != NULL && line != NULL && col != NULL)
      fprintf(stderr, "%s: line %" PRIu64 ", column %" PRIu64 ": %s\n", PROG, line->uint, col->uint,
              code->string);
  }
  jinn_json_free(&d);
  fprintf(stderr, "%s: last error: %.*s\n", PROG, (int)len, (const char *)err);
}

/* Print each render diagnostic on its own line; the count is returned. */
static size_t print_diagnostics(const JinnRenderer *r) {
  const uint8_t *p = NULL;
  size_t len = 0, i, n = 0;
  jinn_json_doc d;
  if (jinn_renderer_diagnostics_json(r, &p, &len) != JINN_STATUS_OK) die("diagnostics");
  if (jinn_json_parse(&d, p, len) != JINN_STATUS_OK) die("the diagnostics are not JSON");
  n = d.root.length;
  for (i = 0; i < n; i++) {
    const jinn_json *e = jinn_json_at(&d.root, i);
    const jinn_json *code = jinn_json_get(e, "code"), *node = jinn_json_get(e, "node"),
                    *prop = jinn_json_get(e, "property"), *msg = jinn_json_get(e, "message");
    fprintf(stderr, "diagnostic: %s node=%" PRIu64 " property=\"%s\": %s\n",
            code ? code->string : "?", node ? node->uint : 0, prop ? prop->string : "",
            msg ? msg->string : "");
  }
  jinn_json_free(&d);
  return n;
}

/* A fingerprint of the pixels, and how many different colours there are
 * (a blank frame has one). */
static void frame_stats(const JinnFrame *f, uint64_t *hash, size_t *colours) {
  uint32_t seen[16];
  size_t n = 0, y, x, k;
  uint64_t h = 1469598103934665603ull;
  for (y = 0; y < f->height; y++)
    for (x = 0; x < f->width; x++) {
      uint32_t px = f->pixels[y * f->stride_pixels + x];
      h = (h ^ px) * 1099511628211ull;
      for (k = 0; k < n && seen[k] != px; k++) {}
      if (k == n && n < sizeof seen / sizeof seen[0]) seen[n++] = px;
    }
  *hash = h;
  *colours = n; /* 16 means "16 or more" */
}

int main(int argc, char **argv) {
  Options o;
  JinnDocument *doc;
  JinnRenderer *r;
  JinnFrame frame;
  JinnStatus s;
  uint8_t *src;
  size_t src_len = 0, diagnostics;
  uint64_t revision = 0, root = 0, hash;
  size_t colours;
  uint32_t px_w, px_h;

  if (argc == 2 && (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)) {
    usage(stdout);
    return 0;
  }
  if (!parse_options(argc, argv, &o)) {
    usage(stderr);
    return 2;
  }
  px_w = (uint32_t)((double)o.width * o.scale + 0.5);
  px_h = (uint32_t)((double)o.height * o.scale + 0.5);
  if (px_w == 0 || px_h == 0 || px_w > JINN_MAX_FRAME_DIMENSION || px_h > JINN_MAX_FRAME_DIMENSION) {
    fprintf(stderr, "%s: the frame would be %ux%u pixels; each side must be 1 to %d\n", PROG, px_w, px_h,
            JINN_MAX_FRAME_DIMENSION);
    return 2;
  }

  /* The library must be the one the headers describe. */
  if (jinn_abi_version() != JINN_ABI_VERSION) {
    fprintf(stderr, "%s: the library and the headers differ in ABI version\n", PROG);
    return 1;
  }

  src = read_file(o.document, &src_len);
  if (src == NULL) return 1;

  doc = jinn_document_new();
  r = jinn_renderer_new();
  if (doc == NULL || r == NULL) die("out of memory");
  if (jinn_kit_load_fonts(r, o.fonts) != JINN_STATUS_OK) die("cannot load the fonts");
  if (jinn_renderer_set_scale(r, o.scale) != JINN_STATUS_OK) die("scale");

  s = jinn_document_load_xml(doc, src, src_len, &revision);
  free(src);
  if (s == JINN_STATUS_PARSE_FAILED) {
    fprintf(stderr, "%s: %s: not a jinn document\n", PROG, o.document);
    explain_parse_error();
    jinn_document_free(doc);
    jinn_renderer_free(r);
    return 1;
  }
  if (s != JINN_STATUS_OK) die("load");

  if (o.kit) {
    jinn_ids ids;
    int ops = 0;
    if (jinn_kit_install(r) != JINN_STATUS_OK) die("install the Kit icons");
    if (jinn_document_root(doc, &root) != JINN_STATUS_OK) die("the document has no root");
    if (jinn_ids_after(&ids, doc) != JINN_STATUS_OK) die("ids");
    {
      uint64_t style_id = jinn_ids_next(&ids), text_id = jinn_ids_next(&ids);
      if (jinn_kit_install_style(doc, root, style_id, text_id) != JINN_STATUS_OK) die("install the Kit stylesheet");
    }
    if (jinn_kit_apply_theme(doc, root, o.theme, o.scheme, &ops) != JINN_STATUS_OK) die("apply the theme");
    printf("kit: theme %s, scheme %s\n", jinn_kit_resolve_theme(o.theme), jinn_kit_resolve_scheme(o.scheme));
  }

  if (jinn_renderer_render(r, doc, px_w, px_h, &frame) != JINN_STATUS_OK) die("render");
  diagnostics = print_diagnostics(r);
  frame_stats(&frame, &hash, &colours);
  if (jinn_kit_write_ppm(&frame, o.out) != JINN_STATUS_OK) die("write the frame");
  printf("frame: %ux%u pixels (%ux%u CSS px at scale %g), %s%zu colours, checksum %016" PRIx64 "\n",
         frame.width, frame.height, o.width, o.height, (double)o.scale, colours >= 16 ? "at least " : "",
         colours, hash);
  printf("diagnostics: %zu\n", diagnostics);
  printf("wrote %s\n", o.out);

  jinn_document_free(doc);
  jinn_renderer_free(r);
  return (o.strict && diagnostics != 0) ? 3 : 0;
}
