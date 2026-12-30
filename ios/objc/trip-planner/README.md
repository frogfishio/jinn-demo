<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Trip planner for iPhone: a weekend by the lake

The [macOS trip planner](../../../macos/c/trip-planner/), laid out for a phone and run as an iOS app. Six
activities sit in cards, each with a badge for how long it takes and a
**Book** or **Cancel** button; a segmented control filters them; a weather
alert can be dismissed; the packing list is an accordion that keeps one
section open. The header with the filter stays at the top, the list scrolls
under the finger, and the footer counts the bookings and clears them. The
screen respects the notch, the status bar and the home indicator, in portrait
and on its side.

The page is Jinn's Core components compiled to C by `jinnc`; the app logic is
C; a thin Objective-C host puts Jinn's CPU frame on screen and feeds it
touches. It runs in the iOS Simulator.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml`, `app.css` | The page: typed state, `block-mobile-content-shell` with a header, a scrolling body and a footer, the cards, the segmented filter, the accordion. |
| `trip.h`, `trip.c` | The trip, the page's five handlers and `trip_project`, which copies the trip into the page's state. |
| `screen.h`, `screen.c` | The Jinn side in portable C: renderer, document, page, fonts from bytes, viewport and insets, what a touch means (tap, pan, momentum), the update loop. |
| `main.m` | The UIKit host: window, view, touches, `CADisplayLink`, the frame as a `CGImage`, and the scripted replay. |
| `Info.plist` | The app's bundle description (iPhone, iOS 15 or later, portrait and landscape). |
| `gritpack.toml`, `gritpack.lock` | The exact SDK: `jinn-sdk` 1.0.4, with a locked build for each target. |
| `bosun.capt` | `sync`, `build` and `run`. |

## Build and run

You need macOS on Apple silicon with Xcode and an iOS Simulator runtime, and
Bosun and Gritpack on `PATH`; no account or login is needed. Xcode must be the
[selected developer directory](../../README.md#what-you-need). Boot a simulator
first; `run` installs into the booted one.

First run `gritpack sync --frozen --target aarch64-apple-ios-sim` here and
[accept the SDK's licence](../../../README.md#before-your-first-build).

```sh
xcrun simctl boot "iPhone 16"          # any iPhone simulator, iOS 15 or later
bosun sync build run
```

`sync` runs
`gritpack sync --frozen --target aarch64-apple-ios-sim`,
which installs two builds of `jinn-sdk` 1.0.4 from `gritpack.lock`: this
Mac's (`packages/jinn-sdk/aarch64-apple-darwin/`, for `jinnc`) and the iOS
Simulator one (`packages/jinn-sdk/aarch64-apple-ios-sim/`, for the headers,
`libjinn.a` and the fonts); then it verifies them.
`build` compiles the page with the Mac build's `jinnc` into
`build/gen/`, compiles that C, `trip.c`, `screen.c` and `main.m` with
`xcrun --sdk iphonesimulator clang -target arm64-apple-ios15.0-simulator`
(`-Wall -Wextra -Werror`, C99 and `-pedantic` for the C), links them with the
simulator SDK's `libjinn.a` and the UIKit, QuartzCore, CoreGraphics and
Foundation frameworks into `build/TripPlanner.app/TripPlanner`, and copies
`Info.plist` and the fonts (Noto Sans Regular and Bold, with their licence,
`OFL.txt`) into the bundle. Simulator builds are not signed beyond the
linker's ad-hoc signature. `run` installs the app and launches it.

The final line of each task is `PASS: N passed, 0 failed, 0 could not be judged`.

## How the host works

- **Fonts** are read from the bundle and handed to Jinn as bytes
  (`jinn_renderer_add_font`); the library reads no files.
- **Scale.** The frame is rendered at device pixels (`set_scale` with the
  screen's scale, 3 on current iPhones); CSS px are UIKit points. A touch's
  position in points is multiplied by the scale before it is fed.
- **Safe areas.** The host puts the view's `safeAreaInsets` into the page's
  `inset_*` state: top and bottom pad the shell, left and right pad its
  content, so backgrounds reach the screen's edges and nothing sits under the
  notch or the home indicator. Rotation is a new size and new insets.
- **Touch.** Jinn's C API takes pointer and wheel input, so `screen.c`
  decides what a finger means: within 10 CSS px it is a tap (press after
  90 ms so the control shows it, release where it came down); beyond that a
  pan, fed as scrolling at the point where the finger came down, with a
  cancel for a pressed control; a pan let go while moving carries on with
  decaying speed. The pointer leaves the canvas after each touch, since a
  finger does not hover.
- **Redraw only on change.** A `CADisplayLink` runs while a touch is down,
  momentum is running or the engine has a deadline
  (`jinn_renderer_advance_time`); otherwise it is paused, and the app uses no
  CPU while idle.

## The scripted replay

The simulator has no command to tap, so the app can replay a session itself:

```sh
xcrun simctl launch --console booted io.frogfish.jinn-demo.trip-planner -replay 8
```

plays the first 8 steps (book the boat trip, dismiss the warning, choose
Indoors, book the pottery workshop, drag the list up, open Food and kitchen,
choose All, turn the phone on its side), 1.2 s apart, and logs each step and
each event the page receives. Taps and the drag go through the view's touch
method that UIKit's `touchesBegan`/`Moved`/`Ended` call, so the touch policy,
the page and the handlers are the real ones; UIKit's own touch delivery is
not part of it. Take a picture at any point with
`xcrun simctl io booted screenshot build/shot.png`.

## Things to know

- The page names the `ios` theme itself and the host applies `ios` in the
  `light` scheme; `jinn_kit_platform_theme()` reports `ios` in this library.
- Pass a variable for `out_font_id` to `jinn_renderer_add_font`, as `screen.c`
  does; the library refuses a NULL there.
- `kit-segment` takes no `id`, so the replay finds a segment by its text
  inside `#filters`.
