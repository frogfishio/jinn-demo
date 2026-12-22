/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * Where the notebook lives: a JSON file. File ownership stays in the
 * application; jinn only renders the result. C99 standard library only.
 *
 * The file looks like this (the layout of the tutorial program this one was
 * ported from):
 *
 *   { "notes": [ { "id": 1, "title": "...", "body": "...", "starred": false } ],
 *     "next_id": 2,
 *     "settings": { "dark": false, "compact": false, "previews": true } }
 *
 * Members this program does not know are ignored when reading and dropped when
 * writing.
 */
#ifndef FIELDNOTES_STORAGE_H
#define FIELDNOTES_STORAGE_H

#include <stddef.h>

#include "json.h"
#include "notebook.h"

/* Serialise to JSON text (two-space indent, a final newline) appended to `out`.
 * The notebook is not checked: save validates first. */
void storage_to_json(const Notebook *nb, StrBuf *out);

/* Build a notebook from parsed JSON and check it. 0 on success, otherwise 1
 * with a sentence in `err`, and `nb` is left empty. */
int storage_from_json(const Json *root, Notebook *nb, char *err, size_t errcap);

/* Load the notebook at `path` into `nb` (replacing its contents). A file that
 * does not exist is not an error: `nb` gets the welcome notes and
 * `*existed` is 0. Unreadable files and invalid JSON are errors (return 1,
 * sentence in `err`); the file is never changed by loading. */
int storage_load(const char *path, Notebook *nb, int *existed, char *err, size_t errcap);

/* Write the notebook to `path`: validate, write the text to `<path>.tmp` beside
 * it, flush and check it, then rename it over `path`, so a reader sees the old
 * notebook or the new one and a failed save leaves the old file as it was.
 * 0 on success, otherwise 1 with a sentence in `err`. */
int storage_save(const char *path, const Notebook *nb, char *err, size_t errcap);

#endif
