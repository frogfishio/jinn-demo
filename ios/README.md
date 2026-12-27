<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Jinn examples for iPhone

| Example | What it is |
| --- | --- |
| [trip-planner](objc/trip-planner/) | Activity cards, a filter and a packing list, with safe areas and rotation |
| [shopping-list](objc/shopping-list/) | Typing from the keyboard, a long list, light and dark |

Both are complete apps for the iOS Simulator. The app logic and the Jinn side
are in C; a small Objective-C host, `main.m`, puts Jinn's frame on the screen
and feeds it touches.

## What you need

- A Mac with Apple silicon and Xcode, with an iOS Simulator runtime (iOS 15 or
  later).
- Gritpack and Bosun: see [the root README](../README.md#what-you-need).

## Build one

```sh
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer   # if Xcode is not the selected one
xcrun simctl boot "iPhone 16"                                     # any iPhone simulator
cd objc/trip-planner
bosun sync build run
```

`build` makes the app bundle under `build/`; `run` installs it in the booted
simulator and starts it. `bosun sync build` alone needs no simulator running.

## Known limits

- Both apps name SDK 1.0.3 and were last built for the simulator with it, using
  Xcode 27.1. They were not run in a simulator for that build. The build does
  not test them on a device.
- The builds target the simulator only. The SDK also has a build for iPhone
  hardware (`aarch64-apple-ios`); using it needs your own signing and a change
  to `bosun.capt`.
- Text entry covers committed text, Backspace and Return, not composition as
  Japanese or Chinese input uses.
