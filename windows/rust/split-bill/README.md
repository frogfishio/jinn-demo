<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Start here: split a bill in Rust, on Windows

![A window with a total, sliders for the tip and the number of people, and what each person pays](../../../docs/images/split-bill.png)

A small desktop program with a real window. Type a total and drag the sliders: what each
person pays follows as you go.

The same program in other languages: [C](../../c/split-bill/) · [C++](../../cpp/split-bill/) · [C#](../../dotnet/split-bill/) · [Oberon](../../oberon/split-bill/)

## Run it

You need Windows 10 or 11 on x64 and Visual Studio 2022 or its Build Tools, with the C++ workload, and Rust with Clippy.

Once, in this folder, install the SDK and
[accept the SDK's licence](../../../README.md#before-your-first-build):

```bat
gritpack sync --frozen
```

Then build the program and open its window:

```bat
bosun sync build run
```

After that, `cargo run` opens it again, from this folder.

## Read it

**The screen is [page.xml](page.xml)**: a field, two sliders and the answer, with the
SDK's own style.

**The application is `split`, at the top of [src/main.rs](src/main.rs)**, and the loop at
the end of `main`. The program remembers the three values, listens for `Input` events from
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
| `src/main.rs` | The sum, the window and its loop. |
| `Cargo.toml`, `.cargo/config.toml`, `gritpack.toml` | The packages it uses. |
| `bosun.capt` | The build, as a list of ordinary commands. |

Next: the [time tracker](../time-tracker/) is a complete application in Rust, with a
list, a clock, the clipboard and a file.
