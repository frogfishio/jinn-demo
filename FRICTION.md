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
7. **A missing component does not mention `--components`.** Compiling a page
   that uses Core components without `--components` fails with
   `no component 'kit-button' (looked for components/kit-button/kit-button.xhtml)`.
   The fix (pass `--components "$JINN_SDK_DIR/sdk/share/jinn/components"`) is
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
