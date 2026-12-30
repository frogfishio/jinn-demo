<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Guest check-in: a front desk form

The front desk of Harbour House checks in today's arrivals. The form asks for
the guest's name and email, a room (a select), the number of nights, breakfast
and acceptance of the house rules (two checkboxes). **Check in** validates the
form: problems mark their fields and are listed at the top, each row a button
that moves focus to its field. A good form checks the guest in, adds them to
the arrivals list and resets itself for the next guest.

This program is **headless**, like all the desktop examples here:
`src/main.rs` scripts two arrivals, renders offscreen and checks the document
after each step. There is no window.

## What it teaches

- **The application validates.** The engine reports a `submit` with the form's
  `(name, value)` pairs and does not check `required` or `min`/`max`; a number
  field accepts any text. `src/form.rs` holds the rules as a plain function,
  `validate`, that returns a `Guest` or a list of problems.
- **Problems on the page.** `src/desk.rs` writes each problem into its field's
  error line, adds `field--error` to the field and `aria-invalid` to the
  control, and builds the summary rows with fresh ids each time. Editing a
  field clears its problem at once; the rules run again on the next submit.
- **Moving focus.** A summary row asks for its field;
  `Renderer::request_focus` moves focus there, with the focus ring visible.
- **Choices and resets.** Checkboxes and the select report `input`; the program
  mirrors them into the document (`checked`, the option's `selected`). To reset
  the form it writes the attributes back: a control takes the document's value
  again when a patch touches that attribute (`value=""` on a text field,
  removing `checked`, moving `selected`).
- **Text in any script.** The second guest's name is Greek; the SDK's Noto Sans
  covers it.

## The files

| File | What it is |
| --- | --- |
| `page.xml` | The screen: header, the problem summary and confirmation (hidden), the form, the arrivals list. |
| `app.css` | The program's own rules, placed after the kit's. |
| `src/form.rs` | The fields, the check-in rules and the `Guest` they produce. |
| `src/desk.rs` | The screen's state and nodes, event handling and the patches that show problems, confirmations and resets. |
| `src/main.rs` | The scripted session and its checks. |
| `src/screen.rs` | The headless harness: fonts, kit, theme, rendering, input, PPM frames, checks. |
| `Cargo.toml`, `Cargo.lock` | The package; its one dependency, `jinn-rs =1.0.4`, locked. |
| `.cargo/config.toml` | The `gritpack` registry, `JINN_SDK_DIR` and the rpath to `libjinn.dylib`. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK the crate links. |
| `bosun.capt` | `sync`: installs the SDK, fetches the crates; `build`: clippy, both link modes, frame comparison. |

## The session

1. Opens the empty form; nobody checked in.
2. Presses **Check in**: three problems (name, email, house rules), each field
   marked, the summary shown.
3. Clicks the summary's Email row: focus moves to the email field. Types
   "ada.example.com": the email problem leaves the summary.
4. Types the name, chooses Harbour suite with the keyboard (ArrowDown twice,
   Enter), types 30 nights, ticks breakfast and the rules: no problems listed.
5. Presses **Check in**: the email has no @ and 30 nights is too long.
6. Fixes both and presses Enter in the email field: "Ada Lovelace: Harbour
   suite, 3 nights, breakfast included."
7. Checks in Νίκος Παπαδόπουλος with only name, email and rules: the
   confirmation shows a single room, one night and no breakfast, so the reset
   worked.

22 checks run. Five frames are written to `build/out-<mode>/NN-<step>.ppm`
(640x900, binary PPM).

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
`target/static/`), and checks that both runs wrote the same frames.
The [hello-rust](../hello-rust/) README explains `JINN_SDK_DIR` and the rpath.

## Expected output

```
jinn SDK 1.0.4 (build 003c0c557714)
frame: 640x900 -> 01-empty.ppm
> Check in with an empty form
frame: 640x900 -> 02-problems.ppm
> Check in with a bad email and 30 nights
frame: 640x900 -> 03-second-try.ppm
> Fix both, Enter
frame: 640x900 -> 04-checked-in.ppm
> Second guest
frame: 640x900 -> 05-second-guest.ppm
guest: Ada Lovelace: Harbour suite, 3 nights, breakfast included. <ada@example.com>
guest: Νίκος Παπαδόπουλος: Single room, 1 night, no breakfast. <nikos@example.gr>
18 renders, 5 frames written; 22 checks, 0 failed
all checks passed
```

A failed check is printed as `FAIL: ...` with what was expected and what was
found, and the exit status is 1.

## Things to know

- Choosing from a select with the keyboard: a click focuses it, the arrow keys
  move through the options and Enter commits; the `input` event carries the
  option's `value`.
- Checkboxes appear in the submitted values only when ticked (as `"on"`).
- `hidden` is a boolean attribute: present means hidden. The program tracks
  whether it wrote it, because removing an absent attribute fails the patch.

## Why there are no components

The C version ([macos/c/guest-checkin](../../c/guest-checkin/)) is built from compiled components
(`kit-text-field`, `kit-select`, `kit-checkbox`, tabs, a menu) with `j:on-*`
handlers, and switches the interface between five languages. The SDK's `jinnc` writes static
documents, C or Oberon, not Rust, so none of that is available from Rust.
This version is a smaller desk on the document API: plain `input`, `select`
and checkbox elements wearing the kit's classes (`field`, `select`,
`validation-summary`, `alert`), one language, and validation in Rust.

## Make it yours

Add a phone number field with its own rule, or let **Escape** in the form
clear it (the `key` events arrive with the other events in `handle`).
