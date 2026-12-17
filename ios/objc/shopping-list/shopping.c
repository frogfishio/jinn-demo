/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/* The handlers of app.xhtml. */
#include "shopping.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void oom(void) {
  fprintf(stderr, "shopping-list: out of memory\n");
  abort();
}

/* Count what is left and what is in the basket. */
static void recount(app *c) {
  size_t i, n = app_items_len(c);
  int64_t done = 0;
  for (i = 0; i < n; i++) done += app_items_get(c, i)->done ? 1 : 0;
  app_set_done_count(c, done);
  app_set_left_count(c, (int64_t)n - done);
}

static void push(Shopping *s, app *c, const char *name, const char *note) {
  app_item it = app_item_new(s->next_iid++, name, note);
  if (!app_items_push(c, &it)) oom();
}

void shopping_init(Shopping *s, app *c) {
  static const char *const start[][2] = {
      {"Milk", "2 litres"},         {"Bread", "2 loaves"},      {"Eggs", "a dozen"},
      {"Butter", ""},               {"Coffee", "ground"},       {"Tea", ""},
      {"Oat milk", "for Sam"},      {"Cheese", "cheddar"},      {"Tomatoes", "1 kg"},
      {"Cucumbers", "3"},           {"Apples", "a bag"},        {"Bananas", ""},
      {"Pasta", "2 packs"},         {"Pesto", "2 jars"},        {"Rice", ""},
      {"Potatoes", "2 kg"},         {"Onions", ""},             {"Sausages", "for the barbecue"},
      {"Veggie burgers", "8"},      {"Buns", "16"},             {"Ketchup", ""},
      {"Charcoal", "one bag"},      {"Matches", ""},            {"Sun cream", "factor 30"},
      {"Insect repellent", ""},     {"Bin bags", ""},
  };
  size_t i;
  s->next_iid = 1;
  for (i = 0; i < sizeof start / sizeof start[0]; i++) push(s, c, start[i][0], start[i][1]);
  recount(c);
}

/* The draft becomes a new item at the top of the list; the field empties. */
static void add_draft(Shopping *s, app *c) {
  const char *draft = app_draft(c);
  app_item it;
  size_t n = strlen(draft);
  while (n > 0 && draft[n - 1] == ' ') n--;
  while (n > 0 && *draft == ' ') draft++, n--;
  if (n == 0) return;
  {
    char name[128];
    snprintf(name, sizeof name, "%.*s", (int)n, draft);
    it = app_item_new(s->next_iid++, name, "");
    if (!app_items_insert(c, 0, &it)) oom();
  }
  if (!app_set_draft(c, "")) oom();
  recount(c);
}

/* Return on the keyboard: the form around the field is submitted. */
void app_on_submitted(app *c, void *user, const jinn_submit *ev) {
  (void)ev;
  add_draft((Shopping *)user, c);
}

void app_on_add(app *c, void *user) {
  add_draft((Shopping *)user, c);
}

/* A checkbox changed: its binding has already written the item's `done`. */
void app_on_toggled(app *c, void *user, int64_t iid) {
  (void)user;
  (void)iid;
  recount(c);
}

void app_on_clear_done(app *c, void *user) {
  size_t i = app_items_len(c);
  (void)user;
  while (i-- > 0)
    if (app_items_get(c, i)->done && !app_items_remove(c, i)) oom();
  recount(c);
}
