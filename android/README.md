<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Jinn examples for Android

| Example | What it is |
| --- | --- |
| [home-climate](c/home-climate/) | Heating for a flat: sliders, a stepper, a number field, on-screen keyboard, rotation |
| [watering-round](c/watering-round/) | A long list that scrolls with momentum, filters, light and dark, landscape |
| [recipe-box](cpp/recipe-box/) | A recipe box that is also a desktop app: a list, a page, a form, a dialog, Back |
| stock-count, in [C++](cpp/stock-count/), [Rust](rust/stock-count/) and [C#](dotnet/stock-count/) | Counting a storeroom: search, a long list, a saved count |

The first two are complete apps written in C on Android's NativeActivity, with no
Java source. Each has its own copy of the host, `host.c`, which turns touches into
taps and scrolling and puts Jinn's frame on the screen. The stock count is the same
application in three languages; its READMEs say what each one needs beyond the
list below.

## What you need

- A Mac with Apple silicon; the build runs the macOS build of `jinnc`.
- The Android SDK with build-tools 36.0.0, platform `android-36` and
  platform-tools.
- An Android NDK (NDK 30 was used) and a JDK (Android Studio's own will do).
- Gritpack and Bosun: see [the root README](../README.md#what-you-need).
- To run an app, an arm64 device or emulator with Android 8.0 or later.

## Build one

The first time in an example's folder, Gritpack asks you to
[accept the SDK's licence](../README.md#before-your-first-build).

```sh
cd c/home-climate
gritpack sync --frozen --target aarch64-linux-android   # type accept
bosun sync build sdk="$ANDROID_HOME" ndk="$ANDROID_NDK_HOME" jdk="$JAVA_HOME"
bosun install run sdk="$ANDROID_HOME"
```

The first command makes a signed debug APK, `build/home-climate.apk`. The second
installs and starts it on the connected device.

## Known limits

- All the apps name SDK 1.0.4. They have been built into APKs with it and run on
  an arm64 Android 16 (API 36) emulator; they have not been run with it on a
  physical device. The recipe box has only been built into an APK and checked on the Mac,
  not run on an emulator. The build runs no test on a device.
- The SDK is for arm64 only: no 32-bit devices and no x86 emulators.
- In the C, C++ and Rust apps the on-screen keyboard sends plain key events: no predictive text,
  composition or voice input.
