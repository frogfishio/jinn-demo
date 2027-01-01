<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Recipe box, for iPhone

![Recipe box: the servings change every amount, two recipes make one shopping list, a search, dark mode, and the same app at the width of a phone](../../../docs/images/recipe-box.gif)

A recipe box you could really use. Change the number of people and every amount
follows. Put two recipes on the shopping list and what they share is added up. Find a
dish by what is in it, keep favourites, write your own recipes. Everything is saved, and
the app follows the system between light and dark.

The same app on [macOS](../../../macos/c/recipe-box/) · [Linux](../../../linux/c/recipe-box/) · [Windows](../../../windows/c/recipe-box/) · [Android](../../../android/cpp/recipe-box/). The screen, the
buttons and the recipes are the same files on all five, in C. What a phone adds is in
C++ and Objective-C++: touch, the keyboard and the safe areas.

## Run it

You need a Mac with Apple silicon, Xcode with an iOS Simulator runtime, Xcode as the
[selected developer directory](../../README.md#what-you-need), Bosun and Gritpack.

Once, in this folder, install the SDK and
[accept the SDK's licence](../../../README.md#before-your-first-build):

```sh
gritpack sync --frozen --target aarch64-apple-ios-sim
```

Then:

```sh
xcrun simctl boot "iPhone 16"   # any iPhone simulator
bosun sync build run
```

`build` first plays the check on the Mac, then makes the app.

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

## The files

| File | What it is |
| --- | --- |
| `app.xhtml`, `app.css` | The screen, and its layout for wide and narrow windows. |
| `components/dish-art/` | A component of its own: the drawings of the dishes, as SVG in markup. |
| `box.c`, `box.h` | What each button does. |
| `recipes.c`, `recipes.h` | The recipes, the shopping list and their file, in plain C. |
| `screen.hpp`, `screen.cpp` | Any page on a phone's screen: taps, scrolling, typing, drawing. Nothing in it knows about recipes. |
| `main.mm` | The iPhone host: touches, the keyboard, safe areas, light and dark, the frame on the screen. |
| `Info.plist` | The app's bundle description (iPhone, iOS 15 or later). |
| `check.cpp` | A session on a phone-sized screen in memory, through the calls a host makes. |
| `gritpack.toml`, `gritpack.lock` | The exact SDK it uses. |
| `bosun.capt` | The build, as a list of ordinary commands. |

## Things to know

- **Simulator only.** It ran in an iPhone 16 simulator, not on a physical phone.
- **The keyboard** covers committed text, Backspace and Return, not composition as
  Japanese or Chinese input uses.

The recipes and the drawings were made for this example.
