/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * The domain data of Fieldnotes: notes, settings and the rules about them.
 * Plain C99; it knows nothing about jinn, windows or files.
 */
#ifndef FIELDNOTES_NOTEBOOK_H
#define FIELDNOTES_NOTEBOOK_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint64_t id; /* never 0, never reused within a notebook */
  char *title;
  char *body;
  int starred;
} Note;

typedef struct {
  int dark;
  int compact;
  int previews;
} Settings;

typedef struct {
  Note *notes;
  size_t count;
  size_t capacity;
  uint64_t next_id; /* greater than every note id; handed out by notebook_add */
  Settings settings;
} Notebook;

void notebook_init(Notebook *nb);
void notebook_free(Notebook *nb);

/* Fill an empty notebook with the three welcome notes. 0 on success, 1 when
 * out of memory. */
int notebook_welcome(Notebook *nb);

/* Check the invariants a file must have: ids non-zero and unique, every id
 * below next_id. 0 when fine, otherwise 1 with a sentence in `err`. */
int notebook_validate(const Notebook *nb, char *err, size_t errcap);

/* Append a note with this id and these texts (copied), as when reading a file.
 * next_id is not changed: validate afterwards. 0 on success, 1 when out of memory. */
int notebook_push(Notebook *nb, uint64_t id, const char *title, const char *body, int starred);

/* Append an "Untitled note" with the next id, written to `*id`. 0 on success;
 * otherwise 1 with a sentence in `err` (no free id, or out of memory). */
int notebook_add(Notebook *nb, uint64_t *id, char *err, size_t errcap);

/* The note with `id`, or NULL. The pointer is valid until the notebook is
 * changed by add or remove. */
Note *notebook_find(Notebook *nb, uint64_t id);
const Note *notebook_find_const(const Notebook *nb, uint64_t id);

/* Remove the note with `id`; nothing happens when there is none. */
void notebook_remove(Notebook *nb, uint64_t id);

/* Replace a note's text. 0 on success, 1 when out of memory (unchanged). */
int note_set_title(Note *note, const char *title);
int note_set_body(Note *note, const char *body);

/* Indices of the notes that match, in notebook order: the query (spaces at
 * either end ignored, ASCII case ignored) must occur in the title or the body,
 * and with `starred_only` the note must be starred. An empty query matches
 * everything. Returns a malloc'd array that the caller frees, with the number
 * of matches in `*count`; NULL (and `*count` 0) when nothing matches. NULL is
 * also returned when out of memory, and then `*failed` (if not NULL) is 1. */
size_t *notebook_matching(const Notebook *nb, const char *query, int starred_only, size_t *count,
                          int *failed);

/* A copy of `s` (NULL counts as ""), or NULL when out of memory. */
char *notebook_strdup(const char *s);

#endif
