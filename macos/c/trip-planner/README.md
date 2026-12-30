<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Trip planner: a weekend by the lake

![The trip planner: activity cards with badges and booking buttons, filter chips and a packing list](../../../docs/images/trip-planner.png)

Plan a team weekend away. Six activities sit in cards, each with a badge for how
long it takes and a button to book it or cancel the booking; chips filter the
list; an alert warns about rain and can be dismissed; the packing list is an
accordion that keeps one section open at a time. The same page turns into one
column on a phone-sized surface.

This program is **headless**, like all the desktop examples here: `main.c`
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
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## The session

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
opened: cupertino / light, 6 activities, 1100x900
frame: 1100x900 -> 01-plan.ppm
> click #book-boat
...
45 frames rendered, 7 written; 36 checks, 0 failed; all checks passed
...
PASS: 17 passed, 0 failed, 0 could not be judged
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

## What is left out

- **A window and platform looks.** This program is headless and uses one theme
  (`cupertino`, light). The [iPhone trip planner](../../../ios/objc/trip-planner/)
  runs the same story in an app.

## Make it yours

Add a fourth packing section, or a "Booked only" chip: filter on `booked` in
`trip_project` and add one more branch to `app_on_choose_filter`.
