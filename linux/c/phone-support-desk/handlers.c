/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/* The handlers of app.xhtml and the projection of the desk into the page. */
#include "handlers.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void oom(void) {
  fprintf(stderr, "phone-support-desk: out of memory\n");
  exit(1);
}

static void text(bool ok) {
  if (!ok) oom();
}

static void label(app *c, bool (*set)(app *, const char *), const char *name, size_t n) {
  char buf[48];
  snprintf(buf, sizeof buf, "%s (%lu)", name, (unsigned long)n);
  text(set(c, buf));
}

/* The rows of one queue. Clearing and pushing again is cheap: the rows are
 * keyed by the caller's id, so each keeps its document node. */
static void project_queue(const Desk *d, Place place, app *c, void (*clear)(app *),
                          bool (*push)(app *, const app_call_row *)) {
  int i;
  clear(c);
  for (i = 0; i < DESK_CALLS; i++) {
    const Call *call = &d->calls[i];
    app_call_row row;
    if (call->place != place) continue;
    row = app_call_row_new(call->id, call->caller, call->issue, call->wait);
    if (!push(c, &row)) oom();
  }
}

void desk_project(app *c, const Desk *d) {
  int active = desk_active(d), seq;
  char detail[128];

  project_queue(d, PLACE_WAITING, c, app_waiting_clear, app_waiting_push);
  project_queue(d, PLACE_HELD, c, app_held_clear, app_held_push);
  app_logged_clear(c);
  for (seq = 1; seq <= d->closed; seq++) {
    const Call *call = desk_logged(d, seq);
    app_logged_row row;
    if (call == NULL) continue;
    row = app_logged_row_new(call->id, call->caller, call->outcome, call->time);
    if (!app_logged_push(c, &row)) oom();
  }
  label(c, app_set_waiting_label, "Waiting", desk_count(d, PLACE_WAITING));
  label(c, app_set_held_label, "On hold", desk_count(d, PLACE_HELD));
  label(c, app_set_logged_label, "Logged today", desk_count(d, PLACE_LOGGED));
  text(app_set_tab(c, d->tab));
  text(app_set_status(c, d->status));
  app_set_transfer_open(c, d->transfer_open != 0);
  app_set_confirm_open(c, d->confirm_open != 0);

  if (active >= 0) {
    const Call *call = &d->calls[active];
    snprintf(detail, sizeof detail, "%s, %s", call->phone, call->plan);
    app_set_on_call(c, true);
    text(app_set_caller(c, call->caller));
    text(app_set_caller_detail(c, detail));
    text(app_set_issue(c, call->issue));
    text(app_set_reason(c, call->reason));
    text(app_set_priority(c, call->priority));
    text(app_set_notes(c, call->notes));
  } else {
    app_set_on_call(c, false);
  }
  text(app_set_reason_error(c, d->reason_error ? "Choose a reason before logging." : ""));
  text(app_set_notes_error(c, d->notes_error ? "Add a note before logging." : ""));
}

int desk_key(app *c, Desk *d, const char *key) {
  /* The dialog is modal: the shortcuts sleep while it is open. */
  if (d->confirm_open || !desk_shortcut(d, key)) return 0;
  desk_project(c, d);
  return 1;
}

/* ---- the handlers: each is one intent, then one projection ------------------------ */

void app_on_choose_tab(app *c, void *user, const char *value) {
  Desk *d = (Desk *)user;
  snprintf(d->tab, sizeof d->tab, "%s", value);
  desk_project(c, d);
}

void app_on_answer(app *c, void *user, const char *value) {
  Desk *d = (Desk *)user;
  desk_answer(d, value);
  desk_project(c, d);
}

void app_on_set_reason(app *c, void *user, const char *value) {
  Desk *d = (Desk *)user;
  desk_set_reason(d, value);
  desk_project(c, d);
}

void app_on_set_priority(app *c, void *user, const char *value) {
  Desk *d = (Desk *)user;
  desk_set_priority(d, value);
  desk_project(c, d);
}

void app_on_edit_notes(app *c, void *user, const char *value) {
  Desk *d = (Desk *)user;
  desk_set_notes(d, value);
  desk_project(c, d);
}

void app_on_log_call(app *c, void *user) {
  Desk *d = (Desk *)user;
  desk_log(d);
  desk_project(c, d);
}

/* The menu button asks; the application owns the menu's open state. */
void app_on_open_transfer(app *c, void *user) {
  Desk *d = (Desk *)user;
  d->transfer_open = !d->transfer_open;
  desk_project(c, d);
}

void app_on_close_transfer(app *c, void *user) {
  Desk *d = (Desk *)user;
  d->transfer_open = 0;
  desk_project(c, d);
}

void app_on_transfer_to(app *c, void *user, const char *value) {
  Desk *d = (Desk *)user;
  desk_transfer(d, value);
  desk_project(c, d);
}

void app_on_hold_call(app *c, void *user) {
  Desk *d = (Desk *)user;
  desk_toggle_hold(d);
  desk_project(c, d);
}

void app_on_ask_end(app *c, void *user) {
  Desk *d = (Desk *)user;
  d->confirm_open = 1;
  desk_project(c, d);
}

/* The dialog's Keep talking button and its `close` (Escape) both come here. */
void app_on_keep_talking(app *c, void *user) {
  Desk *d = (Desk *)user;
  d->confirm_open = 0;
  desk_project(c, d);
}

void app_on_end_call(app *c, void *user) {
  Desk *d = (Desk *)user;
  desk_end(d);
  desk_project(c, d);
}
