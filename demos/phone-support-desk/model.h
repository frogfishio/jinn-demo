/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * The desk: the morning's calls and what the operator can do with them. Plain
 * C99; nothing here knows about jinn. Whenever an action takes away the control
 * that has focus (a row leaves the queue, the form closes), the desk names the
 * element that should have focus next in `pending_focus`; the program that
 * owns the renderer carries that out once the page has been rendered.
 */
#ifndef PHONE_DESK_MODEL_H
#define PHONE_DESK_MODEL_H

#include <stddef.h>

typedef enum { PLACE_WAITING, PLACE_HELD, PLACE_ACTIVE, PLACE_LOGGED } Place;

#define DESK_CALLS 4

typedef struct {
  const char *id;     /* also the suffix of the row's element id */
  const char *caller;
  const char *phone;
  const char *plan;
  const char *issue;
  const char *wait;   /* how long they have waited, as text */
  const char *time;   /* when they rang */
  Place place;
  int logged_seq;     /* 1, 2, ... in the order calls were closed; 0 while open */
  char reason[16];    /* "" until chosen: fault, billing, move, router, cancel */
  char priority[16];  /* low, normal or urgent */
  char notes[1024];
  char outcome[96];
} Call;

typedef struct {
  Call calls[DESK_CALLS];
  int closed;              /* calls logged, transferred or ended so far */
  char tab[16];            /* waiting, held or logged */
  int reason_error, notes_error;
  int transfer_open, confirm_open;
  int focus_in_form;       /* set by the host before a key: focus is in the call form */
  char status[160];
  char pending_focus[48];  /* element id the host should focus next, "" for none */
} Desk;

void desk_init(Desk *d);
/* Index of the call in progress, or -1. */
int desk_active(const Desk *d);
size_t desk_count(const Desk *d, Place place);
/* The call that was closed as the n-th (1-based), or NULL. */
const Call *desk_logged(const Desk *d, int seq);

void desk_answer(Desk *d, const char *id);
void desk_answer_next(Desk *d);
void desk_toggle_hold(Desk *d);
void desk_log(Desk *d);
void desk_transfer(Desk *d, const char *team);
void desk_end(Desk *d);
void desk_set_reason(Desk *d, const char *value);
void desk_set_priority(Desk *d, const char *value);
void desk_set_notes(Desk *d, const char *value);
/* The desk's function keys (F2, F4, F6, F8, F9). Returns 1 when `key` is one. */
int desk_shortcut(Desk *d, const char *key);

#endif
