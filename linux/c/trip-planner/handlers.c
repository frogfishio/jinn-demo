/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/* The handlers of app.xhtml and the projection of the trip into the page. */
#include "handlers.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void oom(void) {
  fprintf(stderr, "trip-planner: out of memory\n");
  exit(1);
}

void trip_init(Trip *t) {
  static const Activity sample[TRIP_ACTIVITIES] = {
      {"boat", "Morning boat trip", "Two hours around the islands, leaving the jetty at nine.", "2 hours", 1, 0},
      {"hike", "Ridge hike", "An eight kilometre loop with a lunch stop at the viewpoint.", "4 hours", 1, 0},
      {"kayak", "Kayak lessons", "Beginners welcome; the club lends wetsuits.", "90 minutes", 1, 0},
      {"pottery", "Pottery workshop", "Make a mug in the village studio, glazed and posted to you.", "2 hours", 0, 0},
      {"museum", "Lake museum", "Boats, maps and a caf\xc3\xa9 with a view of the water.", "1\xe2\x80\x93" "2 hours", 0, 0},
      {"cooking", "Group dinner", "Cook together in the cabin kitchen on Saturday night.", "Evening", 0, 0},
  };
  memcpy(t->activities, sample, sizeof sample);
  strcpy(t->filter, "all");
  t->weather_shown = 1;
  t->open_panel = 1;
}

static int shown(const Trip *t, const Activity *a) {
  if (strcmp(t->filter, "outdoors") == 0) return a->outdoors;
  if (strcmp(t->filter, "indoors") == 0) return !a->outdoors;
  return 1;
}

size_t trip_visible(const Trip *t) {
  size_t i, n = 0;
  for (i = 0; i < TRIP_ACTIVITIES; i++) n += shown(t, &t->activities[i]) ? 1 : 0;
  return n;
}

size_t trip_booked(const Trip *t) {
  size_t i, n = 0;
  for (i = 0; i < TRIP_ACTIVITIES; i++) n += t->activities[i].booked ? 1 : 0;
  return n;
}

void trip_project(app *c, const Trip *t) {
  static const char *const names[] = {"", "Clothes", "Food and kitchen", "Shared gear"};
  char note[64];
  size_t i;
  /* Keyed rows: the same ids keep their document nodes across this rebuild. */
  app_activities_clear(c);
  for (i = 0; i < TRIP_ACTIVITIES; i++) {
    const Activity *a = &t->activities[i];
    app_activity row;
    if (!shown(t, a)) continue;
    row = app_activity_new(a->id, a->title, a->detail, a->length, a->booked != 0);
    if (!app_activities_push(c, &row)) oom();
  }
  if (!app_set_filter(c, t->filter)) oom();
  app_set_booked_count(c, (int64_t)trip_booked(t));
  app_set_shown_count(c, (int64_t)trip_visible(t));
  app_set_weather_shown(c, t->weather_shown != 0);
  app_set_open_panel(c, t->open_panel);
  if (t->open_panel == 0)
    snprintf(note, sizeof note, "Open a section to see what to bring.");
  else
    snprintf(note, sizeof note, "Showing: %s", names[t->open_panel]);
  if (!app_set_packed(c, note)) oom();
}

/* ---- handlers: one per intent, each ends by projecting ----------------------------- */

void app_on_dismiss_weather(app *c, void *user) {
  Trip *t = (Trip *)user;
  t->weather_shown = 0;
  trip_project(c, t);
}

void app_on_choose_filter(app *c, void *user, const char *filter) {
  Trip *t = (Trip *)user;
  if (strcmp(filter, "all") == 0 || strcmp(filter, "outdoors") == 0 || strcmp(filter, "indoors") == 0)
    snprintf(t->filter, sizeof t->filter, "%s", filter);
  trip_project(c, t);
}

void app_on_toggle_booking(app *c, void *user, const char *id) {
  Trip *t = (Trip *)user;
  size_t i;
  for (i = 0; i < TRIP_ACTIVITIES; i++)
    if (strcmp(t->activities[i].id, id) == 0) t->activities[i].booked = !t->activities[i].booked;
  trip_project(c, t);
}

/* Opening one section closes the others; pressing the open one closes it. */
void app_on_toggle_panel(app *c, void *user, int64_t panel_key) {
  Trip *t = (Trip *)user;
  if (panel_key >= 1 && panel_key <= 3) t->open_panel = t->open_panel == (int)panel_key ? 0 : (int)panel_key;
  trip_project(c, t);
}
