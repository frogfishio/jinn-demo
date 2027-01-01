/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/* The recipes and the shopping list, and the text file they are kept in.
 * Plain C: nothing here knows about a screen. */
#ifndef RECIPES_H
#define RECIPES_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" { /* the phone hosts are C++ */
#endif

enum { MAX_RECIPES = 100, MAX_INGREDIENTS = 24, MAX_STEPS = 16, MAX_ITEMS = 200 };

typedef struct {
  double amount; /* 0: as much as you like */
  char unit[8];  /* "g", "tbsp", or "" for things you count */
  char name[80];
} Ingredient;

typedef struct {
  int id; /* never 0, never used twice */
  char title[120], art[12];
  int serves, minutes;
  bool favourite;
  size_t n_ingredients, n_steps;
  Ingredient ingredients[MAX_INGREDIENTS];
  char steps[MAX_STEPS][400];
} Recipe;

typedef struct {
  int id;
  Ingredient what;
  bool done;
} Item;

typedef struct {
  const char *file;
  int last_id;
  size_t n_recipes, n_items;
  Recipe recipes[MAX_RECIPES];
  Item items[MAX_ITEMS];
} Book;

/* Reads the file, or the recipes the app comes with if there is none yet. */
void book_read(Book *book, const char *file);
bool book_write(const Book *book);

Recipe *book_find(Book *book, int id);
Recipe *book_add(Book *book, const char *title); /* NULL when the book is full */
void book_remove(Book *book, int id);

/* Puts one ingredient on the shopping list, together with the same one that is
 * already there. False when the list is full. */
bool book_buy(Book *book, const Ingredient *what);
void book_remove_done(Book *book);

/* Adds one line for each ingredient ("200 g flour") or step. False when there
 * are too many. */
bool recipe_add_ingredients(Recipe *recipe, const char *lines);
bool recipe_add_steps(Recipe *recipe, const char *lines);
bool recipe_matches(const Recipe *recipe, const char *query);

/* The ingredient for another number of people, and its amount in words. */
Ingredient ingredient_for(const Recipe *recipe, size_t i, int serves);
void amount_text(const Ingredient *what, char *out, size_t size);

#ifdef __cplusplus
}
#endif

#endif
