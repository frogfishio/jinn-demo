<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 14: Fieldnotes, a complete notes app

Navigation, editing, search, preferences and JSON persistence in one small
application: a list of notes beside an editor, a search box and a Starred
filter, a settings screen, a delete that asks first, and a notebook that is
saved to a file and comes back when the program is opened again. The same page
turns into a list-then-editor journey on a narrow surface.

This is the C version of the tutorial lesson of the same name. The tutorial
program opens a window; this one is **headless**, like every program in this
repository: `main.c` scripts the input, renders offscreen at two sizes and
checks the result. There is no window.

## What it teaches

- **The shape of an application.** The notebook (`notebook.c`) owns the saved
  data and its rules. The handlers (`handlers.c`) accept an intent, change the
  notebook or the navigation, and call one function, `notes_project`, that copies
  the result into the page's typed state. Controls send semantic events; nothing
  in C builds markup. This is the loop of `first-application.md` at the size of
  a real program.
- **State that is projected, not shared.** The page declares plain state
  (`@state rows: list of note_row`, `title`, `body`, `view`, `dirty`, ...) and
  the handlers set it with the generated setters. A setter given the value the
  field already holds does nothing, so projecting after every event is cheap and
  never rewrites a field the user is typing in.
- **Keyed rows survive a rebuilt list.** `notes_project` clears the row list
  and pushes it again from the model on every turn; the rows are keyed
  (`@for (note of rows) key (note.id)`), so each keeps its document node while
  only changed text is patched. The session checks it: the note's row is the
  same node before and after the note's title and body were edited.
- **Drafts that stay with each note.** Edits go straight into the in-memory
  notebook, so moving to another note and back loses nothing. They live in
  memory until **Save all** writes the notebook; the status next to the button,
  and its disabled state, follow the `dirty` flag.
- **Two views, one page.** `@if (view == "settings") { ... } @else { ... }`
  swaps the settings screen for the notes view, and the same mounted panes are
  arranged by one `@media (max-width: 680px)` rule set: the width passed to
  `jinn_renderer_render` is the viewport. The session resizes the same page to
  390x844 and back, and checks that controls are inside the surface and at least
  44 px tall, and that the hidden pane has no box (`jinn_renderer_node_rect`
  reports not found for an element under `display: none`).
- **A modal confirmation.** `kit-dialog` opens from `confirm_delete`; both its
  `close` (Escape) and the Keep note button reach one handler.
- **Settings through components.** `kit-switch` (no `id` of its own, so a
  wrapper with an `id` and a click on its label), `kit-checkbox` (its `id` is on
  the native input), and the page's colour scheme taken from state
  (`data-scheme="{{ scheme }}"`), with `jinn_kit_apply_theme` having nothing left
  to change.
- **Persistence and JSON in plain C99.** The files `json.c`, `storage.c` and
  `notebook.c` use only the C standard library and know nothing about jinn:
  - `json.c` is a strict reader (RFC 8259: no trailing commas, no leading zeros,
    valid UTF-8, escapes and surrogate pairs decoded, depth limit, repeated
    member names refused, ids held exactly as `uint64_t`) and a small writer.
    Errors say where they are (`line 2, column 7: ...`).
  - `storage.c` loads and validates the notebook. **Only a missing file starts a
    new notebook**; an unreadable file or invalid JSON is an error and the file
    is never touched. It saves by writing `<file>.tmp`, flushing and checking it,
    and renaming it over the notebook, so a failed save leaves the last saved
    notebook as it was and the changes stay in memory.
  - `notebook.c` holds the rules: ids are never reused (`next_id`), a file with a
    repeated, zero or too large id is refused, search ignores case and surrounding
    spaces and looks in titles and bodies.
  - The session also checks these directly (26 checks on malformed JSON, UTF-8,
    escapes, round trips, invalid notebooks and search), then runs them
    again through the real application.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: typed state, the note list, the editor, settings, the dialog. |
| `app.css` | Panes, selected rows, density, the dark surfaces and the narrow layout. |
| `handlers.h`, `handlers.c` | The handlers, the `Notes` struct (what is only about the moment: the open note, the search, a pending delete) and `notes_project`. |
| `notebook.h`, `notebook.c` | The data and its rules. Plain C99. |
| `json.h`, `json.c` | The JSON reader and writer. Plain C99. |
| `storage.h`, `storage.c` | The notebook file: load, validate, save. Plain C99. |
| `main.c` | The harness (as in the other lessons, with a viewport that can change and a session that can be closed and opened again over the same file) and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## The session

`main.c` opens the app on a file that does not exist (so: the welcome notes,
unsaved) and then:

1. Edits the first note, switches notes and back, stars it, saves, and reads the
   file back.
2. Adds a note, searches (`MoUnTaIn` finds a title and a body), applies Starred,
   finds nothing, and clears the search.
3. Opens Settings, turns on dark appearance and compact rows and turns off
   previews, saves, **closes the program and opens it again**: notes and
   settings are back, nothing is unsaved.
4. Deletes a note: Keep note, then Escape, then Delete note. Points the app at a
   path that cannot be written, saves (the changes and the old file are kept and
   the error is shown), points it back, saves again, reopens. Ids are not reused.
5. Resizes to 390x844: list, then editor, search with an empty result, Settings
   and back, save, reopen, and back to 1100x760 with the text intact.
6. Deletes every note of another file, saves, reopens: an empty notebook stays
   empty and invites a first note (which gets the next id).
7. Loads a file that is not JSON: an error, and the file is exactly as it was.

It writes ten frames (`build/out-dynamic/NN-<step>.ppm`, binary PPM) and its
notebook files into the same output directory; nothing outside `build/` is
touched. A failed check is printed as `FAIL: ...` and the exit status is 1.

## Build and run

```sh
bosun sync build
```

`sync` installs the SDK recorded in `gritpack.lock` (`@frogfish/jinn-sdk`, from the private Gritpack hub, profile `frogfish`) into `packages/` and verifies it; there is no fallback to any other SDK. The Core components, fonts and stylesheet are read in place from that SDK. `build` compiles the page with its `jinnc`, checks the generated C as C++17 (syntax only), builds the program against `libjinn.dylib` and `libjinn.a`, runs both and compares their frames. The generated C goes to `build/gen/` and is rebuilt on every run; do not check it in.

## Expected output

The transcript lists each input, the events it produced (raw pointer, key,
focus and blur events are left out), the frames written, and ends with the
summary:

```
jinn SDK 1.0.0-preview.1 (build ...)
opened: cupertino / light, 3 notes, 1100x760
> check the JSON reader, writer and notebook storage
...
> close and open again
opened: cupertino / dark, 4 notes, 1100x760
...
169 frames rendered, 10 written, 6 sessions; 98 checks, 0 failed; all checks passed
...
PASS: 19 passed, 0 failed, 0 could not be judged
```

## Where to read more

These chapters are in the SDK, under `sdk/share/doc/jinn/`:

- `first-application.md`: the loop this program grows from.
- `template-language.md`: `@type`, `@state`, `@if` and `@for ... key`, bindings,
  `j:class-<name>`, formatters (`plural`), `@style`.
- `generated-c.md`: the list functions (`app_rows_clear`, `app_rows_push`), the
  setters and the handler signatures, including the argument `select(note.id)`
  passes.
- `components.md`: `kit-button`, `kit-text-field` (`kind="search"`),
  `kit-textarea`, `kit-checkbox`, `kit-switch` and `kit-dialog`.
- `css-rules.md` (`@media`) and `css.md`.
- `protocol.md`: the event JSON and the node JSON the checks read.
- `troubleshooting.md`: where to click a checkbox or a switch, replacing a field's
  text, and why values arrive as text.

## Things to know

- Handlers receive the notebook through the `user` pointer given to `app_new`
  (`&L->notes`); the page never sees the file or the notebook, only the state
  `notes_project` sets.
- The page's `data-scheme` is bound to state, so the saved "dark" setting is in
  the first patch when the program opens; `jinn_kit_apply_theme` then changes
  nothing (the session checks that it reports zero changes).
- `kit-switch` has no `id` prop: the page wraps it in `<div id="dark-setting">`
  and the session clicks the `label` inside. `kit-checkbox` puts its `id` on the
  native input, which a click at its centre reaches.
- A click that has to reach an element inside a scroll container is preceded by
  `jinn_renderer_scroll_into_view_json` and a render, so the rectangle used for
  the click is where the element now is.
- Save writes `<file>.tmp` and renames it. The name is fixed, so two programs
  saving the same notebook at once are not supported.

## What was left out, and why

- **The window and the platform presentations.** The tutorial program runs in a
  native window, with a theme option, and captures five platform presentations.
  This program is headless and uses one theme (`cupertino`, with a dark scheme).
  Nothing here is a claim about other platforms.
- **The notebook's default location.** The tutorial program stores the notebook
  under the user's data directory, with options to choose a file. Here the
  program uses a file in its output directory, so running it never touches
  anyone's notes; an application that wants a per-user path chooses it (a path
  is just the string given to `notes_open`).
- **Creating the folder, `fsync` and an unmistakably unique temporary name.**
  None is in the C standard library. The folder must exist; the save is
  "write, flush, check, rename", not a power-failure guarantee; and on a system
  where `rename` will not replace an existing file the save needs the platform's
  replace call.
- **Case-insensitive search beyond ASCII.** `notebook.c` ignores ASCII case. Full
  Unicode case folding needs tables the C library does not have.
- **Input method composition.** The session feeds committed text, as the other
  lessons do.

## Make it yours

Derive a word count from the open note's body in `notes_project`, add a typed
page state for it, and show it in the editor's footer.
