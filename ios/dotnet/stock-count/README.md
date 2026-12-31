<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Stock count on iPhone, in C#

The weekly count of a small café's storeroom. Walk along the shelves and press
**+** for each pack you see, or **−** once for an empty shelf. Items with fewer
left than the café wants to keep say how many to order. You can search for an
item, or show only what is left to count or what to order. The count is saved
after every tap, so you can put the phone away and go on later.

All of it is C#, the UIKit host included; there is no Objective-C or Swift. The
same application runs on Android:
[Stock count in C#, for Android](../../../android/dotnet/stock-count/). Only the
host differs. In other languages:
[the table in the root README](../../../README.md#phone-apps).

## What it teaches

- **One application, two phones.** `Stock.cs`, `Page.cs` and `Screen.cs` are the
  same files here and in the Android example. The host tells `Screen` what the
  phone does and shows the frames it gets back.
- **From touch to tap or scroll.** Jinn knows a pointer that presses and a wheel
  that scrolls. `Screen.Touch` decides which of the two a finger means, lets a
  thrown list glide, and lets a finger stop it.
- **The keyboard.** While the search field has the focus, the view is the first
  responder, and what is typed arrives through `UIKeyInput`. The part of the
  screen that the keyboard covers becomes padding, so the list ends above it.
- **Sleeping.** The display link runs only while something moves. When the page
  only wants to be called later, as for a blinking caret, one timer does it.
- **Jinn is linked in.** An iPhone app has no libraries beside it, so the project
  links the SDK's `libjinn.a` into the program.
- **Checking without a phone.** `Check/` plays taps, a drag and typing on the Mac,
  through the calls the host makes.

## The files

| File | What it is |
| --- | --- |
| `page.xml`, `app.css` | The screen in plain elements wearing the kit's classes, and its own styles. |
| `Stock.cs` | The items, the rules and the file that keeps the count. |
| `Page.cs` | The page: events in, patches out. |
| `Screen.cs` | Fonts, theme, safe areas, touch, typing and drawing. |
| `Main.cs`, `PageView.cs` | The iPhone host. |
| `Info.plist` | The app's bundle description (iPhone, iOS 15 or later). |
| `Check/` | The session that the check plays. |
| `StockCount.csproj`, `nuget.config` | The app, the `Jinn` package and its feed. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK, with a locked build for each target. |
| `bosun.capt` | `sync`, `build` and `run`. |

## Build and run

You need a Mac with Apple silicon, Bosun and Gritpack on `PATH`, and the .NET 10
SDK with its iOS workload:

```sh
dotnet workload install ios
```

You also need Xcode, as the selected developer directory, with an iOS Simulator
runtime. Each release of the workload asks for one version of Xcode; if yours is
another, the build stops and names the one it wants.

First run `gritpack sync --frozen --target aarch64-apple-ios-sim` here and
[accept the SDK's licence](../../../README.md#before-your-first-build).

```sh
xcrun simctl boot "iPhone 16"   # any iPhone simulator
bosun sync build run
```

`build` runs the check on the Mac, then makes `build/StockCount.app`; `run`
installs it in the booted simulator and launches it. A failed check is printed as
`FAIL` and stops the build. Switch the appearance while the app runs with
`xcrun simctl ui booted appearance dark` (or `light`).

The count is a text file, `count.txt`, in the app's Documents folder.

## Things to know

- With the simulator's hardware keyboard connected (its default), iOS shows no
  software keyboard; what you type on the Mac's keyboard arrives the same way.
- The keyboard bridge is `UIKeyInput`: committed text, Backspace and Return.
  Composition, as Japanese or Chinese input uses, needs `UITextInput`, which
  this example does not implement.
- The build is for the simulator only. A physical iPhone needs the SDK's
  `aarch64-apple-ios` build and your own signing.
- The items are made up.
