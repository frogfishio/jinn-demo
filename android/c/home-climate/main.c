/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * Home climate on an Android phone: heat a flat room by room.
 *
 * A segmented control picks the room; two switches turn one room's heating or
 * the whole flat (away mode) off; a slider sets the target temperature, a
 * range the warm hours, a number field the night setback and a stepper a
 * boost. The day's energy estimate and the list of every room follow every
 * change.
 *
 * The page (app.xhtml) holds only what is shown. The heating plan is the
 * application's: per room a slider position, a range selection and a number
 * field draft from jinn_kit_numeric.h, and a boost. After every handler
 * `project` copies the plan into the page, so one change updates the settings,
 * every room's row and the estimate together. Temperatures and hours are kept
 * in tenths (precision 1 in the controllers' rules).
 *
 * The window, touch and the loop are host.c's; this file is the application.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "jinn_kit.h"         /* Core component stylesheet, icons, themes */
#include "jinn_kit_numeric.h" /* slider, range and number field controllers */

const demo_options demo_config = {"home-climate", "material", 0, "light"};

#define OUTSIDE 6.0       /* outside temperature today, degrees C */
#define FROST_GUARD 12.0  /* away mode holds every room here */
#define PENCE_PER_KWH 27.0
#define MAX_BOOST 3

/* ---- the heating plan ------------------------------------------------------------ */

typedef struct {
  const char *id, *name;
  double now;  /* temperature right now, degrees C */
  double loss; /* heat loss in kW per degree of difference to outside */
  bool heating;
  jinn_kit_slider target;          /* tenths of a degree */
  jinn_kit_range_selection warm;   /* tenths of an hour from midnight */
  jinn_kit_number_field night;     /* tenths of a degree; the draft is what was typed */
  int boost;                       /* hours, 0 to MAX_BOOST */
} Room;

typedef struct {
  Room rooms[4];
  size_t selected;
  bool away;
  /* A refused range end must also be put back into the slider's input; the
   * flush serves these with a text replacement. */
  bool adopt_lower, adopt_upper;
} Climate;

static jinn_kit_number_rules target_rules(void) {
  jinn_kit_number_rules r;
  memset(&r, 0, sizeof r);
  r.precision = 1;
  r.has_min = r.has_max = true;
  r.min = 150; /* 15.0 */
  r.max = 250; /* 25.0 */
  r.step = 5;
  return r;
}
static jinn_kit_number_rules hours_rules(void) {
  jinn_kit_number_rules r = target_rules();
  r.min = 0;
  r.max = 240; /* 24.0 */
  return r;
}
static jinn_kit_number_rules night_rules(void) {
  jinn_kit_number_rules r = target_rules();
  r.min = 120; /* 12.0 */
  r.max = 200; /* 20.0 */
  return r;
}

static bool room_init(Room *r, const char *id, const char *name, double now, double loss, int target, int from,
                      int until, int night) {
  jinn_kit_number_rules tr = target_rules(), hr = hours_rules(), nr = night_rules();
  memset(r, 0, sizeof *r);
  r->id = id;
  r->name = name;
  r->now = now;
  r->loss = loss;
  r->heating = true;
  return jinn_kit_slider_init(&r->target, target, &tr) && jinn_kit_range_selection_init(&r->warm, from, until, &hr) &&
         jinn_kit_number_field_init(&r->night) && jinn_kit_number_field_set_value(&r->night, true, night, &nr);
}

static bool climate_init(Climate *k) {
  memset(k, 0, sizeof *k);
  return room_init(&k->rooms[0], "lounge", "Lounge", 18.5, 0.030, 210, 70, 225, 170) &&
         room_init(&k->rooms[1], "bedroom", "Bedroom", 17.0, 0.022, 185, 60, 230, 160) &&
         room_init(&k->rooms[2], "study", "Study", 19.0, 0.016, 200, 80, 180, 150) &&
         room_init(&k->rooms[3], "kitchen", "Kitchen", 20.5, 0.018, 200, 60, 220, 180);
}

static void climate_free(Climate *k) {
  size_t i;
  for (i = 0; i < 4; i++) jinn_kit_number_field_destroy(&k->rooms[i].night);
}

static Room *room_of(Climate *k) { return &k->rooms[k->selected]; }

/* kWh the room uses today with its current plan. */
static double energy(const Room *r, bool away) {
  double warm_hours, warm, night;
  if (away) return r->loss * (FROST_GUARD - OUTSIDE) * 24.0 * 0.6;
  if (!r->heating) return 0.0;
  warm_hours = (r->warm.upper - r->warm.lower) / 10.0;
  warm = r->loss * (r->target.value / 10.0 - OUTSIDE) * warm_hours;
  night = r->loss * (r->night.value / 10.0 - OUTSIDE) * (24.0 - warm_hours);
  return warm + night + r->loss * 4.0 * r->boost;
}

static double total_energy(const Climate *k) {
  double sum = 0;
  size_t i;
  for (i = 0; i < 4; i++) sum += energy(&k->rooms[i], k->away);
  return sum;
}

static void status_text(const Room *r, bool away, char out[32]) {
  if (away) snprintf(out, 32, "Away · frost guard");
  else if (!r->heating) snprintf(out, 32, "Off");
  else if (r->boost > 0) snprintf(out, 32, "Boost %d h", r->boost);
  else if (r->now + 0.25 < r->target.value / 10.0) snprintf(out, 32, "Heating");
  else snprintf(out, 32, "At temperature");
}

static void degrees(int64_t tenths, char out[32]) {
  snprintf(out, 32, "%d.%d °C", (int)(tenths / 10), (int)(tenths % 10));
}

/* Tenths of an hour as a clock time: 225 is 22:30. */
static void clock_text(int64_t tenths, char out[16]) {
  snprintf(out, 16, "%02d:%02d", (int)(tenths / 10), (int)(tenths % 10) * 6);
}

static void format_units(const jinn_kit_number_rules *r, int64_t units, char out[32]) {
  if (!jinn_kit_number_format(r, units, out)) snprintf(out, 32, "0");
}

/* Copy the plan into the page: the room rows, the selected room's controls,
 * the text each control shows, which steps are possible, the estimate. */
static void project(app *c, Climate *k) {
  jinn_kit_number_rules tr = target_rules(), hr = hours_rules(), nr = night_rules();
  const Room *r = &k->rooms[k->selected];
  char t[32], a[32], b[32], s[32], line[160];
  double kwh = total_energy(k);
  size_t i, heated = 0;
  int64_t units;

  for (i = 0; i < 4; i++) {
    const Room *q = &k->rooms[i];
    app_room_row row;
    char now[32], target[32], status[32];
    snprintf(now, sizeof now, "%.1f °C", q->now);
    if (k->away) snprintf(target, sizeof target, "%.1f °C", FROST_GUARD);
    else if (q->heating) degrees(q->target.value, target);
    else snprintf(target, sizeof target, "–");
    status_text(q, k->away, status);
    row = app_room_row_new(q->id, q->name, now, target, status, k->away || q->heating);
    if (app_rooms_len(c) <= i) (void)app_rooms_push(c, &row);
    else (void)app_rooms_set(c, i, &row);
    if (q->heating) heated++;
  }

  app_set_room(c, r->id);
  app_set_room_name(c, r->name);
  status_text(r, k->away, s);
  snprintf(line, sizeof line, "Now %.1f °C · %s", r->now, s);
  app_set_room_status(c, line);
  app_set_heat_on(c, r->heating);
  app_set_away(c, k->away);

  format_units(&tr, r->target.value, t);
  app_set_target(c, t);
  degrees(r->target.value, a);
  snprintf(line, sizeof line, "Warm to %s during the warm hours", a);
  app_set_target_text(c, line);

  format_units(&hr, r->warm.lower, t);
  app_set_warm_from(c, t);
  format_units(&hr, r->warm.upper, t);
  app_set_warm_until(c, t);
  clock_text(r->warm.lower, a);
  clock_text(r->warm.upper, b);
  app_set_warm_from_text(c, a);
  app_set_warm_until_text(c, b);
  snprintf(line, sizeof line, "Warm from %s to %s (%.1f hours)", a, b, (r->warm.upper - r->warm.lower) / 10.0);
  app_set_hours_text(c, line);

  /* The night field shows what was typed; the other props follow its draft. */
  if (strcmp(app_night(c), r->night.draft) != 0) app_set_night(c, r->night.draft);
  if (jinn_kit_number_parse(&nr, r->night.draft, &units) == JINN_KIT_NUMBER_VALID &&
      jinn_kit_number_format(&nr, units, t))
    app_set_night_current(c, t);
  else
    app_set_night_current(c, "");
  switch (jinn_kit_number_draft_status(&nr, r->night.draft)) {
    case JINN_KIT_NUMBER_VALID: app_set_night_error(c, ""); break;
    case JINN_KIT_NUMBER_OUT_OF_RANGE: app_set_night_error(c, "Choose between 12 and 20 °C."); break;
    case JINN_KIT_NUMBER_STEP_MISMATCH: app_set_night_error(c, "Use steps of 0.5 °C."); break;
    default: app_set_night_error(c, "Enter a temperature such as 16 or 16.5."); break;
  }
  app_set_night_down(c, jinn_kit_number_stepped(&nr, r->night.draft, -1, NULL));
  app_set_night_up(c, jinn_kit_number_stepped(&nr, r->night.draft, 1, NULL));

  if (r->boost == 0) snprintf(line, sizeof line, "Off");
  else snprintf(line, sizeof line, "%d hour%s", r->boost, r->boost == 1 ? "" : "s");
  app_set_boost_text(c, line);
  app_set_boost_down(c, r->boost > 0);
  app_set_boost_up(c, r->boost < MAX_BOOST);

  snprintf(line, sizeof line, "%.1f kWh · £%.2f", kwh, kwh * PENCE_PER_KWH / 100.0);
  app_set_estimate(c, line);
  if (k->away) snprintf(line, sizeof line, "Away mode holds every room at 12 °C.");
  else snprintf(line, sizeof line, "%zu of 4 rooms heated", heated);
  app_set_estimate_detail(c, line);
}

/* ---- handlers (declared in app.h) ------------------------------------------------- */

void app_on_away_changed(app *c, void *user, bool checked) {
  Climate *k = (Climate *)user;
  k->away = checked;
  project(c, k);
}

void app_on_pick_room(app *c, void *user, const char *value) {
  Climate *k = (Climate *)user;
  size_t i;
  for (i = 0; i < 4; i++)
    if (strcmp(k->rooms[i].id, value) == 0) k->selected = i;
  project(c, k);
}

void app_on_heat_changed(app *c, void *user, bool checked) {
  Climate *k = (Climate *)user;
  room_of(k)->heating = checked;
  project(c, k);
}

/* The slider's input snaps to the page's domain, so the controller always
 * takes what it reports. */
void app_on_target_changed(app *c, void *user, const char *value) {
  Climate *k = (Climate *)user;
  jinn_kit_number_rules r = target_rules();
  (void)jinn_kit_slider_select(&room_of(k)->target, value, &r);
  project(c, k);
}

/* One end of the warm hours moved. The controller refuses an end dragged past
 * the other one; the end then stops there, and the input is asked to show the
 * end's real position. */
static void warm_changed(app *c, Climate *k, int lower, const char *value) {
  Room *room = room_of(k);
  jinn_kit_number_rules r = hours_rules();
  bool took = lower ? jinn_kit_range_select_lower(&room->warm, value, &r)
                    : jinn_kit_range_select_upper(&room->warm, value, &r);
  if (!took) {
    char other[32];
    format_units(&r, lower ? room->warm.upper : room->warm.lower, other);
    if (lower) (void)jinn_kit_range_select_lower(&room->warm, other, &r);
    else (void)jinn_kit_range_select_upper(&room->warm, other, &r);
    if (lower) k->adopt_lower = true;
    else k->adopt_upper = true;
  }
  project(c, k);
}
void app_on_warm_from_changed(app *c, void *user, const char *value) { warm_changed(c, (Climate *)user, 1, value); }
void app_on_warm_until_changed(app *c, void *user, const char *value) { warm_changed(c, (Climate *)user, 0, value); }

/* Typing keeps the draft as typed; a draft that is an allowed value takes
 * effect at once, anything else only shows its explanation. */
void app_on_night_edited(app *c, void *user, const char *value) {
  Climate *k = (Climate *)user;
  Room *room = room_of(k);
  jinn_kit_number_rules r = night_rules();
  if (!jinn_kit_number_field_edit(&room->night, value)) return;
  if (jinn_kit_number_draft_status(&r, room->night.draft) == JINN_KIT_NUMBER_VALID)
    (void)jinn_kit_number_field_commit(&room->night, &r);
  project(c, k);
}

void app_on_night_step(app *c, void *user, int64_t direction) {
  Climate *k = (Climate *)user;
  jinn_kit_number_rules r = night_rules();
  (void)jinn_kit_number_field_step(&room_of(k)->night, direction < 0 ? -1 : 1, &r);
  project(c, k);
}

void app_on_boost_step(app *c, void *user, int64_t direction) {
  Climate *k = (Climate *)user;
  Room *room = room_of(k);
  int next = room->boost + (direction < 0 ? -1 : 1);
  room->boost = next < 0 ? 0 : (next > MAX_BOOST ? MAX_BOOST : next);
  project(c, k);
}

/* ---- what the host asks for (host.h) ----------------------------------------------- */

/* The plan behind the page (also the page's `user` pointer). */
static Climate *the_plan;

app *demo_create(jinn_ids *ids) {
  Climate *k = (Climate *)malloc(sizeof *k);
  app *page;
  if (!k || !climate_init(k)) {
    free(k);
    return NULL;
  }
  page = app_new(ids, NULL, k);
  if (!page) {
    climate_free(k);
    free(k);
    return NULL;
  }
  the_plan = k;
  project(page, k); /* the first projection of the plan, before the mount */
  return page;
}

static uint64_t by_id(JinnDocument *doc, const char *id) {
  uint64_t node = 0;
  if (jinn_document_find_by_attribute(doc, (const uint8_t *)"id", 2, (const uint8_t *)id, strlen(id), &node) !=
      JINN_STATUS_OK)
    return 0;
  return node;
}

/* One patch; a range end the controller refused is also written back into its
 * input as a text replacement. */
JinnStatus demo_flush(app *page, JinnDocument *doc, uint64_t *rev) {
  Climate *k = the_plan;
  jinn_text_value repl[2];
  size_t n = 0;
  if (k->adopt_lower && (repl[n].node = by_id(doc, "hours-lower")) != 0) repl[n++].value = app_warm_from(page);
  if (k->adopt_upper && (repl[n].node = by_id(doc, "hours-upper")) != 0) repl[n++].value = app_warm_until(page);
  k->adopt_lower = k->adopt_upper = false;
  return n ? app_flush_with_text_adoptions(page, doc, rev, NULL, 0, repl, n) : app_flush(page, doc, rev);
}

void demo_destroy(app *page) {
  Climate *k = the_plan;
  app_free(page);
  climate_free(k);
  free(k);
  the_plan = NULL;
}
