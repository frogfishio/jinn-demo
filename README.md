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

## The demos

| Demo | Shows |
| --- | --- |
| [`demos/todo-c`](demos/todo-c) | The bare engine API in C (`jinn.h` only): load a document, render, feed input, read events, apply JSON patches. |
| [`demos/hello-c`](demos/hello-c) | The C quick start with Core components: compile a page with `jinnc --target c`, install the component stylesheet, icons, fonts and theme, handle a button press. |
| [`demos/components`](demos/components) | The template language compiled to static output: includes, components with props and slots, scoped component CSS. |
| [`demos/todo-rc`](demos/todo-rc) | `todo-c`'s app as compiled components: page state, two-way binding, a keyed list of components, component events, one patch per flush. |

Read them in that order: each builds on the one before.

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
the manifest covers on its own. After changing or adding a file, run
`python3 tools/license_manifest.py generate`.

**The MIT License here covers only these demo files.** It grants no right to
the jinn SDK. The SDK (library, headers, compiler, component resources) is
proprietary software, separately licensed under the Frogfish Community
License; its fonts are under the SIL Open Font License. Building or running
these demos means using the SDK under its own licence. "jinn" and "Frogfish"
are trademarks of their owner; the MIT License grants no right to them.
