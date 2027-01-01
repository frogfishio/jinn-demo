/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * The check: cooks, shops and writes a recipe on a screen that exists only in
 * memory, first as wide as a desktop window and then as narrow as a phone. It
 * needs no window, so it runs on a build server too.
 *
 * Usage: check <fonts-dir> <recipes-file>; the file is overwritten.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "box.h"
#include "jinn_kit.h"

static JinnRenderer *renderer;
static JinnDocument *document;
static app *page;
static uint32_t width = 1000, height = 700;
static int failures;

static void ok(JinnStatus status, const char *what) {
  if (status == JINN_STATUS_OK) return;
  fprintf(stderr, "check: %s failed\n", what);
  exit(1);
}

static void expect(bool good, const char *what) {
  printf("%s %s\n", good ? "ok  " : "FAIL", what);
  if (!good) failures++;
}

/* Handles what happened and draws, until nothing changes any more. */
static void settle(void) {
  const uint8_t *event;
  size_t length;
  JinnFrame frame;
  int i;
  for (i = 0; i < 4; i++) {
    while (jinn_renderer_poll_event_json(renderer, &event, &length) == JINN_STATUS_OK)
      app_dispatch(page, event, length);
    ok(app_flush(page, document, NULL), "flush");
    ok(jinn_renderer_render(renderer, document, width, height, &frame), "render");
  }
}

static bool box_of(const char *id, JinnRect *box) {
  uint64_t node;
  return jinn_document_find_by_attribute(document, (const uint8_t *)"id", 2, (const uint8_t *)id, strlen(id),
                                         &node) == JINN_STATUS_OK &&
         jinn_renderer_node_rect(renderer, node, box) == JINN_STATUS_OK && box->w > 0;
}

static void click(const char *id) {
  JinnRect box;
  if (!box_of(id, &box)) {
    expect(false, id);
    return;
  }
  ok(jinn_renderer_feed_pointer(renderer, box.x + box.w / 2, box.y + box.h / 2, 0, JINN_POINTER_PHASE_DOWN), id);
  ok(jinn_renderer_feed_pointer(renderer, box.x + box.w / 2, box.y + box.h / 2, 0, JINN_POINTER_PHASE_UP), id);
  settle();
}

static void type(const char *id, const char *text) {
  click(id);
  ok(jinn_renderer_feed_text(renderer, (const uint8_t *)text, strlen(text)), "type");
  settle();
}

static bool amount(size_t i, const char *text) { return strcmp(app_ingredients_get(page, i)->amount, text) == 0; }

int main(int argc, char **argv) {
  static Book book, again;
  jinn_ids ids;
  JinnRect box;
  if (argc != 3) return 2;
  remove(argv[2]);
  renderer = jinn_renderer_new();
  document = jinn_document_new();
  ok(jinn_kit_load_fonts(renderer, argv[1]), "fonts");
  ok(jinn_kit_install(renderer), "icons");
  ok(jinn_ids_after(&ids, document), "ids");
  book_read(&book, argv[2]);
  page = app_new(&ids, NULL, &book);
  box_start(page, &book);
  app_mount(page, 0, 0);
  ok(app_flush(page, document, NULL), "flush");
  ok(jinn_kit_install_style(document, app_root(page), jinn_ids_next(&ids), jinn_ids_next(&ids)), "style");
  ok(jinn_kit_apply_theme(document, app_root(page), "fluent", "light", NULL), "theme");
  settle();

  expect(app_cards_len(page) == 5 && strcmp(app_title(page), "Tomato soup") == 0, "opens the first of five recipes");
  click("serves-increase");
  click("serves-increase");
  expect(amount(0, "1.5 kg") && amount(1, "3") && amount(2, "4½") && amount(5, ""), "six people need more");
  click("buy");
  expect(app_to_buy(page) == 6, "six ingredients go on the shopping list");

  type("query", "coconut");
  expect(app_cards_len(page) == 1, "search looks at the ingredients");
  click("card-3");
  click("buy");
  expect(app_to_buy(page) == 10, "what both recipes need is there once");
  click("shopping");
  expect(strcmp(app_shopping_get(page, 0)->text, "ripe tomatoes · 2 kg") == 0, "with the amounts added up");
  click("item-6");
  expect(app_shopping_get(page, 0)->done && app_to_buy(page) == 9, "an item is ticked");
  click("clear");
  expect(app_shopping_len(page) == 9, "and removed");

  click("new");
  click("save");
  expect(app_title_error(page)[0] != '\0', "a recipe needs a title");
  type("new-title", "Toast");
  type("new-ingredients", "2 slice of bread\nbutter");
  type("new-steps", "Toast the bread.\nButter it.");
  click("save");
  expect(strcmp(app_title(page), "Toast") == 0 && app_steps_len(page) == 2, "a recipe is written");

  width = 390, height = 844; /* a phone */
  app_set_open(page, false);
  settle();
  expect(box_of("cards", &box) && !box_of("title", &box), "a narrow screen shows the list alone");
  click("card-2");
  expect(!box_of("cards", &box) && box_of("title", &box) && box.x + box.w <= 390, "then the recipe alone");
  click("back");
  expect(box_of("cards", &box), "and goes back");

  book_read(&again, argv[2]);
  expect(again.n_recipes == 6 && again.n_items == 9 && strcmp(again.recipes[5].title, "Toast") == 0 &&
         again.recipes[0].favourite && again.recipes[0].ingredients[0].amount == 1000, "the file keeps it all");

  app_free(page);
  jinn_document_free(document);
  jinn_renderer_free(renderer);
  printf("%s\n", failures ? "FAILED" : "all checks passed");
  return failures != 0;
}
