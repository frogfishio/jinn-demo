<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Stock count in C#, for Android

Counting what is left in the storeroom of a small café. Walk along the shelves
and tap **+** for every bag, box or bottle; **−** on an item nobody has counted
says there is none left. An item that has run low says how many to order. Search
for an item, or show only what is still to count or to order. The count is saved
at every tap, so it is still there when the app starts again.

The app is C# alone: one activity and one view, with no Java source and no XML
layout.

The same application in other languages and on iPhone:
[the table in the root README](../../../README.md#phone-apps).

## What it teaches

- **The application does not know the phone.** `Stock.cs`, `Page.cs` and
  `Screen.cs` are the same files as in the
  [iPhone version](../../../ios/dotnet/stock-count/). What belongs to Android is
  in `MainActivity.cs` and `PageView.cs`.
- **A page of plain elements.** `jinnc` generates no C#, so `page.xml` wears the
  kit's classes, and the program adds the rows and changes them with patches.
- **What a finger means.** Jinn knows a pointer that presses and a wheel that
  scrolls. `Screen.Touch` decides which of the two a finger is: a tap, a drag, a
  throw that glides to rest, or a finger that stops the list.
- **From Jinn's pixels to a `Bitmap`.** Jinn draws into one buffer that is used
  again for every frame; the view puts the colours in Android's order.
- **The keyboard.** It comes up when the search field has the focus and types
  through an `InputConnection`.
- **Safe areas and the keyboard** become the page's padding.
- **Light or dark, following the system,** also while the app runs, and a second
  layout for a phone on its side.
- **Sleeping.** The view asks for another turn only while something moves.
- **Checking without a phone.** `Check/` plays a counting session on the computer
  that builds the app, through the same calls the host makes.

## The files

| File | What it is |
| --- | --- |
| `page.xml`, `app.css` | The page's fixed part and its own styles. |
| `Stock.cs` | The storeroom, the count and its file. |
| `Page.cs` | The page: what the user can do, and the patches that show it. |
| `Screen.cs` | The page on a phone: fonts, theme, safe areas, touch, typing, frames. |
| `MainActivity.cs`, `PageView.cs` | The Android host. |
| `Resources/` | The light and dark window themes. |
| `Check/` | The session that the check plays. |
| `StockCount.csproj`, `nuget.config` | The app, the `Jinn` package and its feed. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK, with a locked build for each target. |
| `bosun.capt` | `sync`, `build`, `install` and `run`. |

## Build and run

You need what the [other Android examples](../../README.md#what-you-need) need
except the NDK, and the .NET 10 SDK with its Android workload:

```sh
dotnet workload install android
```

First run `gritpack sync --frozen --target aarch64-linux-android` here and
[accept the SDK's licence](../../../README.md#before-your-first-build).

```sh
bosun sync build sdk="$ANDROID_HOME" jdk="$JAVA_HOME"
bosun install run sdk="$ANDROID_HOME"
```

`build` runs the check on the Mac, then makes `build/stock-count.apk` for API 26
and arm64, signed with .NET's debug key. A failed check is printed as `FAIL` and
stops the build.

## Things to know

- **A word being composed goes straight into the field** and is corrected there,
  without the underline that other apps show under it.
- **Made-up data.** The storeroom is a table in `Stock.cs`.
