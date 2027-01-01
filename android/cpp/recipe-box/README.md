<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Recipe box, for Android

![Recipe box: the servings change every amount, two recipes make one shopping list, a search, dark mode, and the same app at the width of a phone](../../../docs/images/recipe-box.gif)

A recipe box you could really use. Change the number of people and every amount
follows. Put two recipes on the shopping list and what they share is added up. Find a
dish by what is in it, keep favourites, write your own recipes. Everything is saved, and
the app follows the system between light and dark.

The same app on [macOS](../../../macos/c/recipe-box/) · [Linux](../../../linux/c/recipe-box/) · [Windows](../../../windows/c/recipe-box/) · [iPhone](../../../ios/cpp/recipe-box/). The screen, the
buttons and the recipes are the same files on all five, in C. What a phone adds is in
C++: touch, the keyboard and the safe areas.

## Run it

You need [what every Android example here needs](../../README.md#what-you-need): a Mac
with Apple silicon, the Android SDK, an NDK, a JDK, Bosun and Gritpack, and an arm64
device or emulator with Android 8.0 or later.

Once, in this folder, install the SDK and
[accept the SDK's licence](../../../README.md#before-your-first-build):

```sh
gritpack sync --frozen --target aarch64-linux-android
```

Then:

```sh
bosun sync build sdk="$ANDROID_HOME" ndk="$ANDROID_NDK_HOME" jdk="$JAVA_HOME"
bosun install run sdk="$ANDROID_HOME"
```

`build` first plays the check on the Mac, then makes the app (`build/recipe-box.apk`).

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
| `host.cpp` | The Android host: window, touches, Back, the keyboard, insets, night mode, the loop. |
| `AndroidManifest.xml`, `res/` | The manifest; the window's background and bar icons, light and dark. |
| `check.cpp` | A session on a phone-sized screen in memory, through the calls a host makes. |
| `gritpack.toml`, `gritpack.lock` | The exact SDK it uses. |
| `bosun.capt` | The build, as a list of ordinary commands. |

## Things to know

- **Back** goes from a recipe to the list, and from the list out of the app.
  Android 16 sends Back to the app only because the manifest sets
  `enableOnBackInvokedCallback` to `false`.
- **The keyboard** sends key events to a NativeActivity: no predictive text, composition
  or voice input.
- **Emulator only.** It ran on an arm64 Android 16 emulator, not on a physical phone.

The recipes and the drawings were made for this example.
