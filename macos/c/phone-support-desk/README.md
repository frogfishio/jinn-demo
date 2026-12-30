<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Phone support desk

![The support desk during a call: the queue on the left, the call form on the right](../../../docs/images/phone-support-desk.png)

A call handler's screen, built to be driven with both hands on the keyboard: a
queue of callers in three tabs (waiting, on hold, logged today), a form for the
call in progress, a transfer menu and a dialog that asks before a call is ended
without being logged. Function keys (F2 answer next, F4 hold or resume, F6 jump
between queue and call, F8 log, F9 end call) work whatever has focus, and after
every action focus lands on the next sensible control.

The program is **headless**, like all the desktop examples here: `main.c`
scripts the input, renders offscreen and checks the result. After launch the
script uses no pointer at all: it feeds key presses and committed text, and after
each step it says which element must hold focus and that the element shows the
keyboard focus indicator.

## What it teaches

- **A keyboard-only application.** `kit-tabs` (arrows, Home and End move and
  open), `kit-list navigation="vertical"` (the whole queue is one Tab stop; arrows
  move without answering, Enter answers), `kit-select`, `kit-radio` (one stop,
  arrows change the choice), `kit-textarea` (Enter is a new line, Tab still
  leaves), `kit-menu` with `kit-menu-button` (Escape returns focus to the button)
  and `kit-dialog` (focus enters it, Tab stays inside, Escape returns focus to
  where it opened from) all work from `jinn_renderer_feed_key` alone.
- **Function keys are the host's.** The renderer reports every key as a `key`
  event; `settle` in `main.c` reads it before the page's own dispatch and passes
  F-keys to `desk_key`. The desk's shortcuts sleep while the dialog is open.
- **Asking for focus.** A handler cannot focus anything: it has neither the
  renderer nor a rendered revision. The desk records the id of the element it
  wants in `pending_focus`, and `settle` calls `jinn_renderer_request_focus` after
  the render that follows the flush, with `JINN_FOCUS_VISIBLE` so the indicator
  shows. This is how a row that leaves the queue hands focus to the next one.
- **State that is projected, not shared.** `model.c` (plain C99, no Jinn) owns the
  calls and the rules. Each handler changes the desk and calls `desk_project`,
  which copies it into the page's state; the keyed lists
  (`@for (c of waiting) key (c.id)`) are cleared and pushed again every turn and
  keep their rows.
- **Two-way bound fields, one-way choices.** The select and the textarea write
  `reason` and `notes` themselves; the radios and the tabs are one-way and the
  handler says which is checked or open.
- **A narrow layout.** One `@media (max-width: 600px)` rule set stacks the header
  and puts the queue above the call; the session renders at 390x844 and checks
  that the controls fit.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: typed state, tabs and panels, the queue, the call form, the menu, the dialog. |
| `app.css` | Layout and the phone layout; colours come from the Kit's variables. |
| `model.h`, `model.c` | The morning's calls and the desk's rules, including where focus goes next. Plain C99. |
| `handlers.h`, `handlers.c` | The handlers, `desk_project` and `desk_key`. |
| `main.c` | The harness and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## The session

1. Launch: nothing has focus, four callers wait, no call is open. The queue on a
   phone-sized surface.
2. F6 with nothing focused reaches the queue; Shift+Tab and Tab wrap around its
   one stop.
3. Arrows, Home and End walk the tabs and open their panels; Tab enters the
   queue, arrows, Home and End move through it without answering a caller.
4. Enter answers Tomas Herrera; focus lands on the reason. The select opens with
   Enter and Space, Escape changes nothing, Enter commits "Billing query".
5. The radios: arrows change the priority and wrap through Low, Normal and Urgent.
6. The notes take typing and a new line; F2 and F8 typed as words are only words;
   Tab and Shift+Tab leave the field.
7. The transfer menu opens with Enter, wraps with the arrows, Home and End, and
   Escape returns focus to the button.
8. F8 logs the call and focus goes to the next caller. F2 answers Priya Raman;
   F8 on an empty form names the missing reason and focuses it.
9. F9 opens the dialog: focus enters, Tab holds in both directions, F2 does
   nothing behind it, Escape returns. Space on End call opens it again, Keep
   talking closes it and focus returns to the button.
10. F4 holds the call (the On hold tab opens on the held row) and F4 resumes it;
    F6 jumps between queue and call.
11. F9 and End without logging; focus goes to the next caller. Enter answers
    Joan Whitlock, Space opens the menu, End and Enter transfer her to the duty
    supervisor.
12. The logged panel lists three outcomes and is its own Tab stop.
13. F2 answers the last caller and the surface becomes 390x844.

It writes nine frames (`build/out-dynamic/NN-<step>.ppm`, binary PPM). A failed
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
> launch
> the queue on a phone
> resize to 390x844
...
132 frames rendered, 9 written; 179 checks, 0 failed; all checks passed
...
PASS: 19 passed, 0 failed, 0 could not be judged
```

## Where to read more

These chapters are in the SDK, under `sdk/share/doc/jinn/`:

- `first-application.md` and `generated-c.md`: the loop, the list functions, the
  handler signatures (a bare handler name receives the emit's fields).
- `components.md`: `kit-tabs`, `kit-tab`, `kit-tab-panel`, `kit-list`,
  `kit-list-action`, `kit-select`, `kit-radio-group`, `kit-radio`, `kit-textarea`,
  `kit-button`, `kit-menu-button`, `kit-menu`, `kit-menu-item` and `kit-dialog`,
  each with its keyboard behaviour and where its `id` lands.
- `troubleshooting.md`: keys go to the focused element, and values arrive as text.
- `jinn.h`: `jinn_renderer_request_focus`, `jinn_renderer_focused`,
  `jinn_renderer_pseudo_json` and what `jinn_renderer_feed_key` does by default.

## Things to know

- `kit-menu-button` only asks: it emits `open`. The page owns `transfer_open`,
  passes it to both the button (`expanded`) and the menu (`open`), and clears it
  on the menu's `close` and when an item is chosen.
- `kit-dialog` emits `close` for Escape and the page clears `open`; the Keep
  talking button and `close` share one handler.
- The dialog's own buttons are given `white-space: nowrap` in `app.css`; without
  it the longer label wraps onto two lines.
- Calls leave the queue by changing `place` in the model; their ids are the keys
  of the lists, so a row is never confused with another.
- Notes are held in a fixed 1 KiB buffer per call; longer text is cut.

## What is left out

- **A window and platform looks.** This program is headless and uses one theme
  (`fluent`, light).
- **The telephone.** The calls are the morning's sample data; nothing dials.
- **Pointer input.** The point of the screen is that it needs none; the pointer is
  covered by the other examples.

## Make it yours

Add a fifth transfer target to the menu, or a "Call back later" outcome with its
own status line, and make F8 on a call with `urgent` priority name the engineer
in the logged row.
