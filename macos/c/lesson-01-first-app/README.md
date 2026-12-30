<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 1: Hello, Jinn

A text field, a button and a line of text: the smallest page that does something. Type a name, press **Say hello**, and the line under the button greets you and counts the presses.

This is the C version of the guided lesson
[Hello, Jinn](https://jinn-ui.com/learn/first-app) on the Jinn website. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.

## What it teaches

- A page is XHTML with a few template directives: `@state` declares what the application owns, `{{ ... }}` shows it, `j:on-press="save"` names a handler.
- `kit-text-field value="{{ name }}"` is two-way: typing writes `name` before your code runs.
- `jinnc build app.xhtml --target c` turns the page into `app.h` / `app.c`: state getters and setters (`app_name`, `app_set_saved`), `app_new`, `app_mount`, `app_flush`, `app_dispatch`, and the declaration of the handler you must write (`app_on_save`).
- The loop every program has: feed input, give each polled event to `app_dispatch`, `app_flush` the page's changes as one patch, render.
- Filters in expressions: `default("friend")` for an empty name and `plural("time", "times")`.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: two state fields, a text field, a button and the line that reports them. |
| `app.css` | The page's own style. |
| `main.c` | The handlers, the harness (the same in every lesson) and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## The session

`main.c` types "Ada" into the field, presses **Say hello** twice, and after each step checks both the page's state and the text the document holds. It renders offscreen at 900x460 and writes a few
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
frame: 900x460 -> 01-start.ppm
> click #name
...
9 frames rendered, 2 written; 9 checks, 0 failed; all checks passed
...
PASS: 12 passed, 0 failed, 0 could not be judged
```

## Things to know

- The text of `#readout` is read back from the document (`jinn_document_node_json`), not computed in C: the checks look at what the page shows.
- The page names its theme itself (`data-theme="cupertino" data-scheme="light"`); the program installs the Kit stylesheet and asks for the same theme with `jinn_kit_apply_theme`, which then has nothing to change (0 attribute ops).
- The Kit stylesheet defines the colour variables the page's CSS uses, so the program sends the mount without rendering and installs the stylesheet before the first frame.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
