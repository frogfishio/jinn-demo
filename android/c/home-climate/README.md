<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Home climate on Android

The home-climate task screen from [macos/c/home-climate](../../../macos/c/home-climate/), laid out for a phone
and running as a real Android app. Pick a room and set how warm it gets and
when. The energy estimate and the list of all rooms update with every change.
Away mode switches the whole flat to a frost guard.

The page (`app.xhtml`, `app.css`) is compiled to C by `jinnc`. `main.c` holds
the heating plan and the page's handlers, ported from the macOS example. `host.c`
is the app itself: a NativeActivity in C, with no Java source.

## What it teaches

- **One column, sized for touch.** The page scrolls; flick it and it keeps
  moving, then slows down. Cards fill the width, and the controls are the
  kit's Material sizes: the stepper and number-field buttons are about 40 CSS
  px, a little under Android's 48 dp guideline.
- **Touch handled by the host.** The Jinn C API has no touch input, so
  `host.c` sorts out each gesture itself:
  - A finger that moves less than 10 CSS px is a tap, delivered where the
    finger went down.
  - A finger that moves further scrolls the page. Jinn is told the press was
    cancelled, so no button fires under a scrolling finger.
  - On a slider, the first movement decides: sideways drags the thumb, up or
    down scrolls the page.
- **Typing.** Tapping the night-setback field opens the on-screen keyboard.
  The page scrolls so the field stays above the keyboard, and the keyboard's
  key events go to jinn. A hardware keyboard also works.
- **The window is handled properly.**
  - Edge to edge: the page keeps clear of the system bars and the camera
    cutout, and the strips behind the bars are painted in the page colour.
  - Rotating keeps the state and lays the page out again.
  - Leaving the app and coming back keeps the state.
  - The renderer's scale is the screen density (`density / 160`). Layout
    works in CSS px; the frame is drawn in device px.
- **Drawing only when needed.** The app redraws only when the page or the
  renderer has changed, at up to 60 frames a second while scrolling.
  Otherwise it sleeps until there is input or a timer Jinn asked for.
- **Everything ships in the APK.** The SDK's Noto Sans fonts (and their
  `OFL.txt`) go in `assets/`, and `host.c` passes them to Jinn as bytes.
  `libjinn.so` goes in `lib/arm64-v8a/`, stored uncompressed and aligned to
  16 KB pages.

## What you need

- macOS on Apple silicon. `bosun.capt` runs the `aarch64-apple-darwin`
  build's `jinnc`, and its NDK path uses the `darwin-x86_64` host tag, which
  is the NDK's name for its macOS tools.
- Bosun and Gritpack on `PATH`; no account or login is needed.
- The Android SDK with build-tools 36.0.0, platform `android-36` and
  platform-tools.
- An Android NDK. NDK 30 was used.
- A JDK: Android Studio's bundled JBR will do.
- An arm64 Android 8.0 (API 26) or later device or emulator.

## Build and run

First run `gritpack sync --frozen --target aarch64-linux-android` here and
[accept the SDK's licence](../../../README.md#before-your-first-build).

```sh
bosun sync build sdk="$ANDROID_HOME" ndk="$ANDROID_NDK_HOME" jdk="$JAVA_HOME"
bosun install run sdk="$ANDROID_HOME"
```

A `bosun.capt` cannot read environment variables, so you pass the three tool
locations as task arguments.

**`sync`** installs two builds of `jinn-sdk` 1.0.4, as locked in
`gritpack.lock`, and verifies them. It runs
`gritpack sync --frozen --target aarch64-linux-android`,
which installs:
- `packages/jinn-sdk/aarch64-apple-darwin/`, this Mac's build, for `jinnc`;
- `packages/jinn-sdk/aarch64-linux-android/`, for the headers, `libjinn.so`,
  the Core components and the fonts.

**`build`** runs these steps in order:
1. `jinnc` compiles the page to `build/gen/`.
2. The NDK's clang builds `libhomeclimate.so` (API 26, arm64) from `host.c`,
   `main.c`, the generated C and the NDK's `android_native_app_glue`.
3. `aapt2` compiles `res/` and links it with `AndroidManifest.xml` and the
   fonts.
4. `jar` adds the two libraries, stored uncompressed.
5. `zipalign -P 16` aligns the APK.
6. `apksigner` signs it with a debug key, which `keytool` creates on the
   first build in `build/debug.keystore`. Later builds report that the key
   already exists, and that is accepted.

The result is `build/home-climate.apk`.

**`install`** runs `adb install -r`, and **`run`** starts the activity.

## Things to know

- **Text editing is basic.** A NativeActivity has no `InputConnection`, so
  the on-screen keyboard sends plain key events. Digits, letters and
  backspace work. Predictive text, composition and voice input do not reach
  the page.
- **Back belongs to Android.** It closes the keyboard, or leaves the app.
- The sample data (rooms, temperatures, tariff) is made up.
