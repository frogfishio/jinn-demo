<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# render: look at a document

A small command-line tool that loads one Jinn document, renders it once on the
CPU with the SDK's fonts and writes the frame as a PPM file, printing what the
renderer had to say about it. It opens no window and keeps no state. Copy it
whenever you want to see what a document, a page or a stylesheet looks like
without writing a program around it: it is the shortest complete use of
`jinn_document_load_xml`, `jinn_renderer_render` and the diagnostics.

```sh
render <document> [--width W] [--height H] [--scale S] [--out frame.ppm]
       [--fonts DIR] [--kit] [--theme NAME] [--scheme NAME] [--strict]
```

| Option | Meaning |
| --- | --- |
| `--width`, `--height` | The viewport in CSS px, 1 to 16384 (default 480 by 640). |
| `--scale` | Device pixels per CSS px (default 1). The frame is `width*scale` by `height*scale` pixels; layout uses the CSS size. |
| `--out` | The PPM to write (default `frame.ppm`). It is only written when the document loaded. |
| `--fonts` | A directory holding `NotoSans-Regular.ttf` and `NotoSans-Bold.ttf`. By default `$JINN_SDK_DIR/sdk/share/jinn/fonts`, so give it when `JINN_SDK_DIR` is not set. |
| `--kit` | Install the Kit's icons and stylesheet and apply a theme, the way a Kit application does. |
| `--theme`, `--scheme` | The Kit theme and scheme (`jinn_kit.h` lists them; default `auto`). Either implies `--kit`. |
| `--strict` | Exit with status 3 when the render reported diagnostics. |

It exits with 0 when a frame was written, 1 when the document could not be
loaded (the line, column and code of a parse error are printed) or the frame
not written, 2 for a usage error and 3 for `--strict` with diagnostics.

## What it teaches

- **Loading a document.** `jinn_document_load_xml` takes the document's bytes;
  the document must have `xmlns="jinn:document:1"`. A parse failure is
  `JINN_STATUS_PARSE_FAILED` and the details are the *last error*
  (`jinn_last_error_json`): `{"error":"parse","code":...,"line":...,"col":...}`
  (`sdk/share/doc/jinn/protocol.md`, "Loading XML").
- **Fonts are the host's job.** The library reads no system fonts;
  `jinn_kit_load_fonts` registers the two Noto Sans faces from a directory.
  The SDK ships them under `sdk/share/jinn/fonts`; nothing is copied here.
- **Render, then read the diagnostics.** A render never fails because of a
  style problem. `jinn_renderer_diagnostics_json` lists them afterwards
  (`protocol.md`, "Render diagnostics"): the tool prints one line each, with
  the code, the node, the property and the message.
- **Size and scale.** `jinn_renderer_set_scale` sets the device scale; the
  size given to `jinn_renderer_render` is in device pixels and the layout
  viewport is that size divided by the scale (`jinn.h`).
- **A compiled page.** `jinnc build page.xhtml --out dir` (the static target,
  `generated-c.md`, "The static target") writes `dir/page.xhtml`, the page at
  its initial state with its components expanded and its styles merged. That is
  an ordinary document, so the tool renders it; add `--kit` (and a theme) to
  give it the Kit's look. Only the initial state can be rendered this way: a
  page with handlers needs a program, as in the other examples.

## The files

| File | What it is |
| --- | --- |
| `hello.xhtml` | A plain document with inline styles, rendered without diagnostics. |
| `wrong-style.xhtml` | A document with one misspelt property (`colr`) and one value a property cannot have (`padding: lots`): it still renders, and the tool reports both. |
| `page.xhtml` | A page of Core components (a text field, a switch, a button, a badge) with state, for the compiled-page mode. |

## The samples

`samples/` holds three small documents of this example's own:

## What the build checks

It builds the tool once against the shared library and once against the static
one, compiles `page.xhtml` with `jinnc`, and runs each build over the samples:

- the default 480x640 frame is a P6 PPM of exactly the size its header says
  and is not a single colour; 240x200 CSS px at scale 2 is a 480x400 frame;
- `hello.xhtml` renders with no diagnostics; `wrong-style.xhtml` renders with
  exactly two, `unknown_property` for `colr` and `invalid_value`, and `--strict`
  turns them into exit status 3;
- the compiled page renders with no diagnostics in the light and in the dark
  scheme, the two frames differ, and the page without `--kit` differs from the
  one with it;
- a document that does not parse exits with 1, names line 2 and the code
  `unknown_entity`, and writes no frame; a missing file exits with 1; no
  document, or a width of 0, exits with 2;
- both builds write byte-identical frames.

The Bosun build runs the six renders that write frames (`hello`, `hello2x`,
`wrong`, `page-light`, `page-dark`, `page-nokit`) in both link modes and
compares the frames with `cmp`. Checks that need output matching or an expected
non-zero exit status (the diagnostics, `--strict`, the parse error, usage
errors, the light-versus-dark difference) are not expressed in `bosun.capt`.

## Build and run

First run `gritpack sync --frozen` here and
[accept the SDK's licence](../../../README.md#before-your-first-build).

```sh
bosun sync build
build/render-dynamic samples/hello.xhtml --fonts packages/jinn-sdk/aarch64-apple-darwin/sdk/share/jinn/fonts --out hello.ppm
build/render-dynamic build/static/page.xhtml --fonts packages/jinn-sdk/aarch64-apple-darwin/sdk/share/jinn/fonts --theme cupertino --scheme dark --out page.ppm
```

Everything the build writes goes to the ignored `build/` directory. To view a
PPM, convert it: `sips -s format png frame.ppm --out frame.png` (a macOS tool,
not part of the SDK).

## Expected output

```
$ build/render-dynamic samples/wrong-style.xhtml --width 320 --height 160 --fonts packages/jinn-sdk/aarch64-apple-darwin/sdk/share/jinn/fonts
diagnostic: unknown_property node=3 property="colr": unknown property
diagnostic: invalid_value node=6 property="padding": expected CSS math function, got `lots`
frame: 320x160 pixels (320x160 CSS px at scale 1), at least 16 colours, checksum ...
diagnostics: 2
wrote frame.ppm
```

The "colours" figure counts up to 16 different colours; a blank frame says
`1 colours`. The checksum is a fingerprint of the pixels: the same document,
size and scale give the same one in both link modes.

## Where to read more

In the SDK, under `sdk/share/doc/jinn/`:

- `protocol.md`: load errors, render diagnostics, the last error.
- `generated-c.md`: the static target `jinnc` renders pages with.
- `first-application.md`: the calling order a Kit application follows (the
  `--kit` path here is the same: stylesheet, then theme, then render).
- `css-rules.md`, `css.md`: what a document's styles may say, and the codes a
  rejected declaration gets.

## What is left out

- A mode that renders a compiled page's C output with its handlers: that is an
  application, and [hello-c](../hello-c/) and the lessons show how to write one.
- Reading from standard input, several documents in one run and animation: not
  needed to look at a frame.
- PNG output: the SDK has `jinn_kit_write_ppm` only, and the tool uses it.
