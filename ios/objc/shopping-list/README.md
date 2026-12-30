<!-- SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft -->
<!-- SPDX-License-Identifier: MIT -->
# Shopping list for iPhone: typing, a long list, light and dark

The shopping list for the weekend at the cabin. A field at the top takes a new
item (Return on the keyboard or the **Add** button puts it at the top of the
list), each of the 26 items has a checkbox to put it in the basket, ticked
items are struck through and **Remove ticked items** clears them, and the
header counts what is left. The list is longer than the screen and scrolls
under the finger. The app follows the system's light or dark appearance while
it runs.

It shows what the [trip planner](../trip-planner/) does not: text entry from
the keyboard, with the keyboard shown while a field in the page has focus; a
list long enough that touch scrolling and momentum matter; and the Kit's dark
scheme, switched live.

## The files

| File | What it is |
| --- | --- |
| `app.xhtml`, `app.css` | The page: the items as a keyed list, `block-mobile-content-shell` with the add form in the header, the list in the body, the footer. |
| `shopping.h`, `shopping.c` | The starting list and the page's four handlers (add from Return or the button, tick, remove ticked). |
| `screen.h`, `screen.c` | The Jinn side in portable C: renderer, document, page, fonts from bytes, viewport and insets, touch policy, typed text and keys, light or dark, the update loop. |
| `main.m` | The UIKit host: window, view, touches, the keyboard (`UIKeyInput`), appearance changes, `CADisplayLink`, the frame as a `CGImage`, and the scripted replay. |
| `Info.plist` | The app's bundle description (iPhone, iOS 15 or later). |
| `gritpack.toml`, `gritpack.lock` | The exact SDK: `jinn-sdk` 1.0.4, with a locked build for each target. |
| `bosun.capt` | `sync`, `build` and `run`. |

## Build and run

As for the trip planner: macOS on Apple silicon with Xcode and an iOS
Simulator runtime, Bosun and Gritpack on `PATH` (no account or login is needed),
Xcode as the selected developer directory, and a booted simulator.

First run `gritpack sync --frozen --target aarch64-apple-ios-sim` here and
[accept the SDK's licence](../../../README.md#before-your-first-build).

```sh
xcrun simctl boot "iPhone 16"
bosun sync build run
```

`sync` runs
`gritpack sync --frozen --target aarch64-apple-ios-sim`,
which installs this Mac's build of `jinn-sdk` 1.0.4 (for `jinnc`) and the iOS
Simulator build (for `libjinn.a`) under `packages/jinn-sdk/<target>/`.
`build` writes `build/ShoppingList.app`; `run` installs it in the booted
simulator and launches it. Switch the appearance while it runs with
`xcrun simctl ui booted appearance dark` (or `light`).

## How the host works

Fonts, scale, safe areas, touch and redrawing work as in the trip planner
(see its README). In addition:

- **The keyboard.** After every update the host asks Jinn whether an
  editable text control has focus (`jinn_renderer_text_input_state_json`) and
  becomes or stops being the first responder to match, choosing the keyboard
  type from the control's `hint`. The view implements `UIKeyInput`: typed
  text goes to `jinn_renderer_feed_text`, Backspace and Return are fed as
  keys. Return in the field submits its form, which adds the item and keeps
  the field focused for the next one; Add moves focus to the button, so the
  keyboard goes away.
- **Above the keyboard.** While the keyboard is up, the part of the view it
  covers becomes the bottom inset, so the footer sits on the keyboard, and the
  focused field is scrolled back into view.
- **Light and dark.** `traitCollectionDidChange:` applies the Kit's `ios`
  theme in the `dark` or `light` scheme (`jinn_kit_apply_theme`); the page
  follows at the next frame.

## The scripted replay

```sh
xcrun simctl launch --console booted io.frogfish.jinn-demo.shopping-list -replay 9
```

plays the first 9 steps, 1.4 s apart: tap the field, type "Firewood", press
Return, type "Marshmallows", tap Add, tick Milk and Eggs, drag the list up,
remove the ticked items. Taps and the drag go through the view's touch method
that UIKit's touch callbacks call; typing goes through `insertText:`, the
method the keyboard calls, one character at a time. UIKit's own touch
delivery and the keyboard itself are not part of it. Each step and each event
the page receives is logged.

## Things to know

- With the simulator's hardware keyboard connected (its default), iOS shows
  no software keyboard; text typed on the Mac's keyboard reaches the same
  `insertText:`.
- The keyboard bridge is `UIKeyInput`: committed text, Backspace and Return.
  Marked text (composition, as Japanese or Chinese input uses), the
  selection, autocorrection and the edit menu need `UITextInput`, which this
  example does not implement.
- Item ids come from a counter and are never reused, so the keyed list keeps
  each row's nodes while items are added and removed.
