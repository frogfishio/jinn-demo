<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Forms: a contact form with validation and a save that can fail

A small, realistic form screen built from Core components: a field group with
text fields, a textarea, a choice (radio buttons) and a checkbox, a validation
summary that lists what is wrong and clears as the user fixes it, and a save
that is accepted, can fail, can be cancelled, and is withdrawn when the user
edits again.

The page (`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`)
supplies the handlers the page declares and drives a headless session with
checks. There is no window.

## What it teaches

- **Which part is Jinn's and which is yours.** The form's `submit` event only
  says that the user asked to save. What is valid, what the messages say, and
  what a save means are the application's: `main.c` holds the rules
  (`name_problem`, `email_problem`, `message_problem`) and the page shows their
  result through props (`error="{{ name_error }}"`) and a list of issues.
- **Field groups and fields.** `block-field-group` (a `fieldset` with a legend
  and a description), `kit-text-field` (`required`, `readonly`, `disabled`,
  `helper`, `error`, `kind`), `kit-textarea`, `kit-radio-group` with `kit-radio`
  (its `checked` is one-way: the `select` handler sets the state that drives it)
  and `kit-checkbox` (`checked` is two-way, `change` also reports it). The
  component reference is in `sdk/share/doc/jinn/components.md`.
- **The validation summary.** `kit-validation-summary` takes
  `list of kit_validation_issue` (the row type comes from
  `@include("jinn:core/forms")`; nothing is copied) and a `message`. It hides
  itself when it has neither. Each issue has a stable `key`; `navigable` issues
  are buttons that emit `navigate`.
- **Navigation is a request.** The `navigate` handler checks that the key names
  an issue the page is showing and records the field to focus. The host then
  calls `jinn_renderer_request_focus`, which needs the exact revision just
  rendered and so cannot be done from inside a handler: the harness's `settle`
  does it after the render. An invalid submit asks for the summary itself;
  error updates alone never move focus.
- **Errors appear on submit and clear as they are fixed.** `check(c, 1)` runs
  every rule; `check(c, 0)` runs only the rules of fields that already show an
  error, so an edit can clear an error (or change its message) but never raise
  one.
- **A save is a ticket.** An accepted submit gets a serial number and the owner's
  current epoch. The "provider" is the script, which answers later with
  `complete(epoch, serial, success)`. An answer for a save that was cancelled,
  edited away, reset or already answered is refused, because the epoch moved on
  or no save is pending. One save at a time: Enter in a field cannot start a
  second while one is in flight.
- **Only `submit` saves.** Clicking the native Save button is `activate` on the
  button and then `submit` on the form; the page puts no handler on the button.
  Enter in a text field is `submit` alone. A handler wired to both would run
  twice (see `sdk/share/doc/jinn/troubleshooting.md`).
- **What assistive technology is given.** `jinn_renderer_accessibility_snapshot_json`
  is checked for the role, name, description, `required` and `invalid` of a
  field, and for `read_only`, `disabled` and `checked`. After a failed submit
  the error text is the invalid field's description.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: typed state, the form, the summary, the field groups. |
| `app.css` | The page's own style. |
| `main.c` | The rules and handlers, the harness (as in the lessons, plus serving the application's focus request) and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## The session

`main.c` submits the empty form (three issues, focus on the summary), follows
the first issue to its field, fixes the name, then the email (its message
changes while it is still wrong), then a message that is first too short. It
checks that Enter in the textarea inserts a line break and does not submit,
picks a topic and the checkbox, tries to type into the read-only field and to
click the disabled one, and saves. Then:

1. Enter in a field while the save is in flight starts no second save.
2. The provider fails: the draft is kept, Save is available again, and the
   summary shows a message with no issues.
3. Retry; the first save's late answer is refused.
4. Cancel; the retry's answer is refused too.
5. Save again and edit the name (`select all`, then type): the save is
   withdrawn and its answer is refused.
6. Save once more; the provider succeeds, a repeated answer is refused.
7. Reset clears the draft, the errors and the choices.

It renders offscreen at 640x1120 and writes seven frames
(`build/out-dynamic/NN-<step>.ppm`, binary PPM). A failed check is printed as
`FAIL: ...` and the exit status is 1.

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
frame: 640x1120 -> 01-start.ppm
> click #save
...
52 frames rendered, 7 written; 72 checks, 0 failed; all checks passed
...
PASS: 17 passed, 0 failed, 0 could not be judged
```

A failed check is printed as `FAIL: ...` and the exit status is 1.

## Where to read more

These chapters are in the SDK, under `sdk/share/doc/jinn/`:

- `components.md`: `block-field-group`, `kit-text-field`, `kit-textarea`,
  `kit-radio`, `kit-radio-group`, `kit-checkbox`, `kit-validation-summary`,
  `kit-field-description`, `kit-button` (props, emits, keyboard and pointer
  behaviour, where each component's `id` lands).
- `template-language.md`: `@include("jinn:core/...")`, two-way bindings,
  `j:on-<event>`, `@emit` and the `if` guard.
- `generated-c.md`: handler signatures, including those of a module component
  such as `kit-validation-summary`, and the list functions
  (`app_issues_push`, `app_issues_clear`, ...).
- `protocol.md`: the event order for a click on a submit button and for Enter in
  a field, and the node JSON the checks read.
- `troubleshooting.md`: why a handler runs twice, where to click a checkbox or a
  radio, and how to replace a field's text.

## Things to know

- Validation here is deliberately plain: required fields, a rough address check
  and a minimum length. It is an example of where the application's rules go,
  not a validation library.
- The email check, the issue keys (`name`, `email`, `message`) and the field ids
  are the application's own names; the summary treats keys as opaque text and
  `navigate` carries no command.
- The harness at the top of the session in `main.c` is the lessons' harness,
  with two additions: `settle` serves a focus request after the render it
  needs, and `a11y_is` / `a11y_flag` read the accessibility snapshot.

## What is left out

- Text input state with composition (input method) and the generic binding
  adapter with text adoptions (`jinn_rt.h`): the page's two-way bindings carry
  the values here, and the session feeds committed text, not preedit text. An
  application with an input method reads those parts of `jinn_rt.h` and
  `jinn.h`.
- A summary issue that leads to a field the page has not shown yet (a collapsed
  section that must be opened first) is not part of this form.
- No window and no real save: the provider is the script.
