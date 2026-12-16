<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# todo-rc: the todo list as compiled components

The same todo list as `../todo-c`, but with its behaviour declared in the
template language and compiled to C by `jinnc --target c`. Compare the two:
`todo-c` builds every patch and reads every event by hand; here the page keeps
its own state, renders its list with a keyed `@for`, and the application only
answers two handlers.

- `todo.xhtml` declares a record type (`@type item`), the page state (`items`,
  `draft`, `done_count`), a two-way binding from the text field to `draft`
  (`j:bind-value`), a submit handler (`j:on-submit="add"`), and a keyed list
  of `todo-row` components whose `toggle` event is routed with the row's id
  (`j:on-toggle="toggle(item.id)"`).
- `components/todo-row` is a component with props, a class bound to a prop
  (`j:class-done`) and an emitted event (`@emit toggle`).
- `components/app-header` is a component whose only prop is a literal, so it
  folds away at build time.
- `main.c` defines `todo_on_add` and `todo_on_toggle`, then runs the same
  scripted session as `todo-c`: focus the field, type "Buy milk", press Enter,
  type "Walk dog", click **Add**, mark the first item done. It passes every
  event to `todo_dispatch` and sends the page's changes with `todo_flush`,
  one patch per flush.

| File | What it is |
| --- | --- |
| `todo.xhtml`, `todo.css` | The page and its stylesheet. |
| `components/app-header/app-header.xhtml` | The header component. |
| `components/todo-row/todo-row.xhtml`, `todo-row.css` | The row component and its scoped stylesheet. |
| `main.c` | The two handlers, the session, the patch log and the final check. |
| `gritpack.toml`, `gritpack.lock` | The exact jinn SDK this example builds against. |
| `bosun.capt` | `sync`: installs that SDK; `build`: builds with `cc` and runs both link modes. |

## Build and run

```sh
bosun sync build
```

`sync` installs the SDK recorded in `gritpack.lock` (`@frogfish/jinn-sdk`,
from the private Gritpack hub, profile `frogfish`) into `packages/` and
verifies it; there is no fallback to any other SDK.

`jinnc` writes `todo.h`/`todo.c`, `todo_row.h`/`todo_row.c`, `todo_types.h`
(the `@type` record) and `components.h` to `build/gen/`. The generated code is
C99; the record-type header is C only, so compile the program as C.

## Expected output

Each run prints a transcript: the input it feeds, every event and whether a
handler took it, and every patch (`patch 1 -> 2 (22 ops)`). It ends with:

```
7 frames in .../build/out-static; status: "2 items, 1 done"
all checks passed
```

Exit status 0 means the page's state holds "Buy milk" (done) and "Walk dog"
(open) with a done count of 1 and an empty draft, the rendered list shows the
same two rows with the right classes, the status line reads
"2 items, 1 done", and no render reported a style diagnostic. Each run leaves
in `build/out-<mode>/`:

- `step-N.ppm`: every frame (480x640, binary PPM);
- `patches.jsonl`: one JSON line per applied patch
  (`{"after","base","ops","revision","step"}`), so you can see exactly which
  operations each step sent;
- `session.log`: the transcript.

## Things to know

- Clicking **Add** produces `activate` on the button (no handler: it shows as
  "unrouted") and then `submit` on the form, which runs `add`.
- `add` reads the field's text from the `draft` state, not from the event;
  setting `draft` to `""` clears the field.
- The application allocates the item ids (`t1`, `t2`) that key the list.
