<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# jinn demos

Example programs for **jinn**, a passive UI engine: your application owns the
window, the event loop and the clock; jinn holds a document, lays it out,
renders it to a CPU frame and turns the input you feed it into events.

Every demo here uses jinn only the way any outside developer can: through the
**jinn SDK** (the compiled library, its C headers, the `jinnc` component
compiler and its resource bundle), located by one environment variable,
`JINN_SDK_DIR`. Nothing here contains or reproduces any part of jinn itself.

> **Pre-release.** These demos build against an SDK preview that has not been
> published yet. Until it is, they cannot be built outside the machines that
> have a local build of it. The SDK and these demos are **macOS on Apple silicon
> (arm64) only** for now, and everything runs headless: no window is opened;
> each program scripts its input, renders offscreen and checks the result.

## The examples

Five groups: small apps, tutorial lessons, samples, task apps and tools. Each example's own
README says what it teaches, how to build and run it, what to expect and which
chapter of the SDK's manual (`sdk/share/doc/jinn/`) to read next. The manual
is where to learn how to use jinn; the headers in `sdk/include/` are the
contract for every C function.

### Small apps

| Example | Shows |
| --- | --- |
| [`demos/todo-c`](demos/todo-c) | The bare engine API in C (`jinn.h` only): load a document, render, feed input, read events, apply JSON patches. |
| [`demos/hello-c`](demos/hello-c) | The C quick start with Core components: compile a page with `jinnc --target c`, install the component stylesheet, icons, fonts and theme, handle a button press. |
| [`demos/todo-rc`](demos/todo-rc) | `todo-c`'s app as compiled components: page state, two-way binding, a keyed list of components, component events, one patch per flush. |

### The lessons

The tutorial lessons, in C. Each is one screen built from Core components
(lesson 5 from plain elements), a handful of handlers and a scripted headless
session with checks; read them in order. Lesson 14 is the exception: a whole
application of several files.

| Lesson | Shows |
| --- | --- |
| [`demos/lesson-01-first-app`](demos/lesson-01-first-app) | A text field, a button and a line of text: state, two-way binding, a handler, the input-events-flush-render loop. |
| [`demos/lesson-02-actions`](demos/lesson-02-actions) | Two buttons with two handlers changing state through the generated setters. |
| [`demos/lesson-03-text-entry`](demos/lesson-03-text-entry) | A draft versus an accepted value: `commit` and press into one validating handler. |
| [`demos/lesson-04-choices`](demos/lesson-04-choices) | A checkbox and a switch bound to booleans; defaults restored by writing state. |
| [`demos/lesson-05-keyed-lists`](demos/lesson-05-keyed-lists) | A keyed list of records, a form's `submit`, rows that keep their identity. |
| [`demos/lesson-06-tabs`](demos/lesson-06-tabs) | Tabs and panels whose fields keep their drafts; the application accepts the selection. |
| [`demos/lesson-07-dialogs`](demos/lesson-07-dialogs) | A modal confirmation dialog: open from state, Escape emits `close`, actions slot. |
| [`demos/lesson-08-numbers`](demos/lesson-08-numbers) | An exact decimal draft: `kit-number-field` with the numeric controller (`jinn_kit_numeric.h`): validate, accept, step. |
| [`demos/lesson-09-sliders`](demos/lesson-09-sliders) | A stepped slider and a readout on one value, with the slider controller and the range pair. |
| [`demos/lesson-10-calendar`](demos/lesson-10-calendar) | A calendar with the temporal models (`jinn_kit_temporal.h`): browse, zoom, keyboard, choose a day; date and time models on their own. |
| [`demos/lesson-11-suggestions`](demos/lesson-11-suggestions) | An autocomplete over a catalogue with the suggestions controller (`jinn_kit_suggestions.h`). |
| [`demos/lesson-12-workspace`](demos/lesson-12-workspace) | Three resizable, collapsible panes with the workspace model (`jinn_kit_workspace.h`). |
| [`demos/lesson-13-theme-switching`](demos/lesson-13-theme-switching) | Light and dark from application state (`data-scheme`) and the host's `jinn_kit_apply_theme`. |
| [`demos/lesson-14-notes-app`](demos/lesson-14-notes-app) | Fieldnotes, a complete notes app: navigation, editing, search, settings, a narrow layout and JSON persistence, with the model, JSON and storage code in plain C99. |

The lessons are numbered as in the tutorial series. Lessons 8 to 12 teach the
Kit controller headers one at a time (`jinn_kit_numeric.h`,
`jinn_kit_temporal.h`, `jinn_kit_suggestions.h`, `jinn_kit_workspace.h`):
the component draws and reports input, the controller is the behaviour, and the
application connects them. The gallery then uses several together. Lessons 10 and 11 need row types that the SDK ships as schema files; their
pages include them with `@include("jinn:core/temporal")` and
`@include("jinn:core/suggestions")` (nothing is copied).

### Samples

| Example | Shows |
| --- | --- |
| [`demos/components`](demos/components) | The template language compiled to static output: includes, components with props and slots, scoped component CSS. |
| [`demos/forms`](demos/forms) | A form screen: a field group, text fields, a textarea, radio buttons and a checkbox, a validation summary that shows and clears errors and moves focus on request, and a save that can fail, be cancelled or be withdrawn. |
| [`demos/gallery`](demos/gallery) | The Core components in all eight themes, light and dark: 71 of the 118 on eight sections, a scripted interaction for each interactive one, and a list of those left out and why. |

### Task apps

Whole task screens built from Core components, each with a scripted headless
session that walks a user's journey and checks every step.

| Example | Shows |
| --- | --- |
| [`demos/notebook`](demos/notebook) | A note-bound action sheet (`block-action-sheet`) driven from plain application state, with pin, archive and restore, a revision guard on each choice, and focus moved with `focus-target`. |
| [`demos/trip-planner`](demos/trip-planner) | A weekend trip planner: cards with badges, filter chips, a dismissible rain alert, book and cancel buttons and an accordion packing list, as a keyed list projected from a C model, at desktop and phone width. |
| [`demos/workshop-signup`](demos/workshop-signup) | A workshop registration form: text fields, a select, radios, an optional select, a textarea and checkboxes, a live booking summary, errors that appear on the first attempt and stay live, a confirmation, and a phone layout. |
| [`demos/home-climate`](demos/home-climate) | A heating task screen: a segmented room picker, switches, a slider, a two-thumb range, a number field and a stepper on the numeric controllers, with an overview and an energy estimate that follow every change, plus a narrow layout. |
| [`demos/phone-support-desk`](demos/phone-support-desk) | A keyboard-only call-desk app: a tabbed call queue, a call form, a transfer menu, a confirmation dialog and function keys, driven by a session that checks focus after every key. |
| [`demos/guest-checkin`](demos/guest-checkin) | A front desk in five scripts: names and notes typed in Japanese, Arabic, Greek, Cyrillic and Vietnamese, an interface that switches between five languages live (Arabic turns the page right to left), tabs, a list, a menu and a log. |

### Tools

| Example | Shows |
| --- | --- |
| [`demos/render`](demos/render) | `render <document>`: load a jinn document (or a compiled page's static output), render one CPU frame with the SDK's fonts, print the render diagnostics and write a PPM. A utility to copy. |

Read `todo-c`, `hello-c`, `components` and `todo-rc` in that order: each builds
on the one before.

## Requirements

- macOS 14 or later on Apple silicon, with Xcode's command-line tools (`cc`).
- The jinn SDK for macOS arm64, unpacked anywhere. `JINN_SDK_DIR` is the
  archive's top folder (`jinn-sdk-<version>-macos-arm64/`), the one that holds
  `bin/jinnc`, `sdk/include`, `sdk/lib` and the SDK's own `README.md`.
  `build.sh` scripts print the compiler's `--version`, and every program checks
  that the library it loaded has the identity (`JINN_SDK_VERSION` and
  `JINN_SDK_BUILD_ID` in `jinn_sdk.h`) of the headers it was built with.
  `pkg-config` is optional: the build scripts spell the link lines out, and
  the SDK's `sdk/lib/pkgconfig/jinn.pc` / `jinn-static.pc` give the same flags
  (`PKG_CONFIG_PATH="$JINN_SDK_DIR/sdk/lib/pkgconfig"`).
- `python3` (standard library only) for the repository check.

## Build and run

```sh
export JINN_SDK_DIR=/path/to/jinn-sdk-1.0.0-preview.1-macos-arm64
sh demos/hello-c/build.sh     # one demo, dynamic and static
sh check.sh                   # everything (see below)
```

Each demo's `build.sh` compiles with plain `cc`, links once against
`libjinn.dylib` and once against `libjinn.a`, runs both, and exits non-zero if
the program's own checks fail or the two link modes disagree. Everything a
build writes (generated C, static output, binaries, PPM frames) goes to the
demo's `build/` directory, which is ignored. Generated code is never checked
in: it is made from the SDK you build with.

The Core component templates, schemas, stylesheet and fonts are read in place
from the SDK (`jinnc --components "$JINN_SDK_DIR/sdk/share/jinn/components"`,
`$JINN_SDK_DIR/sdk/share/jinn/fonts`); this repository never copies them.

## The repository check

```sh
JINN_SDK_DIR=... sh check.sh             # manifest, content scan, all demos
JINN_SDK_DIR=... sh check.sh --no-build  # manifest and content scan only
```

It verifies `LICENSE-MANIFEST.json` (`python3 tools/license_manifest.py
verify`), scans every file for content that must not be here (home-directory
and temporary paths, credentials, licence identifiers other than MIT, copies of
SDK files, build output), then builds and runs every demo in both link modes.
Maintainers can add content patterns from a file outside the repository with
`JINN_DEMO_PRIVATE_PATTERNS=<file>` (one `label<TAB>regex` per line); without
it the check says "additional content patterns: not supplied" and goes on.

## Licence

The files in this repository that are listed in `LICENSE-MANIFEST.json` are
licensed under the MIT License (`LICENSE`). Each carries
`SPDX-License-Identifier: MIT`, except files that cannot hold a comment, which
the manifest covers on its own (the one exception is below). After changing or adding a file, run
`python3 tools/license_manifest.py generate`.

**The MIT License here covers only these demo files.** It grants no right to
the jinn SDK. The SDK (library, headers, compiler, component resources) is
proprietary software, separately licensed under the Frogfish Community
License; its fonts are under the SIL Open Font License. Building or running
these demos means using the SDK under its own licence. "jinn" and "Frogfish"
are trademarks of their owner; the MIT License grants no right to them.

### Third-party files

One file in this repository is not MIT: `demos/guest-checkin/fonts/NotoSansArabic.ttf`
(Noto Sans Arabic, The Noto Project Authors), licensed under the SIL Open Font
License 1.1. Its licence text is `demos/guest-checkin/fonts/OFL.txt`. The owner
allowed this font in the repository on 16 December 2026 as a named third-party
file under its own licence. It and its licence text are listed in the
`third_party` section of `LICENSE-MANIFEST.json`, not under the MIT files, and
`tools/license_manifest.py` allows exactly those two paths; any other file of a
type without a marking rule fails `verify`.
