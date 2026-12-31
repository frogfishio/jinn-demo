<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Stock count in C++, for iPhone

Count what is left in the storeroom of a small café, shelf by shelf. Tap **+** for
every bag or box you see, and **−** once for an empty shelf. What falls below the
number to keep turns into an order. Find an item by name, or show only what is still
to count or to order. The count is saved at every tap, so the phone can go back in
your pocket halfway.

Everything about the app is C++17. `main.mm` is Objective-C++ because UIKit, which
owns an iPhone's screen, touches and keyboard, is an Objective-C interface; it is
the only file that is not plain C++.

The same application [for Android](../../../android/cpp/stock-count/): all but the host and
its packaging is the same, file for file.

## What it teaches

- **One application, two phones.** `Screen` knows the page, touch, typing and
  drawing, and nothing about the phone. A host tells it what happens and shows the
  frames it gets back. Only the theme's name differs: here the kit's iOS look (`ios`).
- **A page compiled by `jinnc`.** `app.xhtml` declares the state, a keyed list and the
  handlers' names; the program writes the state, and the next flush patches what
  changed. Filtering and searching only change which rows the list has.
- **Taps, drags and throws.** Jinn knows a pointer and a wheel. `Screen::touch`
  decides which of them a finger means: a short touch presses, a moving one scrolls and
  cancels the press, a fast one lets the list glide on, and a finger on a gliding list
  stops it without pressing anything.
- **Sleeping.** The `CADisplayLink` runs while something moves. Otherwise the host
  waits for a touch, or for the time that `Screen::update` returned.
- **C++ around a C interface.** `unique_ptr`s own Jinn's handles and failed calls
  become exceptions. The handlers are called through C, which an exception must not
  cross, so `Screen::handle` keeps it and `update` throws it again.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml`, `app.css` | The page, its state and its handlers' names; its own styles, in the kit's colours. |
| `stock.hpp`, `stock.cpp` | The storeroom, the count and its file. |
| `screen.hpp`, `screen.cpp` | The application on a phone's screen: handlers, theme, touch, typing, drawing. |
| `check.cpp` | The check. |
| `main.mm` | The iPhone host: a view, touches, the keyboard (`UIKeyInput`), safe areas, light and dark, `CADisplayLink`, the frame as a `CGImage`. |
| `Info.plist` | The app's bundle description (iPhone, iOS 15 or later). |
| `gritpack.toml`, `gritpack.lock` | The exact SDK: `jinn-sdk` 1.0.4, with a locked build for each target. |
| `bosun.capt` | `sync`, `build`, `run`. |

## Build and run

You need a Mac with Apple silicon, Xcode with an iOS Simulator runtime, Xcode as the
[selected developer directory](../../README.md#what-you-need), Bosun and Gritpack.

First run `gritpack sync --frozen --target aarch64-apple-ios-sim` here and
[accept the SDK's licence](../../../README.md#before-your-first-build). Then:

```sh
xcrun simctl boot "iPhone 16"   # any iPhone simulator
bosun sync build run
```

`build` plays the check below on the Mac and makes `build/StockCount.app`; `run`
installs it in the booted simulator and starts it. To see it in the dark:
`xcrun simctl ui booted appearance dark`.

## The check

`check.cpp` plays counting sessions on a phone-sized screen, through the calls a
host makes: tapping, filtering, clearing, searching, dragging and throwing the list,
and starting again with the saved count. It is an ordinary program for the Mac, so it
needs no phone; it does not test the host.

```
ok   starts without a count
ok   taps count, and what is short is to order
...
ok   left alone, the screen rests
all checks passed
```

## Things to know

- **An extra tap on −** below none takes the count back to "not counted" (–).
- **A counted row stays** in *To count* until you press the filter again, so it does
  not jump out from under your finger.
- **Simulator only.** The build targets the simulator. A physical iPhone needs the
  SDK's `aarch64-apple-ios` build and your own signing; that was not tried.
- **The keyboard** brings committed text, Backspace and Return (`UIKeyInput`), not
  composition as Japanese or Chinese input uses.
- **Made-up data.** The items and the numbers to keep are invented, in `stock.cpp`.
