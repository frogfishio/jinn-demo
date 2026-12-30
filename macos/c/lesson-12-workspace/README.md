<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 12: Room for your whole application

Navigation on the left, an editable note in the centre and an inspector on the right. A shared model handles resizing and collapse.

This is the C version of the guided lesson
[Room for your whole application](https://jinn-ui.com/learn/workspace) on the Jinn website. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.
It is also a worked use of the Kit controller in `jinn_kit_workspace.h`: the
controller is the behaviour, the component only draws and reports input.

## What it teaches

- `kit-workspace-frame` lays out three panes from widths it is given and emits `toggle` (a heading button), `resize` (pointer events on a divider: `phase`, `x`, `button`) and `navigate` (keys on a divider); the page's `j:slot="start"`, `"center"` and `"end"` content is ordinary page content (the centre holds a text field).
- The model is one `jinn_kit_workspace` (a plain value: no allocation, nothing to free), started with `jinn_kit_workspace_init(&w, 784.0)`: panes of 220, 328 and 220 CSS pixels with 8-pixel dividers. The handlers pass the event arguments straight to `jinn_kit_workspace_toggle`, `_pointer` and `_key`; `project` copies `widths`, `collapsed` and `jinn_kit_workspace_layout_width` into the page's state.
- `_pointer` and `_key` return what changed: `PREVIEW` while a drag moves, `COMMIT` on release (or for a key), `CANCEL` when the platform cancels the drag, `NONE` for anything that does not apply. The handlers count them.
- The model keeps one pane open (`toggle` returns false; the heading button is disabled); `_resize`, `_set_hidden`, `_visible`, `_enabled` and `_cancel` are exercised on a model of their own in the session.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page. |
| `app.css` | The page's own style. |
| `main.c` | The handlers, the harness (the same in every lesson) and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## The session

The session types into the centre note, collapses and restores the end pane (the note is kept), collapses the start pane, tries to collapse the last open pane, drags the first divider by 60 pixels (previews, then one commit) and drags it again with a cancel (nothing changes), then focuses the second divider and uses ArrowLeft and Home. It renders offscreen at 900x560 and writes a few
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
frame: 900x560 -> 01-start.ppm
> click #note
...
36 frames rendered, 3 written; 41 checks, 0 failed; all checks passed
...
PASS: 12 passed, 0 failed, 0 could not be judged
```

## Things to know

- Pointer coordinates in the `resize` events are CSS pixels (the page is laid out at scale 1 here).
- A key on a divider moves it by 8 pixels, 32 with Shift; Home and End go to the limits.
- The page has no hidden-pane state: `jinn_kit_workspace_set_hidden` is used on a model on its own, and the component's `*_hidden` props are not bound.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
