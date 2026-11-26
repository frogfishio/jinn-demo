<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 7: A clear moment to decide

A decision flow: edit a note, ask before discarding it, and let the person keep editing or accept the destructive action.

This is the C version of the tutorial lesson of the same name. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.

## What it teaches

- `kit-dialog open="{{ showing }}"` is open exactly while the state is true; the engine shows it modally over a backdrop and moves focus into it.
- Escape does not close the dialog itself: it emits `close` (`j:on-close="dismiss"`) and the application clears `showing`. The same `dismiss` handler serves **Keep editing**.
- Buttons for the dialog go in its `actions` slot (`j:slot="actions"`); `variant="destructive"` styles **Discard**.
- Closing the dialog returns focus to the button that opened it.

## The session

`main.c` opens the dialog and dismisses it with Escape (the note is kept), opens and presses **Keep editing**, opens and presses **Discard** (the note is cleared), then types a new note and opens it again. It renders offscreen at 900x560 and writes a few
frames (`build/out-dynamic/NN-<step>.ppm`, binary PPM). A failed check is
printed as `FAIL: ...` and the exit status is 1.

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: a field, the opening button, the message and the dialog. |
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
== lesson-07-...: build/lesson-07-...-dynamic
jinn SDK 1.0.0-preview.1 (build ...)
...
19 frames rendered, 3 written; 15 checks, 0 failed; all checks passed
...
lesson-07-dialogs: dynamic and static runs produced identical frames and transcripts
```

## Things to know

- The dialog is open in the document as an `open` attribute on `<dialog>`; the checks read it there.
- Escape is fed with `jinn_renderer_feed_key("Escape", ...)`: the engine queues `close` for the topmost open modal dialog.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
