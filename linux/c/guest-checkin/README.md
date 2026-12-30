<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Guest check-in: a front desk in five scripts

![The hotel front desk in Arabic, laid out from right to left](../../../docs/images/guest-checkin.png)

A hotel front desk checks in today's international arrivals. Names, origins and
notes stay in each guest's own script (Japanese, Arabic, Greek, Cyrillic,
Vietnamese, German) while the desk's interface switches language live between
English, German, Japanese, Arabic and Vietnamese. In Arabic the whole page
turns right to left.

The header bar carries the desk's name and a select that changes the language of
every label at once. A list of list actions holds the arrivals, each row showing
the guest's name, origin and status. Tabs split the record into registration,
room and note, with text fields, a select for the room, a textarea for the note
and a checkbox for the passport check. A button checks the guest in (or undoes
it) and a menu button opens a menu that prints the registration card, adds a
walk-in guest or records a no-show. Every action lands in the desk log, which
rewrites itself in the language on screen.

The program is **headless**, like all the desktop examples here: `main.c`
scripts the input, renders offscreen and checks the result. There is no window.

## What it teaches

- **A screen whose every string is state.** The page declares one text state per
  label (`@state tab_room: text`, ...) and `desk_project` in `handlers.c` sets
  them all from the language table in `model.c`. Changing the language is one
  handler that changes `Desk.lang` and projects again; setters given the value
  a field already holds do nothing, so only the text that changed is patched.
- **Data that is not translated.** The typed data (names, notes) never goes
  through the table; a language change leaves it as it was, and the session
  checks it.
- **Right to left from one attribute.** `dir="{{ dir }}"` and `lang="{{ lang }}"`
  on the page root are bound to state. In Arabic the tabs, columns, text
  alignment, select arrows and the menu follow the direction; the session checks
  that the first tab is the rightmost, that ArrowLeft moves to the tab on the
  left, and that the menu aligns to the button's inline start.
- **Names inside sentences.** A log line holds a guest's name in the middle of a
  sentence in another script. The name is wrapped in the Unicode isolates FSI and
  PDI so an Arabic name cannot turn a Vietnamese sentence around.
- **Real text editing in several scripts.** The session types Japanese one
  character at a time, steps and selects by kanji, types decomposed Vietnamese and
  checks that one arrow step or one Backspace takes a letter with its marks,
  types Greek, pastes Cyrillic, and checks the caret of an Arabic word inside a
  left-to-right field. It reads the field with `jinn_renderer_text_input_state_json`,
  `jinn_renderer_selected_text` and `jinn_renderer_text_input_geometry_json`.
- **Glyph coverage as a check.** Before each frame is written the font report
  (`jinn_renderer_font_report_json`) is read for glyphs no registered face could
  draw.
- **Components.** `kit-header-bar`, `kit-select`, `kit-list`, `kit-list-action`,
  `kit-tabs`, `kit-tab`, `kit-tab-panel`, `kit-text-field`, `kit-textarea`,
  `kit-checkbox`, `kit-button`, `kit-menu-button`, `kit-menu` and
  `kit-menu-item`. The component reference is `sdk/share/doc/jinn/components.md`.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: header, arrivals list, tabbed record, actions, log. Compiled by `jinnc --target c`. |
| `app.css` | The application layout, including its narrow arrangement (`@media`). |
| `model.h`, `model.c` | The desk in plain C99, no Jinn: the arrivals, the table of interface strings (one row per string, one column per language), the log. |
| `handlers.h`, `handlers.c` | `desk_project` (model to page state) and the page's handlers. The `Desk` is the `user` pointer given to `app_new`. |
| `main.c` | The host: boot, the settle loop, helpers to click, type and read, and the scripted session with its checks. |
| `fonts/` | `NotoSansArabic.ttf`, Noto Sans Arabic by The Noto Project Authors (https://github.com/notofonts/arabic), and `OFL.txt`, its licence (SIL Open Font License 1.1). The font is not covered by this repository's MIT licence. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## The session

1. Six arrivals, each name in its own script, nothing checked in (frame 1).
2. Open Layla's record and her note, which starts with a flight number (frame 2).
3. Add a walk-in guest from the menu, type a Japanese name one character at a time,
   step and select with the arrows, then Vietnamese with combining marks, Greek,
   a pasted Cyrillic word and an Arabic origin (frame 3).
4. Switch to German: the longest labels. Check in without the passport (refused),
   tick the box, choose a room, check in, open the long menu, print the
   registration card (frame 4).
5. Switch to Arabic: the page mirrors. Check in Layla, open the menu, press
   Escape, read the note back (frames 5 to 7).
6. Switch to Japanese and check Misaki in; the log is rewritten (frame 8).
7. Switch to Vietnamese and check Ngoc in; the log reads correctly with an Arabic
   name inside a Vietnamese sentence (frame 9).
8. Record a no-show from the menu (frame 10).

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
-pedantic` against `libjinn.so` and again against `libjinn.a`, runs both and
compares their frames. The generated C goes to `build/gen/` and is rebuilt on
every run; do not check it in.

The program takes `<fonts-dir> <out-dir> <arabic-font>`; `bosun.capt` passes
them. The ten frames are written as PPM under `build/out-dynamic/` and
`build/out-static/`.

## Expected output

The transcript lists each input and the events it produced, then the frames
written. Shortened, for the shared-library build, with Bosun's verdict last.
The font line and the glyph count come from the missing Japanese font: see
"Things to know".

```
jinn SDK 1.0.4 (build fe3f92310c53)
fonts: bundled Noto Sans, Noto Sans Arabic, Japanese not available (Japanese frames show missing glyphs)
theme: cupertino / light (0 attribute ops)
  16 glyphs have no face before arrivals
frame: 1100x760 -> 01-arrivals.ppm
...
159 frames rendered, 10 written; 98 checks, 0 failed; all checks passed
...
PASS: 20 passed, 0 failed, 0 could not be judged
```

A failed check is printed as `FAIL: ...` and the exit status is 1.

## Things to know

- **Japanese needs a font the SDK does not ship.** The bundled Noto Sans covers
  Latin, Greek, Cyrillic and Vietnamese; Arabic comes from `fonts/`. For
  Japanese the program looks for `Arial Unicode.ttf` at its macOS path
  (`/System/Library/Fonts/Supplemental/`), which does not exist on Linux, and registers
  it if found (`jinn_renderer_add_font` refuses font collections such as
  `.ttc`, which is what macOS's Japanese faces are). Without it the session still
  passes, Japanese draws as missing glyphs, and the font report's count is
  printed instead of checked. With it, frames depend on that file, so they are
  identical between the two link modes on one machine but not a claim about
  another machine.
- **`kit-checkbox` and `kit-text-field` put their `id` on the native input**, so
  a click at the centre of that id works. `kit-select` is chosen with the
  keyboard (click, arrows, Enter): `choose` in `main.c`.
- **Every control has an `id`** the page gives it (`field-name`, `check-in`,
  `menu-print`, ...) because the script finds elements by id.
- **Handlers get the fields of the component's emit.** `j:on-change="edit_name"`
  on a text field gives `app_on_edit_name(c, user, value)`; the two-way binding
  has already written the page's `name`.
- **The page is one flex column** (`.desk > * { align-self: stretch; }`): without
  that the header bar keeps its content width.

## What is left out

- **Per-platform looks and capture.** This version renders in one theme
  (`cupertino`, light). Nothing here is a claim about other platforms.
- **Host font discovery.** A real host asks the operating system for fallback
  faces; the SDK offers a registration call but no discovery, so only the
  optional Japanese file above is tried.
- **Arabic reading-order assertions on the heading.** The caret and run order of
  the Arabic record heading are not queried; the checks use the field caret and
  the layout rectangles instead.

## Make it yours

Add a sixth language: one more column in `model.c`'s table, one more option in
the select, and a case in `lang_dir` if it is written right to left.
