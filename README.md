<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Jinn examples

**Jinn is a UI engine for native applications.** You write screens in markup
and CSS; Jinn lays them out, draws them and handles input. One code base runs
on macOS, Linux, Windows, Android and iPhone, with no browser and no scripting
runtime inside your app.

- **A full component kit.** 118 ready-made components, from buttons and forms to
  calendars, tabs and resizable workspaces, in eight themes, light and dark.
- **Any language that can call C.** The examples here are in C, C++, Rust, C#
  and Oberon; the same library sits behind all of them.
- **It fits into your application, not the other way round.** Jinn has no event
  loop, no threads and no callbacks. Your program keeps its window, its loop
  and its clock, and calls Jinn when it wants a frame.
- **Testable without a screen.** The same document and input always produce the
  same pixels, so a UI can be driven and checked on a build server. Most
  desktop examples here do exactly that.
- **Text in any direction.** Right-to-left layout and mixed scripts; the guest
  check-in example switches between five languages.
- **Small.** The whole SDK is a download of less than 15 MB per platform.

| | |
| --- | --- |
| ![Trip planner: activity cards, filter chips and a packing list](docs/images/trip-planner.png) | ![Workshop sign-up: a form with a booking summary](docs/images/workshop-signup.png) |
| ![Home climate: rooms, temperatures and a heating schedule](docs/images/home-climate.png) | ![Guest check-in: a hotel front desk in Arabic, right to left](docs/images/guest-checkin.png) |
| ![Component gallery in the cupertino theme, light](docs/images/gallery.png) | ![Component gallery in the cupertino theme, dark](docs/images/gallery-dark.png) |
| ![Time tracker: a running clock and a timesheet, in a desktop window](docs/images/time-tracker.png) | |

*Frames drawn by the examples in this repository.*

This repository holds 84 small, complete programs written for the Jinn SDK: a
guided course of 14 lessons, apps in C, C++, Rust, C# and Oberon, and phone
apps for Android and iPhone. Each has its own README and builds on its own, all with SDK
1.0.4.

## What you need

Two tools, and a compiler for the language you want to build in. No account or
login is needed for any of it.

**Gritpack** downloads the Jinn SDK that each example names. Install it from
<https://gritpack.org/install/>.

**Bosun** runs each example's build and its checks. Install it with Gritpack:

```sh
gritpack install bosun
```

Gritpack shows Bosun's licence and asks you to accept it before it installs.
The examples also build without Bosun; see [Without Bosun](#without-bosun).

Then, depending on what you want to build:

| To build | You need |
| --- | --- |
| The C examples on macOS | A Mac with Apple silicon and Xcode's command-line tools (`xcode-select --install`) |
| The C examples on Linux | An x86-64 machine with glibc 2.35 or later (Ubuntu 22.04, for example) and a C and C++ compiler (`cc`, `c++`) |
| The Rust examples | A Mac with Apple silicon, the command-line tools above, and Rust with Clippy, installed by [rustup](https://rustup.rs) in its default place |
| The time tracker, in C, C++, Rust, C# or Oberon | A Mac, Linux or Windows machine with a desktop. [Its READMEs](#a-desktop-app-with-a-window) have the details. |
| The Android apps | A Mac with Apple silicon, the Android SDK and NDK, a JDK, and Rust or the .NET SDK for the apps in those languages. [android/](android/) has the details. |
| The iPhone apps | A Mac with Apple silicon, Xcode, an iOS Simulator runtime, and Rust or the .NET SDK for the apps in those languages. [ios/](ios/) has the details. |

## Quick start

On a Mac:

```sh
git clone https://github.com/frogfishio/jinn-demo.git
cd jinn-demo/macos/c/hello-c
```

On Linux the folder is `jinn-demo/linux/c/hello-c`; the commands are the same.

### Before your first build

The SDK is under the Frogfish Community License, and Gritpack installs it only
once you have accepted the licence. It asks in the terminal, which it cannot do from
inside `bosun`, so the first time you build an example, install the SDK
yourself, from the example's folder:

```sh
gritpack sync --frozen
```

Read the licence it prints and type `accept`. Gritpack asks again in each new
example folder, so this comes first in each one. For a phone app, add the
`--target` that its README gives.

Without a terminal, as on a build server, read the licence with
`gritpack license show jinn-sdk@1.0.4`, then install with
`gritpack sync --frozen --accept-license`.

If `bosun sync build` stops with `requires accepting its licence`, this step is
what it is waiting for.

### Build and run

```sh
bosun sync build
```

`sync` downloads the SDK named in `gritpack.lock` into `packages/`. `build`
compiles the page, builds the program, runs it and checks what it drew. On a
Mac the program prints:

```
jinn SDK 1.0.4 (build 003c0c557714)
theme: cupertino / light (2 attribute ops)
name: "Ada"
frame: 400x300 written to build/hello-dynamic.ppm
saved 2 times; all checks passed
```

The frame is an image file. To look at it on a Mac:

```sh
sips -s format png build/hello-dynamic.ppm --out build/hello.png
open build/hello.png
```

Every example builds the same way, in its folder: `gritpack sync --frozen` the
first time, then `bosun sync build`.

### Without Bosun

A `bosun.capt` file is a list of ordinary commands, so you can run them
yourself. For `macos/c/hello-c`, from its folder:

```sh
gritpack sync --frozen
SDK=packages/jinn-sdk/aarch64-apple-darwin
$SDK/bin/jinnc build app.xhtml --target c --out build/gen --components $SDK/sdk/share/jinn/components
cc -std=c99 -I $SDK/sdk/include -I build/gen main.c build/gen/app.c \
  -L $SDK/sdk/lib -ljinn -Wl,-rpath,"$PWD/$SDK/sdk/lib" -o build/hello
build/hello $SDK/sdk/share/jinn/fonts build/hello-dynamic.ppm
```

## The examples

New to Jinn? Build `hello-c`, work through lessons 1 to 14 in order, then read
the app closest to what you want to make. Coming from Rust, start with
`hello-rust`.

To see an application with a window, start with the
[time tracker](#a-desktop-app-with-a-window). The other desktop examples open no
window. Each one plays a scripted session of clicks, typing and key presses, draws
every step in memory, checks the result and writes the frames as image files. That
is why they run the same way at a desk and on a build server. The Android and iPhone examples are real apps with
a screen and touch input.

### A desktop app with a window

The time tracker is one application written five times and set up for three
systems. Start the clock when you start a job, stop it when you finish, correct the
entry and copy the timesheet. It shows the event loop, light and dark following the
system, resizing, the clipboard and a saved file.

| | macOS | Linux | Windows |
| --- | --- | --- | --- |
| C | [macOS](macos/c/time-tracker/) | [Linux](linux/c/time-tracker/) | [Windows](windows/c/time-tracker/) |
| C++ | [macOS](macos/cpp/time-tracker/) | [Linux](linux/cpp/time-tracker/) | [Windows](windows/cpp/time-tracker/) |
| Rust | [macOS](macos/rust/time-tracker/) | [Linux](linux/rust/time-tracker/) | [Windows](windows/rust/time-tracker/) |
| C# | [macOS](macos/dotnet/time-tracker/) | [Linux](linux/dotnet/time-tracker/) | [Windows](windows/dotnet/time-tracker/) |
| Oberon | [macOS](macos/oberon/time-tracker/) | [Linux](linux/oberon/time-tracker/) | [Windows](windows/oberon/time-tracker/) |

The source is the same on all three; only the build files differ. The C, C++ and
Oberon versions compile their screen with `jinnc`; the Rust and C# versions build it
from plain elements.

### The course: 14 lessons in C

These follow the lessons in the website's [Learn](https://jinn-ui.com/learn)
section, one idea at a time.

| Lesson | What it is | Source |
| --- | --- | --- |
| lesson-01-first-app | A text field, a button and a line of text | [macOS](macos/c/lesson-01-first-app/) · [Linux](linux/c/lesson-01-first-app/) |
| lesson-02-actions | Two buttons, each with its own handler | [macOS](macos/c/lesson-02-actions/) · [Linux](linux/c/lesson-02-actions/) |
| lesson-03-text-entry | A draft, a check and an accepted value | [macOS](macos/c/lesson-03-text-entry/) · [Linux](linux/c/lesson-03-text-entry/) |
| lesson-04-choices | A checkbox and a switch bound to state | [macOS](macos/c/lesson-04-choices/) · [Linux](linux/c/lesson-04-choices/) |
| lesson-05-keyed-lists | A task list whose rows keep their identity | [macOS](macos/c/lesson-05-keyed-lists/) · [Linux](linux/c/lesson-05-keyed-lists/) |
| lesson-06-tabs | Tabs that keep each field's draft | [macOS](macos/c/lesson-06-tabs/) · [Linux](linux/c/lesson-06-tabs/) |
| lesson-07-dialogs | A dialog that asks before discarding | [macOS](macos/c/lesson-07-dialogs/) · [Linux](linux/c/lesson-07-dialogs/) |
| lesson-08-numbers | A price field that validates exact steps | [macOS](macos/c/lesson-08-numbers/) · [Linux](linux/c/lesson-08-numbers/) |
| lesson-09-sliders | A slider and a button that set one value | [macOS](macos/c/lesson-09-sliders/) · [Linux](linux/c/lesson-09-sliders/) |
| lesson-10-calendar | A calendar for choosing a date | [macOS](macos/c/lesson-10-calendar/) · [Linux](linux/c/lesson-10-calendar/) |
| lesson-11-suggestions | A field that suggests as you type | [macOS](macos/c/lesson-11-suggestions/) · [Linux](linux/c/lesson-11-suggestions/) |
| lesson-12-workspace | Three panes that resize and collapse | [macOS](macos/c/lesson-12-workspace/) · [Linux](linux/c/lesson-12-workspace/) |
| lesson-13-theme-switching | Light and dark at run time | [macOS](macos/c/lesson-13-theme-switching/) · [Linux](linux/c/lesson-13-theme-switching/) |
| lesson-14-notes-app | A complete notes app with search, settings and saved files | [macOS](macos/c/lesson-14-notes-app/) · [Linux](linux/c/lesson-14-notes-app/) |

### Apps and tools in C

| Example | What it is | Source |
| --- | --- | --- |
| hello-c | The C quick start: one page, two components | [macOS](macos/c/hello-c/) · [Linux](linux/c/hello-c/) |
| trip-planner | A weekend away: activity cards, filter chips, a packing list | [macOS](macos/c/trip-planner/) · [Linux](linux/c/trip-planner/) |
| workshop-signup | A registration form with a live booking summary | [macOS](macos/c/workshop-signup/) · [Linux](linux/c/workshop-signup/) |
| home-climate | Heating for a flat, room by room: sliders, ranges, schedules | [macOS](macos/c/home-climate/) · [Linux](linux/c/home-climate/) |
| guest-checkin | A hotel front desk in five languages, one of them right to left | [macOS](macos/c/guest-checkin/) · [Linux](linux/c/guest-checkin/) |
| phone-support-desk | A call desk driven entirely from the keyboard | [macOS](macos/c/phone-support-desk/) · [Linux](linux/c/phone-support-desk/) |
| notebook | A small notebook built around an action sheet | [macOS](macos/c/notebook/) · [Linux](linux/c/notebook/) |
| forms | A contact form with validation and a save that can fail | [macOS](macos/c/forms/) · [Linux](linux/c/forms/) |
| gallery | 71 Core components in eight themes, light and dark | [macOS](macos/c/gallery/) · [Linux](linux/c/gallery/) |
| components | Your own templates, partials and slots, compiled to a static document | [macOS](macos/c/components/) · [Linux](linux/c/components/) |
| todo-c | A to-do list on the bare C interface, without the compiler | [macOS](macos/c/todo-c/) · [Linux](linux/c/todo-c/) |
| todo-rc | The same to-do list as compiled components | [macOS](macos/c/todo-rc/) · [Linux](linux/c/todo-rc/) |
| render | A command-line tool that renders a document to an image | [macOS](macos/c/render/) · [Linux](linux/c/render/) |

### Apps in Rust

These use the `jinn-rs` crate. The crate supports macOS on Apple silicon, Linux
on x86-64, Windows on x64, Android on arm64 and the iPhone; these five examples
are set up for macOS and tested there. The time tracker above is set up for all
three desktops, and the stock count below for both phones. `jinnc` does not
generate Rust, so they build their screens from plain elements.

| Example | What it is |
| --- | --- |
| [hello-rust](macos/rust/hello-rust/) | The Rust quick start |
| [todo-rs](macos/rust/todo-rs/) | A to-do list: one patch per batch of input |
| [notebook](macos/rust/notebook/) | Notes at the keyboard: selection, cut and paste |
| [guest-checkin](macos/rust/guest-checkin/) | A front desk form with validation |
| [trip-planner](macos/rust/trip-planner/) | The weekend away, with a keyed list written by hand |

### Phone apps

The stock count is one application written three times and set up for both phones:
counting what is left in a café's storeroom, with a search, a long list, the
keyboard, safe areas, light and dark, and a count that is saved at every tap.

| | Android | iPhone |
| --- | --- | --- |
| C++ | [Android](android/cpp/stock-count/) | [iPhone](ios/cpp/stock-count/) |
| Rust | [Android](android/rust/stock-count/) | [iPhone](ios/rust/stock-count/) |
| C# | [Android](android/dotnet/stock-count/) | [iPhone](ios/dotnet/stock-count/) |

In each language the application is the same on both phones; only the host, the
part that talks to the phone, differs.

These four are in C, the iPhone ones with a small Objective-C host:

| Example | What it is |
| --- | --- |
| [home-climate](android/c/home-climate/) for Android | The heating screen as an app: touch, keyboard, rotation |
| [watering-round](android/c/watering-round/) for Android | A long list with momentum, light and dark, landscape |
| [trip-planner](ios/objc/trip-planner/) for iPhone | The weekend away as an app: touch, safe areas, rotation |
| [shopping-list](ios/objc/shopping-list/) for iPhone | Typing, a long list, light and dark |

## How it works

Jinn is a library behind a C interface. Your application owns the window, the
event loop and the clock; Jinn holds a document, lays it out, draws it to an
image in memory and turns the input you feed it into events. A compiler,
`jinnc`, turns pages and components into C that you build with your own code.

## Learn more

- [Get started](https://jinn-ui.com/docs/start), the guided lessons in
  [Learn](https://jinn-ui.com/learn) and the
  [documentation](https://jinn-ui.com/docs) are on <https://jinn-ui.com>.
- The reference manual comes with the SDK. After `bosun sync` it is in each
  example under `packages/jinn-sdk/<target>/sdk/share/doc/jinn/`.

## Licence

Two licences apply, to two different things.

**The examples in this repository are under the [MIT licence](LICENSE).** Copy
them, change them and use them in your own work. The one exception is the Noto
Sans Arabic font in the two C `guest-checkin` examples, which is under the SIL
Open Font License 1.1 (`OFL.txt` beside it).

**The Jinn SDK they download is not open source.** The libraries, the compiler
and the components are proprietary, under the Frogfish Community License 1.0.
It is free for personal, educational and open-source use, and for evaluation:
an organisation may evaluate for up to 90 days, not in production. Commercial
use needs a commercial licence; write to `legal@frogfish.io`.

The MIT licence on an example gives you no right to use the SDK. The SDK's
licence text and a guide to it are in the package, as `LICENSE` and
`LICENSING.md` under `packages/jinn-sdk/<target>/`. That text is what binds;
this section is a summary.
