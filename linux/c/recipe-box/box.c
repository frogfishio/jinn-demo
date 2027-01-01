/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * The application: what each button does. Every function here changes the
 * page's state with app_set_...; jinnc's generated code works out what that
 * changes on the screen. This file is the same on every system.
 */
#include "box.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The setters copy their text, and fail only when memory runs out. */
static void must(bool done) {
  if (!done) abort();
}

static void save(app *page, const Book *book) {
  if (!book_write(book)) must(app_set_status(page, "The recipes could not be saved."));
}

/* ---- showing the book ---- */

static void show_cards(app *page, const Book *book) {
  size_t i;
  app_cards_clear(page);
  for (i = 0; i < book->n_recipes; i++) {
    const Recipe *r = &book->recipes[i];
    char note[60];
    app_card card;
    if (!recipe_matches(r, app_query(page)) || (app_favourites(page) && !r->favourite)) continue;
    if (r->minutes > 0) snprintf(note, sizeof note, "%d minutes", r->minutes);
    else snprintf(note, sizeof note, "Serves %d", r->serves);
    card = app_card_new(r->id, r->title, note, r->art);
    must(app_cards_push(page, &card));
  }
}

/* The amounts for as many people as the page says. */
static void show_ingredients(app *page, const Recipe *r) {
  size_t i;
  app_ingredients_clear(page);
  for (i = 0; i < r->n_ingredients; i++) {
    Ingredient scaled = ingredient_for(r, i, (int)app_serves(page));
    char amount[40];
    app_ingredient row;
    amount_text(&scaled, amount, sizeof amount);
    row = app_ingredient_new((int64_t)i + 1, amount, scaled.name);
    must(app_ingredients_push(page, &row));
  }
}

static void show_recipe(app *page, const Recipe *r) {
  size_t i;
  app_set_chosen(page, r ? r->id : 0);
  must(app_set_view(page, "recipe") && app_set_status(page, ""));
  if (r == NULL) return;
  must(app_set_title(page, r->title) && app_set_art(page, r->art));
  app_set_minutes(page, r->minutes);
  app_set_serves(page, r->serves);
  app_set_favourite(page, r->favourite);
  show_ingredients(page, r);
  app_steps_clear(page);
  for (i = 0; i < r->n_steps; i++) {
    app_step row = app_step_new((int64_t)i + 1, r->steps[i]);
    must(app_steps_push(page, &row));
  }
}

static void show_items(app *page, const Book *book) {
  size_t i;
  int64_t to_buy = 0;
  app_shopping_clear(page);
  for (i = 0; i < book->n_items; i++) {
    const Item *item = &book->items[i];
    char amount[40], text[140];
    app_item row;
    amount_text(&item->what, amount, sizeof amount);
    snprintf(text, sizeof text, "%s%s%s", item->what.name, amount[0] ? " · " : "", amount);
    row = app_item_new(item->id, text, item->done);
    must(app_shopping_push(page, &row));
    if (!item->done) to_buy++;
  }
  app_set_to_buy(page, to_buy);
}

void box_start(app *page, Book *book) {
  show_cards(page, book);
  show_items(page, book);
  show_recipe(page, book->n_recipes ? &book->recipes[0] : NULL);
}

/* ---- the list of recipes ---- */

void app_on_find(app *page, void *book, const jinn_input *event) {
  (void)event; /* the field is bound to `query` */
  show_cards(page, book);
}

void app_on_show_all(app *page, void *book) {
  app_set_favourites(page, false);
  show_cards(page, book);
}

void app_on_show_favourites(app *page, void *book) {
  app_set_favourites(page, true);
  show_cards(page, book);
}

void app_on_choose(app *page, void *book, const jinn_activate *event, int64_t id) {
  (void)event;
  show_recipe(page, book_find(book, (int)id));
  app_set_open(page, true);
}

/* On a phone this returns to the list; `open` means nothing in a wide window. */
void app_on_back(app *page, void *book) {
  (void)book;
  must(app_set_view(page, "recipe"));
  app_set_open(page, false);
}

/* ---- one recipe ---- */

void app_on_change_serves(app *page, void *book, int64_t direction) {
  app_set_serves(page, app_serves(page) + direction);
  show_ingredients(page, book_find(book, (int)app_chosen(page)));
}

void app_on_toggle_favourite(app *page, void *book) {
  Recipe *r = book_find(book, (int)app_chosen(page));
  r->favourite = !r->favourite;
  app_set_favourite(page, r->favourite);
  show_cards(page, book);
  save(page, book);
}

void app_on_buy(app *page, void *book) {
  const Recipe *r = book_find(book, (int)app_chosen(page));
  bool room = true;
  size_t i;
  for (i = 0; i < r->n_ingredients; i++) {
    Ingredient scaled = ingredient_for(r, i, (int)app_serves(page));
    room = book_buy(book, &scaled) && room;
  }
  show_items(page, book);
  must(app_set_status(page, room ? "Added to the shopping list." : "The shopping list is full."));
  save(page, book);
}

void app_on_ask_delete(app *page, void *book) {
  (void)book;
  app_set_deleting(page, true);
}

void app_on_keep(app *page, void *book) {
  (void)book;
  app_set_deleting(page, false);
}

void app_on_delete_recipe(app *page, void *book) {
  Book *b = book;
  app_set_deleting(page, false);
  book_remove(b, (int)app_chosen(page));
  show_cards(page, b);
  show_recipe(page, b->n_recipes ? &b->recipes[0] : NULL);
  app_set_open(page, false);
  save(page, b);
}

/* ---- the shopping list ---- */

void app_on_show_shopping(app *page, void *book, const jinn_activate *event) {
  (void)book, (void)event;
  must(app_set_view(page, "shopping"));
  app_set_open(page, true);
}

void app_on_tick(app *page, void *book, int64_t id, bool done) {
  Book *b = book;
  size_t i;
  for (i = 0; i < b->n_items; i++)
    if (b->items[i].id == id) b->items[i].done = done;
  show_items(page, b);
  save(page, b);
}

void app_on_clear_done(app *page, void *book) {
  book_remove_done(book);
  show_items(page, book);
  save(page, book);
}

/* ---- a new recipe ---- */

void app_on_new_recipe(app *page, void *book) {
  (void)book;
  must(app_set_new_title(page, "") && app_set_new_serves(page, "4") && app_set_new_ingredients(page, "") &&
       app_set_new_steps(page, "") && app_set_title_error(page, "") && app_set_serves_error(page, "") &&
       app_set_amounts_error(page, "") && app_set_view(page, "new"));
  app_set_open(page, true);
}

void app_on_save_recipe(app *page, void *book) {
  const char *title = app_new_title(page) + strspn(app_new_title(page), " ");
  char *end;
  long serves = strtol(app_new_serves(page), &end, 10);
  bool number = *end == '\0' && serves >= 1 && serves <= 24;
  Recipe *r;
  must(app_set_title_error(page, title[0] ? "" : "Give the recipe a title.") &&
       app_set_serves_error(page, number ? "" : "1 to 24.") && app_set_amounts_error(page, ""));
  if (!title[0] || !number) return;
  r = book_add(book, title);
  if (r == NULL) {
    must(app_set_title_error(page, "The recipe box is full."));
    return;
  }
  r->serves = (int)serves;
  if (!recipe_add_ingredients(r, app_new_ingredients(page)) || !recipe_add_steps(r, app_new_steps(page)) ||
      r->n_ingredients == 0) {
    must(app_set_amounts_error(page, r->n_ingredients ? "Up to 24 ingredients and 16 steps fit."
                                                      : "Write at least one ingredient."));
    book_remove(book, r->id);
    return;
  }
  app_set_favourites(page, false);
  must(app_set_query(page, ""));
  show_cards(page, book);
  show_recipe(page, r);
  save(page, book);
}
