<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Jinn examples for macOS

- [`c/`](c/): 27 examples in C: the 14 lessons, and 13 apps and tools.
- [`rust/`](rust/): 5 examples in Rust, on the `jinn-rs` crate.

The [root README](../README.md#the-examples) lists them all with a suggested
order.

## What you need

- A Mac with Apple silicon.
- Xcode's command-line tools: `xcode-select --install`.
- Gritpack and Bosun: see [the root README](../README.md#what-you-need).
- For the Rust examples, Rust with Clippy, installed by
  [rustup](https://rustup.rs) in its default place. Bosun gives build steps a
  clean environment, so a `RUSTUP_HOME` set elsewhere does not reach them.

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
frames are PPM files under `build/`. To look at one:

```sh
sips -s format png build/out-dynamic/02-booked.ppm --out build/booked.png
open build/booked.png
```

## Known limits

- There is no SDK for Macs with an Intel processor.
- The examples open no window: each runs a scripted session and writes frames.
- `jinnc` does not generate Rust, so the Rust examples use plain elements with
  the kit's styles instead of compiled components.
- The C `guest-checkin` uses the system's Arial Unicode font for Japanese; its
  README says what happens without it.
