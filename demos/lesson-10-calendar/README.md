<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 10: Choose a day for your idea

A date chooser with a real calendar model, complete day-grid projection, keyboard navigation and a selected-date readout. Browsing and choosing remain separate actions.

This is the C version of the tutorial lesson of the same name. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.
It is also a worked use of the Kit controller in `jinn_kit_temporal.h`: the
controller is the behaviour, the component only draws and reports input.

## What it teaches

- `kit-calendar` draws rows it is given (`weeks`, `weekdays`, `periods`, `heading`, `active_id`, `mode`) and emits `zoom`, `browse`, `navigate` and `select`; `j:on-zoom`, `j:on-browse`, `j:on-navigate` and `j:on-select` give them to `app_on_zoom`, `app_on_browse`, `app_on_navigate` and `app_on_choose`.
- The model is `jinn_kit_calendar` with `jinn_kit_date_rules`: here 1 January to 31 December 2026 with the 22nd of October disabled. `jinn_kit_calendar_init`, `jinn_kit_calendar_browse_page`, `jinn_kit_calendar_zoom_out`, `jinn_kit_calendar_navigate_from` and `jinn_kit_calendar_activate` are the whole handler code; `jinn_kit_calendar_cells` and `jinn_kit_calendar_periods` give the 6x7 and 4x3 grids that the page's `project` turns into list items (`app_weeks_push`, `app_periods_push`, nested lists built with the generated `app_kit_calendar_day_list_insert`).
- Only `select` on a day changes the selected date; arrows, Next, Previous and the heading change the view. Activating a month or year only drills down (`jinn_kit_calendar_activate` returns false).
- The row types (`kit_calendar_week` and the others) are the SDK's. `build.sh` links the SDK's schema directory into `build/sdk-types` and the page includes `temporal.xhtml` from it, so nothing is copied here.
- The session also calls the model without a component: `jinn_kit_calendar_request_resolve` (a stateless proposal), the date arithmetic (`jinn_kit_date_parse`, `format`, `weekday`, `add_days`, `add_months`, `allows`), `jinn_kit_date_resolve`, the date field (`jinn_kit_date_field_*`), the date picker model (`jinn_kit_date_picker_*`) and the time side of the header (`jinn_kit_time_*`, `jinn_kit_time_picker_*`), none of which has a component in this page.

## The session

The session starts on October 2026, chooses the 21st with a click, moves the cursor with ArrowRight (it skips the disabled 22nd, selecting nothing) and chooses the 24th with Enter, shows that the disabled day cannot be chosen, browses to December (and not beyond) and back, zooms out to the months and the years, drills down through March, and checks the heading, mode, selection and cursor at each step. Then the checks for the date and time functions above. It renders offscreen at 900x720 and writes a few
frames (`build/out-dynamic/NN-<step>.ppm`, binary PPM). A failed check is
printed as `FAIL: ...` and the exit status is 1.

| File | What it is |
| --- | --- |
| `app.xhtml` | The page. |
| `app.css` | The page's own style. |
| `main.c` | The handlers, the harness (the same in every lesson) and the scripted session with its checks. |
| `build.sh` | Runs `jinnc`, builds with `cc` against the SDK, runs both link modes. |
| `build/sdk-types` | Created by `build.sh` (a link, never checked in) to the SDK's schema directory, so the page can include the SDK's own row types. |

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

The page's `@include` is resolved relative to the page, so `build.sh` links
`build/sdk-types` to `$JINN_SDK_DIR/sdk/share/jinn` before running `jinnc`.

## Expected output

The transcript lists each input, the events it produced (raw pointer events
are left out), and the frames written, and ends with the summary:

```
== lesson-10-calendar: build/lesson-10-calendar-dynamic
jinn SDK 1.0.0-preview.1 (build ...)
...
N frames rendered, M written; K checks, 0 failed; all checks passed
...
lesson-10-calendar: dynamic and static runs produced identical frames and transcripts
```

## Things to know

- Weeks start on Monday (`week_start` 0 in `jinn_kit_calendar_init`); `jinn_kit_date_weekday` counts Monday as 0.
- There is no clock in the model: the page does not mark today (`current` stays `false`).
- `jinn_kit_calendar_request_resolve` for an activation reports the date in `update.date`; the proposed calendar's `selected` is left empty. Use `date`.
- A blank grid cell has the zero date (year 0).
- The weekday headings are two letters of the English names; this lesson does not localise anything.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
