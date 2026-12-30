<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# todo-rs: a to-do list on the document API

Today's to-do list: type a task and press Enter (or click **Add**), tick tasks
off, remove them with their × button, and watch the count. The fixed parts of
the screen are Jinn XML (`page.xml`); every row, count and status line is
created and changed by the program with patches.

This program is **headless**, like all the desktop examples here:
`src/main.rs` scripts the input, renders offscreen and checks the document
after each step. There is no window.

## What it teaches

- **A model and one patch per batch of input.** `TodoList` in `src/todo.rs`
  holds the tasks. `handle` drains the events of the last input and builds a
  single `Patch` from all of them; the document applies it whole or not at all.
- **Form submit as the one way in.** Enter in the field and a click on **Add**
  both submit the form; the program acts on the `submit` event only and reads
  the title from its `(name, value)` pairs. It then writes `value=""` on the
  field, which empties it for the next task.
- **Checkbox state.** A checkbox reports `input` with `"true"` or `"false"`. The
  program records the state in the document too (`checked=""` and the row's
  `task--done` class), so the document says what the user sees.
- **Client-allocated ids that are never reused.** Every row's nodes come from
  one `Ids` source. Removing a row retires its ids for the life of the
  document: the session tries to create a node with a removed id and checks
  that the library refuses the patch (`ErrorKind::PatchRejected`, code
  `id_retired`) and leaves the revision unchanged. The next task gets ids
  above every earlier one.

## The files

| File | What it is |
| --- | --- |
| `page.xml` | The screen: heading and count badge, the new-task form, an empty list, a status line. |
| `app.css` | The program's own rules, placed after the kit's. |
| `src/todo.rs` | The tasks, the row nodes, and the event handling that patches the page. |
| `src/main.rs` | The scripted session and its checks. |
| `src/screen.rs` | The headless harness: fonts, kit, theme, rendering, input, PPM frames, checks. |
| `Cargo.toml`, `Cargo.lock` | The package; its one dependency, `jinn-rs =1.0.4`, locked. |
| `.cargo/config.toml` | The `gritpack` registry, `JINN_SDK_DIR` and the rpath to `libjinn.dylib`. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK the crate links. |
| `bosun.capt` | `sync`: installs the SDK, fetches the crates; `build`: clippy, both link modes, frame comparison. |

## The session

1. Opens with three tasks: "3 of 3 left".
2. Types "Buy stamps" and presses Enter; types "Call the plumber" and clicks
   **Add**. Five rows, and the last title is exactly "Call the plumber" (the
   field was emptied in between).
3. Presses Enter in the empty field: nothing is added; the status line says
   why.
4. Ticks "Return library books", ticks and unticks "Buy stamps": "4 of 5 left";
   the ticked row carries `task--done` and its box `checked=""`.
5. Removes "Book the car service": its row is gone from the document.
6. Tries to reuse the removed row's id: refused with `id_retired`.
7. Adds "Post the parcel", whose ids are all fresh.

19 checks run. Four frames are written to `build/out-<mode>/NN-<step>.ppm`
(480x480, binary PPM).

## Build and run

First run `gritpack sync --frozen` here and
[accept the SDK's licence](../../../README.md#before-your-first-build).

```sh
bosun sync build
```

`sync` installs the SDK recorded in `gritpack.lock` into `packages/`, verifies
it and fetches the crates in `Cargo.lock` from the public Cargo registry
`gritpack` (no account or token is needed). `build` runs
clippy with warnings denied, builds and runs the program against
`libjinn.dylib`, then with the `static` feature against `libjinn.a` (in
`target/static/`), and checks that both runs wrote the same frames.
The [hello-rust](../hello-rust/) README explains `JINN_SDK_DIR` and the rpath.

## Expected output

```
jinn SDK 1.0.4 (build 003c0c557714)
frame: 480x480 -> 01-start.ppm
> added two tasks
frame: 480x480 -> 02-added.ppm
> ticked Return library books; ticked and unticked Buy stamps
> removed Book the car service
frame: 480x480 -> 03-ticked-removed.ppm
reusing node 42: id_retired
frame: 480x480 -> 04-final.ppm
[ ] Water the tomatoes
[x] Return library books
[ ] Buy stamps
[ ] Call the plumber
[ ] Post the parcel
14 renders, 4 frames written; 19 checks, 0 failed
all checks passed
```

A failed check is printed as `FAIL: ...` with what was expected and what was
found, and the exit status is 1.

## Things to know

- The list's rows have no `id` attributes: the program clicks them by the node
  ids it created, which it keeps in `Row`.
- `remove_attribute` fails a whole patch if the attribute is absent, so
  `set_done` only writes when the state really changes.

## Why there are no components

The C to-do examples ([macos/c/todo-c](../../c/todo-c/) on the bare API, [macos/c/todo-rc](../../c/todo-rc/) with
compiled components) show the two levels available to C. Rust has only the
first: the SDK's `jinnc` writes static documents, C or Oberon, not Rust, so components and
`j:on-*` handlers are not available here. The kit's stylesheet and class names
(`btn`, `badge`, `field__input`) still style the plain elements.

## Make it yours

Add a "Clear done" button that removes every ticked row in one patch, or keep
the done tasks at the bottom by moving their rows with `Patch::insert`.
