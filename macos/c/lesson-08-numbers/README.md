<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 8: A price with a proper draft

A price field needs more care than converting a string to a floating-point number. This lesson allows a draft, validates exact quarter-unit steps, and keeps the last accepted price separate.

This is the C version of the guided lesson
[A price with a proper draft](https://jinn-ui.com/learn/numbers) on the Jinn website. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.
It is also a worked use of the Kit controller in `jinn_kit_numeric.h`: the
controller is the behaviour, the component only draws and reports input.

## What it teaches

- `kit-number-field` shows the text the user types and emits `change` (every edit), `commit` (Enter or leaving the field) and `step` (the buttons, ArrowUp and ArrowDown). `j:on-change`, `j:on-commit` and `j:on-step` give them to `app_on_edit`, `app_on_commit` and `app_on_step`.
- The values are integer units at a fixed precision: `jinn_kit_number_rules` here is two decimal places, 0 to 10000 (0.00 to 100.00) and a step of 25 (0.25), so 1225 is 12.25.
- The application owns one `jinn_kit_number_field` (`init` ... `destroy`, once). `edit` keeps the exact draft, `commit` accepts it only when it is valid and on the grid, `step` moves to the next grid value and accepts it, `set_value` sets the starting price.
- `jinn_kit_number_draft_status` tells the error to show (`step_mismatch`, `out_of_range`, `incomplete`) and `jinn_kit_number_stepped` whether a step button is available; the handler projects both into `error`, `can_decrease` and `can_increase`. `jinn_kit_number_parse` and `jinn_kit_number_format` give the `current` value for assistive technology.
- The session also calls the stateless functions (`jinn_kit_number_resolve` for commit, step and reset, `allows`, `status_name`, `rules_valid`) directly, with no field.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page. |
| `app.css` | The page's own style. |
| `main.c` | The handlers, the harness (the same in every lesson) and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## The session

The session types 10.10 and presses Accept (refused: off the 0.25 grid, the price stays 10.00), then 12.25 (accepted), uses the step button and the arrow keys, goes to 99.90 and 100.00 (the maximum: no step above, Enter accepts, the disabled button does nothing), then 101 (out of range) and `1.` (incomplete), checking the state, the error text and the controller each time. It renders offscreen at 900x500 and writes a few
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
> click #amount
...
36 frames rendered, 4 written; 37 checks, 0 failed; all checks passed
...
PASS: 13 passed, 0 failed, 0 could not be judged
```

## Things to know

- The page binds `value` two-way, so the field's text reaches the `amount` state before the handler runs; the handler only copies the controller's text back when it differs (a step changes it).
- Accept presses and leaving the field both deliver `commit`, so one click on Accept after typing runs the handler twice; it is idempotent.
- `step` accepts its result: after the step button the accepted price is the new draft.
- `jinn_kit_number_parse` checks the text and its decimal places only; the range and the grid are checked by `jinn_kit_number_draft_status` and by `commit`.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
