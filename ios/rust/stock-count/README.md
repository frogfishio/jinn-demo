<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Stock count on iPhone, in Rust

The weekly count of a small café's storeroom. Walk along the shelves and press
**+** for each pack you see, or **−** once for an empty shelf. Items with fewer
left than the café wants to keep say how many to order. You can search for an
item, or show only what is left to count or what to order. The count is saved
after every tap, so you can put the phone away and go on later.

All of it is Rust, the UIKit host included; there is no Objective-C or Swift.
The same application runs on Android: [Stock count on
Android](../../../android/rust/stock-count/). Only the host differs.

## What it teaches

- **One application, two phones.** `stock.rs`, `page.rs` and `screen.rs` are the
  same files here and in the Android example. The host tells `Screen` what the
  phone does and shows the frames it gets back.
- **A UIKit host in Rust.** `src/main.rs` defines the scene delegate and one
  `UIView` with the `objc2` crates.
- **From touch to tap or scroll.** Jinn knows a pointer that presses and a wheel
  that scrolls. `Screen::touch` decides which of the two a finger means, lets a
  thrown list glide, and lets a finger stop it.
- **The keyboard.** While the search field has the focus, the view is the first
  responder, and what is typed arrives through `UIKeyInput`. The part of the
  screen that the keyboard covers becomes padding, so the list ends above it.
- **Sleeping.** The display link runs only while something moves. When the page
  only wants to be called later, as for a blinking caret, one timer does it.
- **Tests without a phone.** `src/tests.rs` plays taps, a drag and typing through
  the calls the host makes. `cargo test` runs it on the Mac.

## The files

| File | What it is |
| --- | --- |
| `page.xml`, `app.css` | The screen in plain elements wearing the kit's classes, and its own styles. |
| `src/stock.rs` | The items, the rules and the file that keeps the count. |
| `src/page.rs` | The page: events in, patches out. |
| `src/screen.rs` | Fonts, theme, safe areas, touch, typing and drawing. |
| `src/tests.rs` | The sessions `cargo test` plays. |
| `src/main.rs` | The iPhone host. |
| `Info.plist` | The app's bundle description (iPhone, iOS 15 or later). |
| `gritpack.toml`, `gritpack.lock` | The exact SDK: `jinn-sdk` 1.0.4, with a locked build for each target. |
| `Cargo.toml`, `Cargo.lock`, `.cargo/config.toml` | The crates, the target, and where the SDK is. |
| `bosun.capt` | `sync`, `build` and `run`. |

## Build and run

You need a Mac with Apple silicon, Xcode as the selected developer directory with
an iOS Simulator runtime, Bosun and Gritpack on `PATH`, and Rust with the
simulator's target:

```sh
rustup target add aarch64-apple-ios-sim
```

First run `gritpack sync --frozen --target aarch64-apple-ios-sim` here and
[accept the SDK's licence](../../../README.md#before-your-first-build).

```sh
xcrun simctl boot "iPhone 16"   # any iPhone simulator
bosun sync build run
```

`build` runs the tests on the Mac, then makes `build/StockCount.app`; `run`
installs it in the booted simulator and launches it. Switch the appearance while
it runs with `xcrun simctl ui booted appearance dark` (or `light`).

The count is a text file, `stock-count.txt`, in the app's Documents folder.

## Things to know

- With the simulator's hardware keyboard connected (its default), iOS shows no
  software keyboard. The Simulator's menu I/O > Keyboard brings it up.
- The keyboard bridge is `UIKeyInput`: committed text, Backspace and Return.
  Composition, as Japanese or Chinese input uses, needs `UITextInput`, which
  this example does not implement.
- The build is for the simulator only. A physical iPhone needs the SDK's
  `aarch64-apple-ios` build and your own signing.
- The items are made up.
