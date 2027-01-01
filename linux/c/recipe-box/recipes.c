/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
#include "recipes.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The file, and the recipes the app comes with, look like this. */
static const char starter[] =
    "= Tomato soup\nserves 4\nminutes 35\nart soup\nfavourite\n"
    "- 1 kg ripe tomatoes\n- 2 onion\n- 3 garlic clove\n- 500 ml vegetable stock\n- 3 tbsp olive oil\n- basil\n"
    "> Halve the tomatoes and peel the onions and garlic.\n"
    "> Roast them with the oil for 25 minutes at 200 °C, until the edges darken.\n"
    "> Blend with the hot stock, season, and finish with basil.\n"
    "= Buttermilk pancakes\nserves 4\nminutes 20\nart pancakes\nfavourite\n"
    "- 250 g flour\n- 2 egg\n- 400 ml buttermilk\n- 2 tsp baking powder\n- 40 g butter\n- maple syrup\n"
    "> Whisk the flour and baking powder with the eggs and buttermilk. A few lumps are fine.\n"
    "> Melt a little butter in a pan and add batter by the ladle.\n"
    "> Turn each pancake when bubbles open on top, and serve with syrup.\n"
    "= Chickpea curry\nserves 4\nminutes 30\nart curry\n"
    "- 2 onion\n- 4 garlic clove\n- 2 tbsp curry powder\n- 500 g ripe tomatoes\n- 800 g chickpeas\n- 400 ml coconut milk\n- 300 g rice\n"
    "> Fry the sliced onions until golden, then add the garlic and curry powder.\n"
    "> Add the chopped tomatoes, chickpeas and coconut milk and simmer for 15 minutes.\n"
    "> Cook the rice meanwhile, and serve together.\n"
    "= Summer salad\nserves 2\nminutes 10\nart salad\n"
    "- 1 lettuce\n- 200 g ripe tomatoes\n- 1 avocado\n- 100 g sweetcorn\n- 2 tbsp olive oil\n- 1 lemon\n"
    "> Tear the lettuce and slice the tomatoes and avocado.\n"
    "> Toss with the sweetcorn, the oil and the juice of the lemon just before you eat.\n"
    "= Spaghetti with cherry tomatoes\nserves 2\nminutes 15\nart pasta\n"
    "- 200 g spaghetti\n- 250 g cherry tomatoes\n- 2 garlic clove\n- 3 tbsp olive oil\n- 40 g parmesan\n- basil\n"
    "> Cook the spaghetti in salted water.\n"
    "> Meanwhile soften the garlic in the oil, add the tomatoes and let them burst.\n"
    "> Toss everything with a splash of the cooking water, the cheese and basil.\n";

/* Copies `length` bytes, or what fits without cutting a letter in half. */
static void copy(char *out, size_t size, const char *from, size_t length) {
  if (length >= size) {
    length = size - 1;
    while (length > 0 && ((unsigned char)from[length] & 0xC0) == 0x80) length--;
  }
  memcpy(out, from, length);
  out[length] = '\0';
}

/* Takes the next line that is not empty from `*text`, without the spaces
 * around it. */
static bool next_line(const char **text, char *line, size_t size) {
  while (**text) {
    const char *from = *text + strspn(*text, " \t\r\n");
    const char *end = from + strcspn(from, "\r\n");
    *text = end;
    while (end > from && (end[-1] == ' ' || end[-1] == '\t')) end--;
    copy(line, size, from, (size_t)(end - from));
    if (line[0]) return true;
  }
  return false;
}

static bool is_digit(char c) { return c >= '0' && c <= '9'; }
static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

static bool same(const char *a, const char *b) {
  while (*a && lower(*a) == lower(*b)) a++, b++;
  return lower(*a) == lower(*b);
}

/* ---- ingredients ---- */

/* "200 g flour", "2 onion" or "basil". */
static Ingredient read_ingredient(const char *line) {
  static const char *const units[] = {"g", "kg", "ml", "l", "tsp", "tbsp"};
  Ingredient out = {0, "", ""};
  size_t i;
  if (is_digit(line[0])) {
    char *end;
    out.amount = strtod(line, &end);
    if (out.amount > 100000) out.amount = 100000;
    line = end + strspn(end, " ");
    for (i = 0; i < sizeof units / sizeof *units; i++) {
      size_t length = strlen(units[i]);
      if (strncmp(line, units[i], length) == 0 && line[length] == ' ') {
        copy(out.unit, sizeof out.unit, units[i], length);
        line += length + strspn(line + length, " ");
        break;
      }
    }
  }
  /* Grams and millilitres inside; amount_text goes back to kg and l. */
  if (strcmp(out.unit, "kg") == 0) out.amount *= 1000, strcpy(out.unit, "g");
  if (strcmp(out.unit, "l") == 0) out.amount *= 1000, strcpy(out.unit, "ml");
  copy(out.name, sizeof out.name, line, strlen(line));
  return out;
}

Ingredient ingredient_for(const Recipe *recipe, size_t i, int serves) {
  Ingredient out = recipe->ingredients[i];
  out.amount = out.amount * serves / recipe->serves;
  return out;
}

void amount_text(const Ingredient *what, char *out, size_t size) {
  static const char *const quarters[] = {"", "¼", "½", "¾"};
  double a = what->amount;
  bool grams = strcmp(what->unit, "g") == 0, millilitres = strcmp(what->unit, "ml") == 0;
  out[0] = '\0';
  if (a <= 0) return;
  if (grams || millilitres) {
    a = a < 20 ? ceil(a) : floor(a / 5 + 0.5) * 5; /* as a kitchen scale is read */
    if (a >= 1000) snprintf(out, size, "%g %s", a / 1000, grams ? "kg" : "l");
    else snprintf(out, size, "%g %s", a, what->unit);
  } else {
    int n = (int)(a * 4 + 0.5);
    if (n == 0) n = 1;
    if (n >= 4) snprintf(out, size, "%d%s %s", n / 4, quarters[n % 4], what->unit);
    else snprintf(out, size, "%s %s", quarters[n], what->unit);
    if (what->unit[0] == '\0') out[strlen(out) - 1] = '\0'; /* the space */
  }
}

/* ---- recipes ---- */

Recipe *book_find(Book *book, int id) {
  size_t i;
  for (i = 0; i < book->n_recipes; i++)
    if (book->recipes[i].id == id) return &book->recipes[i];
  return NULL;
}

Recipe *book_add(Book *book, const char *title) {
  Recipe *r;
  if (book->n_recipes == MAX_RECIPES) return NULL;
  r = &book->recipes[book->n_recipes++];
  memset(r, 0, sizeof *r);
  r->id = ++book->last_id;
  r->serves = 1;
  copy(r->title, sizeof r->title, title, strlen(title));
  strcpy(r->art, "pot");
  return r;
}

void book_remove(Book *book, int id) {
  Recipe *r = book_find(book, id);
  if (r == NULL) return;
  memmove(r, r + 1, (size_t)(&book->recipes[book->n_recipes] - (r + 1)) * sizeof *r);
  book->n_recipes--;
}

bool recipe_add_ingredients(Recipe *recipe, const char *lines) {
  char line[200];
  while (next_line(&lines, line, sizeof line)) {
    if (recipe->n_ingredients == MAX_INGREDIENTS) return false;
    recipe->ingredients[recipe->n_ingredients++] = read_ingredient(line);
  }
  return true;
}

bool recipe_add_steps(Recipe *recipe, const char *lines) {
  char line[sizeof recipe->steps[0]];
  while (next_line(&lines, line, sizeof line)) {
    if (recipe->n_steps == MAX_STEPS) return false;
    strcpy(recipe->steps[recipe->n_steps++], line);
  }
  return true;
}

static bool contains(const char *text, const char *query) {
  for (; *text; text++) {
    size_t n = 0;
    while (query[n] && lower(text[n]) == lower(query[n])) n++;
    if (query[n] == '\0') return true;
  }
  return query[0] == '\0';
}

bool recipe_matches(const Recipe *recipe, const char *query) {
  size_t i;
  bool found = contains(recipe->title, query);
  for (i = 0; !found && i < recipe->n_ingredients; i++) found = contains(recipe->ingredients[i].name, query);
  return found;
}

/* ---- the shopping list ---- */

static Item *add_item(Book *book, const Ingredient *what, bool done) {
  Item *item;
  if (book->n_items == MAX_ITEMS) return NULL;
  item = &book->items[book->n_items++];
  item->id = ++book->last_id;
  item->what = *what;
  item->done = done;
  return item;
}

bool book_buy(Book *book, const Ingredient *what) {
  size_t i;
  for (i = 0; i < book->n_items; i++) {
    Item *item = &book->items[i];
    if (!item->done && same(item->what.name, what->name) && strcmp(item->what.unit, what->unit) == 0) {
      item->what.amount += what->amount;
      return true;
    }
  }
  return add_item(book, what, false) != NULL;
}

void book_remove_done(Book *book) {
  size_t i, kept = 0;
  for (i = 0; i < book->n_items; i++)
    if (!book->items[i].done) book->items[kept++] = book->items[i];
  book->n_items = kept;
}

/* ---- the file ---- */

static void read_text(Book *book, const char *text) {
  char line[600];
  Recipe *r = NULL;
  while (next_line(&text, line, sizeof line)) {
    const char *rest = line + 1 + strspn(line + 1, " ");
    if (line[0] == '=') r = book_add(book, rest);
    else if (line[0] == '+' || line[0] == 'x') {
      Ingredient what = read_ingredient(rest);
      add_item(book, &what, line[0] == 'x');
    } else if (r == NULL) continue;
    else if (line[0] == '-') recipe_add_ingredients(r, rest);
    else if (line[0] == '>') recipe_add_steps(r, rest);
    else if (strncmp(line, "serves ", 7) == 0) r->serves = atoi(line + 7) > 0 ? atoi(line + 7) : 1;
    else if (strncmp(line, "minutes ", 8) == 0) r->minutes = atoi(line + 8);
    else if (strncmp(line, "art ", 4) == 0) copy(r->art, sizeof r->art, line + 4, strlen(line + 4));
    else if (strcmp(line, "favourite") == 0) r->favourite = true;
  }
}

void book_read(Book *book, const char *file) {
  FILE *f = fopen(file, "rb");
  char *text = NULL;
  long size;
  memset(book, 0, sizeof *book);
  book->file = file;
  if (f != NULL && fseek(f, 0, SEEK_END) == 0 && (size = ftell(f)) >= 0 && (text = malloc((size_t)size + 1))) {
    rewind(f);
    text[fread(text, 1, (size_t)size, f)] = '\0';
  }
  if (f != NULL) fclose(f);
  read_text(book, text ? text : starter);
  free(text);
}

static void write_ingredient(FILE *f, char mark, const Ingredient *what) {
  fprintf(f, "%c ", mark);
  if (what->amount > 0) fprintf(f, "%.8g ", what->amount);
  if (what->unit[0]) fprintf(f, "%s ", what->unit);
  fprintf(f, "%s\n", what->name);
}

bool book_write(const Book *book) {
  FILE *f = fopen(book->file, "wb");
  size_t i, k;
  bool good;
  if (f == NULL) return false;
  for (i = 0; i < book->n_recipes; i++) {
    const Recipe *r = &book->recipes[i];
    fprintf(f, "= %s\nserves %d\nminutes %d\nart %s\n%s", r->title, r->serves, r->minutes, r->art,
            r->favourite ? "favourite\n" : "");
    for (k = 0; k < r->n_ingredients; k++) write_ingredient(f, '-', &r->ingredients[k]);
    for (k = 0; k < r->n_steps; k++) fprintf(f, "> %s\n", r->steps[k]);
  }
  for (i = 0; i < book->n_items; i++) write_ingredient(f, book->items[i].done ? 'x' : '+', &book->items[i].what);
  good = !ferror(f);
  return fclose(f) == 0 && good;
}
