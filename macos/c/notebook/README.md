<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Notebook: a note-bound action sheet

A garden club's small notebook: read a note, open **Note actions** to pin it or
move it to the archive, and bring it back later with its text and its pin.

The page (`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`)
holds a small notebook model, supplies the handlers the page declares and drives
a headless session. There is no window. (Lesson 14 is a different, larger
notes app; this one is about one component, the action sheet, in a real task.)

## What it teaches

- `block-action-sheet` (a Core block, `@include("jinn:core/native")` for its `block_action` row type): a trigger button that opens a sheet of action buttons with Cancel. It has no controller header; the application owns its state, as the manual's "The application's part" says: set `open` after `more`, clear it after `close` or after handling `invoke`.
- The `revision` prop comes back on `invoke`. The model bumps it whenever the offered actions are replaced and refuses an `invoke` whose note id or revision is no longer current, so a choice stays attached to the note it was offered for.
- Pinning and archiving are independent: pin changes the order (a pinned note sorts first in its view), archive changes membership. That is what makes restoring reversible.
- A keyed list of rows, a one-element list as a conditional "reader" (`note_view`), and `kit-badge` for **Pinned** and **Open**.
- Moving focus after an action with the `focus-target` attribute of `<main>`: the application writes an element id, and clears it once that element has focus.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: reset bar, view buttons, the note list, the reader and its action sheet. |
| `app.css` | The page's own style. |
| `main.c` | The notebook model, the handlers, the harness and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## The session

`main.c` opens Garden meeting notes, cancels and then Escapes the sheet (nothing
changes), pins the note (it moves to the front), archives it (the reader falls
back to Seeds), reads it in Archive, makes a stale choice that is refused,
restores it, returns to Notebook (first, pinned, text intact) and presses
**Reset example**. It renders offscreen at 1200x640 and writes seven frames
(`build/out-dynamic/NN-<step>.ppm`). A failed check is printed as `FAIL: ...`
and the exit status is 1.

## Build and run

First run `gritpack sync --frozen` here and
[accept the SDK's licence](../../../README.md#before-your-first-build).

```sh
bosun sync build
```

`sync` installs the SDK recorded in `gritpack.lock` (`jinn-sdk` 1.0.4, from the
public Gritpack hub, `get.gritpack.org`; no account or login is needed) into
`packages/` and verifies it. The Core components, fonts and stylesheet are read
in place from that SDK.

`build` compiles the page with the SDK's `jinnc`, checks the generated C as
C++17 (syntax only), builds the program with `-std=c99 -Wall -Wextra -Werror
-pedantic` against `libjinn.dylib` and again against `libjinn.a`, runs both and
compares their frames. The generated C goes to `build/gen/` and is rebuilt on
every run; do not check it in.

## Expected output

The transcript lists each input and the events it produced, then the frames
written. Shortened, for the shared-library build, with Bosun's verdict last:

```
jinn SDK 1.0.4 (build 003c0c557714)
theme: cupertino / light (0 attribute ops)
frame: 1200x640 -> 01-start.ppm
> click #book-meeting-open
...
54 frames rendered, 7 written; 52 checks, 0 failed; all checks passed
...
PASS: 17 passed, 0 failed, 0 could not be judged
```

## Things to know

- The sheet is a `kit-dialog` inside the block: its open state is the `open` attribute on `#book-actions-dialog`. Its ids are `book-actions-trigger`, `book-actions-action-<id>` and `book-actions-cancel`.
- A record type may not share a name with a state field in C (`@state book_view` and `@type book_view` both become `app_book_view`), so the types here are `note_row` and `note_view`.
- A generated record constructor takes every field (`app_block_action_new(id, label, primary, overflow, disabled, destructive)`).
- Escape on the open sheet arrives as the sheet's `close` (the same handler as Cancel).
- The harness at the top of the second half of `main.c` is the same in every example so each file stands alone.
- The page has one layout; it does not rearrange itself on a narrow surface.
