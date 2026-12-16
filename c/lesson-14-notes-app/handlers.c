/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/* The handlers of app.xhtml and the projection of the model into the page. */
#include "handlers.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "storage.h"

static void oom(void) {
  fprintf(stderr, "fieldnotes: out of memory\n");
  exit(1);
}

/* ---- the model side ------------------------------------------------------------ */

int notes_open(Notes *n, const char *path, char *err, size_t errcap) {
  int existed = 0;
  memset(n, 0, sizeof *n);
  notebook_init(&n->notebook);
  n->path = notebook_strdup(path);
  n->query = notebook_strdup("");
  if (n->path == NULL || n->query == NULL) {
    snprintf(err, errcap, "Out of memory.");
    notes_close(n);
    return 1;
  }
  if (storage_load(path, &n->notebook, &existed, err, errcap)) {
    notes_close(n);
    return 1;
  }
  n->selected = n->notebook.count > 0 ? n->notebook.notes[0].id : 0;
  n->dirty = !existed; /* the welcome notes are not on disk yet */
  return 0;
}

void notes_close(Notes *n) {
  notebook_free(&n->notebook);
  free(n->path);
  free(n->query);
  memset(n, 0, sizeof *n);
}

int notes_set_path(Notes *n, const char *path) {
  char *copy = notebook_strdup(path);
  if (copy == NULL) return 1;
  free(n->path);
  n->path = copy;
  return 0;
}

static void changed(Notes *n) {
  n->dirty = 1;
  n->error[0] = '\0';
}

/* Keep the open note among the matching ones; otherwise open the first. */
static void reconcile_selection(Notes *n) {
  size_t count = 0, i;
  size_t *hits = notebook_matching(&n->notebook, n->query, n->starred_only, &count, NULL);
  int found = 0;
  for (i = 0; i < count; i++)
    if (n->notebook.notes[hits[i]].id == n->selected) found = 1;
  if (!found) n->selected = count > 0 ? n->notebook.notes[hits[0]].id : 0;
  free(hits);
}

/* ---- the page side ------------------------------------------------------------- */

static void set_text(bool ok) {
  if (!ok) oom();
}

/* The list preview: the body's words on one line, at most 64 characters (not
 * bytes: a UTF-8 sequence is never cut). The caller frees it. */
static char *preview_of(const char *body) {
  size_t cap = strlen(body) + 1, used = 0, chars = 0;
  char *out = (char *)malloc(cap);
  int pending_space = 0;
  const unsigned char *p = (const unsigned char *)body;
  if (out == NULL) oom();
  while (*p != '\0' && chars < 64) {
    if (strchr(" \t\r\n\f\v", *p)) {
      pending_space = used > 0;
      p++;
      continue;
    }
    if (pending_space) {
      out[used++] = ' ';
      chars++;
      pending_space = 0;
      if (chars >= 64) break;
    }
    out[used++] = (char)*p++;
    while ((*p & 0xC0) == 0x80) out[used++] = (char)*p++; /* the rest of the character */
    chars++;
  }
  out[used] = '\0';
  return out;
}

static int is_blank(const char *s) {
  while (*s != '\0') {
    if (!strchr(" \t\r\n\f\v", *s)) return 0;
    s++;
  }
  return 1;
}

static const char *base_name(const char *path) {
  const char *slash = strrchr(path, '/');
  return slash ? slash + 1 : path;
}

void notes_project(app *c, const Notes *n) {
  const Notebook *nb = &n->notebook;
  const Note *note = n->selected ? notebook_find_const(nb, n->selected) : NULL;
  size_t count = 0, i;
  size_t *hits = notebook_matching(nb, n->query, n->starred_only, &count, NULL);
  char id[32];
  set_text(app_set_view(c, n->settings_open ? "settings" : "notes"));
  app_set_editing(c, n->editing != 0);
  set_text(app_set_scheme(c, nb->settings.dark ? "dark" : "light"));
  app_set_dark(c, nb->settings.dark != 0);
  app_set_compact(c, nb->settings.compact != 0);
  app_set_previews(c, nb->settings.previews != 0);
  set_text(app_set_filter(c, n->starred_only ? "starred" : "all"));
  app_set_dirty(c, n->dirty != 0);
  set_text(app_set_status(c, n->dirty ? "Unsaved changes" : "Saved to disk"));
  set_text(app_set_error(c, n->error));
  app_set_has_notes(c, nb->count > 0);
  app_set_total(c, (int64_t)nb->count);
  set_text(app_set_storage_file(c, base_name(n->path)));
  if (strcmp(app_query(c), n->query) != 0) set_text(app_set_query(c, n->query));
  app_set_result_count(c, (int64_t)count);

  /* The rows: the same keys give the same document nodes, only changed text is patched. */
  app_rows_clear(c);
  for (i = 0; i < count; i++) {
    const Note *m = &nb->notes[hits[i]];
    char *preview = preview_of(m->body);
    app_note_row row;
    snprintf(id, sizeof id, "%llu", (unsigned long long)m->id);
    row = app_note_row_new(id, is_blank(m->title) ? "Untitled note" : m->title, preview,
                           m->starred != 0);
    if (!app_rows_push(c, &row)) oom();
    free(preview);
  }
  free(hits);

  snprintf(id, sizeof id, "%llu", (unsigned long long)(note ? note->id : 0));
  set_text(app_set_selected(c, note ? id : ""));
  app_set_has_selection(c, note != NULL);
  /* Equal values are no change to the page, so the caret in a field being typed in stays put. */
  set_text(app_set_title(c, note ? note->title : ""));
  set_text(app_set_body(c, note ? note->body : ""));
  app_set_starred(c, note != NULL && note->starred);

  {
    const Note *doomed = n->pending_delete ? notebook_find_const(nb, n->pending_delete) : NULL;
    app_set_confirm_delete(c, n->pending_delete != 0);
    set_text(app_set_delete_title(c, doomed ? doomed->title : "this note"));
  }
  set_text(app_set_empty_title(c, nb->count == 0                 ? "A little room for an idea."
                                  : !is_blank(n->query)         ? "No notes match your search."
                                                                 : "No starred notes here yet."));
}

/* ---- handlers: one per intent, each ends by projecting --------------------------- */

void app_on_select(app *c, void *user, const jinn_activate *ev, const char *id) {
  Notes *n = (Notes *)user;
  char *end = NULL;
  unsigned long long v = strtoull(id, &end, 10);
  (void)ev;
  if (*id != '\0' && *end == '\0' && notebook_find(&n->notebook, (uint64_t)v) != NULL) {
    n->selected = (uint64_t)v;
    n->editing = 1;
  }
  notes_project(c, n);
}

/* `value` is the field's new text; the page's two-way binding has already
 * written it into `title`. */
void app_on_edit_title(app *c, void *user, const char *value) {
  Notes *n = (Notes *)user;
  Note *note = n->selected ? notebook_find(&n->notebook, n->selected) : NULL;
  if (note != NULL) {
    if (note_set_title(note, value)) oom();
    changed(n);
  }
  notes_project(c, n);
}

void app_on_edit_body(app *c, void *user, const char *value) {
  Notes *n = (Notes *)user;
  Note *note = n->selected ? notebook_find(&n->notebook, n->selected) : NULL;
  if (note != NULL) {
    if (note_set_body(note, value)) oom();
    changed(n);
  }
  notes_project(c, n);
}

void app_on_search(app *c, void *user, const char *value) {
  Notes *n = (Notes *)user;
  char *copy = notebook_strdup(value);
  if (copy == NULL) oom();
  free(n->query);
  n->query = copy;
  reconcile_selection(n);
  notes_project(c, n);
}

void app_on_all(app *c, void *user) {
  Notes *n = (Notes *)user;
  n->starred_only = 0;
  reconcile_selection(n);
  notes_project(c, n);
}

void app_on_starred_only(app *c, void *user) {
  Notes *n = (Notes *)user;
  n->starred_only = 1;
  reconcile_selection(n);
  notes_project(c, n);
}

void app_on_clear_search(app *c, void *user) {
  Notes *n = (Notes *)user;
  char *copy = notebook_strdup("");
  if (copy == NULL) oom();
  free(n->query);
  n->query = copy;
  n->starred_only = 0;
  reconcile_selection(n);
  notes_project(c, n);
}

void app_on_new(app *c, void *user) {
  Notes *n = (Notes *)user;
  uint64_t id = 0;
  if (notebook_add(&n->notebook, &id, n->error, sizeof n->error) == 0) {
    char *empty = notebook_strdup("");
    if (empty == NULL) oom();
    free(n->query);
    n->query = empty; /* a new note must not be hidden by the current search */
    n->selected = id;
    n->starred_only = 0;
    n->settings_open = 0;
    n->editing = 1;
    changed(n);
  }
  notes_project(c, n);
}

void app_on_star_changed(app *c, void *user, bool checked) {
  Notes *n = (Notes *)user;
  Note *note = n->selected ? notebook_find(&n->notebook, n->selected) : NULL;
  if (note != NULL) {
    note->starred = checked;
    changed(n);
  }
  notes_project(c, n);
}

void app_on_notes_back(app *c, void *user) {
  Notes *n = (Notes *)user;
  n->editing = 0;
  notes_project(c, n);
}

void app_on_settings(app *c, void *user) {
  Notes *n = (Notes *)user;
  n->settings_open = 1;
  notes_project(c, n);
}

void app_on_back(app *c, void *user) {
  Notes *n = (Notes *)user;
  n->settings_open = 0;
  notes_project(c, n);
}

void app_on_dark_changed(app *c, void *user, bool checked) {
  Notes *n = (Notes *)user;
  n->notebook.settings.dark = checked;
  changed(n);
  notes_project(c, n);
}

void app_on_compact_changed(app *c, void *user, bool checked) {
  Notes *n = (Notes *)user;
  n->notebook.settings.compact = checked;
  changed(n);
  notes_project(c, n);
}

void app_on_previews_changed(app *c, void *user, bool checked) {
  Notes *n = (Notes *)user;
  n->notebook.settings.previews = checked;
  changed(n);
  notes_project(c, n);
}

/* Deleting is two steps: ask (open the dialog), then confirm or cancel. */
void app_on_ask_delete(app *c, void *user) {
  Notes *n = (Notes *)user;
  n->pending_delete = n->selected;
  notes_project(c, n);
}

/* The dialog's Keep note button and its `close` (Escape) both come here. */
void app_on_cancel_delete(app *c, void *user) {
  Notes *n = (Notes *)user;
  n->pending_delete = 0;
  notes_project(c, n);
}

void app_on_delete(app *c, void *user) {
  Notes *n = (Notes *)user;
  if (n->pending_delete != 0) {
    notebook_remove(&n->notebook, n->pending_delete);
    n->pending_delete = 0;
    changed(n);
    reconcile_selection(n);
  }
  notes_project(c, n);
}

/* Save all writes the whole notebook, whatever the search or the open note. A
 * failed save keeps every change in memory and says so. */
void app_on_save(app *c, void *user) {
  Notes *n = (Notes *)user;
  char err[sizeof n->error];
  if (storage_save(n->path, &n->notebook, err, sizeof err) == 0) {
    n->dirty = 0;
    n->error[0] = '\0';
  } else {
    memcpy(n->error, err, sizeof n->error);
  }
  notes_project(c, n);
}
