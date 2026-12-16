<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Trip planner: a weekend by the lake

Plan a team weekend away. Six activities sit in cards, each with a badge for how
long it takes and a button to book it or cancel the booking; chips filter the
list; an alert warns about rain and can be dismissed; the packing list is an
accordion that keeps one section open at a time. The same page turns into one
column on a phone-sized surface.

This program is **headless**, like every program in this repository: `main.c`
scripts the input, renders offscreen at two sizes and checks the result. There
is no window.

## What it teaches

- **A page of Core components doing a job.** `kit-card`, `kit-badge`,
  `kit-button`, `kit-chip`, `kit-alert`, `kit-accordion` and
  `kit-accordion-panel`, laid out by `app.css` (a three-column grid, flex rows,
  one `@media (max-width: 600px)` block for phones).
- **A model that owns the data, a projection that fills the page.** `Trip` in
  `handlers.c` holds the activities, the filter, the open packing section and
  whether the warning shows. Every handler changes it and calls `trip_project`,
  which writes the visible activities, the counts and the packing note into the
  page's typed state.
- **A keyed list that is rebuilt every turn.** `trip_project` clears and pushes
  the visible activities each time. The rows are keyed (`key (a.id)`), so
  switching the filter removes and adds only the cards whose ids left or arrived.
- **Controlled components.** A chip does not select itself (`selected` follows
  the `filter` state), and an accordion panel only asks to be toggled: the
  handler decides that opening one section closes the others, and that
  pressing the open one closes it.
- **Handler arguments.** `j:on-press="toggle_booking(a.id)"` passes the row's id
  to `app_on_toggle_booking`; `j:on-toggle` hands the panel's key to
  `app_on_toggle_panel`.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: typed state, the header, alert, filter chips, cards, the packing accordion. |
| `app.css` | The layout: card grid, toolbar, and the phone rules. |
| `handlers.h`, `handlers.c` | The `Trip` model, its four handlers and `trip_project`. |
| `main.c` | The harness (as in the other app-sized examples) and the scripted session with its checks. |
| `build.sh` | Compile the page with `jinnc`, build in both link modes, run, compare. |

## What the session does

1. Opens the page: six activities, nothing booked, the weather alert showing,
   Clothes open.
2. Books the boat trip and the pottery workshop: the count reads 2, the cards
   offer Cancel booking.
3. Dismisses the weather alert through its close button (found by its
   `aria-label`).
4. Chooses the Indoors chip: exactly the pottery workshop, the museum and the
   group dinner remain, and outdoor cards are gone from the document.
5. Cancels the pottery booking from the filtered view, chooses All, then
   Outdoors, then All again.
6. Opens Shared gear: Clothes closes. Presses it again: nothing is open. Opens
   Food and kitchen.
7. Resizes to 390x844: one column of cards, controls inside the surface; books
   a kayak lesson and opens Clothes on the phone. Resizes back to 1100x900: the
   three-column grid returns.

36 checks run after the steps. Seven frames are written to
`build/out-<mode>/NN-<step>.ppm` (binary PPM).

## Build and run

```sh
export JINN_SDK_DIR=/path/to/jinn-sdk-1.0.0-preview.1-macos-arm64
sh build.sh            # both link modes; or: sh build.sh dynamic | static
```

The Core components, fonts and stylesheet are read in place from the SDK. The
generated C goes to `build/gen/` and is rebuilt on every run. The script
compiles with `-std=c99 -Wall -Wextra -Werror -pedantic`, also compiles the
generated C as C++17 (syntax only), and for `both` checks that the dynamic and
static runs wrote the same transcript and the same frames. A failed check is
printed as `FAIL: ...` and the exit status is 1.

## Expected output

```
== trip-planner (dynamic): build/trip-planner-dynamic
jinn SDK 1.0.0-preview.1 (build ...)
opened: cupertino / light, 6 activities, 1100x900
frame: 1100x900 -> 01-plan.ppm
> click #book-boat
...
45 frames rendered, 7 written; 36 checks, 0 failed; all checks passed
...
trip-planner: dynamic and static runs produced identical frames and transcripts
```

## Where to read more

These chapters are in the SDK, under `sdk/share/doc/jinn/`:

- `first-application.md`: the loop this program follows.
- `template-language.md`: `@type`, `@state`, `@if`, `@for ... key`, bindings.
- `generated-c.md`: the list functions, setters and handler signatures.
- `components.md`: the seven components above.
- `css-rules.md` (`@media`, grid) and `css.md`.
- `protocol.md`: the event JSON and node JSON the checks read.

## Things to know

- A `kit-chip` has no `id` prop and its text carries a trailing newline from
  the component's template; the session finds it by its label inside the
  wrapper `#filters`, ignoring surrounding white space.
- `kit-accordion-panel` puts its `id` on the section; the header is
  `<id>-header` and the body `<id>-body`. A closed body has no box.
- The alert's close button has no id; its label (`dismiss_label`) is its
  `aria-label`.

## What was left out, and why

- **The window, themes and platform presentations.** The original ran in a
  native window with five platform looks. This one is headless with one theme
  (`cupertino`, light).
- **The summary's `activities.len`.** The page shows a `shown_count` state
  instead, set by `trip_project`.

## Make it yours

Add a fourth packing section, or a "Booked only" chip: filter on `booked` in
`trip_project` and add one more branch to `app_on_choose_filter`.
