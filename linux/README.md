<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Jinn examples for Linux

[`c/`](c/) has 27 examples in C: the 14 lessons, and 13 apps and tools. They are
the same programs as in [`macos/c/`](../macos/c/), built with the Linux SDK. The
[root README](../README.md#the-examples) lists them all with a suggested order.

## What you need

- Linux on x86-64 with glibc 2.35 or later (Ubuntu 22.04, for example).
- A C and a C++ compiler, as `cc` and `c++`.
- Gritpack and Bosun: see [the root README](../README.md#what-you-need).

No display is needed: the examples open no window.

## Build one

The first time in an example's folder, Gritpack asks you to
[accept the SDK's licence](../README.md#before-your-first-build).

```sh
cd c/trip-planner
gritpack sync --frozen   # type accept
bosun sync build
```

`sync` installs the SDK into `packages/`; `build` compiles the example, runs it
against the shared and the static library and compares their frames. The
frames are PPM files under `build/`, which most Linux image viewers open.

## Known limits

- There is no SDK for Linux on arm64, or for systems without glibc.
- There are no Rust examples here: the five in [`macos/rust/`](../macos/rust/)
  are set up for macOS, although the `jinn-rs` crate also supports Linux.
- The SDK's fonts have no Japanese. `guest-checkin` still runs; its README says
  what you will see.
