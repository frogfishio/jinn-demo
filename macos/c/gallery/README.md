<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Gallery: the Core components, in every theme and scheme

One page that shows 71 of the 118 Core components, grouped on eight sections
(a tab strip switches between them), and one program that renders it headless
in all sixteen looks the Kit documents (eight themes, each light and dark) and
then uses each interactive component once, checking what the application ended
up with. There is no window.

It is a reference for *which components you can drive from C and how*: a
component holds no state of its own, so each one here is a few attributes in
`app.xhtml` and a handler or two in `main.c`. Where the SDK has a controller
for a component, the handler asks it; where it does not, the component is not
in the gallery (see "Left out" below) rather than imitated.

## What it teaches

- **The page is the state.** A checkbox is the bool the page binds; a radio's
  `checked`, a tab's `selected`, a menu's `open` and a dialog's `open` are set by
  the application's handler after the event, never by the component. Two-way
  props (`value`, `checked`, `values`, `lower`, `upper`) are written by the
  binding before the handler runs. `sdk/share/doc/jinn/components.md` says which
  is which for every component.
- **Controllers answer; the application adopts.** The number field, the stepper,
  the slider and the range ask the numeric controller; the autocomplete and the
  combobox the suggestion controller; the date field the temporal one; the
  toolbar and the accordion their navigation and toggle functions. A handler
  calls the controller and projects its answer (text, error, `can_decrease`,
  open list, active row) back into the page.
- **Looks are the host's job.** `jinn_kit_apply_theme` makes the page show a theme
  and scheme in one patch; the page changes nothing. The program applies all
  sixteen to the same page and state.
- **Finding what has no `id`.** A segment, a chip or a menu item takes no `id`
  prop, so the page wraps the group in an element that has one and the program
  clicks the n-th `button` inside it (the pattern `troubleshooting.md` gives for
  a switch). Rows of a suggestion list get their ids from
  `jinn_kit_suggestion_id`, which hex-encodes the key.
- **Honest scripting.** Pointer input goes through `jinn_renderer_feed_pointer_with`
  at the middle of an element's rectangle (or a fraction along it for a slider
  or a list box); keys go through `jinn_renderer_feed_key`; text through
  `jinn_renderer_feed_text`. Nothing is poked into the document.

## The sections

| Section | Components | What the script does with them |
| --- | --- | --- |
| Actions | `kit-button` (four variants, three sizes, disabled, pending, icon-only), `kit-chip`, `kit-badge`, `kit-toolbar`, `kit-menu-button`, `kit-menu`, `kit-menu-item`, `kit-menu-checkbox`, `kit-menu-radio`, `kit-menu-separator`, `block-dropdown-button`, `block-split-button` | Presses each button kind, a disabled one (no press) and a pending one; toggles chips; toggles a toolbar button, then moves between toolbar items with the arrows, Home and End through `jinn_kit_toolbar_destination`; opens the menu and picks an item, a checkbox item and a radio item, closes it with Escape; opens the dropdown and the split button's menu and picks an item. |
| Text entry | `kit-text-field`, `kit-textarea`, `kit-number-field`, `kit-date-field`, `kit-autocomplete`, `kit-combobox` | Types into a field; a refused email (error on leaving the field) fixed by retyping; a read-only and a disabled field take nothing; steps and refuses an amount (off the grid, out of range) through the numeric controller; refuses a blocked date and accepts an allowed one through the date field controller; filters, navigates and chooses a suggestion by keys and by click, and opens a combobox from its button. |
| Choices | `kit-checkbox`, `kit-switch`, `kit-radio-group`, `kit-radio`, `kit-segmented`, `kit-segment`, `kit-select`, `kit-optional-select`, `kit-multi-select`, `kit-slider`, `kit-range`, `kit-stepper` | Clicks a checkbox, a switch, a radio and a segment (and moves the segment with an arrow); chooses from a select and an optional select by keys; extends a multi-selection with Shift+Arrow; presses a slider track, moves a range end by click and key and is refused when it would pass the other end; steps a stepper. |
| Lists | `kit-list`, `kit-list-action`, `kit-list-item`, `block-list-view`, `block-load-more` | Presses an action row, moves between rows with the arrow key, presses a disabled row (nothing), toggles a switch inside a passive row, selects a list view row, loads pages until the feed ends. |
| Navigation | `kit-tabs`, `kit-tab`, `kit-tab-panel`, `kit-nav`, `kit-nav-item`, `block-breadcrumb`, `kit-accordion`, `kit-accordion-panel`, `block-bottom-navigation` | Switches a tab and its panel (and moves with an arrow); selects a navigation item; goes to a breadcrumb ancestor (the application drops the rest of the path); opens an accordion panel through `jinn_kit_accordion_toggle`, moves between headers with `jinn_kit_accordion_destination`; selects a bottom-navigation destination. |
| Feedback | `kit-alert`, `kit-progress`, `kit-status-bar`, `block-loader`, `block-circular-progress` (indeterminate), `block-content-state`, `block-skeleton`, `block-step-indicator`, `kit-dialog`, `kit-tooltip` | Dismisses an alert (the application removes it with `@if`); advances a progress bar, a status bar and a step indicator from one number; invokes a content state's action (the placeholder becomes "All done" and loses its button); shows a tooltip; opens a modal dialog and closes it with Escape, with Cancel and with Delete. |
| Layout | `kit-card`, `kit-surface`, `kit-divider`, `kit-header-bar`, `block-field-group`, `block-responsive-pane`, `block-app-shell` | Types into a field inside a field group; folds and unfolds a panel; selects in an application frame's side navigation. (`kit-card` and `kit-header-bar` are on every section.) |
| More | `block-otp-field`, `block-duration-field`, `block-masked-field`, `block-rich-rating`, `block-color-palette`, `block-avatar`, `block-wizard`, `block-carousel`, `block-popover`, `block-drawer` | Refuses and accepts a code, a duration and a phone number (the application checks the committed text); rates and clears; picks a swatch; steps a wizard to Finish and back; browses a carousel; opens a popover and closes it with Escape; folds a drawer. |

## The looks

`jinn_kit.h` names eight themes (`cupertino`, `cupertino-glass`, `ios`,
`ios-glass`, `wish`, `fluent`, `adwaita`, `material`) and two schemes (`light`,
`dark`). The program applies each of the 16 combinations to the live page and
renders **every one of the eight sections in each** (128 frames), checking every
render for style diagnostics. The transcript prints a short fingerprint of each
frame, so two builds can be compared line by line, and the program checks that
the 16 looks give 16 different frames. Writing 128 images would be slow and
large, so it writes **all eight sections in `cupertino` light, the Choices
section in each of the other 15 looks**, and five frames taken during the
interactions (a text entry, the choices after use, the tooltip, the open dialog
and the popover); 28 files in `build/out-<mode>/`, none checked in.

A look is a host decision: `show_looks` in `main.c` is the whole of the code
that changes it, and it changes one attribute set on the page's root per look.

## What the program checks

111 checks (the count is printed at the end of the transcript):

- each interactive component above changes the state it should and nothing else
  (a disabled button does not press, a read-only field takes no text, a refused
  value is explained and does not replace the accepted one);
- the controllers and the page agree (the slider's value, the range ends, the
  number draft, the open suggestion list);
- keyboard navigation lands where the controller says (toolbar, accordion, tabs,
  list, segments, multi-select);
- every render in every look reports no diagnostics, the 16 looks differ, and
  `jinn_sdk_identity_json()` matches the headers;
- for `both` link modes: the dynamic and static runs print the same transcript
  (which includes a fingerprint of each of the 128 look frames) and write
  identical files; the generated C compiles as C++17; every component the SDK
  ships is named in this README (a check against the SDK, so a new component
  cannot be missed).

## Left out, and why

Of the 118 components the manual lists, 47 are not in the gallery. The reasons,
using the manual's own words for what the application has to supply:

**Needs a Kit controller that the gallery does not exercise** (the controller is
in a public header; a lesson covers some):
`kit-calendar`, `kit-date-picker`, `kit-time-picker` (temporal models;
`demos/lesson-10-calendar` is the whole story; the gallery uses the date field
only), `block-multi-calendar` (two month grids built from the same models),
`kit-command-palette` (`jinn_kit_commands.h`), `kit-context-menu`
(`jinn_kit_menu.h`), `kit-workspace-frame` (`demos/lesson-12-workspace`),
`kit-tree`, `kit-rich-tree`, `kit-tree-accessory`, `kit-tree-feedback`,
`block-tree-picker` (`jinn_kit_tree.h`, a JSON model of rows).

**Needs behaviour that has no C route** (`components.md` says the application owns
it and no header provides a model, so the gallery would have to write one):
`kit-table` (records, windowing, selection, focus and sorting), `kit-windowed-list`
(which rows are mounted), `kit-wheel` and `kit-calendar-wheel-panel` (wheel models
and pointer routing), `kit-toast` (the toast queue, timing and actions),
`block-sortable-list` (drag), `block-swipe-actions` (swipe), `block-pull-to-refresh`
(pull gesture), `block-split-view` (divider sizing), `block-docking-workspace` and
`block-dock-pane` (docking layout), `block-managed-window` and `block-window-layer`
(window management), `block-tile` and `block-tile-layout` (reordering and
resizing a dashboard), `block-color-gradient` (pointer position to saturation and
brightness), `block-media-controls` (playback). `block-breadcrumb` is in, but
only for a path that fits: which ancestors go into the overflow menu is a
fit decision the manual leaves to the application, and no header provides it.

**Not enough in the manual to use it without guessing:**
`block-circular-progress` is in, but only indeterminate: a determinate one needs
the application to supply the arc path in `arc`, and neither `components.md` nor
a header says what path or in which units. `block-mobile-content-shell` needs
"height and the inset values" with no units or meaning given.

**Documented and usable from state alone, not placed here** (the gallery is
long enough; each is a few attributes and one handler, like its neighbours):
`block-action-bar`, `block-action-sheet`, `block-color-editor`, `block-date-range`,
`block-date-time`, `block-editor-tabs`, `block-floating-action`, `block-inspector`,
`block-interval-editor`, `block-master-detail`, `block-multi-select`,
`block-settings`, `block-token-field`, `kit-menu-submenu`, `kit-popup`.

**Covered elsewhere or inside others:** `kit-validation-summary` is the heart of
`demos/forms`; `kit-field-description` is inside every field component (its
helper, pending and error lines) and is not used on its own.

## Files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: typed state, the header and tab strip, the eight sections. |
| `app.css` | The page's own style (layout only; colours come from the Kit's variables). |
| `main.c` | The application: handlers and controllers, the harness, the look tour and the interaction pass with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## Build and run

```sh
bosun sync build
```

The Core components, fonts and stylesheet are read in place from the SDK that `bosun sync` installs under `packages/`. The
generated C goes to `build/gen/` and is rebuilt on every run; do not check it in.
A run takes about ten seconds per link mode.

## Expected output

The transcript starts with the look tour, one line of fingerprints per look, then
each input and the events it produced, and ends with the summary:

```
== gallery (dynamic): build/gallery-dynamic
jinn SDK 1.0.0-preview.1 (build ...)
look: cupertino / light (2 attribute ops)
...
look: material / dark (1 attribute ops)
  actions 1f3a..., text ..., choices ..., lists ..., navigation ..., feedback ..., layout ..., more ...
16 looks rendered, 16 different Actions frames
> click #btn-primary
...
534 frames rendered, 28 written; 111 checks, 0 failed; all checks passed
...
gallery: dynamic and static runs produced identical frames and transcripts
```

A failed check is printed as `FAIL: ...` and the exit status is 1.

## Where to read more

In the SDK, under `sdk/share/doc/jinn/`:

- `components.md`: every component's props, slots, emits, keyboard and pointer
  behaviour and its controller header (this gallery follows its "Controller:"
  lines).
- `template-language.md`: `@state`, `@include("jinn:core/...")`, `@if`, `@for`,
  `j:on-<emit>` and slots.
- `generated-c.md`: handler signatures for inlined and module components and the
  list functions (`app_tools_set_pressed`, `app_feed_push`, ...).
- `troubleshooting.md`: where to click a switch, why a field's `commit` and a
  button's `press` can both fire, and how to replace a field's text.
- `jinn_kit.h`: the themes, the schemes and the order of installation.
- `jinn_kit_numeric.h`, `jinn_kit_suggestions.h`, `jinn_kit_temporal.h`,
  `jinn_kit_toolbar.h`, `jinn_kit_accordion.h`: the controllers used here
  (`jinn_kit.h` does not include `jinn_kit_accordion.h`; `main.c` does).

## Things to know

- Switching a section uses `@if` inside a plain `div` with `role="tabpanel"`.
  `kit-tab-panel` is used for the tabs inside the Navigation section; `jinnc` does
  not accept one `kit-tab-panel` inside another through any other component
  (`error[component_recursion]`), which is why the outer panels are plain
  elements.
- The page root carries no `data-theme` or `data-scheme`: the host applies them
  (`jinn_kit_apply_theme`), once at start-up and sixteen times in the tour.
- `kit-toolbar` and the accordion move focus only when `focus_target` *changes*.
  Setting it to the id it already has does nothing, so the toolbar's `remember`
  handler and the accordion's `toggle` handler clear it once focus has arrived;
  without that, a second Arrow move to the same item after clicking elsewhere
  leaves focus where it was (the script checks both).
- The options of an inline list (`kit-multi-select`) have no box of their own,
  so the script presses the list at a fraction of its height to choose a row.
- The page's size is 960x840 CSS px. `kit-page` makes the page a column that fits
  the frame; if the content were taller, flex items would shrink instead of the
  page scrolling, which the header bar shows in a too-short frame.
