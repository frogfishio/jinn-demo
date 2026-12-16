<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Friction found while building these demos

These demos are the first programs written against the jinn SDK from the
outside: only the unpacked SDK, `cc` and the SDK's own documentation. This file
records what an outside developer would trip on. It describes the SDK preview
the demos were written against (1.0.0-preview.1, macOS arm64, a local
pre-release build); items may be fixed in later previews. Revisited against a
later local build of the same preview version (`jinnc 0.2.1`, build id
`d954d1d0aadd...`, not a release); struck-through items are fixed there. Revisited
again against a local build made from a newer private set (`jinnc 0.2.3`,
build id `a168a821fae2...`, runtime ABI 2, still not a release): the 13 public
headers now carry real documentation, `jinnc --help` documents the schema
includes, and items that build resolves are struck through with the words that
resolve them. Items 43 to 46 are new in that revisit.

Revisited a third time with the **reference manual** that the same local build
now ships (`sdk/share/doc/jinn/`, chapters named below; build id `a168a821fae2...`,
still a local build, not a release). Two new examples, `demos/forms` and
`demos/lesson-14-notes-app`, were written from that manual, the headers and
`jinnc --help` alone. Items the manual answers are struck through with the
chapter and, where short, its words; items 47 to 57 are new and name the chapter
or header that should have had the missing fact. The section "Found writing the
forms sample and lesson 14 from the manual" says how far the manual carried.

A fourth round wrote `demos/gallery` (every Core component that works from C,
in all eight themes and both schemes) and `demos/render` (a headless render tool)
from the same manual. Items 58 to 74 are new; the section "`components.md`, component by component"
after them is the list for the product team. The manual again carried the
template language, the generated names and the controller wiring; what it did
not carry is the facts about individual components below.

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
6. ~~**`--target rust` is advertised**~~ *Fixed in `jinnc 0.2.3`: the usage is
   `[--target static|c]` and `--target rust` is refused with "unknown target
   `rust` (static or c)". Original text:* **`--target rust` is advertised** but cannot be used: the Rust code it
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

8. ~~**No template-language reference.**~~ *Fixed by the reference manual:
   `template-language.md` documents every construct listed below: the
   declarations (`@prop`, `@state`, `@type`, `@emit`, `@derive`, `@init`,
   `@style`, `@include`), `{{ }}` and `{{-- --}}`, `@if`/`@else`, `@for ... key`
   ("The `key` is required"), expressions, the formatters ("`upper`, `lower`,
   `fixed(n)`, `plural("one", "many")`, `default("text")`"), `j:bind-value`,
   `j:bind-checked`, `j:class-<name>`, `j:on-<event>` with the table of
   `event.<field>`, slots and `:host`. Both new examples were written from that
   chapter. Still open in 0.2.3, before the manual: `jinnc --help`
   documents `@include` (relative to the including file, and
   `@include("jinn:core/<name>")`) and the `j:on-<event>` names, and the Kit
   headers say which props a controller's results belong in, but `jinn_rt.h`
   still lists "the expression semantics of the template language" among what
   it provides without describing them, and nothing documents `@state`,
   `@for`, filters or `j:bind-*`.* Nothing in the SDK documents the
   language `jinnc` compiles: `@state`, `@type`, `@prop`, `@emit`, `@include`,
   `@style`, `@if`/`@else`, `@for ... key (...)`, `{{ }}` expressions and
   filters such as `plural`, `{{-- --}}` comments, `j:on-<event>`,
   `j:bind-value`, `j:class-<name>`, `j:slot`, `:host` in component CSS. These
   demos were written by following existing examples; the usage text lists the
   event names for `j:on-<event>` and nothing else.
9. ~~**No list of Core components and their props and events.**~~ *Fixed by the
   reference manual: `components.md` has an entry for each of the 118 Core
   components with its props (type, default, "required", "two-way: pass a writable
   field"), slots, emits and their fields, binding ports, "Keyboard:" and
   "Pointer:" notes and where its `id` lands. What it still omits is the allowed
   values of a text prop (item 48). Partly addressed in
   0.2.3: the controller headers give, for the components they pair with
   (`kit-number-field`, `kit-slider`, `kit-range`, `kit-calendar`,
   `kit-date-field`, `kit-date-picker`, `kit-time-picker`, `kit-autocomplete`,
   `kit-combobox`, `kit-workspace-frame`), the events, their fields and the props
   to set. `kit-button`, `kit-text-field` and the rest still have only their
   templates.* The only
   description of what `kit-text-field` or `kit-button` accept is the template
   and `binding-ports.json` under `sdk/share/jinn/components/`, which are
   product data rather than documentation. For example, that
   `value="{{ name }}"` on `kit-text-field` is two-way (typing updates `name`)
   is visible only from the SDK sample.
10. ~~**No reference for the JSON shapes.**~~ *Fixed by the reference manual:
    `protocol.md` gives the event JSON (one flat object, every `type` with its
    fields, the order of events for a click and for Enter), the node JSON
    ("`{"id":N,"tag":T,"attrs":[[name,value],...],"children":[...]}`"), the
    patch operations with their rejection codes, load errors, render diagnostics
    and the last error. The accessibility snapshot is not in it (item 47).
    Original text:* Event JSON, node JSON
    (`{"id","tag","attrs":[[k,v],...],"children":[...]}`), patch operations
    and the static-output manifest are described by fragments in header
    comments and by example. A bare-API program (`todo-c`) has to learn the
    patch operation names (`create_element`, `set_attribute`, `insert`,
    `set_text`, ...) from an existing program.
11. ~~**Generated code is the API reference for compiled pages.**~~ *Fixed by
    the reference manual: `generated-c.md` ("so that you can write the application
    before you generate") gives the naming scheme (`P_name`, `P_set_name`,
    `P_<list>_push` and the rest of the list functions, `P_<type>_new`,
    `P_on_<handler>`), the lifecycle, every handler signature by where the action
    sits, and the static target; `first-application.md` builds a whole program.
    Partly addressed in
    0.2.3: `jinn_rt.h` now gives the order of a page program (`_new`, `_mount`,
    `_flush`, `_root`, the dispatch loop, `_unmount`, `_free`) and says the
    generated header "lists the exact names"; the naming scheme itself (setters,
    list helpers, `_flush_with_text_adoptions`) is still only in the generated
    header.* What
    `app_new`, `app_flush`, `app_dispatch`, the state getters and setters and
    the list helpers (`todo_items_push`, `todo_items_set_done`) look like is
    learnt by reading the generated header. That works, but there is no
    document describing the naming scheme before you generate.

## New in this build

21. ~~**Unchanged and still open:**~~ *Superseded: items 6 and 7 are fixed (see
    them); items 8 to 11 are only partly addressed in 0.2.3. Original text:* the usage text still advertises `--target
    rust` (item 6); a page using Core components without `--components` still
    fails with the missing-component message and no hint (item 7); the
    template-language and component references (items 8 to 11) are still not in
    the SDK.
22. ~~**Headers still mention things outside the SDK.**~~ *Fixed in 0.2.3: no
    header mentions a Rust adapter, "the exact Rust state machine", a Rust
    twin or specification rule numbers (searched for rust, JIN-, spec, `.rs`,
    repository). Original text:* Item 12 is only partly
    fixed: `jinn.h` still speaks of "native Rust host adapters" and Rust's
    `add_stylesheet`, `jinn_kit_commands.h` of "the exact Rust state machine",
    and `jinn_rt.h` of "the C twin of the runtime behind jinnc's Rust output"
    and the Rust runtime's list assignment. An outside C developer cannot
    resolve any of these.
23. **The `.pc` files are not relocatable by rpath.** *0.2.3: the README now says
    the dynamic link line "sets an rpath to the SDK's `sdk/lib`" and what to do
    for a movable binary, but still gives no pkg-config recipe.* `jinn.pc`'s dynamic
    link line hard-codes an absolute rpath to the SDK's `sdk/lib`, so a binary
    built that way stops loading `libjinn.dylib` if the SDK moves; the README
    says to use `@executable_path` for that case but gives no pkg-config
    recipe for it.
24. ~~**The identity check needs string matching.**~~ *Fixed in 0.2.3 as far as
    matters: `jinn_sdk.h` documents the identity ("keys in sorted order and no
    whitespace", the `abi` object keyed by macro name) and offers
    `JINN_SDK_ABI_COUNT` and `JINN_SDK_FOR_EACH_ABI(X)`, and includes `jinn.h` and
    `jinn_kit_tree.h` so every number can be checked from that one header; a
    mismatching header stops the compilation. There is still no function that
    compares the identity, so each demo has a small `sdk_identity_matches` that
    looks every member up with `strstr`. Original text:* The SDK gives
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

28. ~~**Rendering before the Kit stylesheet is installed reports diagnostics.**~~ *Fixed
    in 0.2.3: `jinn_kit.h` lists the order ("mount the page ... flush ... install
    the stylesheet ... apply the theme ... the loop"), says `jinn_kit_install_style`
    "needs that root to exist ... before step 3 it fails with
    JINN_STATUS_NOT_FOUND", that the variables "are defined by the stylesheet's
    rules for the theme attributes that jinn_kit_apply_theme sets" so a page using
    them reports "variable_resolution" diagnostics until both are done, and that a
    host stylesheet (`jinn_kit_css()` with `jinn_renderer_bind_stylesheet`) can be
    bound before mounting but still needs the theme. The lessons already did
    exactly this; the host-stylesheet route was not tried. Original text:*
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
29. ~~**One click can run a handler twice, and the event order is only in the
    component templates.**~~ *Fixed in 0.2.3: `jinn_renderer_poll_event_json` now
    states the order ("the press's `pointer`, then any `blur` and `focus`, then the
    release's `pointer`, then `activate` or `input`. So pressing a button after
    editing a field gives the field's `blur` before the button's `focus` and
    `activate`") and `jinn_kit.h` that `kit-text-field` emits `blur` then `commit`.
    A handler wired to both still runs twice; that is how the lessons use it.
    Original text:* `kit-text-field` emits `commit` on Enter and on
    blur, so pressing a button after editing a field delivers `blur`
    (`commit`), then `activate` (`press`); lesson 3 wires both to one handler
    and it runs twice for one click. This is visible only from reading
    `kit-text-field.xhtml` and from the transcript; no header or document
    lists the order of `pointer`, `blur`, `focus`, `activate`, `input`, `submit`
    for a click. (Item 18 covers `activate` then `submit` only.)
30. ~~**Which element takes the click on a compound component.**~~ *Fixed by
    the reference manual: every entry in `components.md` has a "Pointer:" line
    (`kit-checkbox`: "The enclosing `<label>` is the component root, so a click
    anywhere on the row ... toggles") and a "`id`:" line saying where its `id`
    lands (the native input for `kit-checkbox`, none for `kit-switch`), and
    `troubleshooting.md` ("Where to click a checkbox, radio or switch") gives the
    wrapper recipe for the switch. `demos/forms` and `demos/lesson-14-notes-app`
    click `kit-checkbox` and `kit-radio` by their `id` and it works as written.
    Still open in 0.2.3, before the manual:
    `jinn.h` says a checkbox reports `input` with "true"/"false" and `jinn_kit.h`
    that `kit-checkbox` and `kit-switch` report `change` with `checked` (the
    component's event over the raw one), but nothing says where to click a
    compound component; the lessons still click its `label`.* To toggle a
    `kit-checkbox` or `kit-switch` the lessons click the component's own
    `<label>`, found by walking the node JSON from a wrapper `id` the page
    adds. Clicking the centre of the wrapper `div` was not tried; nothing in
    the SDK says which part of a Core component is the target, and the
    component templates do not take an `id` that lands on the label (the
    checkbox's `id` goes to its hidden input).
31. ~~**Value shapes seen only by observation.**~~ *Documented:
    `troubleshooting.md`, "Values arrive as text" (a checkbox's `input` carries
    `"true"` or `"false"`, `{{ flag }}` prints `true`/`false`, a boolean attribute
    "is on while it is present in the node JSON, whatever its value", `plural`
    prints the word only), and `protocol.md`, Nodes. 0.2.3: the checkbox `input` value
    (`"true"`/`"false"`) is now documented in `jinn.h`; the printing of booleans,
    boolean attributes in node JSON and the `plural`/`default` filters are not.* A checkbox or switch emits
    `input` with `"value":"true"` or `"false"` (a string); `{{ flag }}` prints
    `true` / `false`; a boolean attribute such as `hidden` or `open` appears in
    the node JSON only while it is on (the lessons test presence); the
    `plural` and `default` filters behave as the lessons use them. All of it is
    in item 8's missing reference.
32. ~~**Replacing a field's text needs `jinn_renderer_select_all`.**~~ *Fixed in 0.2.3:
    `jinn_renderer_feed_text` says text "goes in where the click put the caret and
    does not replace the value; to replace the whole value call
    `jinn_renderer_select_all` first". Original text:* Typing into
    a field that already holds text appends at the caret (the click lands at
    the end of short text). `jinn_renderer_select_all` followed by
    `jinn_renderer_feed_text` replaces it, which the lessons use, but the
    page and quick start never mention a way to replace instead of append.
33. ~~**Keyboard behaviour is described per component, in template comments.**~~ *Fixed
    in 0.2.3 for what the lessons use: `jinn_kit.h` describes `kit-tabs` (arrows,
    Home, End, activation, "the page sets `selected`") and `kit-dialog` ("`close`
    for Escape; the page clears `open`"), and `jinn.h` the `selection-navigation`
    rules. Original text:*
    That `kit-dialog` closes through `close` on Escape (the application
    clears `open`), and that `kit-tabs` moves selection with the arrow keys
    (`selection-navigation="horizontal"`, the `select` event still goes to the
    page) are visible from the templates and from running them; the headers
    describe `jinn_renderer_feed_key` generally. Both work from C as
    described in the template comments.
34. ~~**No way to know a component's C support before using it.**~~ *Fixed by
    the reference manual: `troubleshooting.md`, "Which components leave their
    behaviour to the application?", and the entries in `components.md`, which say
    "The application's part:" where there is one (for example `kit-validation-summary`:
    "Navigation is a request: the application moves focus to the field; the
    component never does"). Original text:* The README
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

35. ~~**A page cannot include the SDK's schema files.**~~ *Wrong as reported, and
    resolved: a page can include them. `jinnc --help`: "@include(\"jinn:core/<name>\")
    reads a Core schema file from the Core components directory passed with
    --components ... Names: types native forms commands suggestions temporal
    toolbar table tree tree-presentation wheel". Lessons 10 and 11 use
    `@include("jinn:core/temporal")` and `@include("jinn:core/suggestions")` and
    no longer link anything into `build/`. Which row type each schema defines is
    now named in the temporal and suggestions headers. Original text:* `kit-calendar` and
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
36. ~~**Controller headers do not say how they connect to components.**~~ *Fixed in
    0.2.3: `jinn_kit_numeric.h`, `_temporal.h`, `_suggestions.h` and
    `_workspace.h` each open with "Wiring with the Kit components (the component's
    event as a page names it in j:on-<event>, then the call ...)", a table of
    component, event and function, plus the props to set afterwards; the
    `months` field is explained ("-1 or 1: one page in the current mode"). Original text:* No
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
37. ~~**The rows are the application's job and are not documented.**~~ *Fixed in 0.2.3:
    `jinn_kit_temporal.h` describes the weekday, week, day, period and option
    rows field by field (6 weeks of 7 days, a zero date is a blank cell, `tab`
    "0" for the cursor's cell and "-1" otherwise, `current` "date" for today "(the
    model has no clock)", `active_id` "\"\" when that is zero") and
    `jinn_kit_suggestions.h` the suggestion rows and the shared id prefix. The
    projection code stays the application's, as documented. Original text:* Nothing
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
38. **Domain declared twice.** *0.2.3: now documented ("the controller never sees
    the page and nothing compares the two, so the application keeps them equal",
    with a worked pairing for `kit-slider`), not changed: still no diagnostic when
    they disagree.* `kit-slider` and `kit-number-field` take
    `minimum`, `maximum` and `step` as text attributes in the page, while the
    controller takes scaled integers in `jinn_kit_number_rules`. Nothing links
    the two, so a page and its rules can disagree without any diagnostic (the
    lessons keep them equal by hand, "0.25" in the page and 25 in the rules).
    The same for `kit-workspace-frame`'s `start_min` and friends against the
    model's `minimum[]`.
39. ~~**Return values and untouched outputs.**~~ *Fixed in 0.2.3: `*selection` "is
    written only when *committed is true, so do not read it otherwise"; an
    ACTIVATE of a day "reports effect SELECTION with the date in out->date ... 
    `selected` is not set"; `jinn_kit_suggestions_active_id` "an allocated empty
    string, not NULL"; `_choose` makes the query the choice's value in
    AUTOCOMPLETE mode and its label in COMBOBOX mode. Original text:* Observed, not documented:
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
40. ~~**Numeric details.**~~ *Corrected and documented in 0.2.3: `jinn_kit_number_parse`
    checking syntax and precision only is by design ("Bounds, step and `required`
    are NOT checked: with bounds 0..100, \"-1\" and \"101\" are VALID. Use
    jinn_kit_number_draft_status ..."), a step "is committed as well as written to
    the draft", and STEP resolves to PROJECT_TEXT. Original text (the parse
    behaviour was reported here as a surprise; it is not one):* `jinn_kit_number_parse` accepts `-1` and `101` as
    VALID with a range 0..100: it checks the text and the precision only, the
    range is checked by `jinn_kit_number_draft_status`, `_allows` and commit
    (the header does not say so). A step button on `kit-number-field`
    commits its result as well as changing the draft (the header's `step`
    comment does not say). `jinn_kit_number_resolve` with a STEP request
    returns PROJECT_TEXT with the next grid value formatted.
41. ~~**Workspace details.**~~ *Fixed in 0.2.3: `jinn_kit_workspace.h` says the width
    "includes one 8 px divider between each two panes" (784 gives 220, 328, 220),
    arrows move 8 px and 32 with shift, Home and End go to the minima, a zero
    width or an undersized initial size are "accepted and clamped", and `*_hidden`
    from `hidden[0..2]`. Corrected: the hidden-pane props are bound; "restore
    controls, and moving focus out of a pane that is being hidden, are the
    application's", so no lesson covers it by design. Original text:* `jinn_kit_workspace_init(&w, 784.0)` gives panes of
    220, 328 and 220: the width includes two 8-pixel dividers, which no
    comment states. Arrow keys on a divider move it 8 pixels, Shift 32, Home
    and End go to the limits; none of this is documented. The comment on
    `_init_sizes` says invalid input preserves the frame, but a zero width and
    an initial centre below its minimum (50 against 100) both returned true
    (the sizes were adjusted: the centre came out as 300 from a layout of 716).
    The component has `*_hidden` props and the model `_set_hidden`; a hidden
    pane "keeps its rail and focus recovery to the application", which no
    lesson covers.
42. ~~**Keys and focus in the Kit components are only discoverable by running.**~~
    *Fixed by the reference manual: each entry of `components.md` has a
    "Keyboard:" line (`kit-slider`'s Home, End, PageUp and PageDown included) and
    `troubleshooting.md`, "Keys do nothing", says keys go to the focused element
    and that after a click on a button the field must be clicked again. The
    pairings for `kit-date-field`, `kit-date-picker`, `kit-time-picker`,
    `kit-combobox` and `kit-range` are still not exercised by any lesson here.
    Earlier note, 0.2.3,
    partly: the number header says step comes on ArrowUp/ArrowDown "while the text
    field has focus", and the calendar header lists the day keys; the slider's
    keys (Home, End, PageUp, PageDown) and "keys go to the focused element, so
    click the slider again" are still undocumented. Corrected: the pairings for
    `kit-range` (`lower_change`/`upper_change` to `jinn_kit_range_select_lower`/
    `_upper`), `kit-date-field`, `kit-date-picker`, `kit-time-picker` and
    `kit-combobox` exist in the headers; no lesson runs those components, so they
    are still not exercised here.*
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

## Found revisiting with the 0.2.3 headers

43. ~~**`jinn_rt.h` lists "the expression semantics of the template language"**~~
    *Answered by the manual: `template-language.md`, Expressions (the table of
    forms, precedence, "Ints and floats do not mix"). `jinn_rt.h` itself still
    names the semantics without pointing to that chapter. Original text:* among
    what it provides and describes none (items 8 and 9). `jinnc --help` documents
    the `@include` forms, the `j:on-<event>` names and the `jinn:core/` schema
    names; `@state`, `@prop`, `@emit`, `@for`, `{{ }}`, filters and `j:bind-*` were
    documented nowhere in the SDK.
44. ~~**A missing `--components` on a `jinn:core/` include gives a good first error
    and a noisy rest.**~~ *Explained, not changed: `template-language.md`, Core
    schema files, and `troubleshooting.md` ("followed by an `unknown type` error
    for each row type the include would have declared: fix the first error and
    the rest go away").* Checking lesson 10 without it prints \"this jinnc has no
    built-in Core resources; pass --components <dir> naming the Core components
    directory\", which is exactly what is needed, followed by one `unknown type`
    error for every row type the include would have declared.
45. **The identity check still has no one-line form.** *Still open with the
    manual: `troubleshooting.md` ("Which `jinnc` belongs to which library?") says
    what to compare and `jinn_sdk.h` documents the identity, but there is still no
    helper; both new examples carry the same `sdk_identity_matches`.* `JINN_SDK_FOR_EACH_ABI`
    makes every ABI member nameable and `JINN_SDK_ABI_COUNT` countable, but
    comparing them with the library's JSON means stringising each macro and
    searching the text (a library function cannot do it: it would compare the
    library with itself). The demos carry a 15-line `sdk_identity_matches`; a
    header macro or inline function in `jinn_sdk.h` that does the comparison
    would remove it.
46. ~~**Compound components and focus (items 30 and 42) are the largest remaining
    gap for a C host that scripts or tests input**~~ *Closed by the manual (see
    items 30 and 42; "Pointer:" and "Keyboard:" lines in `components.md`,
    `troubleshooting.md`). Original text:* where a checkbox, switch or
    slider takes a click, and which keys the slider handles, are in no header.

## Found writing the forms sample and lesson 14 from the manual (jinnc 0.2.3)

`demos/forms` and `demos/lesson-14-notes-app` were written from the reference
manual in the SDK, the headers and `jinnc --help`. **How far the manual
carried.** Far: both pages compiled on the first attempt, and every construct,
generated name and handler signature they use was answered by
`template-language.md`, `generated-c.md` and `components.md`, including the
payload argument of a module component's handler (`kit-validation-summary`), the
`@include("jinn:core/forms")` schema, which events a radio, a checkbox, a
textarea and a form emit and in what order (`protocol.md`, Order; `jinn.h`), where
a checkbox's `id` lands and where to click a switch (`components.md`,
`troubleshooting.md`), that Enter in a textarea does not submit, and the
set-up order (`first-application.md`, `jinn_kit.h`). Nothing in the manual was
found to be wrong. The first runs failed only on mistakes in the examples' own
test code. What it did not carry is items 47 to 57; for two of them (48, 49) the
component templates in `sdk/share/jinn/components/` were read, which the manual
should have made unnecessary.

47. **The accessibility snapshot has no documented shape.** `jinn.h` says only
    that `jinn_renderer_accessibility_snapshot_json` exports "the current rendered
    accessibility snapshot as JSON" with an optional `current` map, and
    `protocol.md`, "Other JSON", does not list it. The forms sample checks what a
    screen reader would be given, so the shape was found by printing it: the top
    level has `document`, `revision`, `serial`, `root`, `focused` and `nodes`; each
    node has `id` (the document node's id), `role`, `name`, `description`,
    `bounds`, `children` (ids), and `required`, `invalid`, `read_only`, `disabled`,
    `focusable`, `focused`, `checked` (a bool or `null`), `value`, `labelled_by`,
    `described_by`, `actions` and more. The roles seen were `text_field` (also for
    a textarea, with `multiline`), `radio`, `checkbox`, `button`, `group`,
    `heading`, `list`, `list_item`, `static_text` and `document`. A table in
    `protocol.md`, with the roles and the rule that `description` is what
    `aria-describedby` names, would have saved the guesswork.
48. **`components.md` gives no allowed values for text props.** `variant` and
    `size` of `kit-button`, `kind` and `input_mode` of `kit-text-field`, `icon`
    and `tooltip` are `text` props whose accepted values are only in the comment
    inside each component's template (`variant: primary | secondary | plain |
    destructive`, `kind: text | password | search | email | tel | number`, `icon`:
    "a short glyph"). The prop tables have an empty last column that could carry
    them. The examples use `primary`, `destructive`, `search` and `email`.
    *Gallery batch: still open, and the list is longer; see item 59.*
49. **`kit-validation-summary` hides itself, and the manual does not say so.**
    With no issues and no `message` its root gets `hidden`; with a `message` and no
    issues it is shown (the forms sample uses that for a failed save). Neither is
    in the entry, which describes "a title, an optional message and a list of
    issues"; both were read from the template and then checked in the running
    program.
50. **How a handler moves focus is not shown.** `components.md` says of the
    summary that "Navigation is a request: the application moves focus to the
    field; the component never does", and `jinn.h` that
    `jinn_renderer_request_focus` needs "the exact latest rendered document
    revision". A handler has neither the renderer nor a rendered revision, so the
    request has to be recorded by the handler and made by the loop after the
    render that follows the flush (what `demos/forms` does in `settle`). One
    paragraph and a few lines in `first-application.md` or `troubleshooting.md`
    would say so; the pattern is also the answer to "how does a handler ask the
    host for anything".
51. **`@media` and the size you render at.** `css-rules.md` says queries "match
    against the viewport in CSS px" and that "When no viewport is supplied, media
    rules do not match", but not what the viewport is. It is the `width` and
    `height` given to `jinn_renderer_render` divided by the scale, as the comment
    on that function in `jinn.h` says ("Layout uses a CSS viewport of ..."). Lesson
    14's narrow layout depends on it; it was confirmed by rendering at 390 px. A
    sentence and a pointer to `jinn.h` in the `@media` section would do.
52. **Rendering again after the size changes.** `first-application.md` says to
    render again "only when the document's revision changed or
    `jinn_renderer_needs_redraw` says so". A different surface size is a third
    reason (layout, media queries and hit rectangles all follow it), and
    `jinn_renderer_node_rect` answers from the last render. Nothing says this;
    lesson 14 renders after every resize and the layout follows.
53. **Rebuilding a keyed list every turn is fine, but only experiment says so.**
    `generated-c.md` says rows are tracked by their `@for` key and that `swap`,
    `insert` and `remove` touch only those rows. It does not say that
    `P_<list>_clear` followed by `P_<list>_push` of the same keys within one
    flush keeps every row's nodes. Lesson 14 projects its whole model into the
    page after every event on that basis and checks that a row's document node is
    the same before and after its note is edited (it is). That is the design most
    applications want; it deserves a sentence.
54. **After `jinn_renderer_scroll_into_view_json`.** The header for
    `jinn_renderer_set_scroll_offset` says "Render again to see it"; that for
    scroll-into-view says nothing about it, while `jinn_renderer_node_rect` answers
    from the last render. Lesson 14 always renders after it before taking the
    rectangle to click; the opposite was not tried.
55. **A field group has no accessible name in the snapshot.** `components.md`
    calls `block-field-group` "a labelled fieldset", but the group node of the
    `fieldset` has `name` `""` in the accessibility snapshot (its legend appears
    as a child `static_text`) while its description is exposed. This is
    behaviour, not a manual error; it is worth knowing for anyone who tests
    labels, and `components.md` could say what is exposed.
56. **No way to name one issue of the summary from C.** An issue is a `button`
    with no `id` of its own, and `components.md` says only "A click on a navigable
    issue emits navigate". The forms sample finds the first `button` inside the
    summary by walking its node JSON, which works but is a guess about the
    template's structure. A documented id pattern (the issue's key under the
    summary's `id`, as the suggestions rows have) would let a test name an issue.
    *Gallery batch: the same is true of chips, segments and several other parts;
    see item 58.*
57. **May an application use `jinn_json` and `jinn_buf_json_str` for its own
    data?** `jinn_rt.h` lists "a small strict JSON reader" (`jinn_json_parse`,
    with its limits: 128 levels, UTF-8 checked) and a JSON string writer among the
    runtime's tools; no chapter says whether they are meant for application data or
    only for reading events and nodes. For lesson 14 the brief was to write the
    JSON code in plain C99, so they were not used there; a C developer with a
    notebook file would like to know.

## Found writing the gallery and the render tool from the manual (jinnc 0.2.3)

`demos/gallery` uses 71 of the 118 Core components and `demos/render` the document
and renderer API; both were written from `components.md`, `template-language.md`,
`generated-c.md`, `protocol.md`, `troubleshooting.md` and the headers. **How far
the manual carried.** The page compiled after three clear compiler messages
(a `<` in an attribute, which `template-language.md` warns about; a component nested in itself through a card, item 62; and a handler name used with two signatures); every
handler signature in the generated header matched `generated-c.md`; every inner
id of a `block-` component (`<id>-trigger`, `<id>-menu`, `<id>-next`, ...) was in
its entry and worked as written; the controllers' wiring lines (`Controller:` in
each entry) were enough to drive the number field, slider, range, suggestions,
date field, toolbar and accordion. What it did not carry is below.

58. **Many `kit-` components take no `id`, and the manual does not say so.**
    `kit-chip`, `kit-segment`, `kit-menu-checkbox`, `kit-menu-radio`,
    `kit-nav-item`, `kit-alert` and `kit-progress` have no `id` prop (`jinnc` warns
    `unused_prop` when one is written), and neither the prop table nor an `id:`
    line of their `components.md` entries says what to do. A scripted session (or
    anything that must press them from C) wraps the group in an element that has an
    id and walks its node JSON for the n-th `button`; `troubleshooting.md` gives that
    recipe for `kit-switch` only. Every `block-` entry, in contrast, lists its inner
    ids. An `id:` line for each `kit-` entry saying "none: wrap it" (or an `id` prop)
    would remove the guesswork. The same holds for `kit-combobox`: the entry names
    the input, list, label and description ids but not the arrow button's, and for
    `kit-menu` items (only `kit-menu-item` has an `id`).
59. **Allowed values of text props, beyond item 48.** `components.md` has no values
    for: `kit-badge` `tone` (`accent | neutral | danger`, a template comment),
    `kit-alert` `tone` (`info | success | warning | danger`) and `live` (`polite |
    assertive | off`; template comment), `kit-dialog` `size` (`alert` by default,
    `sheet` only appears as a CSS class), `kit-surface` `scheme` (`light | dark`),
    `kit-menu` `position` (`anchor | point`) and `align`, `block-step-indicator`
    `status` (`complete`, `error` and `disabled` mean something; anything else is
    plain; found only in the Kit stylesheet's selectors) and
    `block-content-state` `phase` (`empty`, `loading`, `error`, `complete`; its
    template and stylesheet). The empty last column of every prop table is the place.
60. **What goes inside `kit-select`, `kit-optional-select` and `kit-multi-select`.**
    All three say "Slots: the default slot", and their examples contain the word
    "Content". The slot takes `<option value="...">Label</option>` (and
    `<optgroup>`); that is in a template comment only. `size` above 1 turns the
    select into a list box.
61. **The options of a list box have no box of their own.** `jinn_renderer_node_rect`
    on an `<option>` of a `kit-multi-select` answers `not_found`: "node N has no box
    in the last render". To choose one by pointer a session presses the *select*
    at a fraction of its height (the gallery uses 15% for the first of four rows),
    or uses the keyboard (click, then Arrow keys; Shift+Arrow extends). Nothing in
    `components.md` or `troubleshooting.md` says so; a sentence under "Where to
    click" would.
62. **Nesting a component through another one is a recursion error.** A
    `kit-tab-panel` inside a `kit-card` inside a `kit-tab-panel` (a card in a page
    section with tabs in the card) fails with `error[component_recursion]:
    component kit-tab-panel uses itself (kit-tab-panel -> kit-card -> kit-tab-panel)`.
    `template-language.md`, "Components", says only that "A component that uses
    itself, directly or through others, is an error". That slotted content counts
    as the container using it is the surprise: a tab strip inside a panel of tabs,
    or one `kit-card` inside another, cannot be written. The gallery's section
    panels are plain `div role="tabpanel"` for that reason.
63. **`focus_target` moves focus only when its value changes.** `kit-toolbar`
    and `kit-accordion` move focus "while focus is inside the group" when the
    application sets `focus_target` to an id. Setting it to the id it already has
    does nothing, so after one Arrow move to an item, a later Arrow move to the same
    item (after the user clicked elsewhere) leaves focus where it was; found by a
    failing check in the gallery. The application has to withdraw the request once
    it has been served (the gallery clears it in the toolbar's `remember` handler,
    which runs when an item gets focus, and in the accordion's `toggle` handler).
    Neither `components.md` nor `jinn_kit_toolbar.h` / `jinn_kit_accordion.h` says
    so.
64. **`kit-page` is used by every lesson and is in no chapter.** The page root
    carries `class="kit-page"` in these examples, copied from the tutorial pages. What it
    does is nowhere in the manual. Two things were learnt only by rendering: the
    page behaves as a flex column that follows the frame's height, so content
    taller than the frame makes its children shrink instead of the page scrolling
    (a header bar lost about 16 px of height in the gallery's first frames, until
    the frame was made taller), and its children were not stretched to the page's
    width until the page's own CSS said `align-self: stretch`.
65. **`jinn_kit.h` does not include every controller header it names.** Its wiring
    comment sends the reader to the top of four controller headers, and its
    includes cover seven; `jinn_kit_accordion.h` and `jinn_kit_commands.h`, which
    `components.md` names for `kit-accordion` and `kit-command-palette`, are
    not among them, so a program using `jinn_kit_accordion_toggle` fails to compile
    ("implicit declaration") until it includes that header itself. The toolbar,
    menu, tree and accordion headers are also missing from the wiring comment.
66. **Reading a list argument in a handler.** A handler for a component whose emit
    carries `list of text` (`kit-multi-select`, `kit-optional-select`
    `change(values)`) receives `const jinn_list *` whose "items are `const char *`"
    (`generated-c.md`). The chapter does not say how to read an item;
    `jinn_rt.h` has `jinn_list_at` returning `void *`, so presumably `*(const char **)`.
    The gallery avoids it by reading the page's own state, which the two-way
    binding has already written (`app_toppings_len`, `app_toppings_get`). One line
    in the "Handlers" section would settle it.
67. **`revision` props and emits.** Most `block-` components have a `revision` prop
    (default 1) and echo it in their emits (`invoke(value, revision)`,
    `select(value, revision)`). Nothing says what it is for: presumably the
    application's stale-event guard (reject an event whose revision is not the
    one it rendered), but `components.md` never states that, and the gallery's
    handlers ignore it. A paragraph in the introduction of `components.md` would
    do.
68. **`block-content-state`: what hides a button.** With `primary_action="retry"`
    and an empty `primary_label` the button is drawn as an empty blue box; with an
    empty `primary_action` it is not drawn at all. The entry says only "up to two
    actions". The `phase` values and the `announcement` prop are likewise
    unexplained (see item 59). `block-list-view` shows this component for any
    `phase` other than `ready`, which its entry does not list.
69. **`block-breadcrumb`: does `items` hold the current location?** The entry
    says "A location path of ancestors" and takes `current` as text; the template
    renders `items` and draws the one whose id equals `current` as plain text, so
    `items` is the whole path *including* the current location. Which ancestors go
    into `overflow` is "what does not fit", a decision the application cannot make
    without a measuring model; the gallery shows a path that fits and uses no
    overflow.
70. **`kit-optional-select`: how does the user choose nothing?** "May have no
    option selected" is the entry's description, but the control has no empty
    option of its own, and the entry does not say whether the application is to
    add an `<option value="">`. The gallery starts empty and takes the first choice
    through `values`; clearing was not tried.
71. **A diagnostic message that points elsewhere.** `padding: lots` gives the
    diagnostic `invalid_value` with the message "expected CSS math function, got
    `lots`", which sounds as if a function were required. `css-rules.md`,
    "Diagnostic codes", lists the codes but not what the messages mean.
72. **Rendering a Kit page without the Kit stylesheet is silent.** The render tool's
    compiled-page sample renders with `diagnostics: 0` and an unthemed look when
    `--kit` is left out, because the Core components' own stylesheets use few of
    the Kit variables; `troubleshooting.md` says rendering early gives
    `variable_resolution` diagnostics, which is true only for rules that use a
    `var(--kit-...)`. A page that uses none of them gives no hint.
73. **The meaning of width, height and scale lives in `jinn.h`.** The size given to
    `jinn_renderer_render` is in device pixels and the layout viewport is that size
    divided by the scale (`jinn.h`, on `jinn_renderer_render` and
    `jinn_renderer_set_scale`); `first-application.md` and `protocol.md` do not say.
    The render tool takes CSS px on its command line and multiplies; item 51 is the
    same fact seen from `@media`.
74. **The theme names are listed in one header comment only.**
    `jinn_kit_apply_theme` takes `auto` or one of eight names (and the legacy
    `macos-glass`), which only the comment on that function lists; the manual's
    chapters never do (`components.md` says the themes and schemes come from the
    stylesheet that the application installs, and stops there). What an unknown
    name does is not stated; the gallery passes known ones only.

## Found porting six task apps from the manual (jinnc 0.2.16)

Notebook, trip planner, workshop sign-up, home climate, phone support desk and guest check-in.
Each item was found by an author who had the manual and the headers only.

75. **A state field and a record type may not share a name in C.** `@state
    book_view` beside `@type book_view` stops `jinnc` ("would both be
    `app_book_view` in C; rename one"). The message is clear; the template
    chapter does not warn of it.
76. **`block-action-sheet` has no controller and its contract is one line.**
    The manual says the application sets `open` after `more` and clears it after
    `close` or `invoke`. It does not say that the sheet does not close itself on
    `invoke`, or that `revision` is only a number echoed back, so a guard
    against a stale choice is the application's to write.
77. **A generated record constructor takes every field.** `app_block_action_new`
    wants all six, although the type gives defaults for four.
78. **Handler parameter names are only in the generated header.** Two arguments
    ending in `id` become `id` and `id1`; a bare `j:on-toggle="f"` passes the
    emit's payload (`int64_t panel_key`), a written argument passes what was
    written. The manual shows neither rule.
79. **`focus-target` has no stated semantics.** Set to an id it focuses that
    element; it stays set, so the application clears it once the element holds
    focus. Found by trial (see also item 50).
80. **Reserved class names are not listed.** `class="list"` picked up a Kit
    panel style; `kit-page` aligns its children to the start, so a header or a
    grid body shrinks to its content until the page's own rule says
    `align-items: stretch` (see also item 64).
81. **Slotted text carries the template's trailing newline.** The text of a
    `kit-chip` or `kit-segment` button reads `"Indoors\n"` in node JSON, so an
    exact match fails; `kit-button` text does not.
82. **More components without an `id`.** `kit-chip`, `kit-segment` and
    `kit-switch` warn `unused_prop` and drop it; the alert's dismiss button is
    reachable only by its `aria-label` (see item 58).
83. **Where a select's highlight starts.** `kit-select` and
    `kit-optional-select` open with the current (or first) option highlighted,
    so N arrow presses and Enter choose option N+1. The Keyboard lines do not
    say so (see also items 60 and 70).
84. **Raw event names differ from emit names.** A transcript shows `input` and
    `selection` where the component emits `change`, and an extra `activate` on a
    tab for Home and End. Both names are documented, the mapping is not.
85. **A user's edit does not change the `value` attribute of a slider input.**
    The page state is new, the node JSON is old. Probably intended (the renderer
    holds the live value); nothing says so. For the same reason the effect of a
    `jinn_text_value` replacement on a refused range end could not be observed
    from C, and `jinn_rt.h` has no worked example of one.
86. **No way to ask where a slider thumb is.** A drag needs the thumb's pixel
    position; only the input's rect is available. A click on a range end jumps
    it to the track centre, which may cross the other end.
87. **`jinn_renderer_feed_key` understates Tab.** The header says Tab and
    Shift+Tab move focus "only within an open modal dialog"; they move it across
    the whole document, with wrapping and one stop per group. That
    `kit-textarea` lets Tab leave the field is not stated either.
88. **Application-wide keys have no recipe.** A function key arrives through
    `jinn_renderer_poll_event_json`; `jinn_event_parse` reads it. The manual
    documents `j:on-key` on elements only.
89. **Order of focus requests after a dialog closes.** Flush, render, then
    `jinn_renderer_request_focus` works; the manual does not say that order is
    safe. `jinn_renderer_pseudo_json`, the only way to ask whether the focus
    ring shows, is described as a debugging aid.
90. **A long dialog button label wraps.** At the default dialog width the label
    breaks onto two lines; the `size` values are in a template comment only
    (item 59).
91. **`<b>` is a deferred element.** It compiles with a `deferred_element`
    warning; a styled `<span>` replaces it.
92. **`jinn_renderer_add_font` refuses a NULL `out_font_id`.** The call returns
    `invalid_argument: out_font_id is NULL`, although `jinn.h` says the
    parameter is "NULL or writable".
93. **`jinn_renderer_add_font` rejects font collections.** The error is
    `font_rejected`, "font collections are not supported"; the header does not
    say so. The SDK ships no CJK or Arabic face and has no font discovery call,
    and every macOS Japanese face is a `.ttc`, so a host must find a single-face
    `.ttf` for Japanese on its own.
94. **`kit-checkbox` shows no `checked` attribute in node JSON after a click**
    (`kit-radio` does). The font report's per-usage key `missing_glyphs` is
    only inferable from the header's prose; no example shows the JSON.

## `components.md`, component by component

Where the entry was not enough to use the component (the list for the product
team). "Trial" means found by running the gallery; "template" means found only by
reading the component's template in `sdk/share/jinn/components/`.

| Component | What was missing or wrong |
| --- | --- |
| `kit-button` | Values of `variant`, `size`, `icon` (template). What `tooltip` does: the template only writes it to a `data-kit-tooltip` attribute, and nothing says whether anything shows it (the gallery uses `kit-tooltip` instead). |
| `kit-chip` | No `id`; how to address it (item 58). |
| `kit-badge` | Values of `tone` (template). |
| `kit-toolbar` | Item `id` becomes the element's id (inferred from "emits invoke with its id"); `separator_before` of `kit_toolbar_item` is described nowhere outside the schema file, and `tab` only as "the item whose tab is 0"; `focus_target` same-value behaviour (item 63, trial). |
| `kit-menu-button`, `kit-menu` | That `menu` is the *id of the `kit-menu`* and `anchor` the *id of the button*; values of `position`, `align`, `width`; `kit-menu-checkbox` and `kit-menu-radio` have no `id` (item 58). |
| `kit-menu-item`, `-checkbox`, `-radio` | That the application closes the menu after a selection (stated for `kit-menu`, not on the items). |
| `block-dropdown-button`, `block-split-button` | What `revision` is for (item 67). |
| `kit-text-field` | Values of `kind` and `input_mode` (item 48). |
| `kit-number-field` | That `minimum`, `maximum` and `current` are for assistive technology only and enforce nothing (only `jinn_kit_numeric.h` says so). |
| `kit-date-field` | Nothing missing for the field; the date rules live in `jinn_kit_temporal.h`. |
| `kit-autocomplete`, `kit-combobox` | The combobox's arrow button has no documented id (item 58); `loading`, `provider_error` and `empty` are not described; row ids are hex-encoded keys, so only `jinn_kit_suggestion_id` gives them (documented in the header, not in `components.md`). |
| `kit-radio`, `kit-radio-group` | Nothing missing. |
| `kit-segmented`, `kit-segment` | `kit-segment` has no `id` (item 58). |
| `kit-select`, `kit-optional-select`, `kit-multi-select` | The content is `<option>` elements (item 60); options have no box (item 61); how to choose "none" in the optional select (item 70). |
| `kit-slider`, `kit-range` | What `value_text`, `lower_text`, `upper_text` do (accessible value text, inferred). |
| `kit-stepper` | The values of `tracking` (`none`, `horizontal`) appear only in the Pointer paragraph. |
| `kit-list`, `kit-list-item`, `kit-list-action` | `kit-list-item` has no `id`; its `leading` text is drawn as a round badge (trial). |
| `block-list-view` | `lane`, `first` and `last` of `block_collection_row` are unused by this component; the `phase` values (item 68). |
| `block-load-more` | Nothing missing. |
| `kit-tabs`, `kit-tab`, `kit-tab-panel` | Panels cannot be nested through another component (item 62). |
| `kit-nav`, `kit-nav-item` | `kit-nav-item` has no `id` (item 58); the values of `icon` are not listed. |
| `block-breadcrumb` | Whether `items` contains the current location (item 69). |
| `kit-accordion`, `kit-accordion-panel` | `focus_target` (item 63); that `panel_key` values must be unique and are what the controller sees. |
| `block-bottom-navigation` | Nothing missing. |
| `kit-alert` | Values of `tone` and `live` (item 59); no `id` (item 58). |
| `kit-progress`, `kit-status-bar` | `kit-progress` has no `id`; what `busy` does on the status bar (it sets `aria-busy` on the message, template). |
| `block-circular-progress` | The format of `arc` (item 59 and the gallery's README): a determinate one cannot be used. |
| `block-content-state` | Values of `phase`; the effect of an empty `primary_action` (item 68). |
| `block-step-indicator` | Values of `status` (item 59). |
| `kit-dialog` | Values of `size`. |
| `kit-tooltip` | Where it is placed (below its anchor; trial) and that nothing shows it on hover: the application decides when. |
| `kit-surface` | Values of `scheme`; what "readable ink" means for content. |
| `kit-header-bar` | Nothing missing. |
| `block-field-group`, `block-responsive-pane`, `block-app-shell` | Nothing missing (their inner ids are listed). |
| `block-otp-field`, `block-duration-field`, `block-masked-field`, `block-rich-rating`, `block-color-palette`, `block-avatar`, `block-wizard`, `block-carousel`, `block-popover`, `block-drawer` | Nothing missing for use; `block-avatar`'s image path (adding an image for `source`) was not exercised; `block-masked-field` shows no mask of its own (the application "formats or validates"). |
| `kit-table`, `kit-windowed-list`, `kit-wheel`, `kit-calendar-wheel-panel`, `kit-toast`, the dragging, swiping and window blocks | The entries say the application owns the model, which is clear, but no header provides one, so they cannot be used from C as documented (the gallery's README lists them). `kit-table` also emits `interact` for every pointer, key, focus and blur event on a row, and the entry leaves "interprets interact/header together with the original input events" unexplained. |
| `block-mobile-content-shell` | The units and meaning of "height and the inset values". |

## Header comments

12. ~~**The headers point at things outside the SDK.**~~ *Fixed in 0.2.3 (see item
    22): `jinn_kit_load_fonts` now registers fonts from "`dir`, wherever the app
    ships them". Original text:* Comments in `jinn.h`,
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
15. ~~**Comments are dropped from output (good).**~~ *Documented:
    `template-language.md`, Files: "XML comments `<!-- -->` are allowed and
    dropped, so a file can carry a licence header without changing what is
    built"; `troubleshooting.md`, Comments. Original text:* `<!-- -->` comments before or
    inside a template, `/* */` in component CSS and `{{-- --}}` all vanish
    from static output, so source files can carry licence headers without
    changing what is built. This is not documented.
16. **Generated C compiles cleanly** with `-std=c99 -Wall -Wextra -Werror
    -pedantic` for every page here, in both link modes. Now also as C++17: the
    generated C of every lesson, `forms` and `gallery` is compiled with `c++
    -std=c++17 -Wall -Wextra -Werror` (syntax only) by its build script; that of
    `hello-c` and `todo-rc` and every SDK header was checked once by hand.

## Behaviour worth knowing

17. ~~**`"auto"` theme and scheme.**~~ *Documented in `jinn_kit.h`:
    `jinn_kit_system_scheme` is "The system's scheme. The host does not report it
    yet: always "light"", and `jinn_kit_platform_theme` names the theme per
    platform. Original text:* `jinn_kit_apply_theme(..., "auto", "auto",
    ...)` gives `cupertino` / `light` on macOS; the scheme is always `light`
    because nothing reports the system's scheme.
18. ~~**Click on a submit button = two events.**~~ *Documented: `protocol.md`,
    Order ("Clicking a submit button gives `activate` on the button and then
    `submit` on the form: act on `submit` only"), `troubleshooting.md` ("A form's
    handler runs twice") and `jinn.h`. Both new examples rely on it. Original
    text:* `activate` on the button, then
    `submit` on its form. A form app must act on `submit` only. The bare-API
    demo documents this; compiled pages route only `submit` to the handler.
19. ~~**Finding nodes from C.**~~ *Documented: `troubleshooting.md`, Finding
    nodes from C ("returns the first element with that exact attribute value.
    Give the elements a program needs an `id`"), and `protocol.md`, Nodes (the
    node JSON, for text nodes' ids). Original text:* `jinn_document_find_by_attribute` returns the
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
  10 and 11, the include of the row types (`@include("jinn:core/temporal")`,
  `@include("jinn:core/suggestions")`) instead of a copy of the schema file (see
  item 35). Lesson 9's page gained
  `j:on-change` so that the slider controller is consulted. Each session also
  runs the controller's other functions directly, with no component, which the
  originals did not do. Lesson 10 also covers the date and time models of
  `jinn_kit_temporal.h`, which the original lesson (a calendar only) did not.
  No behaviour that the C headers lack was reimplemented in demo code: the day
  and month grids, the row ids and the heading texts the pages project are
  application code in the originals too.
- **forms** (`demos/forms`): derived from a headless acceptance program for the
  Core form controls, not from a tutorial. Its page and its C consumer were
  re-authored here: the screen is a contact form (name, email, a read-only and a
  disabled field, topic radios, a message textarea, a checkbox) instead of the
  original's draft and notes. Kept: the field group, the validation summary with
  supplied issues, the native-submit-only rule, focus on an invalid submit, the
  summary's navigation as a request, the busy state with an explanation, and the
  save tickets (cancel, edit, reset and stale completions refused). Left out:
  the hidden notes section that a summary link must expand first, the
  input-method (composition) cases, the binding adapter with text adoptions
  (`jinn_rt.h`) and the many-theme accessibility sweep. The original's session
  policy code is not reproduced: the owner here, with its rules and handlers, is about 190 lines at the top of `main.c`.
- **lesson 14** (`demos/lesson-14-notes-app`): the tutorial original is a Rust
  program with a window; this is a C program with the same screens, state, list
  of notes, editing, search, Starred filter, settings, delete confirmation, narrow
  layout and JSON notebook (the same JSON layout; reading each other's files
  was not tried), written against the C headers with its own JSON and storage code in
  plain C99. Left out: the window and the theme option, the five platform
  presentation captures, the per-user default location and the `--data` option,
  creating the notebook's folder and `fsync` (neither is in the C standard
  library), Unicode case folding in the search (ASCII only here), and the
  unique-per-process temporary file name. The page's `kit-button` icon was
  dropped (item 48).
- **gallery** (`demos/gallery`): derived from the headless Kit gallery for C, which
  renders one large page in every theme and scheme and compares its frames with
  another implementation's. Only that program was read as the thing ported. The
  page, the harness and every handler were re-authored here around the public
  manual: eight sections of Core components instead of one page; a scripted
  interaction for each interactive component; no comparison with another
  implementation. Dropped on purpose: the hand-written projection of the wheel
  pickers (the wheel models have no C route, see the gallery's README), the
  calendar, date picker and time picker projections (the large row projections
  that `demos/lesson-10-calendar` already shows), the interval-contract check
  script, the open-menu and open-suggestion screenshot modes and the 1200x900
  size (the gallery fits 960x840 and writes about 28 frames instead of the
  original's several hundred). Added: a render-everything-in-every-look tour with
  fingerprints in the transcript, the C++17 syntax check, the README check
  against the SDK's component list, and the controller wiring for the number
  field, slider, range, stepper, toolbar, accordion and the two suggestion
  components.
- **render** (`demos/render`): the original is a small program written against
  the engine's own Rust API that parses a document, validates it against the
  element profile, renders and writes a PPM. Only its purpose was ported; the
  code is new and uses the C API. The profile validation pass has no C
  function (the parse and the render diagnostics are what the library offers),
  so it is not reproduced. Added: scale, Kit theme, strict mode, exit statuses,
  a diagnostics summary, frame fingerprint, and the compiled-page route through
  `jinnc`'s static output.
