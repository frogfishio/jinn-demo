<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 11: Find a favourite fruit

A query field over a small fruit catalogue: filter as you type, explore the choices, then accept one. The accepted choice stays distinct from the current query.

This is the C version of the tutorial lesson of the same name. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.
It is also a worked use of the Kit controller in `jinn_kit_suggestions.h`: the
controller is the behaviour, the component only draws and reports input.

## What it teaches

- `kit-autocomplete` shows the query and a popup of rows and emits `change` (the query), `navigate` (ArrowDown, ArrowUp, or Enter while the list is open), `select` (a row was pressed) and `close` (Escape or a press outside); `j:on-change`, `j:on-navigate`, `j:on-select` and `j:on-close` give them to `app_on_edit`, `app_on_navigate`, `app_on_choose` and `app_on_dismiss`.
- The behaviour is one `jinn_kit_suggestions` (`init` ... `free`, once) and a catalogue of `jinn_kit_choice` (key, value, label, disabled). `jinn_kit_suggestions_edit` opens and filters, `_key` and `_choose` move the active row or report an explicit selection (`committed`), `_close` closes, `_reconcile` drops an active key that is gone, `_visible` says which choices are rows.
- `project` copies the controller into the page: `query` into `draft`, `open` into `showing`, `active`, the active element id from `jinn_kit_suggestions_active_id` (malloc-owned) and one `kit_suggestion` per visible choice with the id from `jinn_kit_suggestion_id`.
- Exploring (the arrows) accepts nothing; only an explicit selection sets `selected`. After one, the field holds the choice's value (`APL`), not its label.
- The row type `kit_suggestion` is the SDK's. `build.sh` links the SDK's schema directory into `build/sdk-types` and the page includes `suggestions.xhtml` from it.
- The session also uses the controller on its own: a disabled choice is skipped and cannot be chosen, `_clone` is a deep copy, a combobox with custom values accepts `kiwi`, provided results are not filtered a second time.

## The session

The session types `ap` (two rows), moves the active row with ArrowDown and ArrowUp, accepts Apple with Enter, reopens the list, closes it with Escape, finds no match for `zz`, types `p` and presses the Plum row by the id the controller gives it, checking the state after each step. It renders offscreen at 900x520 and writes a few
frames (`build/out-dynamic/NN-<step>.ppm`, binary PPM). A failed check is
printed as `FAIL: ...` and the exit status is 1.

| File | What it is |
| --- | --- |
| `app.xhtml` | The page. |
| `app.css` | The page's own style. |
| `main.c` | The handlers, the harness (the same in every lesson) and the scripted session with its checks. |
| `build.sh` | Runs `jinnc`, builds with `cc` against the SDK, runs both link modes. |
| `build/sdk-types` | Created by `build.sh` (a link, never checked in) to the SDK's schema directory, so the page can include the SDK's own row type. |

## Build and run

```sh
export JINN_SDK_DIR=/path/to/jinn-sdk-1.0.0-preview.1-macos-arm64
sh build.sh            # both link modes; or: sh build.sh dynamic | static
```

The Core components, fonts and stylesheet are read in place from the SDK. The
generated C goes to `build/gen/` and is rebuilt on every run; do not check it
in. The script also compiles the generated C as C++17 (syntax only), and for
`both` checks that the dynamic and static runs wrote the same transcript and
the same frames.

The page's `@include` is resolved relative to the page, so `build.sh` links
`build/sdk-types` to `$JINN_SDK_DIR/sdk/share/jinn` before running `jinnc`.

## Expected output

The transcript lists each input, the events it produced (raw pointer events
are left out), and the frames written, and ends with the summary:

```
== lesson-11-suggestions: build/lesson-11-suggestions-dynamic
jinn SDK 1.0.0-preview.1 (build ...)
...
N frames rendered, M written; K checks, 0 failed; all checks passed
...
lesson-11-suggestions: dynamic and static runs produced identical frames and transcripts
```

## Things to know

- The selection returned by `_key` and `_choose` borrows its text from the catalogue and the controller: copy it before the next call (the handler copies the label into the page state at once).
- When nothing is committed the selection is not written; initialise it before reading it.
- A row's element id is `jinn_kit_suggestion_id(field-id, key)`; the page's field id (`fruit`) must be the one passed to it.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
