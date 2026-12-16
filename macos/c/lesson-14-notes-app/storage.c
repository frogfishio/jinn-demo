/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/* Reading and writing the notebook file; see storage.h. C99, standard library only. */
#include "storage.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_FILE_BYTES ((size_t)16 * 1024 * 1024)

/* Write a sentence into the caller's error buffer, if it gave one. */
static void set_error(char *err, size_t errcap, const char *fmt, ...) {
  va_list ap;
  if (err == NULL || errcap == 0) return;
  va_start(ap, fmt);
  vsnprintf(err, errcap, fmt, ap);
  va_end(ap);
}

/* ---- writing JSON ------------------------------------------------------------- */

static void indent(StrBuf *out, int levels) {
  int i;
  for (i = 0; i < levels; i++) strbuf_puts(out, "  ");
}

static void put_bool(StrBuf *out, int v) { strbuf_puts(out, v ? "true" : "false"); }

void storage_to_json(const Notebook *nb, StrBuf *out) {
  size_t i;
  strbuf_puts(out, "{\n  \"notes\": [");
  for (i = 0; i < nb->count; i++) {
    const Note *n = &nb->notes[i];
    strbuf_puts(out, i ? ",\n" : "\n");
    indent(out, 2);
    strbuf_puts(out, "{\n");
    indent(out, 3);
    strbuf_puts(out, "\"id\": ");
    strbuf_put_uint(out, n->id);
    strbuf_puts(out, ",\n");
    indent(out, 3);
    strbuf_puts(out, "\"title\": ");
    json_write_string(out, n->title);
    strbuf_puts(out, ",\n");
    indent(out, 3);
    strbuf_puts(out, "\"body\": ");
    json_write_string(out, n->body);
    strbuf_puts(out, ",\n");
    indent(out, 3);
    strbuf_puts(out, "\"starred\": ");
    put_bool(out, n->starred);
    strbuf_putc(out, '\n');
    indent(out, 2);
    strbuf_putc(out, '}');
  }
  if (nb->count > 0) {
    strbuf_putc(out, '\n');
    indent(out, 1);
  }
  strbuf_puts(out, "],\n  \"next_id\": ");
  strbuf_put_uint(out, nb->next_id);
  strbuf_puts(out, ",\n  \"settings\": {\n    \"dark\": ");
  put_bool(out, nb->settings.dark);
  strbuf_puts(out, ",\n    \"compact\": ");
  put_bool(out, nb->settings.compact);
  strbuf_puts(out, ",\n    \"previews\": ");
  put_bool(out, nb->settings.previews);
  strbuf_puts(out, "\n  }\n}\n");
}

/* ---- reading JSON ------------------------------------------------------------- */

/* The member `key` of `obj`, which must exist and have this type. */
static const Json *need(const Json *obj, const char *key, JsonType type, char *err,
                        size_t errcap) {
  static const char *const kinds[] = {"nothing", "a yes/no value", "a number", "a text", "a list",
                                      "an object"};
  const Json *v = json_member(obj, key);
  if (v == NULL) {
    set_error(err, errcap, "The notebook JSON has no \"%s\".", key);
    return NULL;
  }
  if (v->type != type) {
    set_error(err, errcap, "The notebook JSON needs %s for \"%s\".", kinds[type], key);
    return NULL;
  }
  return v;
}

/* A whole number of 0 or more (ids are held exactly). */
static const Json *need_uint(const Json *obj, const char *key, char *err, size_t errcap) {
  const Json *v = need(obj, key, JSON_NUMBER, err, errcap);
  if (v != NULL && !v->is_uint) {
    set_error(err, errcap, "The notebook JSON needs a whole number of 0 or more for \"%s\".", key);
    return NULL;
  }
  return v;
}

/* Read one note object and append it. 0 on success. */
static int read_note(const Json *item, Notebook *nb, char *err, size_t errcap) {
  const Json *id, *title, *body, *starred;
  if (item->type != JSON_OBJECT) {
    set_error(err, errcap, "Each note in the notebook JSON must be an object.");
    return 1;
  }
  id = need_uint(item, "id", err, errcap);
  title = id ? need(item, "title", JSON_STRING, err, errcap) : NULL;
  body = title ? need(item, "body", JSON_STRING, err, errcap) : NULL;
  starred = body ? need(item, "starred", JSON_BOOL, err, errcap) : NULL;
  if (starred == NULL) return 1;
  if (notebook_push(nb, id->uint, title->string, body->string, starred->boolean)) {
    set_error(err, errcap, "Out of memory.");
    return 1;
  }
  return 0;
}

int storage_from_json(const Json *root, Notebook *nb, char *err, size_t errcap) {
  const Json *notes, *next, *settings, *dark, *compact, *previews;
  size_t i;
  notebook_free(nb);
  if (root->type != JSON_OBJECT) {
    set_error(err, errcap, "The notebook JSON must be an object.");
    return 1;
  }
  notes = need(root, "notes", JSON_ARRAY, err, errcap);
  next = notes ? need_uint(root, "next_id", err, errcap) : NULL;
  settings = next ? need(root, "settings", JSON_OBJECT, err, errcap) : NULL;
  dark = settings ? need(settings, "dark", JSON_BOOL, err, errcap) : NULL;
  compact = dark ? need(settings, "compact", JSON_BOOL, err, errcap) : NULL;
  previews = compact ? need(settings, "previews", JSON_BOOL, err, errcap) : NULL;
  if (previews == NULL) return 1;
  for (i = 0; i < notes->length; i++) {
    if (read_note(&notes->items[i], nb, err, errcap)) {
      notebook_free(nb);
      return 1;
    }
  }
  nb->next_id = next->uint;
  nb->settings.dark = dark->boolean;
  nb->settings.compact = compact->boolean;
  nb->settings.previews = previews->boolean;
  if (notebook_validate(nb, err, errcap)) {
    notebook_free(nb);
    return 1;
  }
  return 0;
}

/* ---- files -------------------------------------------------------------------- */

typedef enum { READ_OK, READ_CANNOT_OPEN, READ_FAILED } ReadStatus;

/* Read the whole file into a malloc'd, NUL-terminated buffer. When it cannot
 * be opened, errno is the reason from fopen. */
static ReadStatus read_file(const char *path, char **data, size_t *len, char *err,
                            size_t errcap) {
  FILE *f = fopen(path, "rb");
  char *buf = NULL;
  size_t used = 0, cap = 0;
  if (f == NULL) return READ_CANNOT_OPEN;
  for (;;) {
    size_t got;
    if (used == cap) {
      char *bigger;
      cap = cap ? cap * 2 : 4096;
      bigger = (char *)realloc(buf, cap + 1);
      if (bigger == NULL) {
        free(buf);
        fclose(f);
        set_error(err, errcap, "Out of memory while reading the notebook.");
        return READ_FAILED;
      }
      buf = bigger;
    }
    got = fread(buf + used, 1, cap - used, f);
    used += got;
    if (used > MAX_FILE_BYTES) {
      free(buf);
      fclose(f);
      set_error(err, errcap, "The notebook file is larger than 16 MiB.");
      return READ_FAILED;
    }
    if (got == 0) break;
  }
  if (ferror(f)) {
    free(buf);
    fclose(f);
    set_error(err, errcap, "The notebook file could not be read to its end.");
    return READ_FAILED;
  }
  fclose(f);
  buf[used] = '\0';
  *data = buf;
  *len = used;
  return READ_OK;
}

int storage_load(const char *path, Notebook *nb, int *existed, char *err, size_t errcap) {
  char *data = NULL;
  size_t len = 0;
  ReadStatus status;
  Json root;
  char detail[200];
  int bad;
  notebook_free(nb);
  *existed = 0;
  errno = 0;
  status = read_file(path, &data, &len, err, errcap);
  if (status == READ_CANNOT_OPEN) {
    if (errno == ENOENT) { /* only a missing file starts a new notebook */
      if (notebook_welcome(nb)) {
        set_error(err, errcap, "Out of memory.");
        return 1;
      }
      return 0;
    }
    set_error(err, errcap, "Could not read %s: %s", path, strerror(errno));
    return 1;
  }
  if (status != READ_OK) return 1;
  bad = json_parse(data, len, &root, detail, sizeof detail);
  free(data);
  if (bad) {
    set_error(err, errcap, "Could not read the notebook JSON in %s: %s", path, detail);
    return 1;
  }
  bad = storage_from_json(&root, nb, err, errcap);
  json_free(&root);
  if (bad) return 1;
  *existed = 1;
  return 0;
}

int storage_save(const char *path, const Notebook *nb, char *err, size_t errcap) {
  StrBuf text;
  char *tmp;
  FILE *f;
  size_t n;
  char reason[200] = "";
  if (notebook_validate(nb, err, errcap)) return 1;
  n = strlen(path);
  tmp = (char *)malloc(n + 5);
  if (tmp == NULL) {
    set_error(err, errcap, "Out of memory.");
    return 1;
  }
  memcpy(tmp, path, n);
  memcpy(tmp + n, ".tmp", 5);
  strbuf_init(&text);
  storage_to_json(nb, &text);
  if (text.failed) {
    strbuf_free(&text);
    free(tmp);
    set_error(err, errcap, "Out of memory.");
    return 1;
  }
  errno = 0;
  f = fopen(tmp, "wb");
  if (f == NULL) {
    snprintf(reason, sizeof reason, "%s", strerror(errno));
  } else {
    int bad = 0;
    if (fwrite(text.data, 1, text.length, f) != text.length) bad = 1;
    if (!bad && fflush(f) != 0) bad = 1;
    if (!bad && ferror(f)) bad = 1;
    if (bad) snprintf(reason, sizeof reason, "%s", errno ? strerror(errno) : "the write failed");
    if (fclose(f) != 0 && !bad) {
      bad = 1;
      snprintf(reason, sizeof reason, "%s", errno ? strerror(errno) : "the write failed");
    }
    if (!bad && rename(tmp, path) != 0) {
      bad = 1;
      snprintf(reason, sizeof reason, "%s", strerror(errno));
    }
    if (bad) remove(tmp); /* never leave a half-written sibling behind */
  }
  strbuf_free(&text);
  free(tmp);
  if (reason[0] != '\0') {
    set_error(err, errcap, "Your changes are still here, but the file could not be saved: %s", reason);
    return 1;
  }
  return 0;
}
