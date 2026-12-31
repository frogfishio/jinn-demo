<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Time tracker in Oberon, for Windows

A desktop application with a real window. Pick a client, say what you are doing
and press **Start**; the clock runs until you press **Stop**. Finished work
becomes an entry that you can correct in steps of five minutes, remove, and copy
as a timesheet for an email or an invoice. The entries are kept in a text file.

The same application in other languages: [C](../../c/time-tracker/) · [C++](../../cpp/time-tracker/) · [Rust](../../rust/time-tracker/) · [C#](../../dotnet/time-tracker/)

## What it teaches

- **A page compiled to Oberon.** `jinnc` turns `page/app.xhtml` into the modules
  `App`, `App.State` and `App.Types`. The page names its handlers; you write them in
  `App.Handlers` (`OnToggle`, `OnMore`, ...), changing the page through the setters
  of `App.State`. The next flush sends exactly what changed.
- **The loop is yours.** `Tracker.Turn` is all of it: show what changed, wait for the
  window, handle events. While a job runs, the wait ends after 250 ms so the clock
  moves; otherwise it has no limit, and an idle program uses no processor time.
- **Calling C.** `Jinn.Api` declares the library's functions and comes with the SDK.
  The window's few functions are declared by hand in `src/Window.ob`.
- **Linking DLLs.** The build names the import libraries of `jinn.dll` and
  `jinn_window.dll` and copies both DLLs beside the program.
- **It follows the system.** The kit draws the Windows look (`fluent`), and when the
  system goes light or dark, the window tells the program, which applies the theme
  again. `app.css` uses the kit's colour variables, so it needs no dark version.
- **A clock you can move.** The check gives `Time` a simulated clock, so 25 minutes
  of work take no time.

## The files

| File | What it is |
| --- | --- |
| `page/app.xhtml`, `page/app.css` | The screen, its state and the names of its handlers; its own styles. |
| `src/Main.ob` | The command line. |
| `src/Tracker.ob` | The page in its window, and the loop. |
| `src/App/Handlers.ob` | What the user can do. |
| `src/Entries.ob` | The entries, their file and their text form. |
| `src/Window.ob` | The window functions this program uses. |
| `src/Check.ob` | The session `--check` plays. |
| `gen/` | Written by the build; do not edit it or check it in. |
| `gritpack.toml`, `gritpack.lock` | The exact compiler and libraries this example builds with. |
| `sdk/` | The Jinn SDK as a package of its own; see below. |
| `bosun.capt` | `sync`: installs all of that; `build`: builds the program and runs its check. |

## Build and run

You need Windows 10 or 11 on x64, and Gritpack 1.2.94 or later. The Oberon
compiler is one of the packages the example installs; there is nothing else to set up.

First run this here and
[accept the licences](../../../README.md#before-your-first-build):

```bat
gritpack sync --frozen
gritpack sync --frozen --path sdk
```

Then:

```bat
bosun sync build
```

This opens the window for a moment, because the build ends with the check below.
To use the application:

```bat
build\time-tracker.exe sdk\packages\jinn-sdk\x86_64-pc-windows-msvc\sdk\share\jinn\fonts timesheet.txt
```

The last argument is the file that keeps your entries; it is created when the
first job ends. Closing the window while the clock runs ends the job and keeps it.

## Why the SDK has its own folder

The Oberon 1.4.1 compiler for Windows stops with `expected a self-contained static
archive` when the project it builds depends on the Jinn SDK. So `sdk/` is a small
Gritpack package that installs the SDK, and the build names the libraries it needs
from there. On macOS and Linux the SDK is an ordinary dependency.

## The check

With `--check` the program plays a short session in its own window, on a simulated
clock: two jobs, a correction, a removal, and a reload of the file. It starts
without entries, overwrites the file it is given, and leaves your clipboard alone.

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
