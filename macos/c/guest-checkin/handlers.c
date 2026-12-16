/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * What the language switch, the arrivals list and the record do. The desk owns
 * the guests, the language and the log; every string on screen comes from its
 * language table, so a change of language re-projects the page and only what
 * changed is patched.
 */
#include "handlers.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void fatal_oom(void) {
  fprintf(stderr, "guest-checkin: out of memory\n");
  exit(1);
}

#define SET(setter, c, value)       \
  do {                              \
    if (!setter((c), (value))) fatal_oom(); \
  } while (0)

void desk_project(app *c, const Desk *d) {
  char buf[MAX_TEXT + 64], n[16], m[16];
  const Guest *cur = &d->guests[d->selected];
  Lang L = d->lang;
  size_t i;
  static const struct {
    const char *id;
    Str label;
  } rooms[] = {{"118", S_ROOM_118}, {"214", S_ROOM_214}, {"305", S_ROOM_305},
               {"412", S_ROOM_412}, {"508", S_ROOM_508}, {"620", S_ROOM_620}};

  SET(app_set_dir, c, lang_dir(L));
  SET(app_set_lang, c, lang_code(L));
  SET(app_set_title, c, tr(L, S_TITLE));
  SET(app_set_today, c, tr(L, S_TODAY));
  SET(app_set_language_label, c, tr(L, S_LANGUAGE));
  SET(app_set_arrivals_label, c, tr(L, S_ARRIVALS));
  snprintf(n, sizeof n, "%zu", desk_checked_in(d));
  snprintf(m, sizeof m, "%zu", d->count);
  fill(buf, sizeof buf, tr(L, S_PROGRESS), NULL, NULL, n, m);
  SET(app_set_progress, c, buf);

  /* The arrivals: the list is keyed by guest id, so each row keeps its node
   * while only the text that changed is patched. */
  app_guests_clear(c);
  for (i = 0; i < d->count; i++) {
    app_guest_row row;
    char status[MAX_TEXT];
    desk_status(d, &d->guests[i], status, sizeof status);
    row = app_guest_row_new(d->guests[i].id, desk_display_name(d, &d->guests[i]), d->guests[i].origin, status);
    if (!app_guests_push(c, &row)) fatal_oom();
  }
  SET(app_set_selected, c, cur->id);
  SET(app_set_record_name, c, desk_display_name(d, cur));
  SET(app_set_tab, c, d->tab);
  SET(app_set_tabs_label, c, tr(L, S_TAB_LABEL));
  SET(app_set_tab_passport, c, tr(L, S_TAB_PASSPORT));
  SET(app_set_tab_room, c, tr(L, S_TAB_ROOM));
  SET(app_set_tab_note, c, tr(L, S_TAB_NOTE));
  SET(app_set_name_label, c, tr(L, S_NAME));
  SET(app_set_latin_label, c, tr(L, S_LATIN));
  SET(app_set_origin_label, c, tr(L, S_ORIGIN));
  SET(app_set_passport_label, c, tr(L, S_PASSPORT));
  SET(app_set_room_label, c, tr(L, S_ROOM));
  SET(app_set_room_help, c, tr(L, S_ROOM_HELP));
  SET(app_set_note_label, c, tr(L, S_NOTE));
  SET(app_set_note_help, c, tr(L, S_NOTE_HELP));
  SET(app_set_name, c, cur->name);
  SET(app_set_latin, c, cur->latin);
  SET(app_set_origin, c, cur->origin);
  SET(app_set_note, c, cur->note);
  SET(app_set_room, c, cur->room);
  app_rooms_clear(c);
  for (i = 0; i < sizeof rooms / sizeof rooms[0]; i++) {
    app_room_row row = app_room_row_new(rooms[i].id, tr(L, rooms[i].label));
    if (!app_rooms_push(c, &row)) fatal_oom();
  }
  app_set_passport(c, cur->passport);
  SET(app_set_problem, c, d->problem >= 0 ? tr(L, (Str)d->problem) : "");
  SET(app_set_check_label, c, tr(L, cur->checked_in ? S_UNDO : S_CHECK_IN));
  SET(app_set_actions_label, c, tr(L, S_ACTIONS));
  app_set_actions_open(c, d->actions_open);
  SET(app_set_print_label, c, tr(L, S_PRINT));
  SET(app_set_walk_label, c, tr(L, S_WALK_IN));
  SET(app_set_no_show_label, c, tr(L, S_MARK_NO_SHOW));
  SET(app_set_log_label, c, tr(L, S_LOG));
  SET(app_set_log_empty, c, tr(L, S_LOG_EMPTY));

  /* The log, newest first. An entry's id is its position in the log, so a
   * line keeps its node when the language changes and only its text is patched. */
  app_log_clear(c);
  for (i = d->nlog; i > 0; i--) {
    char id[16], line[MAX_TEXT * 2 + 96];
    app_log_row row;
    snprintf(id, sizeof id, "%zu", i - 1);
    desk_log_line(d, &d->log[i - 1], line, sizeof line);
    row = app_log_row_new(id, line);
    if (!app_log_push(c, &row)) fatal_oom();
  }
}

/* ---- handlers ------------------------------------------------------------------- */

void app_on_set_language(app *c, void *user, const char *value) {
  Desk *d = (Desk *)user;
  d->lang = lang_from_code(value);
  desk_project(c, d);
}

void app_on_pick_guest(app *c, void *user, const char *value) {
  Desk *d = (Desk *)user;
  size_t i;
  for (i = 0; i < d->count; i++) {
    if (strcmp(d->guests[i].id, value) == 0) {
      d->selected = i;
      d->problem = -1;
      snprintf(d->tab, sizeof d->tab, "passport");
    }
  }
  desk_project(c, d);
}

void app_on_choose_tab(app *c, void *user, const char *value) {
  Desk *d = (Desk *)user;
  snprintf(d->tab, sizeof d->tab, "%s", value);
  desk_project(c, d);
}

/* The two-way binding has already written the typed text into the page; the
 * desk takes it from the handler's argument and projects the other views of it
 * (the list row and the heading). */
void app_on_edit_name(app *c, void *user, const char *value) {
  Desk *d = (Desk *)user;
  snprintf(desk_current(d)->name, MAX_TEXT, "%s", value);
  d->problem = -1;
  desk_project(c, d);
}

void app_on_edit_latin(app *c, void *user, const char *value) {
  Desk *d = (Desk *)user;
  snprintf(desk_current(d)->latin, MAX_TEXT, "%s", value);
  desk_project(c, d);
}

void app_on_edit_origin(app *c, void *user, const char *value) {
  Desk *d = (Desk *)user;
  snprintf(desk_current(d)->origin, MAX_TEXT, "%s", value);
  desk_project(c, d);
}

void app_on_edit_note(app *c, void *user, const char *value) {
  Desk *d = (Desk *)user;
  snprintf(desk_current(d)->note, MAX_NOTE, "%s", value);
  desk_project(c, d);
}

void app_on_set_room(app *c, void *user, const char *value) {
  Desk *d = (Desk *)user;
  snprintf(desk_current(d)->room, sizeof desk_current(d)->room, "%s", value);
  desk_project(c, d);
}

void app_on_set_passport(app *c, void *user, bool checked) {
  Desk *d = (Desk *)user;
  desk_current(d)->passport = checked;
  d->problem = -1;
  desk_project(c, d);
}

/* Check in, or undo a check-in. A guest cannot be checked in without a name or
 * before the passport has been seen: the problem is shown above the buttons. */
void app_on_toggle_check_in(app *c, void *user) {
  Desk *d = (Desk *)user;
  Guest *g = desk_current(d);
  if (g->checked_in) {
    g->checked_in = false;
    desk_log_add(d, LOG_UNDO, g->name, NULL);
  } else if (g->name[0] == '\0') {
    d->problem = S_NEED_NAME;
  } else if (!g->passport) {
    d->problem = S_NEED_PASSPORT;
    snprintf(d->tab, sizeof d->tab, "passport");
  } else {
    g->checked_in = true;
    g->no_show = false;
    d->problem = -1;
    desk_log_add(d, LOG_IN, g->name, g->room);
  }
  desk_project(c, d);
}

/* The menu button asks for the menu; the application decides it is open and
 * keeps the button's `expanded` in step through the same state. */
void app_on_open_actions(app *c, void *user) {
  Desk *d = (Desk *)user;
  d->actions_open = !d->actions_open;
  desk_project(c, d);
}

void app_on_close_actions(app *c, void *user) {
  Desk *d = (Desk *)user;
  d->actions_open = false;
  desk_project(c, d);
}

void app_on_run_action(app *c, void *user, const char *value) {
  Desk *d = (Desk *)user;
  Guest *g = desk_current(d);
  d->actions_open = false;
  if (strcmp(value, "print") == 0) {
    desk_log_add(d, LOG_PRINT, g->name, NULL);
  } else if (strcmp(value, "no-show") == 0) {
    g->no_show = true;
    g->checked_in = false;
    desk_log_add(d, LOG_NO_SHOW, g->name, NULL);
  } else if (desk_add_walk_in(d)) {
    desk_log_add(d, LOG_WALK, NULL, NULL);
  }
  d->problem = -1;
  desk_project(c, d);
}
