// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! The application: its window, its state, and the patches that show it.
//!
//! Jinn has no event loop and calls nothing back. [`Tracker::turn`] is the
//! whole loop: the window waits for the system and feeds input to the
//! renderer, the program handles the renderer's events and patches the
//! document, and one present shows the result.

use std::error::Error;
use std::fs;
use std::path::{Path, PathBuf};
use std::time::{Duration, Instant};

use jinn::window::{Window, WindowOptions};
use jinn::{Document, EventKind, Ids, NodeId, Patch, Renderer};

use crate::entries::{self, Entry};

pub type AppResult<T> = Result<T, Box<dyn Error>>;

const FIVE_MINUTES: u64 = 5 * 60;

/// An entry and the nodes of its row.
struct Row {
    entry: Entry,
    row: NodeId,
    time: NodeId, // the text node that shows the time
    less: NodeId,
    more: NodeId,
    remove: NodeId,
}

/// The page's nodes that the program reads events from or writes to.
struct View {
    root: NodeId,
    timer: NodeId,
    client: NodeId,
    options: Vec<(String, NodeId)>,
    work: NodeId,
    entries: NodeId,
    empty: NodeId,
    copy: NodeId,
    // Text nodes, added to the elements the page leaves empty.
    total: NodeId,
    clock: NodeId,
    toggle: NodeId,
    status: NodeId,
}

pub struct Tracker {
    window: Window,
    pub(crate) renderer: Renderer,
    pub(crate) doc: Document,
    ids: Ids,
    view: View,
    file: PathBuf,
    rows: Vec<Row>,
    client: String,
    work: String,
    started: Option<Instant>,
    /// The check's clock runs ahead by this much.
    pub(crate) skipped: Duration,
    shown_clock: String,
}

impl Tracker {
    pub fn open(fonts: &Path, file: PathBuf) -> AppResult<Self> {
        let window = Window::open("Time tracker", 640, 560, WindowOptions::default())?;
        let mut renderer = Renderer::new()?;
        for name in ["NotoSans-Regular.ttf", "NotoSans-Bold.ttf"] {
            let path = fonts.join(name);
            let bytes = fs::read(&path).map_err(|e| format!("{}: {e}", path.display()))?;
            renderer.add_font(&bytes)?;
        }
        jinn::kit::install_icons(&mut renderer)?;
        // The kit's rules first, then the application's own.
        renderer.bind_stylesheet(jinn::kit::stylesheet()?)?;
        renderer.bind_stylesheet(include_str!("../app.css"))?;

        let mut doc = Document::parse(include_str!("../page.xml"))?;
        // Every new node id comes from here: the library never picks ids.
        let mut ids = Ids::starting_at(doc.next_id());
        let view = View::find(&mut doc, &mut ids)?;
        let mut tracker = Tracker {
            window,
            renderer,
            doc,
            ids,
            client: view.options[0].0.clone(),
            view,
            file,
            rows: Vec::new(),
            work: String::new(),
            started: None,
            skipped: Duration::ZERO,
            shown_clock: String::new(),
        };
        tracker.apply_theme()?;
        tracker.show_running("")?;
        tracker.show_entries()?;
        Ok(tracker)
    }

    /// One turn: show what changed, wait for something to happen, handle it.
    /// Returns false once the user closes the window.
    pub fn turn(&mut self, wait: Option<Duration>) -> AppResult<bool> {
        self.show_clock()?;
        self.window.present(&mut self.renderer, &mut self.doc)?;
        let happened = self.window.poll(&mut self.renderer, &mut self.doc, wait)?;
        while let Some(event) = self.renderer.poll_event()? {
            self.handle(event.target, event.kind)?;
        }
        if happened.appearance {
            self.apply_theme()?;
        }
        Ok(!happened.close)
    }

    fn handle(&mut self, target: NodeId, kind: EventKind) -> AppResult<()> {
        match kind {
            // Start or Stop, or Enter in the text field.
            EventKind::Submit { .. } if target == self.view.timer => match self.started {
                Some(_) => self.stop(),
                None => {
                    self.started = Some(self.now());
                    self.show_running("")
                }
            },
            EventKind::Input { value } if target == self.view.work => {
                self.work = value;
                Ok(())
            }
            EventKind::Input { value } if target == self.view.client => self.choose(value),
            EventKind::Activate if target == self.view.copy => self.copy(),
            EventKind::Activate => self.row_button(target),
            _ => Ok(()),
        }
    }

    // ---- what the user can do ----

    pub fn stop(&mut self) -> AppResult<()> {
        let Some(started) = self.started.take() else {
            return Ok(());
        };
        let work = std::mem::take(&mut self.work);
        self.add(Entry {
            client: self.client.clone(),
            work: if work.is_empty() {
                "Unnamed work".into()
            } else {
                work
            },
            seconds: self.now().duration_since(started).as_secs(),
        })?;
        // Writing the attribute replaces what the field shows.
        self.doc
            .apply(Patch::new().set_attribute(self.view.work, "value", ""))?;
        self.show_running("Entry added.")?;
        self.entries_changed()
    }

    /// The document says which option is chosen, so the program moves it.
    fn choose(&mut self, client: String) -> AppResult<()> {
        let mut patch = Patch::new();
        for (name, option) in &self.view.options {
            if *name == self.client && *name != client {
                patch.remove_attribute(*option, "selected");
            } else if *name == client {
                patch.set_attribute(*option, "selected", "");
            }
        }
        self.doc.apply(&patch)?;
        self.client = client;
        Ok(())
    }

    fn row_button(&mut self, button: NodeId) -> AppResult<()> {
        let pressed = |r: &Row| [r.less, r.more, r.remove].contains(&button);
        let Some(i) = self.rows.iter().position(pressed) else {
            return Ok(());
        };
        if button == self.rows[i].remove {
            let row = self.rows.remove(i);
            let mut patch = Patch::new();
            patch
                .remove(row.row)
                .set_text(self.view.status, "Entry removed.");
            self.doc.apply(&patch)?;
        } else {
            let row = &mut self.rows[i];
            row.entry.seconds = if button == row.less {
                row.entry.seconds.saturating_sub(FIVE_MINUTES)
            } else {
                row.entry.seconds + FIVE_MINUTES
            };
            let time = entries::format_time(row.entry.seconds);
            self.doc.apply(Patch::new().set_text(row.time, &time))?;
        }
        self.entries_changed()
    }

    fn copy(&mut self) -> AppResult<()> {
        let text = self.timesheet();
        // The wrapper has no clipboard call yet; this is the library's own.
        // SAFETY: a live window on its thread; the text is borrowed for the call.
        let status = unsafe {
            jinn::sys::jinn_window_set_clipboard(self.window.as_raw(), text.as_ptr(), text.len())
        };
        self.show_status(if status == jinn::sys::JINN_WINDOW_OK {
            "Timesheet copied. Paste it into an email or an invoice."
        } else {
            "The timesheet could not be copied."
        })
    }

    // ---- the entries ----

    pub fn load(&mut self) -> AppResult<()> {
        for entry in entries::load(&self.file)? {
            self.add(entry)?;
        }
        self.show_entries()
    }

    fn entries_changed(&mut self) -> AppResult<()> {
        if let Err(e) = entries::save(&self.file, self.entries()) {
            self.show_status(&format!("The timesheet could not be saved: {e}"))?;
        }
        self.show_entries()
    }

    pub fn entries(&self) -> impl Iterator<Item = &Entry> + Clone {
        self.rows.iter().map(|r| &r.entry)
    }

    pub fn timesheet(&self) -> String {
        entries::timesheet(self.entries())
    }

    /// Adds an entry and its row.
    fn add(&mut self, entry: Entry) -> AppResult<()> {
        let mut b = Builder {
            patch: Patch::new(),
            ids: &mut self.ids,
        };
        let row = b.element(self.view.entries, "li", &[("class", "entry")]);
        let what = b.element(row, "div", &[("class", "entry__what")]);
        let work = b.element(what, "span", &[]);
        b.text(work, &entry.work);
        let client = b.element(what, "span", &[("class", "entry__client")]);
        b.text(client, &entry.client);
        let less = b.button(row, "−5", &format!("5 minutes less for {}", entry.work));
        let shown = b.element(row, "span", &[("class", "entry__time")]);
        let time = b.text(shown, &entries::format_time(entry.seconds));
        let more = b.button(row, "+5", &format!("5 minutes more for {}", entry.work));
        let remove = b.button(row, "Remove", &format!("Remove {}", entry.work));
        self.doc.apply(&b.patch)?;
        self.rows.push(Row {
            entry,
            row,
            time,
            less,
            more,
            remove,
        });
        Ok(())
    }

    // ---- showing the state ----

    /// The total, the hint for an empty list, and whether there is anything to copy.
    fn show_entries(&mut self) -> AppResult<()> {
        let mut patch = Patch::new();
        patch.set_text(self.view.total, &entries::total(self.entries()));
        for (node, name, wanted) in [
            (self.view.empty, "hidden", !self.rows.is_empty()),
            (self.view.copy, "disabled", self.rows.is_empty()),
        ] {
            // Removing an attribute that is not there would fail the patch.
            patch.set_attribute(node, name, "");
            if !wanted {
                patch.remove_attribute(node, name);
            }
        }
        self.doc.apply(&patch)?;
        Ok(())
    }

    fn show_running(&mut self, status: &str) -> AppResult<()> {
        let (class, label) = match self.started {
            Some(_) => ("timer is-running", "Stop"),
            None => ("timer", "Start"),
        };
        let mut patch = Patch::new();
        patch
            .set_attribute(self.view.timer, "class", class)
            .set_text(self.view.toggle, label)
            .set_text(self.view.status, status);
        self.doc.apply(&patch)?;
        Ok(())
    }

    fn show_status(&mut self, status: &str) -> AppResult<()> {
        self.doc
            .apply(Patch::new().set_text(self.view.status, status))?;
        Ok(())
    }

    /// Changes the document only when the clock reads differently.
    fn show_clock(&mut self) -> AppResult<()> {
        let s = self
            .started
            .map_or(0, |t| self.now().duration_since(t).as_secs());
        let clock = format!("{}:{:02}:{:02}", s / 3600, s / 60 % 60, s % 60);
        if clock != self.shown_clock {
            self.doc
                .apply(Patch::new().set_text(self.view.clock, &clock))?;
            self.shown_clock = clock;
        }
        Ok(())
    }

    /// The kit's look for this platform, light or dark as the window is.
    fn apply_theme(&mut self) -> AppResult<()> {
        let scheme = if self.window.is_dark() {
            "dark"
        } else {
            "light"
        };
        jinn::kit::apply_theme(&mut self.doc, self.view.root, "auto", scheme)?;
        Ok(())
    }

    // ---- small things ----

    pub fn is_running(&self) -> bool {
        self.started.is_some()
    }

    fn now(&self) -> Instant {
        Instant::now() + self.skipped
    }

    pub fn clock(&self) -> &str {
        &self.shown_clock
    }

    pub fn client(&self) -> &str {
        &self.client
    }

    pub fn work(&self) -> &str {
        &self.work
    }

    pub fn row_buttons(&self, i: usize) -> [NodeId; 3] {
        let r = &self.rows[i];
        [r.less, r.more, r.remove]
    }

    /// Forgets the entries on the screen; the file keeps them.
    pub fn clear(&mut self) -> AppResult<()> {
        let mut patch = Patch::new();
        for row in self.rows.drain(..) {
            patch.remove(row.row);
        }
        self.doc.apply(&patch)?;
        self.show_entries()
    }

    pub fn scale(&self) -> AppResult<f32> {
        Ok(self.window.size()?.scale as f32)
    }
}

impl View {
    fn find(doc: &mut Document, ids: &mut Ids) -> AppResult<Self> {
        let mut patch = Patch::new();
        let node = |id: &str| -> AppResult<NodeId> {
            doc.element_by_id(id)?
                .ok_or_else(|| format!("the page has no element with id=\"{id}\"").into())
        };
        let mut text = |id: &str| -> AppResult<NodeId> {
            let text = ids.next_id();
            patch.create_text(text, "").append(node(id)?, text);
            Ok(text)
        };
        let mut options = Vec::new();
        for name in ["Harbour House", "Northwind Studio", "Own projects"] {
            let option = doc.find_by_attribute("value", name)?;
            options.push((name.to_string(), option.ok_or("a client is missing")?));
        }
        let view = View {
            root: node("app")?,
            timer: node("timer")?,
            client: node("client")?,
            options,
            work: node("work")?,
            entries: node("entries")?,
            empty: node("empty")?,
            copy: node("copy")?,
            total: text("total")?,
            clock: text("clock")?,
            toggle: text("toggle")?,
            status: text("status")?,
        };
        doc.apply(&patch)?;
        Ok(view)
    }
}

/// Collects new nodes in a patch, giving each a fresh id.
struct Builder<'a> {
    patch: Patch,
    ids: &'a mut Ids,
}

impl Builder<'_> {
    fn element(&mut self, parent: NodeId, tag: &str, attributes: &[(&str, &str)]) -> NodeId {
        let id = self.ids.next_id();
        self.patch.create_element(id, tag);
        for (name, value) in attributes {
            self.patch.set_attribute(id, name, value);
        }
        self.patch.append(parent, id);
        id
    }

    fn text(&mut self, parent: NodeId, text: &str) -> NodeId {
        let id = self.ids.next_id();
        self.patch.create_text(id, text).append(parent, id);
        id
    }

    fn button(&mut self, parent: NodeId, label: &str, description: &str) -> NodeId {
        let class = "btn btn--plain btn--small";
        let attributes = [
            ("type", "button"),
            ("class", class),
            ("aria-label", description),
        ];
        let id = self.element(parent, "button", &attributes);
        self.text(id, label);
        id
    }
}
