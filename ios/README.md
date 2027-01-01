<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Jinn examples for iPhone

| Example | What it is |
| --- | --- |
| [trip-planner](objc/trip-planner/) | Activity cards, a filter and a packing list, with safe areas and rotation |
| [shopping-list](objc/shopping-list/) | Typing from the keyboard, a long list, light and dark |
| [recipe-box](cpp/recipe-box/) | A recipe box that is also a desktop app: a list, a page, a form, a dialog |
| stock-count, in [C++](cpp/stock-count/), [Rust](rust/stock-count/) and [C#](dotnet/stock-count/) | Counting a storeroom: search, a long list, a saved count |

All are complete apps for the iOS Simulator. In the first two the app logic and the
Jinn side are in C; a small Objective-C host, `main.m`, puts Jinn's frame on the
screen and feeds it touches. The stock count is the same application in three
languages; its READMEs say what each one needs beyond the list below.

## What you need

- A Mac with Apple silicon and Xcode, with an iOS Simulator runtime (iOS 15 or
  later).
- Xcode as the selected developer directory. `xcode-select -p` shows which one
  is; only if it points elsewhere, select Xcode with
  `sudo xcode-select -s /Applications/Xcode.app`. Setting `DEVELOPER_DIR` is not
  enough: Bosun 1.1.0 gives build steps a clean environment.
- Gritpack and Bosun: see [the root README](../README.md#what-you-need).

## Build one

The first time in an example's folder, Gritpack asks you to
[accept the SDK's licence](../README.md#before-your-first-build).

```sh
xcrun simctl boot "iPhone 16"   # any iPhone simulator
cd objc/trip-planner
gritpack sync --frozen --target aarch64-apple-ios-sim   # type accept
bosun sync build run
```

`build` makes the app bundle under `build/`; `run` installs it in the booted
simulator and starts it. `bosun sync build` alone needs no simulator running.

## Known limits

- All the apps name SDK 1.0.4. Built with it using Xcode 27.1, the first two ran
  in iOS 27.0 (iPhone 17) and iOS 18.3 (iPhone 16) simulators and completed their
  scripted replays on both. The stock count and the recipe box ran in iOS 18.3 simulators.
- The builds target the simulator only. With `bosun.capt` changed to use the
  SDK's build for iPhone hardware (`aarch64-apple-ios`), the first two also compiled
  and linked, but they were not run: nothing has been run on a physical phone.
  Doing so needs your own signing.
- Text entry covers committed text, Backspace and Return, not composition as
  Japanese or Chinese input uses.
