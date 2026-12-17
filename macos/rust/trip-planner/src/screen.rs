// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! The headless harness: one document, one renderer, one id source and a
//! clock. It stands in for the window an application would normally own:
//! it renders offscreen, plays input where the page laid things out, and
//! writes frames as binary PPM images.

use std::error::Error;
use std::fmt;
use std::fs;
use std::path::Path;

use jinn::{Document, Event, Ids, NodeId, Patch, Rect, Renderer};

/// Anything that can stop the session: a jinn call, a file, a missing node.
pub type AppResult<T> = Result<T, Box<dyn Error>>;

/// The fonts the SDK ships; the first one registered is the default family.
const FONTS: [&str; 2] = ["NotoSans-Regular.ttf", "NotoSans-Bold.ttf"];

/// An element a session expected but did not find.
#[derive(Debug)]
pub struct Missing(pub String);

impl fmt::Display for Missing {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "the page has no element with id=\"{}\"", self.0)
    }
}

impl Error for Missing {}

pub struct Screen {
    pub doc: Document,
    pub renderer: Renderer,
    /// The only source of new node ids for this document.
    pub ids: Ids,
    pub width: u32,
    pub height: u32,
    /// The host's clock in milliseconds; each click moves it on.
    clock_ms: f64,
    /// Renders so far, and the diagnostics any of them reported.
    pub renders: usize,
    pub diagnostics: Vec<String>,
}

impl Screen {
    /// Loads `page` (jinn XML), registers the SDK fonts from `fonts_dir`,
    /// installs the kit's icons and stylesheet, applies the platform theme
    /// and appends the application's own `css` after the kit's.
    pub fn open(
        page: &str,
        css: &str,
        fonts_dir: &Path,
        width: u32,
        height: u32,
    ) -> AppResult<Self> {
        let mut renderer = Renderer::new()?;
        for name in FONTS {
            let path = fonts_dir.join(name);
            let bytes = fs::read(&path).map_err(|e| format!("{}: {e}", path.display()))?;
            renderer.add_font(&bytes)?;
        }
        jinn::kit::install_icons(&mut renderer)?;

        let mut doc = Document::parse(page)?;
        let root = doc.root().ok_or("the page has no root element")?;
        // Every id this program creates comes from here, after the ones the
        // page itself used; the library never picks ids.
        let mut ids = Ids::starting_at(doc.next_id());
        jinn::kit::install_style(&mut doc, root, ids.next_id(), ids.next_id())?;
        jinn::kit::apply_theme(&mut doc, root, "auto", "auto")?;

        let (style, text) = (ids.next_id(), ids.next_id());
        let mut patch = Patch::new();
        patch
            .create_element(style, "style")
            .create_text(text, css)
            .append(style, text)
            .append(root, style);
        doc.apply(&patch)?;

        let mut screen = Screen {
            doc,
            renderer,
            ids,
            width,
            height,
            clock_ms: 0.0,
            renders: 0,
            diagnostics: Vec::new(),
        };
        screen.render()?;
        Ok(screen)
    }

    /// The element with `id="..."`.
    pub fn node(&self, id: &str) -> AppResult<NodeId> {
        Ok(self
            .doc
            .element_by_id(id)?
            .ok_or_else(|| Missing(id.to_string()))?)
    }

    /// Lays out and paints the document; keeps any style diagnostics.
    pub fn render(&mut self) -> AppResult<()> {
        self.renderer.render(&self.doc, self.width, self.height)?;
        self.rendered()
    }

    /// Counts a render and keeps what it reported.
    fn rendered(&mut self) -> AppResult<()> {
        self.renders += 1;
        let diagnostics = self.renderer.diagnostics_json()?;
        if diagnostics != "[]" {
            println!("  diagnostics: {diagnostics}");
            self.diagnostics.push(diagnostics);
        }
        Ok(())
    }

    /// Applies one patch at the document's current revision.
    pub fn apply(&mut self, patch: &Patch) -> AppResult<()> {
        if !patch.is_empty() {
            self.doc.apply(patch)?;
        }
        Ok(())
    }

    /// A primary click in the middle of `node` as last laid out.
    pub fn click(&mut self, node: NodeId) -> AppResult<()> {
        let rect = self
            .renderer
            .node_rect(node)?
            .ok_or_else(|| format!("node {node} has no box to click"))?;
        let (x, y) = rect.center();
        // Far enough apart that two clicks never make a double click.
        self.clock_ms += 400.0;
        self.renderer.click(x, y, Some(self.clock_ms))?;
        Ok(())
    }

    /// The surface changed size, as a window would on resize; the next
    /// render lays the page out again and `@media` rules follow the width.
    pub fn resize(&mut self, width: u32, height: u32) -> AppResult<()> {
        self.width = width;
        self.height = height;
        self.render()
    }

    /// Scrolls with the wheel, over the middle of the surface, until all of
    /// `node` is inside it. Positive `dy` reveals content further down.
    pub fn reveal(&mut self, node: NodeId) -> AppResult<()> {
        const MARGIN: f32 = 16.0;
        let rect = self.rect(node)?;
        let below = rect.y + rect.h + MARGIN - self.height as f32;
        let above = rect.y - MARGIN;
        let dy = if below > 0.0 {
            below
        } else if above < 0.0 {
            above
        } else {
            return Ok(());
        };
        let (x, y) = (self.width as f32 / 2.0, self.height as f32 / 2.0);
        self.renderer.feed_scroll(x, y, 0.0, dy)?;
        self.render()
    }

    /// The border box of `node` in the last layout, in CSS px.
    pub fn rect(&self, node: NodeId) -> AppResult<Rect> {
        Ok(self
            .renderer
            .node_rect(node)?
            .ok_or_else(|| format!("node {node} has no box"))?)
    }

    /// Every event the input so far produced, oldest first.
    pub fn events(&mut self) -> AppResult<Vec<Event>> {
        Ok(self.renderer.drain_events()?)
    }

    /// The text inside `node`, all descendants joined, as the document holds it.
    pub fn text(&mut self, node: NodeId) -> AppResult<String> {
        Ok(text_content(&self.doc.node_json(node)?))
    }

    /// Renders and writes the frame to `dir/name` as a binary PPM.
    pub fn save(&mut self, dir: &Path, name: &str) -> AppResult<()> {
        let out = {
            // The frame borrows the renderer until this block ends.
            let frame = self.renderer.render(&self.doc, self.width, self.height)?;
            let mut out = format!("P6\n{} {}\n255\n", frame.width(), frame.height()).into_bytes();
            for y in 0..frame.height() {
                for pixel in frame.row(y) {
                    // Opaque frames are 0x00RRGGBB.
                    out.extend_from_slice(&[(pixel >> 16) as u8, (pixel >> 8) as u8, *pixel as u8]);
                }
            }
            out
        };
        self.rendered()?;
        let path = dir.join(name);
        fs::write(&path, out).map_err(|e| format!("{}: {e}", path.display()))?;
        println!("frame: {}x{} -> {name}", self.width, self.height);
        Ok(())
    }
}

/// Joins the `"text"` members of a node's JSON (`{"id":3,"text":"..."}`),
/// which are exactly its text nodes: attributes are `[name, value]` pairs.
pub fn text_content(json: &str) -> String {
    const KEY: &str = "\"text\":\"";
    let mut out = String::new();
    let mut rest = json;
    while let Some(start) = rest.find(KEY) {
        rest = &rest[start + KEY.len()..];
        let mut chars = rest.char_indices();
        let mut end = rest.len();
        while let Some((i, c)) = chars.next() {
            match c {
                '"' => {
                    end = i;
                    break;
                }
                '\\' => match chars.next().map(|(_, c)| c) {
                    Some('n') => out.push('\n'),
                    Some('t') => out.push('\t'),
                    Some('u') => {
                        let hex: String = chars.by_ref().take(4).map(|(_, c)| c).collect();
                        let code = u32::from_str_radix(&hex, 16).unwrap_or(0xfffd);
                        out.push(char::from_u32(code).unwrap_or('\u{fffd}'));
                    }
                    Some(other) => out.push(other),
                    None => {}
                },
                c => out.push(c),
            }
        }
        rest = &rest[end..];
    }
    out
}

/// Counts the checks of a session and reports each failure with what was
/// expected and what was found.
#[derive(Default)]
pub struct Checks {
    pub run: usize,
    pub failed: usize,
}

impl Checks {
    /// Checks that `found` equals `expected`.
    pub fn equal<T: PartialEq + fmt::Debug>(&mut self, what: &str, found: T, expected: T) {
        self.run += 1;
        if found != expected {
            self.failed += 1;
            println!("FAIL: {what}: expected {expected:?}, found {found:?}");
        }
    }

    /// Checks a condition; `expected` says what should have been true.
    pub fn that(&mut self, expected: &str, ok: bool) {
        self.run += 1;
        if !ok {
            self.failed += 1;
            println!("FAIL: expected {expected}");
        }
    }

    pub fn passed(&self) -> bool {
        self.failed == 0
    }
}
