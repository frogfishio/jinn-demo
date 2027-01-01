/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * Recipe box on a desktop: this file opens the window and runs the loop.
 *
 *   app.xhtml, app.css   the screen
 *   box.c                what the buttons do
 *   recipes.c            the recipes, the shopping list and their file
 *
 * Usage: recipe-box [recipes-file]
 */
#include <stdio.h>
#include <stdlib.h>

#include "box.h"
#include "jinn_kit.h"
#include "jinn_window.h"

#define FONTS "packages/jinn-sdk/x86_64-unknown-linux-gnu/sdk/share/jinn/fonts"

static void check(bool ok, const char *what) {
  if (ok) return;
  fprintf(stderr, "recipe-box: %s failed\n", what);
  exit(1);
}

static void follow_system(JinnWindow *window, JinnDocument *document, app *page) {
  const char *scheme = jinn_window_is_dark(window) ? "dark" : "light";
  jinn_kit_apply_theme(document, app_root(page), "auto", scheme, NULL);
}

int main(int argc, char **argv) {
  static Book book;
  JinnRenderer *renderer = jinn_renderer_new();
  JinnDocument *document = jinn_document_new();
  check(jinn_kit_load_fonts(renderer, FONTS) == JINN_STATUS_OK, "loading the fonts");
  check(jinn_kit_install(renderer) == JINN_STATUS_OK, "adding the icons");

  jinn_ids ids;
  check(jinn_ids_after(&ids, document) == JINN_STATUS_OK, "starting the page");
  book_read(&book, argc > 1 ? argv[1] : "build/recipes.txt");
  app *page = app_new(&ids, NULL, &book); /* the handlers receive the book */
  check(page != NULL, "making the page");
  box_start(page, &book);
  app_mount(page, 0, 0);
  check(app_flush(page, document, NULL) == JINN_STATUS_OK, "showing the page");
  check(jinn_kit_install_style(document, app_root(page), jinn_ids_next(&ids),
                               jinn_ids_next(&ids)) == JINN_STATUS_OK, "adding the style");

  JinnWindow *window = jinn_window_open((const uint8_t *)"Recipe box", 10, 1000, 700, 0);
  check(window != NULL, "opening the window");
  check(jinn_window_attach(window, renderer, document) == JINN_WINDOW_OK, "filling the window");
  follow_system(window, document, page);

  /* The loop is yours: draw, wait, and pass on what happened. */
  uint32_t happened = 0;
  while (!(happened & JINN_WINDOW_CLOSE)) {
    const uint8_t *event;
    size_t length;
    check(app_flush(page, document, NULL) == JINN_STATUS_OK, "updating the page");
    check(jinn_window_present(window, NULL) == JINN_WINDOW_OK, "drawing");
    check(jinn_window_poll(window, -1, &happened) == JINN_WINDOW_OK, "waiting");
    while (jinn_renderer_poll_event_json(renderer, &event, &length) == JINN_STATUS_OK)
      app_dispatch(page, event, length); /* runs the handlers in box.c */
    if (happened & JINN_WINDOW_APPEARANCE) follow_system(window, document, page);
  }

  jinn_window_free(window);
  app_free(page);
  jinn_document_free(document);
  jinn_renderer_free(renderer);
  return 0;
}
