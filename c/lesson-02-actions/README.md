<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 2: A button with a job

Two buttons with distinct jobs. **Save** records an action and **Reset** starts again; both rewrite a sentence that shows what happened.

This is the C version of the tutorial lesson of the same name. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.

## What it teaches

- Each `j:on-press="name"` gets its own C handler: `app_on_save` and `app_on_reset`.
- A handler changes state only through the generated setters; the page's text is rebuilt from the state at the next flush, as one patch.
- Setting a value to what it already is changes nothing and sends nothing.

## The session

`main.c` presses Save, Reset, then Save twice, and checks the counter, the message and the sentence after each press. It renders offscreen at 900x360 and writes a few
frames (`build/out-dynamic/NN-<step>.ppm`, binary PPM). A failed check is
printed as `FAIL: ...` and the exit status is 1.

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: two buttons and the sentence built from `message` and `saved`. |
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
== lesson-02-...: build/lesson-02-...-dynamic
jinn SDK 1.0.0-preview.1 (build ...)
...
10 frames rendered, 2 written; 10 checks, 0 failed; all checks passed
...
lesson-02-actions: dynamic and static runs produced identical frames and transcripts
```

## Things to know

- Both buttons are the same component; only the handler name differs.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
