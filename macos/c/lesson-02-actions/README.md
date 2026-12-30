<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 2: A button with a job

Two buttons with distinct jobs. **Save** records an action and **Reset** starts again; both rewrite a sentence that shows what happened.

This is the C version of the guided lesson
[A button with a job](https://jinn-ui.com/learn/actions) on the Jinn website. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.

## What it teaches

- Each `j:on-press="name"` gets its own C handler: `app_on_save` and `app_on_reset`.
- A handler changes state only through the generated setters; the page's text is rebuilt from the state at the next flush, as one patch.
- Setting a value to what it already is changes nothing and sends nothing.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: two buttons and the sentence built from `message` and `saved`. |
| `app.css` | The page's own style. |
| `main.c` | The handlers, the harness (the same in every lesson) and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## The session

`main.c` presses Save, Reset, then Save twice, and checks the counter, the message and the sentence after each press. It renders offscreen at 900x360 and writes a few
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
frame: 900x360 -> 01-start.ppm
> click #save
...
10 frames rendered, 2 written; 10 checks, 0 failed; all checks passed
...
PASS: 12 passed, 0 failed, 0 could not be judged
```

## Things to know

- Both buttons are the same component; only the handler name differs.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
