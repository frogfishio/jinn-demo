<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# hello-rust: the Rust quick start

The smallest complete Jinn program in Rust: a name field, a **Save** button and
a line that counts the saves. The page is Jinn XML (`page.xml`), the program
(`src/main.rs`) owns the state and changes the page with patches, and the only
dependency is the published `jinn-rs` crate.

This program is **headless**, like all the desktop examples here: it types
"Ada" into the field, presses **Save** twice, renders each state offscreen,
checks the document and writes the final frame. There is no window.

## What it teaches

The steps every Rust program on Jinn takes:

- **Check the library.** `jinn::sdk_identity()` returns the loaded library's
  version, build id and target, and fails with `ErrorKind::Incompatible` if
  it is not the exact build the crate was written for. The program prints it
  with `jinn::library_version()`.
- **Hand over bytes.** The library reads no files: the program reads the SDK's
  Noto Sans faces and passes them to `Renderer::add_font`, and the page text to
  `Document::parse`.
- **Use the kit without components.** `kit::install_icons`,
  `kit::install_style` (the kit stylesheet as a `<style>` element, with two ids
  from the program) and `kit::apply_theme(.., "auto", "auto")`, which picks
  `cupertino` / `light` on macOS. The page's plain elements wear the kit's
  class names (`field__input`, `btn btn--primary`), so they look like the
  components.
- **Own every id.** One `Ids` source, started at `Document::next_id`, hands out
  every new node id. The summary's text node is created by the program, so it
  knows the id it later changes with `Patch::set_text`.
- **Run the loop.** Feed input (`Renderer::click` at the centre of
  `node_rect`, `feed_text`), drain events (`drain_events`), answer them with a
  patch, render again.

## The files

| File | What it is |
| --- | --- |
| `page.xml` | The page: a heading, the name field, the Save button, an empty summary line. |
| `app.css` | The program's own rules, placed after the kit's. |
| `src/main.rs` | The state, the event handling and the session with its checks. |
| `src/screen.rs` | The headless harness: fonts, kit, theme, rendering, clicks, PPM frames, checks. |
| `Cargo.toml`, `Cargo.lock` | The package; its one dependency, `jinn-rs =1.0.4`, locked. |
| `.cargo/config.toml` | The `gritpack` registry, `JINN_SDK_DIR` and the rpath to `libjinn.dylib`. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK the crate links. |
| `bosun.capt` | `sync`: installs the SDK, fetches the crates; `build`: clippy, both link modes, frame comparison. |

## Build and run

First run `gritpack sync --frozen` here and
[accept the SDK's licence](../../../README.md#before-your-first-build).

```sh
bosun sync build
```

`sync` installs the SDK recorded in `gritpack.lock` (`jinn-sdk`
1.0.4 for `aarch64-apple-darwin`, from the public Gritpack hub,
`get.gritpack.org`) into `packages/`, verifies it, and fetches the crates
`Cargo.lock` pins (`jinn-rs` and `jinn-sys` 1.0.4) from the public
Cargo registry `gritpack`, which `.cargo/config.toml` defines. Neither needs an
account, a login or a token. Nothing after `sync` uses the network
(`--offline`).

`build` runs clippy with warnings denied, builds and runs the program against
`libjinn.dylib`, builds it again with the `static` feature (`libjinn.a`, in
`target/static/`), runs that and compares the two frames byte for byte. The
frames are `build/out-dynamic/hello.ppm` and `build/out-static/hello.ppm`
(400x300, binary PPM).

How the crate finds the SDK: `jinn-sys`'s build script reads `JINN_SDK_DIR`,
which `.cargo/config.toml` sets to `packages/jinn-sdk/aarch64-apple-darwin` relative to
this folder, checks that the SDK is the version and build the crate was
written for, and links it. A dependency cannot give your program an rpath, so
the same file adds `@executable_path/../../packages/jinn-sdk/aarch64-apple-darwin/sdk/lib`
to the link; the dynamic program finds `libjinn.dylib` from `target/debug/`.

## Expected output

```
jinn SDK 1.0.4 for aarch64-apple-darwin (build 003c0c557714), library 1.0.4
theme: cupertino / light
name: "Ada"
frame: 400x300 -> hello.ppm
saved 2 times; 6 renders; 8 checks, 0 failed
all checks passed
```

Exit status 0 means: the library is the build the crate expects, the summary
read "Saved 0 times", then "Saved 1 time, Ada", then "Saved 2 times, Ada" in
the document, the field's input events carried "Ada", the field had focus
after the click, and no render reported a style diagnostic. A failed check is
printed as `FAIL: <what>: expected ..., found ...` and the exit status is 1.

## Things to know

- The SDK package, the crates and the library all carry one version: the
  library reports `1.0.4`, the same as `jinn-sdk` and `jinn-rs`.
- Input never changes the document. The field's text lives in the renderer;
  the program learns it from `input` events, which carry the whole value.
- `Renderer::click` takes CSS px at scale 1, which is what `node_rect` returns.

## Why there are no components

The C examples write pages in the template language and compile them with
`jinnc`; that is where `kit-button`, `kit-text-field` and `j:on-*` handlers
come from. The SDK's `jinnc` writes static
documents, C or Oberon; there is no Rust target, so components and handlers are not available from Rust. Compare
[macos/c/hello-c](../../c/hello-c/): the same screen, there as components, here as plain
elements driven through the document API.

## Make it yours

Add a **Clear** button that empties the field (`Patch::set_attribute` on the
input's `value`) and resets the count.
