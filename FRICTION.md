<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Friction found while building these demos

These demos are the first programs written against the jinn SDK from the
outside: only the unpacked SDK, `cc` and the SDK's own documentation. This file
records what an outside developer would trip on. It describes the SDK preview
the demos were written against (1.0.0-preview.1, macOS arm64, a local
pre-release build); items may be fixed in later previews. Revisited against a
later local build of the same preview version (`jinnc 0.2.1`, build id
`d954d1d0aadd...`, not a release); struck-through items are fixed there.

## Getting started

1. ~~**Which directory is the SDK.**~~ *Partly fixed: the SDK README and sample
   now use `JINN_SDK_DIR` and define it as the directory holding `bin/`, `sdk/`
   and the README. The archive still unpacks into a versioned inner folder, so
   the variable names that folder, not the place you unpacked to. Original text:* The archive unpacks into a versioned
   directory (`jinn-sdk-<version>-macos-arm64/`). `JINN_SDK_DIR` must point at
   that inner directory, not at the place you unpacked to. The SDK has no
   canonical environment variable: its own sample uses `JINN_SDK` and
   defaults to a path relative to itself, these demos use `JINN_SDK_DIR`.
2. ~~**No pkg-config or CMake package.**~~ *Fixed for pkg-config: the SDK now
   ships `sdk/lib/pkgconfig/jinn.pc` and `jinn-static.pc` (found relative to
   themselves; variables `components`, `fontsdir`, `jinnc`), verified with
   `hello-c` in both modes. Still no `jinnConfig.cmake` (the sample has its own
   `CMakeLists.txt`), and pkg-config is not installed on stock macOS, so these
   demos keep the explicit link lines. Original text:* There is no `jinn.pc` and no
   `jinnConfig.cmake`. The link line, in particular the static one
   (`libjinn.a -framework CoreFoundation -liconv -lm`), is known only from the
   SDK README and its sample's `build.sh`.
3. ~~**`jinnc` has no `--help` or `--version`.**~~ *Fixed: `jinnc --help` and
   `--version` (`jinnc 0.2.1`) work. The README and headers name
   `JINN_SDK_VERSION`/`JINN_SDK_BUILD_ID`, but `jinnc --version` prints the
   compiler's own number, not the SDK's version or build id, so a compiler
   from another SDK build is still not detectable from the compiler alone. Original text:* `jinnc --help` prints the usage
   after "unknown option"; `jinnc --version` is "unknown command". There is no
   way to ask `jinnc` which SDK it belongs to, although the README says to use
   the compiler, headers and library of the same SDK. (The library answers
   `jinn_sdk_identity_json()`.)
4. **Different minimum macOS versions.** The library needs macOS 11, `jinnc`
   needs macOS 14 (stated once in the README's limits).

## The compiler's usage text

5. ~~**It describes a different product.**~~ *Fixed: the usage text now
   names only the jinn headers and library. Original text:* The linking line in `jinnc`'s usage
   names a runtime source file and a static library file that the SDK does not
   ship, and a documentation file that is not in the SDK. In the SDK the
   runtime is already inside `libjinn`, and the correct link line is the
   README's. Someone reading only the usage text would look for files that do
   not exist.
6. **`--target rust` is advertised** but cannot be used: the Rust code it
   generates needs Rust libraries that are not available. Only `--target c` and the
   static output (no `--target`) are usable with this SDK.
7. ~~**A missing component does not mention `--components`.**~~ *Fixed in `jinnc
   0.2.2`: the error now ends with a note, "pass `--components <dir>` for each
   directory of components the page uses (an SDK keeps its Core components in
   `sdk/share/jinn/components`)". Original text:* Compiling a page
   that uses Core components without `--components` failed with
   `no component 'kit-button' (looked for components/kit-button/kit-button.xhtml)`.
   The fix (pass `--components "$JINN_SDK_DIR/sdk/share/jinn/components"`) was
   only in the README.

## Missing documentation

8. **No template-language reference.** Nothing in the SDK documents the
   language `jinnc` compiles: `@state`, `@type`, `@prop`, `@emit`, `@include`,
   `@style`, `@if`/`@else`, `@for ... key (...)`, `{{ }}` expressions and
   filters such as `plural`, `{{-- --}}` comments, `j:on-<event>`,
   `j:bind-value`, `j:class-<name>`, `j:slot`, `:host` in component CSS. These
   demos were written by following existing examples; the usage text lists the
   event names for `j:on-<event>` and nothing else.
9. **No list of Core components and their props and events.** The only
   description of what `kit-text-field` or `kit-button` accept is the template
   and `binding-ports.json` under `sdk/share/jinn/components/`, which are
   product data rather than documentation. For example, that
   `value="{{ name }}"` on `kit-text-field` is two-way (typing updates `name`)
   is visible only from the SDK sample.
10. **No reference for the JSON shapes.** Event JSON, node JSON
    (`{"id","tag","attrs":[[k,v],...],"children":[...]}`), patch operations
    and the static-output manifest are described by fragments in header
    comments and by example. A bare-API program (`todo-c`) has to learn the
    patch operation names (`create_element`, `set_attribute`, `insert`,
    `set_text`, ...) from an existing program.
11. **Generated code is the API reference for compiled pages.** What
    `app_new`, `app_flush`, `app_dispatch`, the state getters and setters and
    the list helpers (`todo_items_push`, `todo_items_set_done`) look like is
    learnt by reading the generated header. That works, but there is no
    document describing the naming scheme before you generate.

## New in this build

21. **Unchanged and still open:** the usage text still advertises `--target
    rust` (item 6); a page using Core components without `--components` still
    fails with the missing-component message and no hint (item 7); the
    template-language and component references (items 8 to 11) are still not in
    the SDK.
22. **Headers still mention things outside the SDK.** Item 12 is only partly
    fixed: `jinn.h` still speaks of "native Rust host adapters" and Rust's
    `add_stylesheet`, `jinn_kit_commands.h` of "the exact Rust state machine",
    and `jinn_rt.h` of "the C twin of the runtime behind jinnc's Rust output"
    and the Rust runtime's list assignment. An outside C developer cannot
    resolve any of these.
23. **The `.pc` files are not relocatable by rpath.** `jinn.pc`'s dynamic
    link line hard-codes an absolute rpath to the SDK's `sdk/lib`, so a binary
    built that way stops loading `libjinn.dylib` if the SDK moves; the README
    says to use `@executable_path` for that case but gives no pkg-config
    recipe for it.
24. **The identity check needs string matching.** The SDK gives
    `jinn_sdk_identity_json()` and the matching macros but no function that
    compares them, so every program carries its own `strstr` on
    `"build_id":"..."` and `"public_version":"..."` (done in all four demos).
    The JSON has no spaces after `:` today; that format is not documented.
25. **The sample's default rpath is relative to the sample.** Its `build.sh`
    uses `@executable_path/../../../sdk/lib` unless `JINN_SDK_DIR` or
    `BUILD_DIR` is set; the demos always set an absolute rpath.
26. **The SDK now ships the MIT text byte-for-byte.** `LICENSES/MIT.txt` in the
    archive is identical to this repository's `LICENSE`, which tripped the
    check's "copy of an SDK file" scan; `check.sh` now leaves `LICENSES/` out
    of that comparison.
27. **The SDK is still a local build.** `LOCAL-BUILD-NOT-A-RELEASE.txt` and the
    README say it is not published, so these demos still cannot be built from
    anything public.

## Found porting the tutorial lessons (jinnc 0.2.2)

Lessons 1 to 7 and 13 of the tutorial series are `demos/lesson-*`. Written
against `jinnc 0.2.2` (SDK build id `026f85ec603d...`, still a local build).
Items 6 and 8 to 11 above are unchanged in this build: the usage text still
lists `--target rust`, and there is still no template-language, component or
JSON-shape reference in the SDK. Everything below was found by writing
the lessons from the SDK alone.

28. **Rendering before the Kit stylesheet is installed reports diagnostics.**
    A page whose CSS uses the Kit's colour variables (`color:
    var(--kit-fg-muted)`, as the lessons' `.intro` rule does) renders with
    `{"code":"variable_resolution","message":"undefined custom property
    `--kit-fg-muted`"}` until `jinn_kit_install_style` has put the stylesheet
    in the document. The README says to install the stylesheet and `hello-c`
    does it after a first `settle()`, which works only because its page uses
    no Kit variable. Nothing says that the variables come with the stylesheet,
    or that `jinn_kit_install_style` needs the mounted root and so forces
    "mount, then install, then render". I looked in `jinn_kit.h`, the README
    and the sample. The lessons flush the mount without rendering. The header
    does describe `jinn_renderer_bind_stylesheet` with `jinn_kit_css()` as a
    host sheet that can be bound before mounting; whether the Kit variables
    resolve that way was not tried.
29. **One click can run a handler twice, and the event order is only in the
    component templates.** `kit-text-field` emits `commit` on Enter and on
    blur, so pressing a button after editing a field delivers `blur`
    (`commit`), then `activate` (`press`); lesson 3 wires both to one handler
    and it runs twice for one click. This is visible only from reading
    `kit-text-field.xhtml` and from the transcript; no header or document
    lists the order of `pointer`, `blur`, `focus`, `activate`, `input`, `submit`
    for a click. (Item 18 covers `activate` then `submit` only.)
30. **Which element takes the click on a compound component.** To toggle a
    `kit-checkbox` or `kit-switch` the lessons click the component's own
    `<label>`, found by walking the node JSON from a wrapper `id` the page
    adds. Clicking the centre of the wrapper `div` was not tried; nothing in
    the SDK says which part of a Core component is the target, and the
    component templates do not take an `id` that lands on the label (the
    checkbox's `id` goes to its hidden input).
31. **Value shapes seen only by observation.** A checkbox or switch emits
    `input` with `"value":"true"` or `"false"` (a string); `{{ flag }}` prints
    `true` / `false`; a boolean attribute such as `hidden` or `open` appears in
    the node JSON only while it is on (the lessons test presence); the
    `plural` and `default` filters behave as the lessons use them. All of it is
    in item 8's missing reference.
32. **Replacing a field's text needs `jinn_renderer_select_all`.** Typing into
    a field that already holds text appends at the caret (the click lands at
    the end of short text). `jinn_renderer_select_all` followed by
    `jinn_renderer_feed_text` replaces it, which the lessons use, but the
    page and quick start never mention a way to replace instead of append.
33. **Keyboard behaviour is described per component, in template comments.**
    That `kit-dialog` closes through `close` on Escape (the application
    clears `open`), and that `kit-tabs` moves selection with the arrow keys
    (`selection-navigation="horizontal"`, the `select` event still goes to the
    page) are visible from the templates and from running them; the headers
    describe `jinn_renderer_feed_key` generally. Both work from C as
    described in the template comments.
34. **No way to know a component's C support before using it.** The README
    names the Core components that leave behaviour to the application (windowed
    lists, table, wheel pickers, drag and drop, surfaces, toasts, tooltips,
    context menus). The lessons' components (`kit-button`, `kit-text-field`,
    `kit-checkbox`, `kit-switch`, `kit-tabs`, `kit-tab`, `kit-tab-panel`,
    `kit-dialog`) all behaved as their templates promise in C, so nothing was
    skipped, but there is no per-component list to check this before writing a
    lesson.

## Found porting lessons 8 to 12 (the Kit controllers, jinnc 0.2.2)

Lessons 8 to 12 are the only programs here that use `jinn_kit_numeric.h`,
`jinn_kit_temporal.h`, `jinn_kit_suggestions.h` and `jinn_kit_workspace.h`.
Every call in those headers that a lesson needed worked from C as the header
comments say; each controller was used from page handlers and again on its own.
Nothing was skipped. What an outside developer would trip on:

35. **A page cannot include the SDK's schema files.** `kit-calendar` and
    `kit-autocomplete` take row types (`kit_calendar_week`, `kit_weekday`,
    `kit_calendar_period_row`, `kit_suggestion`) that a page must declare.
    The SDK ships them (`sdk/share/jinn/temporal.xhtml`, `suggestions.xhtml`,
    `types/core.xhtml`), but `@include` resolves only relative to the page
    (`included file not found (looked for temporal.xhtml)`), and
    `--components` directories are not searched for includes. A public page
    therefore has to copy the file next to itself, or, as lessons 10 and 11
    do, `build.sh` links the SDK's directory into `build/` and the page
    includes `build/sdk-types/temporal.xhtml`. Nothing in the README or
    `jinnc --help` says which file defines which type or that includes work
    this way; I found the files by listing `sdk/share/jinn`. An include
    search path (or `--components` also serving `@include`) would fix it.
36. **Controller headers do not say how they connect to components.** No
    header or document says which `@emit` of which component feeds which
    controller function, or which component props the controller's results
    belong in. Found by reading the component templates and by trial: `kit-number-field` `change`/`commit`/`step` to
    `jinn_kit_number_field_edit`/`commit`/`step`; `kit-calendar`
    `browse {months}` to `jinn_kit_calendar_browse_page` (the header also has
    `jinn_kit_calendar_browse` taking months, and the event's field is called
    `months` but only ever carries -1 or 1); `navigate {date, pressed, shift}`
    to `navigate_from`; `select {date}` to `activate`; `kit-autocomplete`
    `navigate`/`select`/`close` to `_key`/`_choose`/`_close`;
    `kit-workspace-frame` `resize`/`navigate`/`toggle` to
    `_pointer`/`_key`/`_toggle`. A table of "component, event, function" in
    each header, or in the README, would remove the guesswork.
37. **The rows are the application's job and are not documented.** Nothing
    provides the 6x7 day grid, the 4x3 month or year grid, the two-letter
    weekday headings, the `tab` values ("0" for the cell with the cursor, "-1"
    otherwise), the `day-<date>` / `period-<mode>-<date>` element ids that
    `active_id` must name, or the `current` text (`"date"` marks today; the
    model has no clock, so the lesson never marks it). `jinn_kit_calendar_cells`
    and `_periods` give dates only; about 100 lines of projection per page
    follow, and an outside developer has only the component template to learn
    them from. The same for
    autocomplete: the row's `id` must be `jinn_kit_suggestion_id(field, key)`
    and `active_id` `jinn_kit_suggestions_active_id(...)`, which the header
    comments do not connect to the component.
38. **Domain declared twice.** `kit-slider` and `kit-number-field` take
    `minimum`, `maximum` and `step` as text attributes in the page, while the
    controller takes scaled integers in `jinn_kit_number_rules`. Nothing links
    the two, so a page and its rules can disagree without any diagnostic (the
    lessons keep them equal by hand, "0.25" in the page and 25 in the rules).
    The same for `kit-workspace-frame`'s `start_min` and friends against the
    model's `minimum[]`.
39. **Return values and untouched outputs.** Observed, not documented:
    `jinn_kit_suggestions_key` and `_choose` return true with `committed`
    false when the list is closed, the key is unknown or the choice is
    disabled, and then leave the `jinn_kit_selection` unwritten (reading it
    uninitialised crashed a probe; the header only says `committed` is set
    false first and that the result is borrowed). `jinn_kit_calendar_request_resolve`
    for an `ACTIVATE` of a day reports the date in `update.date` and leaves
    `update.calendar.selected` empty, while the stateful `_activate` sets
    `selected`. `jinn_kit_suggestions_active_id` returns an allocated empty
    string, not NULL, when no row is active. After a selection the query
    becomes the choice's `value` (`APL`), not its label.
40. **Numeric details.** `jinn_kit_number_parse` accepts `-1` and `101` as
    VALID with a range 0..100: it checks the text and the precision only, the
    range is checked by `jinn_kit_number_draft_status`, `_allows` and commit
    (the header does not say so). A step button on `kit-number-field`
    commits its result as well as changing the draft (the header's `step`
    comment does not say). `jinn_kit_number_resolve` with a STEP request
    returns PROJECT_TEXT with the next grid value formatted.
41. **Workspace details.** `jinn_kit_workspace_init(&w, 784.0)` gives panes of
    220, 328 and 220: the width includes two 8-pixel dividers, which no
    comment states. Arrow keys on a divider move it 8 pixels, Shift 32, Home
    and End go to the limits; none of this is documented. The comment on
    `_init_sizes` says invalid input preserves the frame, but a zero width and
    an initial centre below its minimum (50 against 100) both returned true
    (the sizes were adjusted: the centre came out as 300 from a layout of 716).
    The component has `*_hidden` props and the model `_set_hidden`; a hidden
    pane "keeps its rail and focus recovery to the application", which no
    lesson covers.
42. **Keys and focus in the Kit components are only discoverable by running.**
    `kit-slider` gives Home, End and the arrows (and PageUp/PageDown, ten
    steps) through the engine's range input, not through the page or the
    controller; the keys go to the focused element, so after pressing a button
    a session must click the slider again (lesson 9 hit this). In lesson 8 the
    arrow keys on `kit-number-field` work only while its text field has focus
    (after a step button click, focus is on the button). The same keys do
    nothing for a day cell until the cell is focused. `kit-date-field`,
    `kit-date-picker`, `kit-time-picker`, `kit-combobox` and `kit-range` have
    controller functions (`jinn_kit_date_field_*`, `_date_picker_*`,
    `_time_picker_*`, `_date_popup_*`, `_time_popup_*`, suggestions in combobox
    mode, `jinn_kit_range_selection_*`), but no lesson uses their components;
    lesson 10 and 9 call those functions without a component, so the
    component-and-controller pairing for them is **not verified** here.

## Header comments

12. **The headers point at things outside the SDK.** Comments in `jinn.h`,
    `jinn_rt.h`, `jinn_kit.h` and `jinn_kit_commands.h` refer to specification
    rules, design documents, source files, a code generator's input file and
    library names that are not part of the SDK, and compare functions with
    their equivalents in another language's API. `jinn_kit_load_fonts` says it
    takes "the repository's fonts/ directory"; in the SDK that is
    `sdk/share/jinn/fonts`.
13. ~~**The headers' licence lines contradict the README.**~~ *Fixed: headers are
   MIT-marked and the archive ships `LICENSING.md` and `LICENSES/MIT.txt` with a
   map of which licence covers which file. Original text:* Every header carries
    a proprietary source-licence identifier, while the README says the SDK is
    under the Community License. An outside developer cannot tell from the
    files which terms apply to the headers.

## Build output

14. ~~**Generated output embeds absolute paths.**~~ *Fixed for generated C:
   comments now give paths relative to the component directory
   (`kit-text-field/kit-text-field.xhtml:33:3`); no absolute path found in the
   generated C of `hello-c` or `todo-rc`, nor in the static output of
   `components`. Original text:* `jinnc --target c` writes the
    absolute path of each Core component template it used into comments in
    the generated C, and the static output's `app.manifest.json` lists the
    absolute paths of every source file. Both therefore reveal where the
    developer's files and SDK live. These demos keep all generated output in
    an ignored `build/` directory.
15. **Comments are dropped from output (good).** `<!-- -->` comments before or
    inside a template, `/* */` in component CSS and `{{-- --}}` all vanish
    from static output, so source files can carry licence headers without
    changing what is built. This is not documented.
16. **Generated C compiles cleanly** with `-std=c99 -Wall -Wextra -Werror
    -pedantic` for every page here, in both link modes. Now also as C++17: the generated C of `hello-c` and
    `todo-rc` and every SDK header compile with `c++ -std=c++17 -Wall -Wextra
    -Werror` (checked once by hand, not part of the build scripts).

## Behaviour worth knowing

17. **`"auto"` theme and scheme.** `jinn_kit_apply_theme(..., "auto", "auto",
    ...)` gives `cupertino` / `light` on macOS; the scheme is always `light`
    because nothing reports the system's scheme.
18. **Click on a submit button = two events.** `activate` on the button, then
    `submit` on its form. A form app must act on `submit` only. The bare-API
    demo documents this; compiled pages route only `submit` to the handler.
19. **Finding nodes from C.** `jinn_document_find_by_attribute` returns the
    first element only, and `set_text` needs a text node's id, so a bare-API
    program reads node JSON to find children. Scripted sessions need `id`
    attributes on components to find what to click (`hello-c` adds two).
20. **Rendering is deterministic across link modes.** Every demo's dynamic
    and static builds produce byte-identical frames (and, for `todo-rc`,
    identical patch logs); the build scripts check this.

## What was left out of the source programs

These demos are rewrites of example programs that were developed alongside
jinn itself. From those programs:

- **todo-c**: the build no longer compiles the library from source; the font
  comes from the SDK instead of a source-tree path; the program takes its
  document, font and output directory as arguments; the notes on how the API
  evolved were replaced by "Things to know". A failure is now also reported
  when any render produces style diagnostics.
- **hello-c**: the build no longer compiles the C runtime, the Core component
  support code or the component data file from source: all of it is inside
  `libjinn` in the SDK. The page was taken over from a sibling quick start
  for another language, with `id` attributes added. The original only wrote
  one frame; this version scripts typing and two presses and checks the
  result.
- **components**: the build line used the compiler from a source build; it
  now uses the SDK's `jinnc`. The original was checked by tests elsewhere in
  the source tree; `check.c` replaces them. The mention of a Rust output
  target was dropped (see item 6).
- **todo-rc**: it now carries its own copies of the page, stylesheet and two
  components (the original read them from a sibling program for another
  language). Dropped: the scripts and C programs that compared its frames and
  patch logs with that sibling program's, compiled other test pages, and
  compiled another application's generated code; all of them need the jinn
  source tree. The final check now covers the app state, both rendered rows
  and style diagnostics, not only the status line.
- No demo in this batch needed a component whose behaviour is not available
  from C, so nothing was cut for that reason.
- **lessons 1 to 7 and 13** (`demos/lesson-*`): the originals are Rust programs
  that run in a window and, with an argument, a headless self-check. These are
  new C programs with the same screens and interactions, authored here: the
  page files are adapted from the lessons (an `id` added to the sentence the
  checks read, the text "reached Rust" changed to "reached C", plain
  `kit-*` components unchanged), the Rust handlers are rewritten as C handlers,
  and the Rust support code is replaced by a small harness in each `main.c`.
  The window, the platform tour and the screenshots were not ported. Lesson 6
  also checks the arrow keys, which the original does not. No lesson needed a
  component whose behaviour is not available from C, so nothing was cut for
  that reason; ~~lessons 8 to 12 are a later batch~~ lessons 8 to 12 are in the last item
  of this list.
- **lessons 8 to 12** (`demos/lesson-08-numbers` to `demos/lesson-12-workspace`):
  as lessons 1 to 7, with the window and screenshots left out. The Rust
  handlers (which called the Kit's Rust controllers) are rewritten against the C
  headers; pages are the originals with an `id` on the readout and, for lessons
  10 and 11, the include of the row types taken from the SDK at build time
  instead of a copy of the schema file (see item 35). Lesson 9's page gained
  `j:on-change` so that the slider controller is consulted. Each session also
  runs the controller's other functions directly, with no component, which the
  originals did not do. Lesson 10 also covers the date and time models of
  `jinn_kit_temporal.h`, which the original lesson (a calendar only) did not.
  No behaviour that the C headers lack was reimplemented in demo code: the day
  and month grids, the row ids and the heading texts the pages project are
  application code in the originals too.
