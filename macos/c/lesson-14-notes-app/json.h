/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * A small JSON reader and writer in C99, standard library only.
 *
 * It belongs to the application, not to jinn: Fieldnotes keeps its notebook
 * in a JSON file and needs to read and write exactly that and nothing else.
 *
 * The reader is strict (RFC 8259): no comments, no trailing commas, no
 * leading zeros, no control characters in strings, valid UTF-8 only, escapes
 * and surrogate pairs decoded, nothing after the value, nesting at most
 * JSON_MAX_DEPTH deep, repeated object members refused. A string holding
 * U+0000 is refused too, because strings here are C strings. A leading UTF-8
 * byte order mark is skipped. Numbers keep
 * their exact value as a uint64_t when they are non-negative integers that fit
 * (note ids), and as a double otherwise.
 */
#ifndef FIELDNOTES_JSON_H
#define FIELDNOTES_JSON_H

#include <stddef.h>
#include <stdint.h>

#define JSON_MAX_DEPTH 64

typedef enum {
  JSON_NULL,
  JSON_BOOL,
  JSON_NUMBER,
  JSON_STRING,
  JSON_ARRAY,
  JSON_OBJECT
} JsonType;

typedef struct Json Json;
struct Json {
  JsonType type;
  int boolean;     /* JSON_BOOL */
  double number;   /* JSON_NUMBER */
  int is_uint;     /* JSON_NUMBER: a non-negative integer that fits `uint` */
  uint64_t uint;
  char *string;    /* JSON_STRING: decoded UTF-8, NUL-terminated */
  size_t length;   /* JSON_STRING: bytes; JSON_ARRAY and JSON_OBJECT: members */
  Json *items;     /* JSON_ARRAY elements, JSON_OBJECT values */
  char **keys;     /* JSON_OBJECT keys, parallel to `items` */
};

/* Parse `text` (`len` bytes) into `*out`. Returns 0 on success. On failure
 * returns 1, leaves `*out` empty and, when `err` is not NULL, writes a message
 * with the line and column into it (at most `errcap` bytes, NUL-terminated).
 * Free a parsed value with json_free. */
int json_parse(const char *text, size_t len, Json *out, char *err, size_t errcap);
void json_free(Json *v);

/* The member `key` of an object, or NULL (also when `obj` is not an object). */
const Json *json_member(const Json *obj, const char *key);

/* ---- writing ---------------------------------------------------------------- */

/* A growable text buffer that is always NUL-terminated while `data` is set.
 * A failed allocation sets `failed` and keeps what fitted. */
typedef struct {
  char *data;
  size_t length;
  size_t capacity;
  int failed;
} StrBuf;

void strbuf_init(StrBuf *b);
void strbuf_free(StrBuf *b);
void strbuf_put(StrBuf *b, const char *s, size_t n);
void strbuf_puts(StrBuf *b, const char *s);
void strbuf_putc(StrBuf *b, char c);
void strbuf_put_uint(StrBuf *b, uint64_t v);

/* Append `s` as a JSON string literal: quotes, `\"` `\\` and the usual short
 * escapes, \u00xx for the other control characters; bytes of UTF-8 text are
 * copied as they are. */
void json_write_string(StrBuf *b, const char *s);

#endif
