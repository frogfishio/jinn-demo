// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! The page on a phone's screen: fonts, theme, safe areas, touch, typing and
//! drawing. The host tells it what the phone does and shows the frames; there
//! is nothing here that belongs to one platform.

use std::path::PathBuf;

use jinn::{Button, Document, Frame, KeyPhase, Modifiers, PointerPhase, Renderer};

use crate::page::Page;
use crate::AppResult;

/// CSS px a finger may wander and still tap.
const SLOP: f32 = 10.0;
/// A finger that rests this long presses what is under it.
const PRESS_AFTER_MS: f64 = 90.0;
/// A thrown list loses its speed with this time constant.
const FLING_MS: f64 = 325.0;
/// CSS px per ms below which a thrown list stops.
const SLOWEST: f32 = 0.05;

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum TouchPhase {
    Began,
    Moved,
    Ended,
    Cancelled,
}

/// What the system covers at each edge, in CSS px.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Insets {
    pub top: f32,
    pub right: f32,
    pub bottom: f32,
    pub left: f32,
}

/// What the finger is doing. Points are device px.
#[derive(Clone, Copy, PartialEq)]
enum Gesture {
    None,
    /// Down, not yet known whether it taps or drags.
    Waiting {
        since: f64,
    },
    Pressed,
    Dragging,
    /// It stopped a thrown list; it can drag, but does not tap.
    Caught,
    /// Lifted; the list goes on by itself since the given time.
    Thrown {
        at: f64,
    },
}

pub struct Screen {
    renderer: Renderer,
    doc: Document,
    page: Page,
    theme: &'static str,
    dark: bool,
    width: u32,
    height: u32,
    scale: f32,
    insets: Insets,
    dirty: bool,
    gesture: Gesture,
    start: (f32, f32),
    last: (f32, f32),
    last_ms: f64,
    /// Device px per ms, in the direction the finger moves.
    speed: (f32, f32),
    /// When the renderer wants to be called again.
    deadline: Option<f64>,
}

impl Screen {
    /// `fonts`: the first is the default family. `theme`: a kit theme.
    /// `file`: where the count is kept.
    pub fn new(fonts: &[&[u8]], theme: &'static str, dark: bool, file: PathBuf) -> AppResult<Self> {
        let mut renderer = Renderer::new()?;
        for font in fonts {
            renderer.add_font(font)?;
        }
        jinn::kit::install_icons(&mut renderer)?;
        // The kit's rules first, then the application's own.
        renderer.bind_stylesheet(jinn::kit::stylesheet()?)?;
        renderer.bind_stylesheet(include_str!("../app.css"))?;
        let mut doc = Document::parse(include_str!("../page.xml"))?;
        let page = Page::new(&mut doc, file)?;
        let mut screen = Screen {
            renderer,
            doc,
            page,
            theme,
            dark,
            width: 0,
            height: 0,
            scale: 1.0,
            insets: Insets::default(),
            dirty: true,
            gesture: Gesture::None,
            start: (0.0, 0.0),
            last: (0.0, 0.0),
            last_ms: 0.0,
            speed: (0.0, 0.0),
            deadline: None,
        };
        screen.apply_theme()?;
        Ok(screen)
    }

    // ---- what the phone does ----

    /// The whole screen in device px, device px per CSS px, and what the
    /// system bars, the camera cut-out and the keyboard cover.
    pub fn set_viewport(
        &mut self,
        width: u32,
        height: u32,
        scale: f32,
        insets: Insets,
    ) -> AppResult<()> {
        if (width, height, scale, insets) == (self.width, self.height, self.scale, self.insets) {
            return Ok(());
        }
        (self.width, self.height, self.scale) = (width, height, scale);
        self.insets = insets;
        self.renderer.set_scale(scale)?;
        let Insets {
            top,
            right,
            bottom,
            left,
        } = insets;
        let style = format!("padding: {top}px {right}px {bottom}px {left}px");
        let root = self.page.root();
        self.doc
            .apply(jinn::Patch::new().set_attribute(root, "style", &style))?;
        self.dirty = true;
        Ok(())
    }

    pub fn set_dark(&mut self, dark: bool) -> AppResult<()> {
        if dark != self.dark {
            self.dark = dark;
            self.apply_theme()?;
        }
        Ok(())
    }

    fn apply_theme(&mut self) -> AppResult<()> {
        let scheme = if self.dark { "dark" } else { "light" };
        jinn::kit::apply_theme(&mut self.doc, self.page.root(), self.theme, scheme)?;
        self.dirty = true;
        Ok(())
    }

    /// The one finger that counts, in device px, at a monotonic time in ms.
    ///
    /// Jinn knows a pointer that presses and a wheel that scrolls; which of
    /// the two a finger means is decided here.
    pub fn touch(&mut self, phase: TouchPhase, x: f32, y: f32, ms: f64) -> AppResult<()> {
        match phase {
            TouchPhase::Began => {
                self.gesture = match self.gesture {
                    Gesture::Thrown { .. } => Gesture::Caught,
                    _ => Gesture::Waiting { since: ms },
                };
                self.start = (x, y);
                self.last = (x, y);
                self.last_ms = ms;
                self.speed = (0.0, 0.0);
            }
            TouchPhase::Moved => self.drag(x, y, ms)?,
            TouchPhase::Ended => {
                self.drag(x, y, ms)?;
                match self.gesture {
                    Gesture::Waiting { .. } => {
                        self.press(ms)?;
                        self.pointer(PointerPhase::Up, ms)?;
                    }
                    Gesture::Pressed => self.pointer(PointerPhase::Up, ms)?,
                    _ => {}
                }
                // A finger that rested before it lifted does not throw.
                let thrown = self.gesture == Gesture::Dragging
                    && ms - self.last_ms < 60.0
                    && self.is_moving();
                self.lift(if thrown {
                    Gesture::Thrown { at: ms }
                } else {
                    Gesture::None
                })?;
            }
            TouchPhase::Cancelled => {
                if self.gesture == Gesture::Pressed {
                    self.pointer(PointerPhase::Cancel, ms)?;
                }
                self.lift(Gesture::None)?;
            }
        }
        Ok(())
    }

    fn drag(&mut self, x: f32, y: f32, ms: f64) -> AppResult<()> {
        let (dx, dy) = (x - self.last.0, y - self.last.1);
        match self.gesture {
            Gesture::None | Gesture::Thrown { .. } => return Ok(()),
            Gesture::Dragging if (dx, dy) == (0.0, 0.0) => return Ok(()),
            Gesture::Dragging => {}
            _ => {
                let moved = (x - self.start.0).hypot(y - self.start.1);
                if moved <= SLOP * self.scale {
                    return Ok(());
                }
                // It drags after all: whatever it pressed is let go unused.
                if self.gesture == Gesture::Pressed {
                    self.pointer(PointerPhase::Cancel, ms)?;
                }
                self.gesture = Gesture::Dragging;
            }
        }
        // The list follows the finger: up reveals what is further down.
        self.renderer
            .feed_scroll(self.start.0, self.start.1, -dx, -dy)?;
        let dt = (ms - self.last_ms) as f32;
        if dt > 0.0 {
            self.speed.0 = 0.6 * dx / dt + 0.4 * self.speed.0;
            self.speed.1 = 0.6 * dy / dt + 0.4 * self.speed.1;
        }
        self.last = (x, y);
        self.last_ms = ms;
        Ok(())
    }

    fn press(&mut self, ms: f64) -> AppResult<()> {
        self.gesture = Gesture::Pressed;
        self.pointer(PointerPhase::Down, ms)
    }

    /// Always where the finger went down: a tap does not wander.
    fn pointer(&mut self, phase: PointerPhase, ms: f64) -> AppResult<()> {
        let (x, y) = self.start;
        self.renderer
            .feed_pointer(x, y, Button::Primary, phase, Modifiers::NONE, Some(ms))?;
        Ok(())
    }

    /// A finger does not hover: once it lifts, there is no pointer.
    fn lift(&mut self, next: Gesture) -> AppResult<()> {
        self.renderer.pointer_leave()?;
        self.gesture = next;
        Ok(())
    }

    fn is_moving(&self) -> bool {
        self.speed.0.hypot(self.speed.1) > SLOWEST * self.scale
    }

    /// Text from the keyboard.
    pub fn type_text(&mut self, text: &str) -> AppResult<()> {
        self.renderer.feed_text(text)?;
        Ok(())
    }

    /// A key that is not text, by its DOM name: "Backspace", "Enter".
    /// Enter ends the search, which puts the keyboard away.
    pub fn key(&mut self, key: &str, ms: f64) -> AppResult<()> {
        for phase in [KeyPhase::Down, KeyPhase::Up] {
            self.renderer
                .feed_key(key, phase, Modifiers::NONE, false, Some(ms))?;
        }
        if key == "Enter" {
            self.renderer
                .request_focus(&self.doc, None, Default::default())?;
        }
        Ok(())
    }

    /// Whether a text field has the focus, so the keyboard should be up.
    pub fn wants_keyboard(&mut self) -> bool {
        let (mut text, mut len) = (std::ptr::null(), 0);
        // The wrapper has no call for this yet; this is the library's own.
        // SAFETY: a live renderer, used exclusively; the answer is not read.
        let status = unsafe {
            jinn::sys::jinn_renderer_text_input_state_json(
                self.renderer.as_raw(),
                &mut text,
                &mut len,
            )
        };
        status == jinn::sys::JINN_STATUS_OK
    }

    // ---- drawing ----

    /// Draws again at the next update, though nothing changed: the window lost
    /// what it showed.
    pub fn redraw(&mut self) {
        self.dirty = true;
    }

    /// Brings the page up to `now` and draws it if it looks different.
    /// `show` gets each new frame: 0x00RRGGBB words in device px.
    ///
    /// Returns when to call again if nothing happens: after that many ms, or
    /// never.
    pub fn update(&mut self, now: f64, show: &mut dyn FnMut(&Frame)) -> AppResult<Option<f64>> {
        self.deadline = self.renderer.advance_time(now).map(|wait| now + wait);
        if let Gesture::Waiting { since } = self.gesture {
            if now - since >= PRESS_AFTER_MS {
                self.press(now)?;
            }
        }
        self.glide(now)?;
        // An event can change the page, and a changed page can bring events.
        for _ in 0..8 {
            let revision = self.doc.revision();
            while let Some(event) = self.renderer.poll_event()? {
                self.page.handle(&mut self.doc, event.target, &event.kind)?;
            }
            self.dirty |= self.doc.revision() != revision || self.renderer.needs_redraw();
            if !self.dirty || self.width == 0 || self.height == 0 {
                break;
            }
            self.dirty = false;
            show(&self.renderer.render(&self.doc, self.width, self.height)?);
        }
        Ok(match self.gesture {
            Gesture::Thrown { .. } => Some(0.0),
            Gesture::Waiting { since } => Some((since + PRESS_AFTER_MS - now).max(0.0)),
            _ => self.deadline.map(|at| (at - now).max(0.0)),
        })
    }

    /// Moves a thrown list on, slower and slower.
    fn glide(&mut self, now: f64) -> AppResult<()> {
        let Gesture::Thrown { at } = self.gesture else {
            return Ok(());
        };
        let dt = now - at;
        if dt <= 0.0 {
            return Ok(());
        }
        let left = (-dt / FLING_MS).exp() as f32;
        // The distance covered while the speed falls to `left` of what it was.
        let far = FLING_MS as f32 * (1.0 - left);
        let (vx, vy) = self.speed;
        self.renderer
            .feed_scroll(self.start.0, self.start.1, -vx * far, -vy * far)?;
        self.speed = (vx * left, vy * left);
        // Nothing scrolled any more: it is at the end.
        let stopped = !self.renderer.needs_redraw();
        self.gesture = if stopped || !self.is_moving() {
            Gesture::None
        } else {
            Gesture::Thrown { at: now }
        };
        Ok(())
    }
}

#[cfg(test)]
#[path = "tests.rs"]
mod tests;
