<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# components: templates, partials and slots, compiled to static output

A todo list written with an include and two of its own components, compiled by
`jinnc` to **static output**: one plain document with everything folded in,
its stylesheet and a manifest. No C is generated; a small check program
(`check.c`) loads the result into Jinn, renders it and checks what the
compiler produced.

```
app.xhtml                                  page: <style>, @include, three todo-items
partials/header.xhtml                      included header
components/todo-item/todo-item.xhtml       template: @prop title, done; default and "actions" slots; a build-time @if
components/todo-item/todo-item.css         :host, :host([data-done]) .title, .actions .hint
components/icon-button/icon-button.xhtml   template used inside todo-item
components/icon-button/icon-button.css     :host, :host:hover, .glyph
components/icon-button/icon-button.c       empty; only listed in the manifest
check.c                                    loads, renders and checks the output
gritpack.toml, gritpack.lock               the Jinn SDK this builds against
bosun.capt                                 jinnc, then cc, then the check
```

`jinnc` looks for components in a `components/` directory next to the page
(and in any `--components` directory you pass). This page uses no Core
components, so it needs nothing from the SDK at compile time but `jinnc`.

## Build and run

First run `gritpack sync --frozen` here and
[accept the SDK's licence](../../../README.md#before-your-first-build).

```sh
bosun sync build
```

`sync` installs the SDK recorded in `gritpack.lock` (`jinn-sdk` 1.0.4, from the
public Gritpack hub, `get.gritpack.org`; no account or login is needed) into
`packages/` and verifies it. `build` runs `jinnc check app.xhtml` (compile without writing), then
`jinnc build app.xhtml --out build/static-output`, which writes
`app.xhtml`, `app.css` and `app.manifest.json` there. Then it builds
`check.c` against `libjinn.dylib` and `libjinn.a` and runs both.

## Expected output

The check program prints one line per check. Shortened, for the shared-library
build, with Bosun's verdict last:

```
jinn SDK 1.0.4 (build 003c0c557714)
the template language is gone:
  ok   no {{ }} left
  ok   no @prop, @if or @include left
...
frame: 400x600 written to build/components-dynamic.ppm
all checks passed
...
PASS: 9 passed, 0 failed, 0 could not be judged
```

Exit status 0 means every check below passed and the document rendered with no
style diagnostics. The frames are `build/components-dynamic.ppm` and
`build/components-static.ppm` (400x600).

## What to notice in `build/static-output/app.xhtml`

The first item comes out as (abridged):

```xml
<li data-done="" class="first" data-jc="todo-item" data-jh="todo-item" data-ji="1"><button type="button" class="icon-button" aria-label="Toggle Buy milk" data-jc="icon-button" data-jh="icon-button" data-ji="2"><span class="glyph" data-jc="icon-button">+</span>
</button>
  <span class="title" data-jc="todo-item">Buy milk</span>
  <span class="detail" data-jc="todo-item">
      <span class="note">2 litres, semi-skimmed</span>
    </span>
  <span class="actions" data-jc="todo-item"><small class="hint" data-jc="todo-item">{none}</small></span><small class="hint" data-jc="todo-item">done</small></li>
```

and the component stylesheets are rewritten to match only their own elements,
for example `[data-jh="todo-item"][data-done] { opacity: 0.55; }`.

- Every prop here is a literal, so everything folds at build time: the output
  has no trace of `{{ }}`, `@prop` or `@if`.
- `done="true"` is a `bool` prop, so `data-done="{{ done }}"` is a flag:
  present (`""`) when true, absent when false. `@if (done) { ... }` keeps its
  branch only for the first item.
- `class="first"` on the first usage is appended to that instance root's class
  list.
- Instance roots are numbered in document order: todo-items are 1, 3, 5 and
  their icon-buttons 2, 4, 6. `jinn_document_find_by_attribute` with
  `data-ji` = `3` finds the second item.
- The prop `title="Fish &amp; chips &lt;tonight&gt;"` is substituted as text,
  so it stays escaped, in text and in the nested `aria-label`.
- Slot content from the page (`<em class="note">`) is not stamped with
  `todo-item`, so `.note` from the page CSS styles it and todo-item's CSS does
  not. The third item has no slot content and shows the fallbacks.
- `Walk {dog}` and `{none}` are text: single braces are not syntax.
- Comments in the sources (`<!-- -->` in templates, `/* */` in CSS, `{{-- --}}`
  in the template language) do not reach the output.

`check.c` checks each of these points against the document Jinn loaded.

## Things to know

- `app.manifest.json` lists the absolute paths of the source files it was built
  from. It is build output: keep it out of anything you publish.
