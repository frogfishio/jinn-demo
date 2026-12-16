/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * The front desk's data, in plain C99 that knows nothing about jinn: today's
 * arrivals in their own scripts, the table of interface strings in five
 * languages, and the desk log. The handlers project this into the page.
 */
#ifndef GUEST_MODEL_H
#define GUEST_MODEL_H

#include <stdbool.h>
#include <stddef.h>

typedef enum { LANG_EN, LANG_DE, LANG_JA, LANG_AR, LANG_VI, LANG_COUNT } Lang;

/* Every interface string. The table in model.c has one row per id and one
 * column per language, in the order of `Lang`. */
typedef enum {
  S_TITLE, S_TODAY, S_LANGUAGE, S_ARRIVALS, S_PROGRESS, S_EXPECTED, S_IN_ROOM, S_NO_SHOW,
  S_TAB_LABEL, S_TAB_PASSPORT, S_TAB_ROOM, S_TAB_NOTE,
  S_NAME, S_LATIN, S_ORIGIN, S_PASSPORT, S_ROOM, S_ROOM_HELP,
  S_ROOM_118, S_ROOM_214, S_ROOM_305, S_ROOM_412, S_ROOM_508, S_ROOM_620,
  S_NOTE, S_NOTE_HELP, S_CHECK_IN, S_UNDO, S_ACTIONS, S_PRINT, S_WALK_IN, S_MARK_NO_SHOW,
  S_LOG, S_LOG_EMPTY, S_LOG_IN, S_LOG_UNDO, S_LOG_PRINT, S_LOG_WALK, S_LOG_NO_SHOW,
  S_NEED_PASSPORT, S_NEED_NAME, S_WALK_NAME,
  S_COUNT
} Str;

const char *tr(Lang lang, Str id);
Lang lang_from_code(const char *code);
const char *lang_code(Lang lang);
const char *lang_dir(Lang lang); /* "rtl" for Arabic, "ltr" otherwise */

/* Fill a template's {g}, {r}, {n} and {m} placeholders (any may be NULL). The
 * result is truncated to `size` bytes and always terminated. */
void fill(char *out, size_t size, const char *tmpl, const char *g, const char *r, const char *n,
          const char *m);

#define MAX_GUESTS 16
#define MAX_LOG 64
#define MAX_TEXT 192
#define MAX_NOTE 768

typedef struct {
  char id[24];
  char name[MAX_TEXT];
  char latin[MAX_TEXT];
  char origin[MAX_TEXT];
  char note[MAX_NOTE];
  char room[8];
  bool passport, checked_in, no_show;
} Guest;

typedef enum { LOG_IN, LOG_UNDO, LOG_PRINT, LOG_WALK, LOG_NO_SHOW } LogKind;

typedef struct {
  LogKind kind;
  char guest[MAX_TEXT];
  char room[8];
} LogEntry;

typedef struct {
  Lang lang;
  Guest guests[MAX_GUESTS];
  size_t count, selected;
  char tab[16];       /* "passport", "room" or "note" */
  bool actions_open;
  int problem;        /* a Str to show above the buttons, or -1 */
  LogEntry log[MAX_LOG];
  size_t nlog;
  int walk_ins;
} Desk;

void desk_init(Desk *d);
Guest *desk_current(Desk *d);
size_t desk_checked_in(const Desk *d);
/* Text, as shown for a guest: a blank walk-in is "New walk-in guest". */
const char *desk_display_name(const Desk *d, const Guest *g);
void desk_status(const Desk *d, const Guest *g, char *out, size_t size);
void desk_log_line(const Desk *d, const LogEntry *e, char *out, size_t size);
void desk_log_add(Desk *d, LogKind kind, const char *guest, const char *room);
/* Append a blank walk-in and select it. Returns false when the desk is full. */
bool desk_add_walk_in(Desk *d);

#endif
