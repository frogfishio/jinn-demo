/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/* The JSON reader and writer; see json.h. C99, standard library only. */
#include "json.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- strings and buffers ------------------------------------------------------ */

static char *copy_bytes(const char *s, size_t n) {
  char *p = (char *)malloc(n + 1);
  if (p == NULL) return NULL;
  memcpy(p, s, n);
  p[n] = '\0';
  return p;
}

void strbuf_init(StrBuf *b) {
  b->data = NULL;
  b->length = b->capacity = 0;
  b->failed = 0;
}

void strbuf_free(StrBuf *b) {
  free(b->data);
  strbuf_init(b);
}

static int strbuf_reserve(StrBuf *b, size_t extra) {
  size_t need = b->length + extra + 1, cap = b->capacity ? b->capacity : 64;
  char *p;
  if (b->failed) return 0;
  if (need < b->length) { /* overflow */
    b->failed = 1;
    return 0;
  }
  if (need <= b->capacity) return 1;
  while (cap < need) {
    if (cap > ((size_t)-1) / 2) {
      b->failed = 1;
      return 0;
    }
    cap *= 2;
  }
  p = (char *)realloc(b->data, cap);
  if (p == NULL) {
    b->failed = 1;
    return 0;
  }
  b->data = p;
  b->capacity = cap;
  return 1;
}

void strbuf_put(StrBuf *b, const char *s, size_t n) {
  if (!strbuf_reserve(b, n)) return;
  memcpy(b->data + b->length, s, n);
  b->length += n;
  b->data[b->length] = '\0';
}

void strbuf_puts(StrBuf *b, const char *s) { strbuf_put(b, s, strlen(s)); }
void strbuf_putc(StrBuf *b, char c) { strbuf_put(b, &c, 1); }

void strbuf_put_uint(StrBuf *b, uint64_t v) {
  char digits[24];
  size_t n = 0;
  do {
    digits[n++] = (char)('0' + (int)(v % 10));
    v /= 10;
  } while (v != 0);
  while (n > 0) strbuf_putc(b, digits[--n]);
}

void json_write_string(StrBuf *b, const char *s) {
  static const char hex[] = "0123456789abcdef";
  strbuf_putc(b, '"');
  for (; *s != '\0'; s++) {
    unsigned char c = (unsigned char)*s;
    switch (c) {
      case '"': strbuf_puts(b, "\\\""); break;
      case '\\': strbuf_puts(b, "\\\\"); break;
      case '\b': strbuf_puts(b, "\\b"); break;
      case '\f': strbuf_puts(b, "\\f"); break;
      case '\n': strbuf_puts(b, "\\n"); break;
      case '\r': strbuf_puts(b, "\\r"); break;
      case '\t': strbuf_puts(b, "\\t"); break;
      default:
        if (c < 0x20) {
          strbuf_puts(b, "\\u00");
          strbuf_putc(b, hex[c >> 4]);
          strbuf_putc(b, hex[c & 15]);
        } else {
          strbuf_putc(b, (char)c);
        }
    }
  }
  strbuf_putc(b, '"');
}

/* ---- reading ------------------------------------------------------------------ */

typedef struct {
  const char *text;
  size_t len, pos;
  char *err;
  size_t errcap;
} Parser;

/* Record the first error at the current position; always returns 1. */
static int fail(Parser *p, const char *message) {
  if (p->err != NULL && p->errcap > 0 && p->err[0] == '\0') {
    size_t i, line = 1, col = 1;
    for (i = 0; i < p->pos && i < p->len; i++) {
      if (p->text[i] == '\n') {
        line++;
        col = 1;
      } else {
        col++;
      }
    }
    snprintf(p->err, p->errcap, "line %lu, column %lu: %s", (unsigned long)line,
             (unsigned long)col, message);
  }
  return 1;
}

static void skip_space(Parser *p) {
  while (p->pos < p->len) {
    char c = p->text[p->pos];
    if (c != ' ' && c != '\t' && c != '\n' && c != '\r') break;
    p->pos++;
  }
}

static int hex4(Parser *p, uint32_t *out) {
  uint32_t v = 0;
  int i;
  if (p->len - p->pos < 4) return fail(p, "a \\u escape needs four hex digits");
  for (i = 0; i < 4; i++) {
    char c = p->text[p->pos + (size_t)i];
    v <<= 4;
    if (c >= '0' && c <= '9') v |= (uint32_t)(c - '0');
    else if (c >= 'a' && c <= 'f') v |= (uint32_t)(c - 'a' + 10);
    else if (c >= 'A' && c <= 'F') v |= (uint32_t)(c - 'A' + 10);
    else return fail(p, "a \\u escape needs four hex digits");
  }
  p->pos += 4;
  *out = v;
  return 0;
}

static void put_utf8(StrBuf *b, uint32_t cp) {
  if (cp < 0x80) {
    strbuf_putc(b, (char)cp);
  } else if (cp < 0x800) {
    strbuf_putc(b, (char)(0xC0 | (cp >> 6)));
    strbuf_putc(b, (char)(0x80 | (cp & 0x3F)));
  } else if (cp < 0x10000) {
    strbuf_putc(b, (char)(0xE0 | (cp >> 12)));
    strbuf_putc(b, (char)(0x80 | ((cp >> 6) & 0x3F)));
    strbuf_putc(b, (char)(0x80 | (cp & 0x3F)));
  } else {
    strbuf_putc(b, (char)(0xF0 | (cp >> 18)));
    strbuf_putc(b, (char)(0x80 | ((cp >> 12) & 0x3F)));
    strbuf_putc(b, (char)(0x80 | ((cp >> 6) & 0x3F)));
    strbuf_putc(b, (char)(0x80 | (cp & 0x3F)));
  }
}

/* The length of the well-formed UTF-8 sequence at `s` (at most `avail` bytes),
 * or 0: rejects stray continuation bytes, overlong forms, surrogates and
 * values above U+10FFFF. */
static size_t utf8_sequence(const unsigned char *s, size_t avail) {
  unsigned char c = s[0];
  if (c < 0x80) return 1;
  if (c >= 0xC2 && c <= 0xDF) return avail >= 2 && (s[1] & 0xC0) == 0x80 ? 2 : 0;
  if (c >= 0xE0 && c <= 0xEF) {
    if (avail < 3 || (s[1] & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80) return 0;
    if (c == 0xE0 && s[1] < 0xA0) return 0; /* overlong */
    if (c == 0xED && s[1] > 0x9F) return 0; /* surrogate */
    return 3;
  }
  if (c >= 0xF0 && c <= 0xF4) {
    if (avail < 4 || (s[1] & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80 || (s[3] & 0xC0) != 0x80)
      return 0;
    if (c == 0xF0 && s[1] < 0x90) return 0; /* overlong */
    if (c == 0xF4 && s[1] > 0x8F) return 0; /* above U+10FFFF */
    return 4;
  }
  return 0;
}

/* After the opening quote: decode to a new C string in `*out`. */
static int parse_string(Parser *p, char **out, size_t *out_len) {
  StrBuf b;
  strbuf_init(&b);
  for (;;) {
    unsigned char c;
    if (p->pos >= p->len) {
      strbuf_free(&b);
      return fail(p, "the string is not closed");
    }
    c = (unsigned char)p->text[p->pos];
    if (c == '"') {
      p->pos++;
      break;
    }
    if (c < 0x20) {
      strbuf_free(&b);
      return fail(p, "a control character must be escaped inside a string");
    }
    if (c == '\\') {
      p->pos++;
      if (p->pos >= p->len) {
        strbuf_free(&b);
        return fail(p, "the string is not closed");
      }
      c = (unsigned char)p->text[p->pos++];
      switch (c) {
        case '"': strbuf_putc(&b, '"'); break;
        case '\\': strbuf_putc(&b, '\\'); break;
        case '/': strbuf_putc(&b, '/'); break;
        case 'b': strbuf_putc(&b, '\b'); break;
        case 'f': strbuf_putc(&b, '\f'); break;
        case 'n': strbuf_putc(&b, '\n'); break;
        case 'r': strbuf_putc(&b, '\r'); break;
        case 't': strbuf_putc(&b, '\t'); break;
        case 'u': {
          uint32_t cp, low;
          if (hex4(p, &cp)) {
            strbuf_free(&b);
            return 1;
          }
          if (cp >= 0xD800 && cp <= 0xDBFF) { /* a high surrogate needs its pair */
            if (p->len - p->pos < 2 || p->text[p->pos] != '\\' || p->text[p->pos + 1] != 'u') {
              strbuf_free(&b);
              return fail(p, "a high surrogate must be followed by a low surrogate escape");
            }
            p->pos += 2;
            if (hex4(p, &low)) {
              strbuf_free(&b);
              return 1;
            }
            if (low < 0xDC00 || low > 0xDFFF) {
              strbuf_free(&b);
              return fail(p, "a high surrogate must be followed by a low surrogate escape");
            }
            cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
          } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
            strbuf_free(&b);
            return fail(p, "a low surrogate escape without its high surrogate");
          }
          if (cp == 0) {
            strbuf_free(&b);
            return fail(p, "U+0000 is not supported in strings");
          }
          put_utf8(&b, cp);
          break;
        }
        default:
          p->pos--;
          strbuf_free(&b);
          return fail(p, "unknown escape in a string");
      }
    } else {
      size_t n = utf8_sequence((const unsigned char *)p->text + p->pos, p->len - p->pos);
      if (n == 0) {
        strbuf_free(&b);
        return fail(p, "the text is not valid UTF-8");
      }
      strbuf_put(&b, p->text + p->pos, n);
      p->pos += n;
    }
  }
  if (b.failed) {
    strbuf_free(&b);
    return fail(p, "out of memory");
  }
  if (b.data == NULL) { /* an empty string */
    b.data = copy_bytes("", 0);
    if (b.data == NULL) return fail(p, "out of memory");
  }
  *out_len = b.length;
  *out = b.data;
  return 0;
}

static int is_digit(char c) { return c >= '0' && c <= '9'; }

static int parse_number(Parser *p, Json *out) {
  size_t start = p->pos;
  int integer = 1, negative = 0;
  char *copy, *end;
  if (p->pos < p->len && p->text[p->pos] == '-') {
    negative = 1;
    p->pos++;
  }
  if (p->pos >= p->len || !is_digit(p->text[p->pos])) return fail(p, "a number needs digits");
  if (p->text[p->pos] == '0') {
    p->pos++;
    if (p->pos < p->len && is_digit(p->text[p->pos])) return fail(p, "a number may not have a leading zero");
  } else {
    while (p->pos < p->len && is_digit(p->text[p->pos])) p->pos++;
  }
  if (p->pos < p->len && p->text[p->pos] == '.') {
    integer = 0;
    p->pos++;
    if (p->pos >= p->len || !is_digit(p->text[p->pos])) return fail(p, "a fraction needs digits");
    while (p->pos < p->len && is_digit(p->text[p->pos])) p->pos++;
  }
  if (p->pos < p->len && (p->text[p->pos] == 'e' || p->text[p->pos] == 'E')) {
    integer = 0;
    p->pos++;
    if (p->pos < p->len && (p->text[p->pos] == '+' || p->text[p->pos] == '-')) p->pos++;
    if (p->pos >= p->len || !is_digit(p->text[p->pos])) return fail(p, "an exponent needs digits");
    while (p->pos < p->len && is_digit(p->text[p->pos])) p->pos++;
  }
  copy = copy_bytes(p->text + start, p->pos - start);
  if (copy == NULL) return fail(p, "out of memory");
  out->type = JSON_NUMBER;
  out->number = strtod(copy, &end); /* the "C" locale: this program never calls setlocale */
  free(copy);
  if (integer && !negative) { /* the exact value, unless it does not fit */
    uint64_t v = 0;
    size_t i;
    int fits = 1;
    for (i = start; i < p->pos && fits; i++) {
      uint64_t d = (uint64_t)(p->text[i] - '0');
      if (v > (UINT64_MAX - d) / 10) fits = 0;
      else v = v * 10 + d;
    }
    out->is_uint = fits;
    out->uint = fits ? v : 0;
  }
  return 0;
}

static int literal(Parser *p, const char *word, size_t n) {
  if (p->len - p->pos < n || memcmp(p->text + p->pos, word, n) != 0) return 0;
  p->pos += n;
  return 1;
}

static int parse_value(Parser *p, Json *out, int depth);

/* Append a zeroed member to `v` (array or object) and return it, or NULL when
 * out of memory. The arrays hold 4 members at first and double when full. */
static Json *add_member(Json *v) {
  size_t n = v->length;
  if (n == 0 || (n >= 4 && (n & (n - 1)) == 0)) { /* empty, or full at a power of two */
    size_t cap = n == 0 ? 4 : n * 2;
    Json *items;
    if (n > ((size_t)-1) / 4 / sizeof(Json)) return NULL;
    items = (Json *)realloc(v->items, cap * sizeof(Json));
    if (items == NULL) return NULL;
    v->items = items;
    if (v->type == JSON_OBJECT) {
      char **keys = (char **)realloc(v->keys, cap * sizeof(char *));
      if (keys == NULL) return NULL;
      v->keys = keys;
    }
  }
  memset(&v->items[n], 0, sizeof(Json));
  if (v->type == JSON_OBJECT) v->keys[n] = NULL;
  v->length++; /* counted at once, so json_free reaches a half-parsed member */
  return &v->items[n];
}

static int parse_array(Parser *p, Json *out, int depth) {
  out->type = JSON_ARRAY;
  skip_space(p);
  if (p->pos < p->len && p->text[p->pos] == ']') {
    p->pos++;
    return 0;
  }
  for (;;) {
    Json *item = add_member(out);
    if (item == NULL) return fail(p, "out of memory");
    if (parse_value(p, item, depth + 1)) return 1;
    skip_space(p);
    if (p->pos >= p->len) return fail(p, "the array is not closed");
    if (p->text[p->pos] == ',') {
      p->pos++;
      continue;
    }
    if (p->text[p->pos] == ']') {
      p->pos++;
      return 0;
    }
    return fail(p, "expected ',' or ']' in an array");
  }
}

static int parse_object(Parser *p, Json *out, int depth) {
  out->type = JSON_OBJECT;
  skip_space(p);
  if (p->pos < p->len && p->text[p->pos] == '}') {
    p->pos++;
    return 0;
  }
  for (;;) {
    Json *item;
    char *key = NULL;
    size_t key_len = 0, i;
    skip_space(p);
    if (p->pos >= p->len || p->text[p->pos] != '"') return fail(p, "expected a member name");
    p->pos++;
    if (parse_string(p, &key, &key_len)) return 1;
    for (i = 0; i < out->length; i++) {
      if (strcmp(out->keys[i], key) == 0) {
        free(key);
        return fail(p, "a member name is repeated");
      }
    }
    skip_space(p);
    if (p->pos >= p->len || p->text[p->pos] != ':') {
      free(key);
      return fail(p, "expected ':' after a member name");
    }
    p->pos++;
    item = add_member(out);
    if (item == NULL) {
      free(key);
      return fail(p, "out of memory");
    }
    out->keys[out->length - 1] = key;
    if (parse_value(p, item, depth + 1)) return 1;
    skip_space(p);
    if (p->pos >= p->len) return fail(p, "the object is not closed");
    if (p->text[p->pos] == ',') {
      p->pos++;
      continue;
    }
    if (p->text[p->pos] == '}') {
      p->pos++;
      return 0;
    }
    return fail(p, "expected ',' or '}' in an object");
  }
}

static int parse_value(Parser *p, Json *out, int depth) {
  char c;
  if (depth > JSON_MAX_DEPTH) return fail(p, "the nesting is too deep");
  skip_space(p);
  if (p->pos >= p->len) return fail(p, "a value is missing");
  c = p->text[p->pos];
  if (c == '{') {
    p->pos++;
    return parse_object(p, out, depth);
  }
  if (c == '[') {
    p->pos++;
    return parse_array(p, out, depth);
  }
  if (c == '"') {
    p->pos++;
    out->type = JSON_STRING;
    return parse_string(p, &out->string, &out->length);
  }
  if (c == '-' || is_digit(c)) return parse_number(p, out);
  if (literal(p, "true", 4)) {
    out->type = JSON_BOOL;
    out->boolean = 1;
    return 0;
  }
  if (literal(p, "false", 5)) {
    out->type = JSON_BOOL;
    out->boolean = 0;
    return 0;
  }
  if (literal(p, "null", 4)) {
    out->type = JSON_NULL;
    return 0;
  }
  return fail(p, "this is not a JSON value");
}

int json_parse(const char *text, size_t len, Json *out, char *err, size_t errcap) {
  Parser p;
  memset(out, 0, sizeof *out);
  if (err != NULL && errcap > 0) err[0] = '\0';
  p.text = text;
  p.len = len;
  p.pos = 0;
  p.err = err;
  p.errcap = errcap;
  if (len >= 3 && memcmp(text, "\xEF\xBB\xBF", 3) == 0) p.pos = 3; /* a byte order mark */
  if (parse_value(&p, out, 0)) {
    json_free(out);
    return 1;
  }
  skip_space(&p);
  if (p.pos != len) {
    json_free(out);
    fail(&p, "unexpected text after the value");
    return 1;
  }
  return 0;
}

void json_free(Json *v) {
  size_t i;
  if (v == NULL) return;
  if (v->type == JSON_STRING) free(v->string);
  if (v->type == JSON_ARRAY || v->type == JSON_OBJECT) {
    for (i = 0; i < v->length; i++) {
      json_free(&v->items[i]);
      if (v->type == JSON_OBJECT) free(v->keys[i]);
    }
    free(v->items);
    free(v->keys);
  }
  memset(v, 0, sizeof *v);
}

const Json *json_member(const Json *obj, const char *key) {
  size_t i;
  if (obj == NULL || obj->type != JSON_OBJECT) return NULL;
  for (i = 0; i < obj->length; i++)
    if (strcmp(obj->keys[i], key) == 0) return &obj->items[i];
  return NULL;
}
