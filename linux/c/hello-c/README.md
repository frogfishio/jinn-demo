<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# hello-c: the C quick start with Core components

The smallest page built from Jinn's Core components: a text field, a **Save**
button and a line that counts the saves. The page is written in the template
language (`app.xhtml`), compiled to C by `jinnc`, and driven by a short C
program (`main.c`).

It shows the steps every component-based C program takes:

- `jinnc build app.xhtml --target c --components packages/jinn-sdk/x86_64-unknown-linux-gnu/sdk/share/jinn/components`
  turns the page and the Core components it uses (`kit-text-field`,
  `kit-button`) into `app.h` / `app.c`, read in place from the SDK;
- the program defines the handler the page declares (`app_on_save`);
- it registers the SDK's fonts (`jinn_kit_load_fonts`), the Core icons
  (`jinn_kit_install`) and stylesheet (`jinn_kit_install_style`), and applies
  a theme (`jinn_kit_apply_theme`, here `"auto"`);
- it runs the loop: feed input, pass every event to `app_dispatch`, send the
  page's changes with `app_flush`, render.

There is no window. The program types "Ada" into the field, presses **Save**
twice, renders each state offscreen and writes the final frame.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: two state fields, the two components and a summary line. |
| `main.c` | The handler, the session and its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: runs `jinnc`, builds with `cc`, runs both link modes. |

## Build and run

First run `gritpack sync --frozen` here and
[accept the SDK's licence](../../../README.md#before-your-first-build).

```sh
bosun sync build
```

`sync` installs the SDK recorded in `gritpack.lock` (`jinn-sdk` 1.0.4, from the
public Gritpack hub, `get.gritpack.org`; no account or login is needed) into
`packages/` and verifies it. `build` compiles the page
with that SDK's `jinnc`, links `main.c` against its `libjinn.so` and
`libjinn.a`, runs both programs and compares their frames. The generated C
goes to `build/gen/` and is rebuilt on every run; do not check it in (it
embeds the paths of the component templates it was made from).

## Expected output

```
  jinnc: app.xhtml to C              pass
  cc: dynamic libjinn                pass
jinn SDK 1.0.4 (build fe3f92310c53)
theme: adwaita / light (2 attribute ops)
name: "Ada"
frame: 400x300 written to build/hello-dynamic.ppm
saved 2 times; all checks passed
  hello-c (dynamic)                  pass
  ...
  Dynamic and static frames identical pass
PASS: 8 passed, 0 failed, 0 could not be judged
```

A program's exit status 0 means: the theme resolved, the summary line read "Saved 0 times",
then "Saved 1 time Ada", then "Saved 2 times Ada" in the document, the field's
text reached the page's `name` state through its binding, and no render
reported a diagnostic. The final frames are `build/hello-dynamic.ppm` and
`build/hello-static.ppm` (400x300, binary PPM).

## Things to know

- `jinn_kit_apply_theme(..., "auto", "auto", ...)` picks the platform theme;
  on Linux that is `adwaita`, in the `light` scheme.
- Node ids come from one `jinn_ids` source shared by everything that patches
  the document; the stylesheet's two nodes are taken from it too.
- The `id` attributes on the components (`id="name"`, `id="save"`) are only
  there so the scripted session can find what to click.
