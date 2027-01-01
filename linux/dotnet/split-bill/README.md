<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Start here: split a bill in C#, on Linux

![A window with a total, sliders for the tip and the number of people, and what each person pays](../../../docs/images/split-bill.png)

A small desktop program with a real window. Type a total and drag the sliders: what each
person pays follows as you go.

The same program in other languages: [C](../../c/split-bill/) · [C++](../../cpp/split-bill/) · [Rust](../../rust/split-bill/) · [Oberon](../../oberon/split-bill/)

## Run it

You need an x86-64 machine with glibc 2.35 or later and a desktop session. On an X11 desktop the window also needs the `libxkbcommon-x11` library (`libxkbcommon-x11-0` on Ubuntu), and the .NET 10 SDK.

Once, in this folder, install the SDK and
[accept the SDK's licence](../../../README.md#before-your-first-build):

```sh
gritpack sync --frozen
```

Then build the program and open its window:

```sh
bosun sync build run
```

After that, `dotnet build/app/split-bill.dll` opens it again, from this folder.

## Read it

**The screen is [page.xml](page.xml)**: a field, two sliders and the answer, with the
SDK's own style.

**The application is `Split`, at the top of [Program.cs](Program.cs)**, and the loop at
the end of `Main`. The program remembers the three values, listens for `Input` events from
the field and the sliders, and sets three texts. Jinn redraws only what changed.

The rest opens a window and finds the elements. You can keep it as it is.

## Change something

Change `max="30"` in `page.xml` to `50`, or the sizes in `app.css`.

Then run `bosun build run`.

## The files

| File | What it is |
| --- | --- |
| `page.xml` | The screen. |
| `app.css` | Its layout. |
| `Program.cs` | The sum, the window and its loop. |
| `SplitBill.csproj`, `nuget.config`, `gritpack.toml` | The packages it uses. |
| `bosun.capt` | The build, as a list of ordinary commands. |

Next: the [time tracker](../time-tracker/) is a complete application in C#, with a
list, a clock, the clipboard and a file.
