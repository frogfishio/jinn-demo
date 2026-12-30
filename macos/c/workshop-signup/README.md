<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Workshop sign-up: a registration form with a live booking summary

![The workshop form filled in, with the booking summary beside it](../../../docs/images/workshop-signup.png)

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

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: typed state, the form, the confirmation, the booking summary. |
| `app.css` | The page's own style, with the phone layout. |
| `main.c` | The catalogue, the rules, the handlers, the harness and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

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
frame: 1100x760 -> 01-form.ppm
> click #reserve
...
43 frames rendered, 6 written; 71 checks, 0 failed; all checks passed
...
PASS: 16 passed, 0 failed, 0 could not be judged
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
