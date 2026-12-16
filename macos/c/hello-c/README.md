<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# hello-c: the C quick start with Core components

The smallest page built from jinn's Core components: a text field, a **Save**
button and a line that counts the saves. The page is written in the template
language (`app.xhtml`), compiled to C by `jinnc`, and driven by a short C
program (`main.c`).

It shows the steps every component-based C program takes:

- `jinnc build app.xhtml --target c --components "$JINN_SDK_DIR/sdk/share/jinn/components"`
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

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: two state fields, the two components and a summary line. |
| `main.c` | The handler, the session and its checks. |
| `build.sh` | Runs `jinnc`, builds with `cc` against the SDK, runs both link modes. |

## Build and run

```sh
export JINN_SDK_DIR=/path/to/jinn-sdk-1.0.0-preview.1-macos-arm64
sh build.sh            # both link modes; or: sh build.sh dynamic | static
```

The generated C goes to `build/gen/` and is rebuilt on every run; do not
check it in (it embeds the absolute paths of the component templates it was
made from). Use the `jinnc`, headers and library of the same SDK.

## Expected output

```
== hello-c (dynamic): .../build/hello-c-dynamic
theme: cupertino / light (2 attribute ops)
name: "Ada"
frame: 400x300 written to .../build/hello-dynamic.ppm
saved 2 times; all checks passed
== hello-c (static): ...
...
hello-c: dynamic and static frames are identical
```

Exit status 0 means: the theme resolved, the summary line read "Saved 0 times",
then "Saved 1 time Ada", then "Saved 2 times Ada" in the document, the field's
text reached the page's `name` state through its binding, and no render
reported a diagnostic. The final frames are `build/hello-dynamic.ppm` and
`build/hello-static.ppm` (400x300, binary PPM).

## Things to know

- `jinn_kit_apply_theme(..., "auto", "auto", ...)` picks the platform theme;
  on macOS that is `cupertino`, in the `light` scheme.
- Node ids come from one `jinn_ids` source shared by everything that patches
  the document; the stylesheet's two nodes are taken from it too.
- The `id` attributes on the components (`id="name"`, `id="save"`) are only
  there so the scripted session can find what to click.
