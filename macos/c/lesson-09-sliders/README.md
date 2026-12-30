<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 9: Find your volume

A stepped slider and a visible readout share the same value, and a button sets the same value from application code.

This is the C version of the guided lesson
[Find your volume](https://jinn-ui.com/learn/sliders) on the Jinn website. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.
It is also a worked use of the Kit controller in `jinn_kit_numeric.h`: the
controller is the behaviour, the component only draws and reports input.

## What it teaches

- `kit-slider` is bound two-way to the `volume` state (`value`, `minimum`, `maximum` and `step` are text attributes), so a press on the track or a key writes it; `value_text` gives assistive technology "50%".
- The slider's domain is also kept as `jinn_kit_number_rules` (precision 0, 0 to 100, step 5) for the slider controller. The page's `change` handler (`j:on-change="changed"`) asks `jinn_kit_slider_select` to accept the text; a refusal would put the last good value back. `jinn_kit_slider_init` and `jinn_kit_slider_rules_valid` set it up; the controller holds no memory, so there is nothing to free.
- The button's handler also goes through the controller before it writes `volume`.
- Focus the slider (a click) and Home, End and the arrow keys move it by whole steps; the component and the engine do that, the page just receives `change`. PageUp is ten steps.
- The session also uses the range pair, `jinn_kit_range_selection_init`, `jinn_kit_range_select_lower` and `jinn_kit_range_select_upper`, directly: the two ends are kept on the same grid and cannot cross.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page. |
| `app.css` | The page's own style. |
| `main.c` | The handlers, the harness (the same in every lesson) and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## The session

The session presses a quarter of the way along the track, uses the button, then with the slider focused End, ArrowLeft, Home and ArrowRight, checking `volume`, the controller's value and the readout after each. It then asks the controller itself about 47 (off the grid), 105 (out of range) and `ten` (not a number), all refused with the value kept. It renders offscreen at 900x400 and writes a few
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
frame: 900x400 -> 01-start.ppm
> click #volume at 25% of its width
...
15 frames rendered, 3 written; 29 checks, 0 failed; all checks passed
...
PASS: 12 passed, 0 failed, 0 could not be judged
```

## Things to know

- The slider never produces a value off its grid, so the controller's refusal path is exercised by calling it directly, not through the page.
- The component has no ids on its own parts; the page gives the slider an `id` and the session presses it with the pointer at a fraction of its width.
- `kit-range` (two ends) exists in the Core components; this lesson does not use it, only the controller functions behind it.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
