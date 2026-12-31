<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Time tracker in Rust, for Linux

A desktop application with a real window. Pick a client, say what you are doing
and press **Start**; the clock runs until you press **Stop**. Finished work
becomes an entry that you can correct in steps of five minutes, remove, and copy
as a timesheet for an email or an invoice. The entries are kept in a text file.

The same application in other languages: [C](../../c/time-tracker/) · [C++](../../cpp/time-tracker/) · [C#](../../dotnet/time-tracker/) · [Oberon](../../oberon/time-tracker/)

## What it teaches

- **The loop is yours.** `Tracker::turn` is all of it: show what changed, wait for the
  window, handle events. While a job runs, the wait ends after 250 ms so the clock
  moves; otherwise it has no limit, and an idle program uses no processor time.
- **Plain elements and patches.** `jinnc` does not generate Rust, so the program
  finds its nodes once (`View::find`) and changes them with a `Patch`. A row keeps
  its nodes: correcting a time rewrites one text, and the button keeps the focus.
- **Ids are the program's.** Every new node gets its id from one `Ids`; the
  library never picks one.
- **It follows the system.** The kit draws the GNOME look (`adwaita`), and when the
  system goes light or dark, the window tells the program, which applies the theme
  again. `app.css` uses the kit's colour variables, so it needs no dark version.
- **It resizes.** The list takes the free height and scrolls; a narrow window
  stacks the two fields.
- **The clipboard**: `jinn_window_set_clipboard`, through `jinn::sys`: the crate has no safe call for it yet.

## The files

| File | What it is |
| --- | --- |
| `page.xml` | The screen, in plain elements with the kit's classes. |
| `app.css` | The application's own rules, after the kit's. |
| `src/entries.rs` | The entries, their file and their text form; no UI. |
| `src/tracker.rs` | The application: window, loop, state and patches. |
| `src/check.rs` | The session `--check` plays. |
| `src/main.rs` | The command line. |
| `Cargo.toml`, `Cargo.lock`, `.cargo/config.toml` | The `jinn-rs` crate, its registry and where the SDK is. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: builds the program and runs its check. |

## Build and run

You need an x86-64 machine with glibc 2.35 or later and a desktop session. On an X11 desktop the window also needs the `libxkbcommon-x11` library (`libxkbcommon-x11-0` on Ubuntu); and a C compiler (`cc`, for linking) and Rust with Clippy.

First run `gritpack sync --frozen` here and
[accept the SDK's licence](../../../README.md#before-your-first-build). Then:

```sh
bosun sync build
```

This opens the window for a moment, because the build ends with the check below.
To use the application:

```sh
target/debug/time-tracker packages/jinn-sdk/x86_64-unknown-linux-gnu/sdk/share/jinn/fonts timesheet.txt
```

The last argument is the file that keeps your entries; it is created when the
first job ends. Closing the window while the clock runs ends the job and keeps it.

## The check

With `--check` the program plays a short session in its own window, on a clock it
can move forward: two jobs, a correction, a removal, and a reload of the file. It
starts without entries, overwrites the file it is given, and leaves your clipboard
alone.

```
ok   starts without entries
ok   Enter starts the clock
ok   the clock shows 25 minutes
...
ok   the timesheet reads right
all checks passed
```

A failed check is printed as `FAIL` and the exit status is 1. The check needs a
desktop session, because it opens a window.
