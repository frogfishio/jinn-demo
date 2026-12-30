<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Notebook: notes at the keyboard

A garden club's notebook: a list of notes beside an editor with a title field
and a text area. Move through the notes with the arrow keys, type at the end of
a note, select a line, cut it and paste it at the top, rename the note, and
start a new one.

This program is **headless**, like all the desktop examples here:
`src/main.rs` plays the session at the keyboard, renders offscreen and checks
the notes and the document after each step. There is no window.

## What it teaches

- **Text editing belongs to the renderer.** Caret, selection, Shift+Home,
  `Renderer::cut`, `paste` and `select_all` all happen inside the renderer; the
  program never sees keystrokes as edits. It hears `input` events that carry a
  control's whole value, and keeps the note.
- **The clipboard is the host's.** `cut` and `selected_text` hand the text to
  the program, and `paste` takes text from it; the library has no clipboard of
  its own.
- **Keyboard navigation in a list.** `selection-navigation="vertical"` on the
  list makes ArrowUp/ArrowDown, Home and End move focus between the notes'
  buttons, wrapping at the ends, and activate the button reached; the program
  opens a note on `activate`, whether it came from a click or a key.
- **Loading a note into the editor.** Writing the title field's `value` and the
  text of the textarea's text node (which the program created) makes both
  controls take the open note's text, whatever was typed before.
- **Live labels.** Typing a title updates the note's button in the list on
  every `input`.
- **Focus by request.** **New note** moves focus to the title with
  `Renderer::request_focus`; Tab moves on to the text area.

## The files

| File | What it is |
| --- | --- |
| `page.xml` | The screen: the list (empty) and New note beside the editor and a status line. |
| `app.css` | The program's own rules, placed after the kit's. |
| `src/notebook.rs` | The notes, the list's nodes, and the event handling that patches the page. |
| `src/main.rs` | The scripted session and its checks. |
| `src/screen.rs` | The headless harness, with key presses that hold modifiers. |
| `Cargo.toml`, `Cargo.lock` | The package; its one dependency, `jinn-rs =1.0.4`, locked. |
| `.cargo/config.toml` | The `gritpack` registry, `JINN_SDK_DIR` and the rpath to `libjinn.dylib`. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK the crate links. |
| `bosun.capt` | `sync`: installs the SDK, fetches the crates; `build`: clippy, both link modes, frame comparison. |

## The session

1. Opens with Seed swap in the editor: "Seed swap · 2 lines · 7 words".
2. Clicks the first note and presses ArrowDown three times and End: Compost
   rota, Spring planting, Seed swap (wrapped), Spring planting. Focus is on the
   last note's button and the editor shows its text.
3. Clicks into the text, selects all and presses ArrowRight (to the end), types
   a new line: "Net the brassicas."
4. Shift+Home selects that line; cuts it, Backspace removes the empty line,
   select all and ArrowLeft go to the start, and the line is pasted at the top.
5. Renames the note "Spring jobs": the list follows.
6. Opens Seed swap and back: the editor shows the edited text from the notes.
7. **New note**: focus is in the title. Types "Pond", Tab, types its text.

18 checks run. Four frames are written to `build/out-<mode>/NN-<step>.ppm`
(900x560, binary PPM).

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
frame: 900x560 -> 01-open.ppm
> ArrowDown x3, End: ["Compost rota", "Spring planting", "Seed swap", "Spring planting"]
frame: 900x560 -> 02-keyboard.ppm
> moved "Net the brassicas." to the top
frame: 900x560 -> 03-edited.ppm
> new note
frame: 900x560 -> 04-new-note.ppm
note: Seed swap
note: Compost rota
note: Spring jobs
note: Pond
19 renders, 4 frames written; 18 checks, 0 failed
all checks passed
```

A failed check is printed as `FAIL: ...` with what was expected and what was
found, and the exit status is 1.

## Things to know

- The session moves the caret with select all plus ArrowRight or ArrowLeft;
  it does not rely on platform shortcuts such as Cmd+ArrowDown.
- The program does not write the title's `value` while the user types in it:
  that would make the field take the document's value again mid-edit. It
  writes `value` only when another note is opened.

## Why there are no components

The C notebook ([macos/c/notebook](../../c/notebook/)) and lesson 14 are built from compiled
components (`block-action-sheet`, `kit-textarea`, keyed `@for` lists) with
`j:on-*` handlers. The SDK's `jinnc` writes static
documents, C or Oberon, not Rust, so those are
not available from Rust. Here the list, the fields and the editor are plain
elements wearing the kit's classes, driven through the document API.

## Make it yours

Add a **Delete** button that removes the open note's row (its ids are then
retired) and opens its neighbour, or a search field that hides the notes whose
title does not match.
