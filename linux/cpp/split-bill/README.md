<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Start here: split a bill in C++, on Linux

![A window with a total, sliders for the tip and the number of people, and what each person pays](../../../docs/images/split-bill.png)

A small desktop program with a real window. Type a total and drag the sliders: what each
person pays follows as you go.

The same program in other languages: [C](../../c/split-bill/) · [Rust](../../rust/split-bill/) · [C#](../../dotnet/split-bill/) · [Oberon](../../oberon/split-bill/)

## Run it

You need an x86-64 machine with glibc 2.35 or later and a desktop session. On an X11 desktop the window also needs the `libxkbcommon-x11` library (`libxkbcommon-x11-0` on Ubuntu), and C and C++17 compilers (`cc`, `c++`).

Once, in this folder, install the SDK and
[accept the SDK's licence](../../../README.md#before-your-first-build):

```sh
gritpack sync --frozen
```

Then build the program and open its window:

```sh
bosun sync build run
```

After that, `build/split-bill` opens it again, from this folder.

## Read it

**The whole screen is [app.xhtml](app.xhtml).** It keeps three values: the total, the tip and
the number of people. The field and the sliders are bound to them, and so are the labels
that show them:

```xml
<kit-slider id="tip" label="{{ 'Tip: ' + tip + '%' }}" value="{{ tip }}" maximum="30"/>
```

**The whole application is `split`, at the top of [main.cpp](main.cpp).** It reads
those values (`app_total(page)`), works out the sum and sets the answer (`app_set_each`). Nothing in it
mentions a slider, a label or a redraw: Jinn's compiler, `jinnc`, turned the page into
C that updates whatever shows a value when it changes.

The rest of the file opens a window and runs its loop. You can keep it as it is.

## Change something

Change `maximum="30"` in `app.xhtml` to `50`, or add a line under the answer:

```xml
<p>{{ tip }}% tip, split {{ people }} ways.</p>
```

Then run `bosun build run`.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml` | The screen, and the three values it keeps. |
| `app.css` | Its layout. |
| `main.cpp` | The sum, then the window and its loop. |
| `gritpack.toml` | The packages it uses. |
| `bosun.capt` | The build, as a list of ordinary commands. |

Next: the [time tracker](../time-tracker/) is a complete application in C++, with a
list, a clock, the clipboard and a file.
