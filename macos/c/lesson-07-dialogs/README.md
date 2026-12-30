<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 7: A clear moment to decide

A decision flow: edit a note, ask before discarding it, and let the person keep editing or accept the destructive action.

This is the C version of the guided lesson
[A clear moment to decide](https://jinn-ui.com/learn/dialogs) on the Jinn website. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.

## What it teaches

- `kit-dialog open="{{ showing }}"` is open exactly while the state is true; the engine shows it modally over a backdrop and moves focus into it.
- Escape does not close the dialog itself: it emits `close` (`j:on-close="dismiss"`) and the application clears `showing`. The same `dismiss` handler serves **Keep editing**.
- Buttons for the dialog go in its `actions` slot (`j:slot="actions"`); `variant="destructive"` styles **Discard**.
- Closing the dialog returns focus to the button that opened it.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: a field, the opening button, the message and the dialog. |
| `app.css` | The page's own style. |
| `main.c` | The handlers, the harness (the same in every lesson) and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## The session

`main.c` opens the dialog and dismisses it with Escape (the note is kept), opens and presses **Keep editing**, opens and presses **Discard** (the note is cleared), then types a new note and opens it again. It renders offscreen at 900x560 and writes a few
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
> click #open
...
19 frames rendered, 3 written; 15 checks, 0 failed; all checks passed
...
PASS: 12 passed, 0 failed, 0 could not be judged
```

## Things to know

- The dialog is open in the document as an `open` attribute on `<dialog>`; the checks read it there.
- Escape is fed with `jinn_renderer_feed_key("Escape", ...)`: the engine queues `close` for the topmost open modal dialog.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
