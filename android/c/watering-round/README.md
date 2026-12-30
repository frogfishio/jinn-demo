<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Watering round on Android

Today's watering round for the 48 plants in a small studio. Each plant has a
spot, a watering interval and a date it was last watered. The plants that are
due today make up the round, and you tick each one as you water it. The
header shows how far the round has got. Three filter chips choose what the
list shows: plants still to water, plants watered today, or every plant.

The page (`app.xhtml`, `app.css`) is compiled to C by `jinnc`. `main.c` holds
the plants and the page's handlers. `host.c` is the same NativeActivity host
as [home-climate](../home-climate/): C only, with no Java source.

## What it teaches

What this example shows that home-climate does not:

- **A long list that scrolls on its own, with momentum.** Only the list
  scrolls; the header stays put above it. That is the usual shape of a
  phone list screen, unlike home-climate, where the whole page scrolls.
  - The list has plants grouped under six spot headings, built by a keyed
    `@for`.
  - A flick keeps the list moving, then it slows down.
  - A finger that lands while the list is still moving stops it, and does
    not tick the plant under it.
- **Rows that come and go.** Each filter chip rebuilds the list, so the keyed
  list inserts and removes rows and headings, not only updates them. Under
  *To water*, a plant you tick stays in place, marked done, so the row does
  not jump out from under your finger.
- **Light or dark, following the system.** The page starts in the system's
  scheme (`res/values-night/` gives the window a matching dark background).
  Switching the system between light and dark while the app runs re-themes
  the page in one patch. It keeps the state and the scroll position, and the
  status-bar and navigation-bar icons change colour to suit.
- **A landscape layout.** With a phone on its side, an `@media` rule moves
  the header into a column on the left and the list fills the rest.

The Core components used are `kit-checkbox` (two-way bound to each row's
`watered`), `kit-badge` (*Due* and *Dry*), `kit-chip` (the filters) and
`kit-progress`.

## What you need

These are the same as for [home-climate](../home-climate/):

- macOS on Apple silicon, because `bosun.capt` runs the
  `aarch64-apple-darwin` build's `jinnc` and the NDK's macOS tools;
- Bosun and Gritpack on `PATH`; no account or login is needed;
- the Android SDK with build-tools 36.0.0, platform `android-36` and
  platform-tools;
- an Android NDK;
- a JDK;
- an arm64 Android 8.0 or later device or emulator.

## Build and run

First run `gritpack sync --frozen --target aarch64-linux-android` here and
[accept the SDK's licence](../../../README.md#before-your-first-build).

```sh
bosun sync build sdk="$ANDROID_HOME" ndk="$ANDROID_NDK_HOME" jdk="$JAVA_HOME"
bosun install run sdk="$ANDROID_HOME"
```

The steps are the same as for [home-climate](../home-climate/). `sync` runs
`gritpack sync --frozen --target aarch64-linux-android`,
which installs `jinn-sdk` 1.0.4 twice from `gritpack.lock`: this Mac's build
(`packages/jinn-sdk/aarch64-apple-darwin/`, for `jinnc`) and the Android one
(`packages/jinn-sdk/aarch64-linux-android/`, for the headers, `libjinn.so`,
the components and the fonts). Then `build`:

1. `jinnc` compiles the page.
2. The NDK's clang builds `libwateringround.so` for API 26, arm64.
3. `aapt2` builds the resources, `jar` adds the libraries, `zipalign -P 16`
   aligns the APK and `apksigner` signs it.

The debug key is created on the first build in `build/debug.keystore`. The
result is `build/watering-round.apk`. A `bosun.capt` cannot read environment
variables, so you pass the three tool locations as task arguments.

To try the scheme change, run `adb shell cmd uimode night yes` (or `no`)
while the app is open.

## Things to know

- **Taps.** A tap on the box or on the plant's name ticks the plant. The
  line of detail under the name does not, because a `kit-checkbox`'s label
  is a single line of text.
- **Bar icons.** Changing the icon colour while the app runs needs Android
  11 (API 30) or later. On older versions the colour set at start-up stays.
- **Made-up data.** The plants, intervals and dates are invented, and *today*
  is fixed.
