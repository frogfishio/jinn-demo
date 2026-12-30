<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Home climate: heat a flat room by room

![The home climate screen: an overview of the rooms beside the schedule of one of them](../../../docs/images/home-climate.png)

A task screen for a small flat: choose a room, set how warm it should be and
when, and watch the day's energy estimate and the overview of every room follow
each change. Away mode puts the whole flat on a frost guard.

The page (`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`)
supplies the handlers the page declares, holds the heating plan and drives a
headless session with checks. There is no window.

## What it teaches

- **Numeric and on/off controls doing a real job.** A `kit-segmented` control
  with `kit-segment` buttons picks the room; two `kit-switch` controls turn one
  room's heating or the whole flat (away mode) off; a `kit-slider` sets the
  target temperature; a `kit-range` sets the warm hours with two thumbs; a
  `kit-number-field` takes the night setback, typed or stepped half a degree at
  a time; a `kit-stepper` adds a boost of up to three hours; a `kit-divider`
  separates the room's comfort settings from its schedule.
- **The controllers own the rules.** Each room keeps a `jinn_kit_slider`, a
  `jinn_kit_range_selection` and a `jinn_kit_number_field` from
  `jinn_kit_numeric.h`. The page states each domain a second time as text
  (`minimum="15.0" maximum="25.0" step="0.5"`) and the rules in `main.c` say
  the same in tenths (precision 1: 21.5 is 215), so nothing drifts and a typed
  night setback keeps what was typed until it is an allowed value.
- **One projection.** After every handler `project` writes the whole plan into
  the page: the overview rows (a keyed list of a record type), the selected
  room's controls and helper texts, which steps are possible and the estimate.
  A change to one setting therefore updates the settings, the overview and the
  estimate together.
- **A refused range end.** The controller refuses an end dragged past the other
  one. The application's policy is that the end stops there; because the
  slider's input would still show the refused position, the harness's flush
  also writes the real value back with a text replacement
  (`app_flush_with_text_adoptions`).
- **Where the application's part begins.** `kit-segment`'s `selected`, the
  stepper's value and its two enabled flags, and the number field's error and
  step flags are set by the application from what it received.
- **Layout from CSS.** On a desktop the overview sits left and the settings
  right; under 600 px the settings come first (`column-reverse`). The session
  renders the same page at 390 px wide to show it.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: typed state, the overview, the room settings. |
| `app.css` | The page's own style, including the narrow-screen layout. |
| `main.c` | The heating plan, the handlers, the harness (as in the lessons, plus slider drags and a resizable viewport) and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## The session

`main.c` runs this journey and checks after each step:

1. The flat as it opens: the lounge warms to 21.0 °C, four of four rooms are
   heated, the range's helper spells out the hours.
2. Drag the lounge's target thumb down: its row, the slider's helper and the
   estimate follow.
3. Press Boost's **+** twice: the stepper reads *2 hours*, the lounge shows
   *Boost 2 h* and the estimate rises again.
4. Choose **Bedroom**, drag the start of its warm hours later; type `9` as the
   night setback (refused with an explanation, the setback stays at 16.0), type
   `15` (accepted) and step down to 14.5.
5. Choose **Study** and switch off **Heat this room**: its row says *Off* and
   three of four rooms are heated.
6. Switch on **Away mode**: every room reads *Away · frost guard* at 12.0 °C,
   the room's controls are disabled; the same screen is rendered at 390 px wide.
7. Switch Away mode off: the plan returns as it was.
8. Back on the bedroom, push the warm-hours ends past each other with Home and
   End: each stops at the other end, and one arrow key moves it a step.

It renders offscreen at 1100x760 (and 390x1180 for the narrow frame) and
writes six frames (`build/out-dynamic/NN-<step>.ppm`, binary PPM). A failed
check is printed as `FAIL: ...` and the exit status is 1.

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
frame: 1100x760 -> 01-overview.ppm
> drag the thumb of #target by -90 px
...
51 frames rendered, 6 written; 50 checks, 0 failed; all checks passed
...
PASS: 16 passed, 0 failed, 0 could not be judged
```

## Where to read more

These chapters are in the SDK, under `sdk/share/doc/jinn/`, and the header
`sdk/include/jinn_kit_numeric.h`:

- `components.md`: `kit-slider`, `kit-range`, `kit-number-field`,
  `kit-stepper`, `kit-segmented`, `kit-segment`, `kit-switch`, `kit-divider`
  (props, emits, keyboard and pointer behaviour, where each `id` lands).
- `jinn_kit_numeric.h`: the controllers, their units and the wiring table.
- `generated-c.md`: handler signatures and the list functions
  (`app_rooms_push`, `app_rooms_set`).
- `css-rules.md`: media queries and the size you render at.

## Things to know

- `kit-segment` and `kit-switch` take no `id`, so the page wraps the group and
  each switch in an element with an `id` and the session clicks inside it.
- The `value` attribute of a slider's input in the document is not updated by
  the user's own input (the renderer keeps the live value), so the checks read
  the application's plan and the page's state, not that attribute.
- The sample data (rooms, temperatures, tariff) is invented.

## What is left out

- Per-platform presentations and the platform look of each control: this example
  renders one theme (cupertino, light).
- Scrolling the narrow layout: the narrow frame is rendered tall enough to show
  the whole page.
- No window and no real thermostat: the clock, the weather and the energy
  figure are fixed numbers in `main.c`.
