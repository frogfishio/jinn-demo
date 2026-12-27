// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! The notebook: notes the program owns, a list that shows their titles and
//! an editor for the open one. Text editing itself (caret, selection, cut,
//! paste) happens inside the renderer; the program hears the result as
//! `input` events carrying a control's whole value, and keeps its notes.

use jinn::{EventKind, FocusOptions, Ids, NodeId, Patch};

use crate::screen::{AppResult, Screen};

pub struct Note {
    pub title: String,
    pub body: String,
    /// The note's button in the list, and the text node of its label.
    pub button: NodeId,
    label_text: NodeId,
}

impl Note {
    /// The list shows "Untitled" for a note without a title.
    pub fn label(&self) -> &str {
        if self.title.is_empty() {
            "Untitled"
        } else {
            &self.title
        }
    }
}

pub struct Notebook {
    pub notes: Vec<Note>,
    /// Index of the note in the editor.
    pub open: usize,
    list: NodeId,
    new_note: NodeId,
    title: NodeId,
    body: NodeId,
    /// The textarea's text node: writing it replaces what the field holds.
    body_text: NodeId,
    status_text: NodeId,
}

impl Notebook {
    /// Fills the list with `notes` (title, body) and opens the first.
    pub fn attach(screen: &mut Screen, notes: &[(&str, &str)]) -> AppResult<Self> {
        let (body_text, status_text) = (screen.ids.next_id(), screen.ids.next_id());
        let mut notebook = Notebook {
            notes: Vec::new(),
            open: 0,
            list: screen.node("notes")?,
            new_note: screen.node("new-note")?,
            title: screen.node("title")?,
            body: screen.node("body")?,
            body_text,
            status_text,
        };
        let mut patch = Patch::new();
        patch
            .create_text(body_text, "")
            .append(notebook.body, body_text)
            .create_text(status_text, "")
            .append(screen.node("status")?, status_text);
        for (title, body) in notes {
            notebook.add(&mut patch, &mut screen.ids, title, body);
        }
        notebook.show(&mut patch, 0);
        patch.set_text(status_text, &notebook.status());
        screen.apply(&patch)?;
        screen.render()?;
        Ok(notebook)
    }

    pub fn current(&self) -> &Note {
        &self.notes[self.open]
    }

    /// Drains the events of the last input and answers them with one patch.
    pub fn handle(&mut self, screen: &mut Screen) -> AppResult<()> {
        let mut patch = Patch::new();
        let mut focus = None;
        for event in screen.events()? {
            let target = event.target;
            match event.kind {
                // A click on a note, or an arrow key that reached it.
                EventKind::Activate => {
                    if let Some(i) = self.notes.iter().position(|n| n.button == target) {
                        self.show(&mut patch, i);
                    } else if target == self.new_note {
                        self.add(&mut patch, &mut screen.ids, "", "");
                        self.show(&mut patch, self.notes.len() - 1);
                        focus = Some(self.title);
                    }
                }
                // The fields report their whole value after every edit. The
                // field already shows it; only the list label follows.
                EventKind::Input { value } if target == self.title => {
                    let note = &mut self.notes[self.open];
                    note.title = value;
                    patch.set_text(note.label_text, note.label());
                }
                EventKind::Input { value } if target == self.body => {
                    self.notes[self.open].body = value;
                }
                _ => {}
            }
        }
        patch.set_text(self.status_text, &self.status());
        screen.apply(&patch)?;
        screen.render()?;
        if let Some(field) = focus {
            screen
                .renderer
                .request_focus(&screen.doc, Some(field), FocusOptions::default())?;
            screen.render()?;
        }
        Ok(())
    }

    /// Appends a note and its button to the list.
    fn add(&mut self, patch: &mut Patch, ids: &mut Ids, title: &str, body: &str) {
        let (item, button, label_text) = (ids.next_id(), ids.next_id(), ids.next_id());
        let note = Note {
            title: title.to_string(),
            body: body.to_string(),
            button,
            label_text,
        };
        patch
            .create_element(item, "li")
            .create_element(button, "button")
            .set_attribute(button, "type", "button")
            .set_attribute(button, "class", "note")
            .create_text(label_text, note.label())
            .append(button, label_text)
            .append(item, button)
            .append(self.list, item);
        self.notes.push(note);
    }

    /// Puts note `index` in the editor and marks it in the list.
    fn show(&mut self, patch: &mut Patch, index: usize) {
        let old = &self.notes[self.open];
        patch
            .set_attribute(old.button, "class", "note")
            .set_attribute(old.button, "aria-current", "false");
        self.open = index;
        let note = &self.notes[index];
        patch
            .set_attribute(note.button, "class", "note note--current")
            .set_attribute(note.button, "aria-current", "true")
            // Writing the field's value and the textarea's text makes both
            // controls take the open note's text, whatever was typed before.
            .set_attribute(self.title, "value", &note.title)
            .set_text(self.body_text, &note.body);
    }

    /// "<title> · N lines · N words" for the open note.
    pub fn status(&self) -> String {
        let note = self.current();
        let lines = note.body.lines().count();
        let words = note.body.split_whitespace().count();
        let plural =
            |n: usize, one: &str, many: &str| format!("{n} {}", if n == 1 { one } else { many });
        format!(
            "{} · {} · {}",
            note.label(),
            plural(lines, "line", "lines"),
            plural(words, "word", "words")
        )
    }
}
