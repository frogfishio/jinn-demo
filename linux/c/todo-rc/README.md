<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# todo-rc: the todo list as compiled components

The same todo list as [todo-c](../todo-c/), but with its behaviour declared in the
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

## The files

| File | What it is |
| --- | --- |
| `todo.xhtml`, `todo.css` | The page and its stylesheet. |
| `components/app-header/app-header.xhtml` | The header component. |
| `components/todo-row/todo-row.xhtml`, `todo-row.css` | The row component and its scoped stylesheet. |
| `main.c` | The two handlers, the session, the patch log and the final check. |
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
`packages/` and verifies it.

`jinnc` writes `todo.h`/`todo.c`, `todo_row.h`/`todo_row.c`, `todo_types.h`
(the `@type` record) and `components.h` to `build/gen/`. The generated code is
C99; the record-type header is C only, so compile the program as C.

## Expected output

The transcript lists each input and the events it produced, then the frames
written. Shortened, for the shared-library build, with Bosun's verdict last.

```
jinn SDK 1.0.4 (build fe3f92310c53)
  patch 0 -> 1 (56 ops)
[step 0] loaded (revision 1)
> click node 11 at (206, 92)
...
7 frames in build/out-dynamic; status: "2 items, 1 done"
all checks passed
...
PASS: 15 passed, 0 failed, 0 could not be judged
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
