<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Stock count in C++, for Android

Count what is left in the storeroom of a small café, shelf by shelf. Tap **+** for
every bag or box you see, and **−** once for an empty shelf. What falls below the
number to keep turns into an order. Find an item by name, or show only what is still
to count or to order. The count is saved at every tap, so the phone can go back in
your pocket halfway.

Everything is C++17, and there is no Java source: the app is a NativeActivity, and
`host.cpp` asks Android's Java objects through JNI for the few things that have no
C function.

The same application [for iPhone](../../../ios/cpp/stock-count/): all but the host and
its packaging is the same, file for file.

## What it teaches

- **One application, two phones.** `Screen` knows the page, touch, typing and
  drawing, and nothing about the phone. A host tells it what happens and shows the
  frames it gets back. Only the theme's name differs: here the kit's Material look (`material`).
- **A page compiled by `jinnc`.** `app.xhtml` declares the state, a keyed list and the
  handlers' names; the program writes the state, and the next flush patches what
  changed. Filtering and searching only change which rows the list has.
- **Taps, drags and throws.** Jinn knows a pointer and a wheel. `Screen::touch`
  decides which of them a finger means: a short touch presses, a moving one scrolls and
  cancels the press, a fast one lets the list glide on, and a finger on a gliding list
  stops it without pressing anything.
- **Edge to edge.** The page fills the window and keeps clear of the status bar, the
  camera cut-out and the keyboard through its own padding, which the host measures.
- **Sleeping.** The loop waits for input, or for the time that `Screen::update`
  returned. Nothing tells native code that the insets changed, so it also looks at
  them twice a second.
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
| `host.cpp` | The Android host: window, touches, keys, the on-screen keyboard, insets, night mode, the loop. |
| `AndroidManifest.xml`, `res/` | The manifest; the window's background and bar icons, light and dark. |
| `gritpack.toml`, `gritpack.lock` | The exact SDK: `jinn-sdk` 1.0.4, with a locked build for each target. |
| `bosun.capt` | `sync`, `build`, `install`, `run`. |

## Build and run

You need [what every Android example here needs](../../README.md#what-you-need): a Mac
with Apple silicon, the Android SDK, an NDK, a JDK, Bosun and Gritpack, and an arm64
device or emulator with Android 8.0 or later.

First run `gritpack sync --frozen --target aarch64-linux-android` here and
[accept the SDK's licence](../../../README.md#before-your-first-build). Then:

```sh
bosun sync build sdk="$ANDROID_HOME" ndk="$ANDROID_NDK_HOME" jdk="$JAVA_HOME"
bosun install run sdk="$ANDROID_HOME"
```

`build` plays the check below on the Mac and makes a signed debug APK,
`build/stock-count.apk`; `install` and `run` put it on the connected device and start
it. To see it in the dark: `adb shell cmd uimode night yes`.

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
- **The keyboard** sends key events to a NativeActivity: no predictive text,
  composition or voice input.
- **Bar icons** change colour with night mode while the app runs from Android 11 on.
  On older versions they keep the colour they started with.
- **Made-up data.** The items and the numbers to keep are invented, in `stock.cpp`.
