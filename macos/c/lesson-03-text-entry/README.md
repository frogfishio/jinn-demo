<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 3: Make yourself at home

A field's draft and an accepted value are different things. Edit a display name freely; it is accepted only once it has at least two characters.

This is the C version of the guided lesson
[Make yourself at home](https://jinn-ui.com/learn/text-entry) on the Jinn website. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.

## What it teaches

- The field is bound to the draft (`value="{{ name }}"`); `accepted` is separate state that changes only when `accept` runs.
- One handler can serve two events: `j:on-commit="accept"` on the field (Enter, or leaving the field) and `j:on-press="accept"` on the button.
- Validation is application code: `app_on_accept` trims the draft, counts characters (as UTF-8 code points) and either sets `error` (the field shows it) or clears it and accepts.
- Strings passed to setters are copied; strings returned borrow the page until the next setter on that field.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: the field, the button, the draft line and the welcome line. |
| `app.css` | The page's own style. |
| `main.c` | The handlers, the harness (the same in every lesson) and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## The session

`main.c` types one character and presses **Use this name** (rejected), keeps typing "da Lovelace" and presses the button (accepted), then types " Jr" and accepts with Enter. It renders offscreen at 900x500 and writes a few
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
frame: 900x500 -> 01-start.ppm
> click #name
...
17 frames rendered, 3 written; 18 checks, 0 failed; all checks passed
...
PASS: 13 passed, 0 failed, 0 could not be judged
```

## Things to know

- Clicking the button first moves focus out of the field, which commits it: the transcript shows `blur` (handled: `commit` runs `accept`) and then the button's `activate`, so `accept` runs twice for one click. It is idempotent here; a handler that is not should act on one of the two.
- `jinn_renderer_feed_text` commits text at the caret of the focused field; the second click puts the caret at the end of the short text, so typing continues the draft.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
