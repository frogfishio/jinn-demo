<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# todo-c: a todo list on the bare engine API

A todo list written in plain C against `jinn.h` alone: no compiler step, no
components, no runtime helpers. It is the lowest level at which you can use
Jinn, and shows the whole loop an application runs:

1. read the document (`todo.xhtml`) and a font from disk (your program reads
   files; the library never touches the filesystem) and hand them over as
   bytes: `jinn_renderer_add_font`, `jinn_document_load_xml`;
2. find the nodes you need by attribute (`jinn_document_find_by_attribute`)
   and render offscreen (`jinn_renderer_render`);
3. feed input (`jinn_renderer_feed_pointer` at the centre of
   `jinn_renderer_node_rect`, `jinn_renderer_feed_text`,
   `jinn_renderer_feed_key`);
4. drain events (`jinn_renderer_poll_event_json` until `JINN_STATUS_EMPTY`)
   and answer them with JSON patches (`jinn_document_apply` at the current
   `jinn_document_revision`, new node ids from `jinn_document_next_id`);
5. render again while the revision changed or `jinn_renderer_needs_redraw`
   says so.

There is no window. The session is scripted: focus the field, type
"Buy milk", press Enter, type "Walk dog", click **Add**, then mark the first
item done. Every frame is written as a PPM image.

## The files

| File | What it is |
| --- | --- |
| `todo.xhtml` | The document: a heading, a form with a text field and a button, an empty list, a status line, and its stylesheet. |
| `main.c` | The application: state, event handling, patch building, the scripted session and the final check. |
| `gritpack.toml`, `gritpack.lock` | The exact Jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: builds with `cc`, runs both link modes. |

## Build and run

You need Xcode's command-line tools (`cc`) and `bosun` and `gritpack` on your path.

First run `gritpack sync --frozen` here and
[accept the SDK's licence](../../../README.md#before-your-first-build).

```sh
bosun sync build
```

`sync` installs the SDK recorded in `gritpack.lock` (`jinn-sdk` 1.0.4, from the
public Gritpack hub, `get.gritpack.org`; no account or login is needed) into
`packages/` and verifies it. `build` compiles `main.c` with `-std=c99 -Wall -Wextra -Werror -pedantic`
twice: once against `libjinn.dylib`, once against `libjinn.a` (which also
needs `-framework CoreFoundation -liconv -lm`). It runs each binary with the
SDK's `sdk/share/jinn/fonts/NotoSans-Regular.ttf` and checks that both runs
wrote identical frames. Everything goes under `build/`.

## Expected output

The transcript lists each input and the events it produced, then the frames
written. Shortened, for the shared-library build, with Bosun's verdict last:

```
jinn SDK 1.0.4 (build 003c0c557714)
jinn 1.0.4 (ABI 45)
ids: form 9, input 11, add 13, list 17, status text 20; next free 22
[step 0] loaded -> build/out-dynamic/step-0.ppm (revision 1)
...
ok: 2 items, 1 done, 7 frames in build/out-dynamic
...
PASS: 14 passed, 0 failed, 0 could not be judged
```

Exit status 0 means the final document holds exactly "Buy milk" (marked done)
and "Walk dog" (open), the status line reads "2 items, 1 done", and no render
reported a style diagnostic. Frames are in `build/out-dynamic/step-N.ppm` and
`build/out-static/step-N.ppm` (480x640, binary PPM).

## Things to know

- Everything crosses the API as JSON: events arrive as JSON text and changes go
  in as JSON patches. This program reads the flat event objects with `strstr`
  and builds patches with `snprintf`; a real program would use a JSON library.
  The compiled-component examples ([hello-c](../hello-c/), [todo-rc](../todo-rc/)) do not need any of
  this.
- `set_text` needs the id of the text node, but lookups return elements: the
  program reads the element's `jinn_document_node_json` to find its first
  child.
- Clicking a submit button produces `activate` on the button and then `submit`
  on its form. Act on `submit` only, or the item is added twice.
- The `submit` event carries the form's values, so the program does not have
  to mirror the text field. Writing `value=""` clears the field.
- Buffers returned by the library are NUL-terminated and valid until the next
  call that uses the same handle; copy anything you keep longer.
