<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 5: A small list, properly connected

A tiny task list: it starts with two tasks, adds a task from a form and lets each row toggle its done state.

This is the C version of the tutorial lesson of the same name. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.

## What it teaches

- `@type item { ... }` declares a record and `@state items: list of item` a list of them; `jinnc` generates `app_item`, `app_item_new` and the list helpers (`app_items_push`, `app_items_get`, `app_items_set_done`, `app_items_len`, ...).
- `@for (item of items) key (item.id) { ... }` draws one row per item. The key is the row's identity: changing an item rewrites only the nodes bound to the changed field, and the row keeps its document nodes. The program proves it by comparing the rows' node ids before and after.
- `j:on-submit="add"` on a form: both the button and Enter in the input end up as one `submit` event; the draft is bound to the input with `j:bind-value`.
- `j:on-activate="toggle(item.id)"` passes the row's own key to the handler.
- Ids are never reused: the application hands out `task1`, `task2`, ... from a counter that lives in the `user` pointer.

## The session

`main.c` adds a task with the button and another with Enter, submits an empty draft (ignored), toggles the second task to done and back, and checks state, row styling, labels and that the first two rows are the same nodes throughout. It renders offscreen at 900x560 and writes a few
frames (`build/out-dynamic/NN-<step>.ppm`, binary PPM). A failed check is
printed as `FAIL: ...` and the exit status is 1.

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: a form and a keyed list of rows, using plain elements with Kit classes. |
| `app.css` | The page's own style, including the list rows. |
| `main.c` | The handlers, the harness (the same in every lesson) and the scripted session with its checks. |
| `gritpack.toml`, `gritpack.lock` | The exact jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: builds with `cc` and runs both link modes. |

## Build and run

```sh
bosun sync build
```

`sync` installs the SDK recorded in `gritpack.lock` (`@frogfish/jinn-sdk`,
from the private Gritpack hub, profile `frogfish`) into `packages/` and
verifies it; there is no fallback to any other SDK. The Core components, fonts
and stylesheet are read in place from that SDK. The generated C goes to
`build/gen/` and is rebuilt on every run; do not check it in. `build` also
compiles the generated C as C++17 (syntax only) and checks that the dynamic and
static runs wrote the same frames.

## Expected output

The transcript lists each input, the events it produced (raw pointer events
are left out), and the frames written, and ends with the summary:

```
== lesson-05-...: build/lesson-05-...-dynamic
jinn SDK 1.0.0-preview.1 (build ...)
...
15 frames rendered, 3 written; 19 checks, 0 failed; all checks passed
...
```

## Things to know

- This lesson uses no Core component: a plain `form`, `input` and `button` with the Kit's CSS classes (`field__input`, `btn`).
- A click on the submit button is two events, `activate` on the button and `submit` on the form. Only `submit` is routed here; the button's `activate` has no handler.
- The seed tasks go into the state before `app_mount`, so the first patch already contains them.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
