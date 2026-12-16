<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 4: Your everyday preferences

A checkbox and a switch connected to two boolean preferences, and one button that restores the defaults.

This is the C version of the tutorial lesson of the same name. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.

## What it teaches

- `checked="{{ remember }}"` on `kit-checkbox` and `kit-switch` is two-way: a click writes the state, a write to the state moves the control.
- No C code reads the controls. The only handler, `app_on_reset`, writes the state.
- A compound component is addressed through the wrapper you gave an `id`; the click goes to the component's own `label`.

## The session

`main.c` clicks the checkbox and the switch, presses **Restore defaults**, clicks the checkbox again, and checks the state and the sentence after each step. It renders offscreen at 900x420 and writes a few
frames (`build/out-dynamic/NN-<step>.ppm`, binary PPM). A failed check is
printed as `FAIL: ...` and the exit status is 1.

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: the two controls in id'd wrappers, the sentence and the reset button. |
| `app.css` | The page's own style. |
| `main.c` | The handlers, the harness (the same in every lesson) and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: builds with `cc` and runs both link modes. |

## Build and run

```sh
bosun sync build
```

`sync` installs the SDK recorded in `gritpack.lock` (`@frogfish/jinn-sdk`,
from the private Gritpack hub, profile `frogfish`) into `packages/` and
verifies it; there is no fallback to any other SDK. The Core components, fonts
and stylesheet are read in place from that SDK. The generated C goes to
`build/gen/` and is rebuilt on every run; do not check it in. `build` also
compiles the generated C as C++17 (syntax only) and checks that the dynamic and
static runs wrote the same frames.

## Expected output

The transcript lists each input, the events it produced (raw pointer events
are left out), and the frames written, and ends with the summary:

```
== lesson-04-...: build/lesson-04-...-dynamic
jinn SDK 1.0.0-preview.1 (build ...)
...
11 frames rendered, 3 written; 10 checks, 0 failed; all checks passed
...
```

## Things to know

- The controls report toggles as `input` events whose value is `"true"` or `"false"`; the binding consumes them, so the page needs no handler for them.
- Booleans print as `true` / `false` in `{{ }}`.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
