/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/* The notebook model; see notebook.h. C99, standard library only. */
#include "notebook.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *notebook_strdup(const char *s) {
  size_t n;
  char *p;
  if (s == NULL) s = "";
  n = strlen(s);
  p = (char *)malloc(n + 1);
  if (p != NULL) memcpy(p, s, n + 1);
  return p;
}

static void message(char *err, size_t errcap, const char *text) {
  if (err != NULL && errcap > 0) snprintf(err, errcap, "%s", text);
}

void notebook_init(Notebook *nb) {
  memset(nb, 0, sizeof *nb);
  nb->next_id = 1;
  nb->settings.previews = 1;
}

static void note_free(Note *note) {
  free(note->title);
  free(note->body);
  note->title = note->body = NULL;
}

void notebook_free(Notebook *nb) {
  size_t i;
  for (i = 0; i < nb->count; i++) note_free(&nb->notes[i]);
  free(nb->notes);
  notebook_init(nb);
}

int notebook_push(Notebook *nb, uint64_t id, const char *title, const char *body, int starred) {
  Note note;
  if (nb->count == nb->capacity) {
    size_t cap = nb->capacity ? nb->capacity * 2 : 8;
    Note *notes = (Note *)realloc(nb->notes, cap * sizeof(Note));
    if (notes == NULL) return 1;
    nb->notes = notes;
    nb->capacity = cap;
  }
  note.id = id;
  note.title = notebook_strdup(title);
  note.body = notebook_strdup(body);
  note.starred = starred;
  if (note.title == NULL || note.body == NULL) {
    note_free(&note);
    return 1;
  }
  nb->notes[nb->count++] = note;
  return 0;
}

int notebook_welcome(Notebook *nb) {
  notebook_free(nb);
  nb->next_id = 4;
  if (notebook_push(nb, 1, "Welcome to Fieldnotes",
           "A little room for your ideas.\n\nChoose a note on the left, or make a new one. "
           "Your edits stay with you as you move around.\n\nUse Save all to keep your notes "
           "and settings for the next time you open the app.",
           0) ||
      notebook_push(nb, 2, "Weekend ideas",
           "Take a train to the coast.\nFind a small bookshop.\nMake time for a long lunch.", 0) ||
      notebook_push(nb, 3, "Design the little details",
           "Clear labels. Comfortable spacing.\nA useful empty state.\nA save action you can trust.",
           1)) {
    notebook_free(nb);
    return 1;
  }
  return 0;
}

int notebook_validate(const Notebook *nb, char *err, size_t errcap) {
  size_t i, j;
  if (nb->next_id == 0) {
    message(err, errcap, "The notebook's next ID must be positive.");
    return 1;
  }
  for (i = 0; i < nb->count; i++) {
    if (nb->notes[i].id == 0) {
      message(err, errcap, "The notebook contains an invalid or repeated note ID.");
      return 1;
    }
    for (j = 0; j < i; j++) { /* quadratic, which is fine for a personal notebook */
      if (nb->notes[j].id == nb->notes[i].id) {
        message(err, errcap, "The notebook contains an invalid or repeated note ID.");
        return 1;
      }
    }
    if (nb->notes[i].id >= nb->next_id) {
      message(err, errcap, "The notebook's next ID must be greater than its note IDs.");
      return 1;
    }
  }
  return 0;
}

int notebook_add(Notebook *nb, uint64_t *id, char *err, size_t errcap) {
  if (nb->next_id == UINT64_MAX) {
    message(err, errcap, "The notebook has no free note IDs.");
    return 1;
  }
  if (notebook_push(nb, nb->next_id, "Untitled note", "", 0)) {
    message(err, errcap, "Out of memory.");
    return 1;
  }
  *id = nb->next_id++;
  return 0;
}

const Note *notebook_find_const(const Notebook *nb, uint64_t id) {
  size_t i;
  for (i = 0; i < nb->count; i++)
    if (nb->notes[i].id == id) return &nb->notes[i];
  return NULL;
}

Note *notebook_find(Notebook *nb, uint64_t id) {
  return (Note *)notebook_find_const(nb, id);
}

void notebook_remove(Notebook *nb, uint64_t id) {
  size_t i;
  for (i = 0; i < nb->count; i++) {
    if (nb->notes[i].id == id) {
      note_free(&nb->notes[i]);
      memmove(&nb->notes[i], &nb->notes[i + 1], (nb->count - i - 1) * sizeof(Note));
      nb->count--;
      return;
    }
  }
}

int note_set_title(Note *note, const char *title) {
  char *copy = notebook_strdup(title);
  if (copy == NULL) return 1;
  free(note->title);
  note->title = copy;
  return 0;
}

int note_set_body(Note *note, const char *body) {
  char *copy = notebook_strdup(body);
  if (copy == NULL) return 1;
  free(note->body);
  note->body = copy;
  return 0;
}

static char lower_ascii(char c) {
  return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

/* Whether `needle` (n bytes) occurs in `hay`, ASCII letters compared without
 * case. Bytes above 127 (UTF-8) are compared exactly. */
static int contains_fold(const char *hay, const char *needle, size_t n) {
  size_t i, j;
  size_t h = strlen(hay);
  if (n == 0) return 1;
  if (n > h) return 0;
  for (i = 0; i + n <= h; i++) {
    for (j = 0; j < n; j++)
      if (lower_ascii(hay[i + j]) != lower_ascii(needle[j])) break;
    if (j == n) return 1;
  }
  return 0;
}

size_t *notebook_matching(const Notebook *nb, const char *query, int starred_only, size_t *count,
                          int *failed) {
  size_t start = 0, end = strlen(query), i, n = 0;
  size_t *hits;
  *count = 0;
  if (failed != NULL) *failed = 0;
  while (start < end && strchr(" \t\r\n\f\v", query[start])) start++;
  while (end > start && strchr(" \t\r\n\f\v", query[end - 1])) end--;
  hits = (size_t *)malloc((nb->count ? nb->count : 1) * sizeof(size_t));
  if (hits == NULL) {
    if (failed != NULL) *failed = 1;
    return NULL;
  }
  for (i = 0; i < nb->count; i++) {
    const Note *note = &nb->notes[i];
    if (starred_only && !note->starred) continue;
    if (contains_fold(note->title, query + start, end - start) ||
        contains_fold(note->body, query + start, end - start))
      hits[n++] = i;
  }
  if (n == 0) {
    free(hits);
    return NULL;
  }
  *count = n;
  return hits;
}
