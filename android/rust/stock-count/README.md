<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Stock count in Rust, for Android

Counting what is left in the storeroom of a small café. Walk along the shelves
and tap **+** for every bag, box or bottle; **−** on an item nobody has counted
says there is none left. An item that has run low says how many to order. Search
for an item, or show only what is still to count or to order. The count is saved
at every tap, so it is still there when the app starts again.

The app is Rust alone: a NativeActivity, with no Java source and no C.

The same application in other languages and on iPhone:
[the table in the root README](../../../README.md#phone-apps).

## What it teaches

- **The application does not know the phone.** `stock.rs`, `page.rs` and
  `screen.rs` are the same files as in the
  [iPhone version](../../../ios/rust/stock-count/). What belongs to Android is in
  `host.rs`.
- **A page of plain elements.** `jinnc` generates no Rust, so `page.xml` wears the
  kit's classes, and the program adds the rows and changes them with patches.
- **What a finger means.** Jinn knows a pointer that presses and a wheel that
  scrolls. `Screen::touch` decides which of the two a finger is: a tap, a drag, a
  throw that glides to rest, or a finger that stops the list.
- **Safe areas and the keyboard.** The status bar, the camera cut-out, the
  navigation bar and the keyboard become the page's padding.
- **Light or dark, following the system,** also while the app runs, and a second
  layout for a phone on its side.
- **Testing without a phone.** `cargo test` plays a counting session on the
  computer that builds the app, through the same calls the host makes.

## The files

| File | What it is |
| --- | --- |
| `page.xml`, `app.css` | The page's fixed part and its own styles. |
| `src/stock.rs` | The storeroom, the count and its file. |
| `src/page.rs` | The page: what the user can do, and the patches that show it. |
| `src/screen.rs` | The page on a phone: fonts, theme, safe areas, touch, typing, frames. |
| `src/host.rs` | The Android host: the loop, input, the window, and the few Java calls that Android has no native function for. |
| `src/tests.rs` | The session that `cargo test` plays. |
| `AndroidManifest.xml`, `res/` | The app's description, and its light and dark window themes. |
| `gritpack.toml`, `gritpack.lock` | The exact SDK, with a locked build for each target. |
| `Cargo.toml`, `Cargo.lock`, `.cargo/config.toml` | The crates and where they come from. |
| `bosun.capt` | `sync`, `build`, `install` and `run`. |

## Build and run

You need what the [other Android examples](../../README.md#what-you-need) need,
and Rust with Clippy and the Android target:

```sh
rustup target add aarch64-linux-android
```

First run `gritpack sync --frozen --target aarch64-linux-android` here and
[accept the SDK's licence](../../../README.md#before-your-first-build).

```sh
bosun sync build sdk="$ANDROID_HOME" ndk="$ANDROID_NDK_HOME" jdk="$JAVA_HOME"
bosun install run sdk="$ANDROID_HOME"
```

`build` runs the tests on the Mac, builds `libstock_count.so` for API 26 and
arm64 with cargo and the NDK's linker, and packs, aligns and signs
`build/stock-count.apk` with a debug key made in `build/`.

## Things to know

- **The keyboard sends keys, not text.** That is all a NativeActivity gets: no
  suggestions, no swipe typing and no composition, as Japanese or Chinese needs.
- **The insets are polled.** Android does not tell native code that the bars or the
  keyboard moved, so the host looks twice a second, and more often while the
  keyboard is up. It draws only when something changed.
- **Made-up data.** The storeroom is a table in `src/stock.rs`.
