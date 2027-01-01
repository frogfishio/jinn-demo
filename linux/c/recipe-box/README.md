<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Recipe box in C, on Linux

![Recipe box: the servings change every amount, two recipes make one shopping list, a search, dark mode, and the same app at the width of a phone](../../../docs/images/recipe-box.gif)

A recipe box you could really use. Change the number of people and every amount
follows. Put two recipes on the shopping list and what they share is added up. Find a
dish by what is in it, keep favourites, write your own recipes. Everything is saved, and
the app follows the system between light and dark.

The same app on [macOS](../../../macos/c/recipe-box/) · [Windows](../../../windows/c/recipe-box/) · [Android](../../../android/cpp/recipe-box/) · [iPhone](../../../ios/cpp/recipe-box/): the screen, the buttons and the recipes are
the same files on all five.

## Run it

You need an x86-64 machine with glibc 2.35 or later, a C compiler (`cc`) and a desktop session. On an
X11 desktop the window also needs the `libxkbcommon-x11` library (`libxkbcommon-x11-0` on Ubuntu).

Once, in this folder, install the SDK and
[accept the SDK's licence](../../../README.md#before-your-first-build):

```sh
gritpack sync --frozen
```

Then build the app and open its window:

```sh
bosun sync build run
```

After that, `build/recipe-box` opens it again, from this folder. The recipes are kept in
`build/recipes.txt`; name another file to keep them elsewhere. Make the window narrow
to see the phone layout.

## Read it

**The whole screen is [app.xhtml](app.xhtml),** for a wide window and a phone. The
servings and the amounts look like this:

```xml
<kit-stepper label="Serves" value="{{ '' + serves }}" j:on-step="change_serves"/>

@for (i of ingredients) key (i.id) {
  <li><strong>{{ i.amount }}</strong><span>{{ i.name }}</span></li>
}
```

**What a button does is in [box.c](box.c).** This is all of **+** and **−**:

```c
void app_on_change_serves(app *page, void *book, int64_t direction) {
  app_set_serves(page, app_serves(page) + direction);
  show_ingredients(page, book_find(book, (int)app_chosen(page)));
}
```

It sets the number and fills the list. Nothing redraws anything: `jinnc`, Jinn's
compiler, turned the page into C that changes only what now looks different.

**The narrow layout is one `@media` rule in [app.css](app.css).** Below 720 px the page
shows the list or the recipe, not both.

**[recipes.c](recipes.c) knows nothing about screens.** It holds the recipes, works out
the amounts and keeps everything in a text file you can read.

## Change something

In `app.xhtml`, add a line under the ingredients' heading:

```xml
<p class="muted">For {{ serves }} people</p>
```

Then run `bosun build run` and press **+**. The new line follows too.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml`, `app.css` | The screen, and its layout for wide and narrow windows. |
| `components/dish-art/` | A component of its own: the drawings of the dishes, as SVG in markup. |
| `box.c`, `box.h` | What each button does. |
| `recipes.c`, `recipes.h` | The recipes, the shopping list and their file, in plain C. |
| `main.c` | The window and its loop. |
| `check.c` | A session on a screen in memory: cook, shop, write a recipe, then the same at phone width. Run it with `bosun check`. |
| `gritpack.toml`, `gritpack.lock` | The exact SDK it uses. |
| `bosun.capt` | The build, as a list of ordinary commands. |

The recipes and the drawings were made for this example.
