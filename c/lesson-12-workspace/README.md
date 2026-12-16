<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 12: Room for your whole application

Navigation on the left, an editable note in the centre and an inspector on the right. A shared model handles resizing and collapse.

This is the C version of the tutorial lesson of the same name. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.
It is also a worked use of the Kit controller in `jinn_kit_workspace.h`: the
controller is the behaviour, the component only draws and reports input.

## What it teaches

- `kit-workspace-frame` lays out three panes from widths it is given and emits `toggle` (a heading button), `resize` (pointer events on a divider: `phase`, `x`, `button`) and `navigate` (keys on a divider); the page's `j:slot="start"`, `"center"` and `"end"` content is ordinary page content (the centre holds a text field).
- The model is one `jinn_kit_workspace` (a plain value: no allocation, nothing to free), started with `jinn_kit_workspace_init(&w, 784.0)`: panes of 220, 328 and 220 CSS pixels with 8-pixel dividers. The handlers pass the event arguments straight to `jinn_kit_workspace_toggle`, `_pointer` and `_key`; `project` copies `widths`, `collapsed` and `jinn_kit_workspace_layout_width` into the page's state.
- `_pointer` and `_key` return what changed: `PREVIEW` while a drag moves, `COMMIT` on release (or for a key), `CANCEL` when the platform cancels the drag, `NONE` for anything that does not apply. The handlers count them.
- The model keeps one pane open (`toggle` returns false; the heading button is disabled); `_resize`, `_set_hidden`, `_visible`, `_enabled` and `_cancel` are exercised on a model of their own in the session.

## The session

The session types into the centre note, collapses and restores the end pane (the note is kept), collapses the start pane, tries to collapse the last open pane, drags the first divider by 60 pixels (previews, then one commit) and drags it again with a cancel (nothing changes), then focuses the second divider and uses ArrowLeft and Home. It renders offscreen at 900x560 and writes a few
frames (`build/out-dynamic/NN-<step>.ppm`, binary PPM). A failed check is
printed as `FAIL: ...` and the exit status is 1.

| File | What it is |
| --- | --- |
| `app.xhtml` | The page. |
| `app.css` | The page's own style. |
| `main.c` | The handlers, the harness (the same in every lesson) and the scripted session with its checks. |
| `build.sh` | Runs `jinnc`, builds with `cc` against the SDK, runs both link modes. |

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

## Expected output

The transcript lists each input, the events it produced (raw pointer events
are left out), and the frames written, and ends with the summary:

```
== lesson-12-workspace: build/lesson-12-workspace-dynamic
jinn SDK 1.0.0-preview.1 (build ...)
...
N frames rendered, M written; K checks, 0 failed; all checks passed
...
lesson-12-workspace: dynamic and static runs produced identical frames and transcripts
```

## Things to know

- Pointer coordinates in the `resize` events are CSS pixels (the page is laid out at scale 1 here).
- A key on a divider moves it by 8 pixels, 32 with Shift; Home and End go to the limits.
- The page has no hidden-pane state: `jinn_kit_workspace_set_hidden` is used on a model on its own, and the component's `*_hidden` props are not bound.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
