<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Trip planner: a weekend by the lake

Plan a team weekend away. Six activities sit in cards, each with a badge for
how long it takes and a button to book it or cancel the booking; chips filter
the list; an alert warns about rain and can be dismissed; the packing list
keeps one section open at a time. The same page turns into one column on a
phone-sized surface.

The story is the one of [macos/c/trip-planner](../../c/trip-planner/); this version is built from
plain elements on the document API. It is **headless**, like all the desktop
examples here: `src/main.rs` scripts the input, renders offscreen at two
sizes and checks the result. There is no window.

## What it teaches

- **A model and a view.** `Trip` in `src/trip.rs` is the plan, with no Jinn
  types in it. `TripView` in `src/view.rs` turns each batch of events into
  model changes, then `sync` writes one patch with only the differences.
- **A keyed list by hand.** Cards are keyed by the activity. When the filter
  changes, cards that left are removed (their ids retired), cards that stayed
  keep their nodes, and cards that arrive are created and inserted before the
  card that follows them, so the page keeps the model's order. A card that
  comes back is a new node with new ids.
- **Disclosure the application controls.** The packing sections are `details`
  elements. A `details` opens and closes itself and reports `toggle`; the
  program records the open one in the document and closes the others by
  removing their `open` attribute.
- **Removing a part of the page.** Dismissing the alert removes its node.
- **One page, two widths.** `app.css` has one `@media (max-width: 600px)`
  block; resizing the surface is just rendering at another size. On the phone
  the page scrolls: the session scrolls with `Renderer::feed_scroll` until a
  button is inside the surface before it clicks.
- **The kit on plain elements.** The chips, cards, badges, buttons and alert
  use the kit's class names, and the chips show the kit's tick icons
  (`<img src="kit-tick-light">`, bound by `kit::install_icons`).

## The files

| File | What it is |
| --- | --- |
| `page.xml` | The page: header, the weather alert, filter chips, an empty card grid, the packing sections. |
| `app.css` | The layout: card grid, toolbar, the alert's own layout, and the phone rules. |
| `src/trip.rs` | The plan: activities, bookings, filter, weather warning, open section. |
| `src/view.rs` | Events into the plan; the keyed cards and every other patch. |
| `src/main.rs` | The scripted session and its checks. |
| `src/screen.rs` | The headless harness, with resize and scroll-into-view. |
| `Cargo.toml`, `Cargo.lock` | The package; its one dependency, `jinn-rs =1.0.4`, locked. |
| `.cargo/config.toml` | The `gritpack` registry, `JINN_SDK_DIR` and the rpath to `libjinn.dylib`. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK the crate links. |
| `bosun.capt` | `sync`: installs the SDK, fetches the crates; `build`: clippy, both link modes, frame comparison. |

## The session

1. Opens the plan at 1100x900: six activities, nothing booked, the weather
   alert showing, Clothes open.
2. Books the boat trip and the pottery workshop: "2 booked · 6 shown", the
   cards offer Cancel booking.
3. Dismisses the weather alert: its node is gone from the document.
4. Chooses Indoors: pottery, museum and dinner remain, the outdoor cards are
   gone from the document, and the pottery card is still the same node.
5. Cancels the pottery booking from the filtered view, chooses All (the boat
   card comes back as a new node, still booked), Outdoors, All.
6. Opens Shared gear: Clothes closes. Presses it again: nothing is open. Opens
   Food and kitchen.
7. Resizes to 390x844: one column of cards, each inside the surface; books a
   kayak lesson and opens Clothes on the phone.
8. Resizes back to 1100x900: three cards in the first row again.

26 checks run. Seven frames are written to `build/out-<mode>/NN-<step>.ppm`
(binary PPM).

## Build and run

First run `gritpack sync --frozen` here and
[accept the SDK's licence](../../../README.md#before-your-first-build).

```sh
bosun sync build
```

`sync` installs the SDK recorded in `gritpack.lock` into `packages/`, verifies
it and fetches the crates in `Cargo.lock` from the public Cargo registry
`gritpack` (no account or token is needed). `build` runs
clippy with warnings denied, builds and runs the program against
`libjinn.dylib`, then with the `static` feature against `libjinn.a` (in
`target/static/`), and checks that both runs wrote the same seven frames.
The [hello-rust](../hello-rust/) README explains `JINN_SDK_DIR` and the rpath.

## Expected output

```
jinn SDK 1.0.4 (build 003c0c557714)
opened: 6 activities, 1100x900
frame: 1100x900 -> 01-plan.ppm
> booked boat and pottery
frame: 1100x900 -> 02-booked.ppm
> dismissed the weather warning
> Indoors
frame: 1100x900 -> 03-indoors.ppm
> opened Shared gear
frame: 1100x900 -> 04-packing.ppm
> resized to 390x844
frame: 390x844 -> 05-phone-plan.ppm
> booked kayak and opened Clothes on the phone
frame: 390x844 -> 06-phone-packing.ppm
frame: 1100x900 -> 07-desktop-again.ppm
[booked] Morning boat trip
[      ] Ridge hike
[booked] Kayak lessons
[      ] Pottery workshop
[      ] Lake museum
[      ] Group dinner
24 renders, 7 frames written; 26 checks, 0 failed
all checks passed
```

A failed check is printed as `FAIL: ...` with what was expected and what was
found, and the exit status is 1.

## Things to know

- Whether a section is open is read from the layout: a closed `details` body
  has no box (`node_rect` returns `None`).
- The kit's component stylesheets (for example `kit-alert.css`, which makes the
  alert a row with the dismiss button at the end) are applied by `jinnc` to
  compiled components; `kit::stylesheet()` does not contain them. `app.css`
  states the alert's layout itself.

## Why there are no components

The C version uses `kit-card`, `kit-chip`, `kit-alert`, `kit-accordion` and
`j:on-press` handlers compiled by `jinnc`, and its keyed list comes from
`@for ... key`. The SDK's `jinnc` writes static
documents, C or Oberon, not Rust, so none of that
is available from Rust; `src/view.rs` does by hand what the generated code
does there.

## Make it yours

Add a "Booked only" chip: one more `Filter` variant, one more branch in
`Trip::is_shown`, one more button in `page.xml`.
