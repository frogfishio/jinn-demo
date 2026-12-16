<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Workshop sign-up: a registration form with a live booking summary

Book a place on a Saturday workshop at a makers' studio. The user fills in a
name and an email, picks a workshop, a session and an optional lunch, leaves a
note for the tutor, confirms the safety rules and reserves. A booking summary
beside the form follows every choice, and a confirmation takes the form's place
once the place is booked.

The page (`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`)
supplies the handlers the page declares and drives a headless session with
checks. There is no window.

## What it teaches

- **A form built only from Core components.** `kit-text-field` (`required`,
  `kind="email"`, `helper`, `error`), `kit-select`, `kit-radio-group` with
  `kit-radio`, `kit-optional-select` (reports a list of values, empty for no
  choice), `kit-textarea`, `kit-checkbox`, `kit-field-description`, `kit-alert`
  and `kit-button`. The component reference is `sdk/share/doc/jinn/components.md`.
- **The draft lives in the page.** The fields are two-way bound to `@state`, so
  the handlers only react: after each edit `project` in `main.c` recomputes the
  messages, the places left, the lunch line and the total from the draft. The
  page never holds a figure the draft does not.
- **Errors appear after the first attempt, then stay live.** Nothing is checked
  while the form is untouched. Reserve checks name, email and safety rules at
  once; from then on each message is recomputed on every edit, so a half-typed
  email shows a different message until it is complete and every message clears
  as it is fixed. The alert and the "n to fix above" line follow the count.
- **A radio's `checked` is one-way.** The `select` handler writes the state that
  drives it (`app_set_session`); a `kit-select` or `kit-checkbox` binds its own.
- **A condition swaps whole regions.** `@if (submitted)` shows the confirmation
  in place of the form; `@if (problem_count > 0)` shows the alert.
- **One stylesheet, two layouts.** A `@media (max-width: 600px)` block in
  `app.css` stacks the columns on a phone and puts the summary under the Reserve
  button; the session resizes the surface and checks the boxes.
- **What assistive technology is given.** The accessibility snapshot is checked
  for the invalid, required text field whose description is its error message.

## The session

`main.c` follows the user: the empty form (no problems yet), Reserve with nothing
filled in (three problems, an alert, messages replacing the helpers), the name,
a half-typed and then complete email, the planter workshop (summary and total
follow), the afternoon session (places left follow), the soup (the total grows by
its price), a note, the safety rules (the last problem and the alert clear), the
newsletter, Reserve (the confirmation lists workshop, session, lunch, note and
newsletter) and Register someone else (a fresh form). Last, a new attempt on a
phone-sized surface (390x844): one column, the summary under the button and
reachable by scrolling. It writes six frames (`build/out-dynamic/NN-<step>.ppm`,
binary PPM). A failed check is printed as `FAIL: ...` and the exit status is 1.

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: typed state, the form, the confirmation, the booking summary. |
| `app.css` | The page's own style, with the phone layout. |
| `main.c` | The catalogue, the rules, the handlers, the harness and the scripted session with its checks. |
| `build.sh` | Runs `jinnc`, builds with `cc` against the SDK, runs both link modes. |

## Build and run

```sh
export JINN_SDK_DIR=/path/to/jinn-sdk-1.0.0-preview.1-macos-arm64
sh build.sh            # both link modes; or: sh build.sh dynamic | static
```

The Core components, fonts and stylesheet are read in place from the SDK. The
generated C goes to `build/gen/` and is rebuilt on every run; do not check it
in. The script also compiles the generated C as C++17 (syntax only), and for
`both` checks that the dynamic and static runs wrote the same transcript and
the same frames.

## Expected output

The transcript lists each input and the events it produced (raw pointer and key
events are left out), the frames written and ends with the summary:

```
== workshop-signup (dynamic): build/workshop-signup-dynamic
...
43 frames rendered, 6 written; 71 checks, 0 failed; all checks passed
...
workshop-signup: dynamic and static runs produced identical frames and transcripts
```

## Where to read more

These chapters are in the SDK, under `sdk/share/doc/jinn/`:

- `components.md`: every component above (props, emits, keyboard, where its
  `id` lands).
- `template-language.md`: `@state`, `@if`/`@else`, two-way bindings and
  `j:on-<event>`.
- `generated-c.md`: handler signatures (a `list of text` arrives as a
  `const jinn_list *`) and the list functions (`app_lunch_get`, `app_lunch_clear`).
- `css-rules.md`: `@media`.
- `troubleshooting.md`: where to click a checkbox or a radio and how to
  replace a field's text.

## Things to know

- Validation is deliberately plain: a name, a rough address check and one box.
  It shows where an application's rules go; it is not a validation library.
- The page root carries `kit-page`, which aligns its children to the start; the
  page's own rule sets `align-items: stretch` so the columns fill the surface.
- No window, no payment and no real booking: the places left are a table in
  `main.c`.
