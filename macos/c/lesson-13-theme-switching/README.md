<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 13: The same app, a different look

Switch a complete Material interface between light and dark while the name and the preference stay exactly where they belong.

This is the C version of the guided lesson
[The same app, a different look](https://jinn-ui.com/learn/theme-switching) on the Jinn website. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.

## What it teaches

- A theme and a scheme are two attributes on the page's root: `data-theme` and `data-scheme`. The Kit stylesheet holds every theme in both schemes and selects by those attributes.
- Here the scheme is state: `data-scheme="{{ scheme }}"`. `app_on_toggle` flips `dark` and writes `"dark"` or `"light"`; the next flush is one `set_attribute`, and the stylesheet restyles everything. Nothing else is touched, so the field text and the switch keep their values.
- The host's side: `jinn_kit_apply_theme(doc, root, theme, scheme, &ops)` changes the same two attributes in one patch (and `jinn_kit_resolve_theme` resolves `"auto"`). The program calls it at start-up with what the page already says, so it reports 0 ops.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: Material theme, scheme bound to state, a field, a switch and a button. |
| `app.css` | The page's own style. |
| `main.c` | The handlers, the harness (the same in every lesson) and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## The session

`main.c` replaces the name, turns the switch off, switches to dark and back, checking the root's `data-scheme`, the state, the sentence and that the light and dark frames differ. It renders offscreen at 900x520 and writes a few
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
theme: material / light (0 attribute ops)
frame: 900x520 -> 01-light.ppm
> click #name
...
12 frames rendered, 3 written; 12 checks, 0 failed; all checks passed
...
PASS: 12 passed, 0 failed, 0 could not be judged
```

## Things to know

- Give the scheme one owner. The page's binding and the host's `jinn_kit_apply_theme` write the same attribute, so with two owners whichever wrote last wins.
- The sentence box keeps the light-green colour from the page's own CSS in both schemes; only what the Kit styles follows the scheme. A page that wants its own colours to follow uses the Kit's variables (as `.intro` does with `--kit-fg-muted`).
- The system scheme is not reported by the SDK (`jinn_kit_system_scheme` is always light), so an application keeps the choice itself.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
