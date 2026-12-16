/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/* The desk's calls and rules. Every caller is fictional. */
#include "model.h"

#include <stdio.h>
#include <string.h>

static void copy(char *dst, size_t cap, const char *src) {
  snprintf(dst, cap, "%s", src);
}

static void set_focus(Desk *d, const char *id) {
  copy(d->pending_focus, sizeof d->pending_focus, id);
}

/* The status line: `before`, a caller's name, `after`. */
static void say(Desk *d, const char *before, const char *name, const char *after) {
  snprintf(d->status, sizeof d->status, "%s%s%s", before, name, after);
}

static void call_init(Call *c, const char *id, const char *caller, const char *phone,
                      const char *plan, const char *issue, const char *wait, const char *time) {
  memset(c, 0, sizeof *c);
  c->id = id;
  c->caller = caller;
  c->phone = phone;
  c->plan = plan;
  c->issue = issue;
  c->wait = wait;
  c->time = time;
  c->place = PLACE_WAITING;
  copy(c->priority, sizeof c->priority, "normal");
}

void desk_init(Desk *d) {
  memset(d, 0, sizeof *d);
  call_init(&d->calls[0], "priya", "Priya Raman", "020 7946 0142", "Fibre 500",
            "No dial tone since this morning", "6 min", "09:41");
  call_init(&d->calls[1], "tomas", "Tom\xC3\xA1s Herrera", "0161 496 0177", "Fibre 150",
            "Charged twice for October", "4 min", "09:44");
  call_init(&d->calls[2], "joan", "Joan Whitlock", "0131 496 0123", "Copper line",
            "Moving house on the 14th", "3 min", "09:47");
  call_init(&d->calls[3], "dele", "Dele Okafor", "0117 496 0199", "Fibre 500",
            "Router keeps restarting", "1 min", "09:52");
  copy(d->tab, sizeof d->tab, "waiting");
  copy(d->status, sizeof d->status, "Ready. Four callers waiting.");
}

int desk_active(const Desk *d) {
  int i;
  for (i = 0; i < DESK_CALLS; i++)
    if (d->calls[i].place == PLACE_ACTIVE) return i;
  return -1;
}

size_t desk_count(const Desk *d, Place place) {
  size_t i, n = 0;
  for (i = 0; i < DESK_CALLS; i++)
    if (d->calls[i].place == place) n++;
  return n;
}

const Call *desk_logged(const Desk *d, int seq) {
  int i;
  for (i = 0; i < DESK_CALLS; i++)
    if (d->calls[i].place == PLACE_LOGGED && d->calls[i].logged_seq == seq) return &d->calls[i];
  return NULL;
}

static Call *first_in(Desk *d, Place place) {
  int i;
  for (i = 0; i < DESK_CALLS; i++)
    if (d->calls[i].place == place) return &d->calls[i];
  return NULL;
}

static void hold_active(Desk *d) {
  int i = desk_active(d);
  if (i >= 0) d->calls[i].place = PLACE_HELD;
}

/* Close the call in progress with this outcome. */
static void close_active(Desk *d, const char *outcome) {
  int i = desk_active(d);
  if (i < 0) return;
  copy(d->calls[i].outcome, sizeof d->calls[i].outcome, outcome);
  d->calls[i].place = PLACE_LOGGED;
  d->calls[i].logged_seq = ++d->closed;
}

/* Where focus goes when the form closes: the next waiting row, or the tab of
 * the queue when no row is left. */
static void focus_after_call(Desk *d) {
  Call *next = first_in(d, PLACE_WAITING);
  copy(d->tab, sizeof d->tab, "waiting");
  if (next != NULL) {
    char id[48];
    snprintf(id, sizeof id, "call-%s", next->id);
    set_focus(d, id);
  } else {
    set_focus(d, "tab-waiting");
  }
}

void desk_answer(Desk *d, const char *id) {
  int i;
  for (i = 0; i < DESK_CALLS; i++) {
    if (strcmp(d->calls[i].id, id) == 0 && d->calls[i].place != PLACE_ACTIVE &&
        d->calls[i].place != PLACE_LOGGED) {
      hold_active(d);
      d->calls[i].place = PLACE_ACTIVE;
      say(d, "On a call with ", d->calls[i].caller, ".");
      d->reason_error = d->notes_error = 0;
      set_focus(d, "field-reason");
      return;
    }
  }
}

void desk_answer_next(Desk *d) {
  Call *next = first_in(d, PLACE_WAITING);
  if (next != NULL) desk_answer(d, next->id);
  else copy(d->status, sizeof d->status, "Nobody is waiting.");
}

void desk_toggle_hold(Desk *d) {
  int i = desk_active(d);
  if (i >= 0) {
    char id[48];
    say(d, "", d->calls[i].caller, " is on hold.");
    d->calls[i].place = PLACE_HELD;
    copy(d->tab, sizeof d->tab, "held");
    snprintf(id, sizeof id, "held-%s", d->calls[i].id);
    set_focus(d, id);
  } else {
    Call *held = first_in(d, PLACE_HELD);
    if (held != NULL) desk_answer(d, held->id);
  }
}

static const char *reason_label(const char *reason) {
  if (strcmp(reason, "fault") == 0) return "Line fault";
  if (strcmp(reason, "billing") == 0) return "Billing query";
  if (strcmp(reason, "move") == 0) return "Moving house";
  if (strcmp(reason, "router") == 0) return "Router or equipment";
  return "Cancelling service";
}

static int is_blank(const char *s) {
  while (*s != '\0') {
    if (!strchr(" \t\r\n", *s)) return 0;
    s++;
  }
  return 1;
}

void desk_log(Desk *d) {
  char outcome[96];
  int i = desk_active(d);
  if (i < 0) return;
  d->reason_error = d->calls[i].reason[0] == '\0';
  d->notes_error = is_blank(d->calls[i].notes);
  if (d->reason_error) {
    set_focus(d, "field-reason");
    return;
  }
  if (d->notes_error) {
    set_focus(d, "field-notes");
    return;
  }
  snprintf(outcome, sizeof outcome, "%s%s", reason_label(d->calls[i].reason),
           strcmp(d->calls[i].priority, "urgent") == 0 ? ", urgent" : "");
  say(d, "Logged the call with ", d->calls[i].caller, ".");
  close_active(d, outcome);
  focus_after_call(d);
}

void desk_transfer(Desk *d, const char *team) {
  int i = desk_active(d);
  char outcome[96];
  d->transfer_open = 0;
  if (i < 0) return;
  snprintf(outcome, sizeof outcome, "Transferred to %s", team);
  snprintf(d->status, sizeof d->status, "%s transferred to %s.", d->calls[i].caller, team);
  close_active(d, outcome);
  focus_after_call(d);
}

void desk_end(Desk *d) {
  int i = desk_active(d);
  d->confirm_open = 0;
  if (i < 0) return;
  say(d, "Ended the call with ", d->calls[i].caller, " without logging it.");
  close_active(d, "Ended, not logged");
  focus_after_call(d);
}

void desk_set_reason(Desk *d, const char *value) {
  int i = desk_active(d);
  if (i < 0) return;
  copy(d->calls[i].reason, sizeof d->calls[i].reason, value);
  d->reason_error = 0;
}

void desk_set_priority(Desk *d, const char *value) {
  int i = desk_active(d);
  if (i >= 0) copy(d->calls[i].priority, sizeof d->calls[i].priority, value);
}

void desk_set_notes(Desk *d, const char *value) {
  int i = desk_active(d);
  if (i < 0) return;
  copy(d->calls[i].notes, sizeof d->calls[i].notes, value);
  d->notes_error = 0;
}

int desk_shortcut(Desk *d, const char *key) {
  if (strcmp(key, "F2") == 0) {
    desk_answer_next(d);
  } else if (strcmp(key, "F4") == 0) {
    desk_toggle_hold(d);
  } else if (strcmp(key, "F6") == 0) {
    int in_call = desk_active(d) >= 0;
    int at_form = d->pending_focus[0] == '\0' && in_call && d->focus_in_form;
    if (at_form || !in_call) {
      Call *next = first_in(d, PLACE_WAITING);
      if (next != NULL && strcmp(d->tab, "waiting") == 0) {
        char id[48];
        snprintf(id, sizeof id, "call-%s", next->id);
        set_focus(d, id);
      } else {
        char id[48];
        snprintf(id, sizeof id, "tab-%s", d->tab);
        set_focus(d, id);
      }
    } else {
      set_focus(d, "field-reason");
    }
  } else if (strcmp(key, "F8") == 0) {
    desk_log(d);
  } else if (strcmp(key, "F9") == 0) {
    if (desk_active(d) >= 0) d->confirm_open = 1;
  } else {
    return 0;
  }
  return 1;
}
