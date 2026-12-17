/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * Watering round: today's round of the plants in a small studio.
 *
 * Every plant has a spot, how often it wants water and when it last had some.
 * The plants that are due today make the round; tick each one as it is
 * watered. The header shows how far the round has got, and three filter chips
 * choose what the list shows: what is still to water, what has been watered
 * today, or every plant. The list is long (48 plants under six spots) and
 * scrolls under the header.
 *
 * Under "To water" a plant just ticked stays in the list, marked done, so the
 * row does not jump out from under the finger; the list is chosen again when a
 * filter chip is pressed.
 *
 * The window, touch, the loop and light or dark (which follows the system)
 * are host.c's; this file is the application.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"

const demo_options demo_config = {"watering-round", "material", 1, "light"};

/* ---- the plants ------------------------------------------------------------------ */

typedef struct {
  const char *id, *name;
} Spot;

typedef struct {
  const char *id, *name;
  int spot;  /* index into spots */
  int every; /* wants water every so many days */
  int since; /* days since it was last watered, before today */
  bool watered; /* watered today */
} Plant;

static const Spot spots[] = {
    {"spot-window", "Front window"}, {"spot-studio", "Studio"},   {"spot-kitchen", "Kitchen"},
    {"spot-meeting", "Meeting room"}, {"spot-stairs", "Stairwell"}, {"spot-terrace", "Roof terrace"},
};
#define N_SPOTS (sizeof spots / sizeof spots[0])

static const Plant initial[] = {
    {"p01", "Monstera", 0, 7, 8, false},          {"p02", "Fiddle-leaf fig", 0, 7, 3, false},
    {"p03", "Bird of paradise", 0, 7, 9, false},  {"p04", "Snake plant", 0, 21, 12, false},
    {"p05", "Rubber plant", 0, 10, 10, false},    {"p06", "Kentia palm", 0, 7, 7, false},
    {"p07", "String of pearls", 0, 14, 6, false}, {"p08", "Aloe vera", 0, 21, 25, false},
    {"p09", "Golden pothos", 1, 7, 7, false},     {"p10", "Peace lily", 1, 5, 7, false},
    {"p11", "ZZ plant", 1, 21, 4, false},         {"p12", "Calathea", 1, 4, 4, false},
    {"p13", "Heartleaf philodendron", 1, 7, 2, false}, {"p14", "Dracaena", 1, 10, 11, false},
    {"p15", "Swiss cheese vine", 1, 7, 5, false}, {"p16", "Chinese money plant", 1, 7, 8, false},
    {"p17", "Basil", 2, 2, 2, false},             {"p18", "Mint", 2, 2, 3, false},
    {"p19", "Parsley", 2, 3, 1, false},           {"p20", "Chives", 2, 3, 3, false},
    {"p21", "Spider plant", 2, 7, 6, false},      {"p22", "Jade plant", 2, 21, 22, false},
    {"p23", "Boston fern", 2, 3, 5, false},       {"p24", "Thyme", 2, 4, 2, false},
    {"p25", "Weeping fig", 3, 7, 7, false},       {"p26", "Areca palm", 3, 5, 3, false},
    {"p27", "Cast-iron plant", 3, 14, 15, false}, {"p28", "Prayer plant", 3, 4, 6, false},
    {"p29", "Anthurium", 3, 7, 1, false},         {"p30", "Croton", 3, 5, 5, false},
    {"p31", "Umbrella tree", 3, 10, 4, false},    {"p32", "Ponytail palm", 3, 21, 9, false},
    {"p33", "English ivy", 4, 5, 6, false},       {"p34", "Maidenhair fern", 4, 2, 2, false},
    {"p35", "Hoya", 4, 14, 3, false},             {"p36", "Bromeliad", 4, 7, 8, false},
    {"p37", "Arrowhead plant", 4, 7, 6, false},   {"p38", "Cyclamen", 4, 4, 5, false},
    {"p39", "Parlour palm", 4, 7, 2, false},      {"p40", "Begonia", 4, 4, 4, false},
    {"p41", "Olive tree", 5, 7, 9, false},        {"p42", "Bay laurel", 5, 7, 4, false},
    {"p43", "Lavender", 5, 10, 12, false},        {"p44", "Rosemary", 5, 10, 3, false},
    {"p45", "Geranium", 5, 3, 3, false},          {"p46", "Hydrangea", 5, 2, 4, false},
    {"p47", "Strawberries", 5, 2, 1, false},      {"p48", "Lemon tree", 5, 5, 6, false},
};
#define N_PLANTS (sizeof initial / sizeof initial[0])

enum { SHOW_DUE, SHOW_DONE, SHOW_ALL };

typedef struct {
  Plant plants[N_PLANTS];
  int filter;
  bool shown[N_PLANTS]; /* in the list, decided when the filter was chosen */
} Round;

static bool due(const Plant *p) { return p->since >= p->every; }
static int overdue_by(const Plant *p) { return p->since - p->every; }

static bool wanted(const Plant *p, int filter) {
  switch (filter) {
  case SHOW_DUE: return due(p) && !p->watered;
  case SHOW_DONE: return p->watered;
  default: return true;
  }
}

static void choose(Round *r, int filter) {
  size_t i;
  r->filter = filter;
  for (i = 0; i < N_PLANTS; i++) r->shown[i] = wanted(&r->plants[i], filter);
}

static void days(int n, char out[32]) {
  if (n == 0) snprintf(out, 32, "today");
  else if (n == 1) snprintf(out, 32, "yesterday");
  else snprintf(out, 32, "%d days ago", n);
}

/* ---- the page from the plants ----------------------------------------------------- */

static size_t put_row(app *c, size_t at, const app_plant_row *row) {
  bool done = at < app_rows_len(c) ? app_rows_set(c, at, row) : app_rows_push(c, row);
  return done ? at + 1 : at;
}

static void project(app *c, Round *r) {
  size_t i, s, at = 0;
  int due_n = 0, due_done = 0, left = 0, done = 0;
  char line[96];

  for (i = 0; i < N_PLANTS; i++) {
    const Plant *p = &r->plants[i];
    if (due(p)) {
      due_n++;
      if (p->watered) due_done++;
      else left++;
    }
    if (p->watered) done++;
  }

  /* The list: each spot's heading, then its plants that are shown. */
  for (s = 0; s < N_SPOTS; s++) {
    bool any = false;
    for (i = 0; i < N_PLANTS; i++) any = any || (r->shown[i] && r->plants[i].spot == (int)s);
    if (!any) continue;
    {
      app_plant_row head = app_plant_row_new(spots[s].id, true, spots[s].name, "", false, "", "");
      at = put_row(c, at, &head);
    }
    for (i = 0; i < N_PLANTS; i++) {
      const Plant *p = &r->plants[i];
      char last[32], detail[96];
      const char *badge = "", *tone = "accent";
      app_plant_row row;
      if (!r->shown[i] || p->spot != (int)s) continue;
      days(p->watered ? 0 : p->since, last);
      snprintf(detail, sizeof detail, "Every %d days · watered %s", p->every, last);
      if (!p->watered && due(p)) {
        if (overdue_by(p) >= 2) badge = "Dry", tone = "danger";
        else badge = "Due";
      }
      row = app_plant_row_new(p->id, false, p->name, detail, p->watered, badge, tone);
      at = put_row(c, at, &row);
    }
  }
  while (app_rows_len(c) > at) (void)app_rows_remove(c, app_rows_len(c) - 1);

  app_set_filter(c, r->filter == SHOW_DUE ? "due" : r->filter == SHOW_DONE ? "done" : "all");
  if (left == 0) snprintf(line, sizeof line, "Round done: all %d plants watered", due_n);
  else snprintf(line, sizeof line, "%d of %d plants watered", due_done, due_n);
  app_set_progress_text(c, line);
  app_set_progress(c, due_n ? (int64_t)due_done * 100 / due_n : 100);
  snprintf(line, sizeof line, "To water %d", left);
  app_set_left_text(c, line);
  snprintf(line, sizeof line, "Watered %d", done);
  app_set_done_text(c, line);
  snprintf(line, sizeof line, "All %d", (int)N_PLANTS);
  app_set_all_text(c, line);
  app_set_empty_text(c, at > 0                  ? ""
                        : r->filter == SHOW_DUE ? "Nothing left to water today."
                                                : "Nothing watered yet today.");
}

/* ---- handlers --------------------------------------------------------------------- */

static Round *the_round; /* the page's user pointer; the generated C has no getter */

void app_on_show(app *c, void *user, const char *which) {
  Round *r = user;
  choose(r, strcmp(which, "done") == 0 ? SHOW_DONE : strcmp(which, "all") == 0 ? SHOW_ALL : SHOW_DUE);
  project(c, r);
}

/* The checkbox's two-way binding has already written the row's `watered`. */
void app_on_watered(app *c, void *user, const char *id) {
  Round *r = user;
  size_t i, k;
  for (k = 0; k < app_rows_len(c); k++)
    if (strcmp(app_rows_get(c, k)->id, id) == 0) break;
  for (i = 0; i < N_PLANTS; i++)
    if (strcmp(r->plants[i].id, id) == 0) {
      r->plants[i].watered = k < app_rows_len(c) ? app_rows_get(c, k)->watered : !r->plants[i].watered;
      break;
    }
  project(c, r);
}

/* ---- the host's hooks ------------------------------------------------------------- */

app *demo_create(jinn_ids *ids) {
  Round *r = malloc(sizeof *r);
  app *page;
  if (!r) return NULL;
  memcpy(r->plants, initial, sizeof initial);
  choose(r, SHOW_DUE);
  page = app_new(ids, NULL, r);
  if (!page) {
    free(r);
    return NULL;
  }
  the_round = r;
  project(page, r);
  return page;
}

JinnStatus demo_flush(app *page, JinnDocument *doc, uint64_t *rev) { return app_flush(page, doc, rev); }

void demo_destroy(app *page) {
  app_free(page);
  free(the_round);
  the_round = NULL;
}
