<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 11: Find a favourite fruit

A query field over a small fruit catalogue: filter as you type, explore the choices, then accept one. The accepted choice stays distinct from the current query.

This is the C version of the guided lesson
[Find a favourite fruit](https://jinn-ui.com/learn/suggestions) on the Jinn website. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.
It is also a worked use of the Kit controller in `jinn_kit_suggestions.h`: the
controller is the behaviour, the component only draws and reports input.

## What it teaches

- `kit-autocomplete` shows the query and a popup of rows and emits `change` (the query), `navigate` (ArrowDown, ArrowUp, or Enter while the list is open), `select` (a row was pressed) and `close` (Escape or a press outside); `j:on-change`, `j:on-navigate`, `j:on-select` and `j:on-close` give them to `app_on_edit`, `app_on_navigate`, `app_on_choose` and `app_on_dismiss`.
- The behaviour is one `jinn_kit_suggestions` (`init` ... `free`, once) and a catalogue of `jinn_kit_choice` (key, value, label, disabled). `jinn_kit_suggestions_edit` opens and filters, `_key` and `_choose` move the active row or report an explicit selection (`committed`), `_close` closes, `_reconcile` drops an active key that is gone, `_visible` says which choices are rows.
- `project` copies the controller into the page: `query` into `draft`, `open` into `showing`, `active`, the active element id from `jinn_kit_suggestions_active_id` (malloc-owned) and one `kit_suggestion` per visible choice with the id from `jinn_kit_suggestion_id`.
- Exploring (the arrows) accepts nothing; only an explicit selection sets `selected`. After one, the field holds the choice's value (`APL`), not its label.
- The row type `kit_suggestion` is the SDK's. `@include("jinn:core/suggestions")` reads it from the Core components directory that the build passes to `jinnc --components`.
- The session also uses the controller on its own: a disabled choice is skipped and cannot be chosen, `_clone` is a deep copy, a combobox with custom values accepts `kiwi`, provided results are not filtered a second time.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page. |
| `app.css` | The page's own style. |
| `main.c` | The handlers, the harness (the same in every lesson) and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## The session

The session types `ap` (two rows), moves the active row with ArrowDown and ArrowUp, accepts Apple with Enter, reopens the list, closes it with Escape, finds no match for `zz`, types `p` and presses the Plum row by the id the controller gives it, checking the state after each step. It renders offscreen at 900x520 and writes a few
frames (`build/out-dynamic/NN-<step>.ppm`, binary PPM). A failed check is
printed as `FAIL: ...` and the exit status is 1.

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
frame: 900x520 -> 01-start.ppm
> click #fruit
...
27 frames rendered, 4 written; 39 checks, 0 failed; all checks passed
...
PASS: 13 passed, 0 failed, 0 could not be judged
```

## Things to know

- The selection returned by `_key` and `_choose` borrows its text from the catalogue and the controller: copy it before the next call (the handler copies the label into the page state at once).
- When nothing is committed the selection is not written; initialise it before reading it.
- A row's element id is `jinn_kit_suggestion_id(field-id, key)`; the page's field id (`fruit`) must be the one passed to it.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
