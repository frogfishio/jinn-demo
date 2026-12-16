<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Lesson 6: A place for each preference

Two related preferences organised into tabs, with their values kept alive as you move between views.

This is the C version of the tutorial lesson of the same name. The page
(`app.xhtml`) is compiled to C by `jinnc`; the C program (`main.c`) supplies the
handlers the page declares and drives a headless session. There is no window.

## What it teaches

- `kit-tabs`, `kit-tab` and `kit-tab-panel` are only structure: the page owns which tab is selected. A tab press emits `select` with its `value`; `j:on-select="pick"` gives it to `app_on_pick(c, user, value)`, which stores it.
- `selected="{{ tab == 'privacy' }}"` and `active="{{ tab == 'privacy' }}"` follow the state; an inactive panel is hidden (`hidden` attribute), not removed.
- The tab group handles the arrow keys itself (`selection-navigation="horizontal"` on `kit-tabs`): with a tab focused, ArrowRight and ArrowLeft focus and activate the neighbour, and the page still receives `select`.
- Because both panels stay in the document and each field is bound to its own state, a draft survives switching away and back.

## The session

`main.c` replaces the name with "Grace" (select all, then type), visits Privacy and back, moves between the tabs with ArrowRight and ArrowLeft, returns to Privacy and clears the checkbox, checking the selected tab, which panel is hidden, and both values. It renders offscreen at 900x480 and writes a few
frames (`build/out-dynamic/NN-<step>.ppm`, binary PPM). A failed check is
printed as `FAIL: ...` and the exit status is 1.

| File | What it is |
| --- | --- |
| `app.xhtml` | The page: tab list, two panels, the readout. |
| `app.css` | The page's own style. |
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
== lesson-06-...: build/lesson-06-...-dynamic
jinn SDK 1.0.0-preview.1 (build ...)
...
18 frames rendered, 3 written; 16 checks, 0 failed; all checks passed
...
```

## Things to know

- `jinn_renderer_select_all` selects the whole field so the next `feed_text` replaces it.
- Tab semantics (roles, `aria-selected`, `aria-controls`) come from the components.
- The harness at the top of `main.c` (`settle`, `click`, `snapshot`, ...) is
  the same in every lesson so each file stands alone; the lesson itself is the
  handlers at the top and `main` at the bottom.
