// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! The to-do list: the tasks the program owns, and the patches that show
//! them. The document never changes by itself; every change below is one
//! patch, built from the events of one batch of input.

use jinn::{EventKind, Ids, NodeId, Patch};

use crate::screen::{AppResult, Screen};

/// The nodes of one task's row. The program created them, so it knows them.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Row {
    pub item: NodeId,
    pub check: NodeId,
    pub title: NodeId,
    pub remove: NodeId,
}

#[derive(Debug)]
pub struct Task {
    pub title: String,
    pub done: bool,
    pub row: Row,
}

pub struct TodoList {
    pub tasks: Vec<Task>,
    /// What the last action did, shown under the list.
    pub status: String,
    form: NodeId,
    field: NodeId,
    list: NodeId,
    count_text: NodeId,
    status_text: NodeId,
}

impl TodoList {
    /// Finds the page's fixed nodes and fills the list with `titles`.
    pub fn attach(screen: &mut Screen, titles: &[&str]) -> AppResult<Self> {
        let (count_text, status_text) = (screen.ids.next_id(), screen.ids.next_id());
        let mut todo = TodoList {
            tasks: Vec::new(),
            status: String::new(),
            form: screen.node("new-task")?,
            field: screen.node("title")?,
            list: screen.node("tasks")?,
            count_text,
            status_text,
        };
        let mut patch = Patch::new();
        patch
            .create_text(count_text, "")
            .append(screen.node("count")?, count_text)
            .create_text(status_text, "")
            .append(screen.node("status")?, status_text);
        for title in titles {
            todo.add(&mut patch, &mut screen.ids, title);
        }
        todo.show_counts(&mut patch);
        screen.apply(&patch)?;
        screen.render()?;
        Ok(todo)
    }

    pub fn left(&self) -> usize {
        self.tasks.iter().filter(|t| !t.done).count()
    }

    /// The index of the task whose row contains `node` as `part`.
    fn find(&self, part: impl Fn(&Row) -> NodeId, node: NodeId) -> Option<usize> {
        self.tasks.iter().position(|t| part(&t.row) == node)
    }

    /// Drains the events of the last input and answers them with one patch.
    pub fn handle(&mut self, screen: &mut Screen) -> AppResult<()> {
        let mut patch = Patch::new();
        for event in screen.events()? {
            match event.kind {
                // Enter in the field and a click on Add both submit the form.
                EventKind::Submit { values } if event.target == self.form => {
                    let title = values
                        .iter()
                        .find(|(name, _)| name == "title")
                        .map_or("", |(_, value)| value.trim());
                    if title.is_empty() {
                        self.status = "Type a task first, then press Enter.".to_string();
                    } else {
                        self.add(&mut patch, &mut screen.ids, title);
                        self.status = format!("Added “{title}”.");
                        // Empty the field for the next task.
                        patch.set_attribute(self.field, "value", "");
                    }
                }
                // A checkbox reports its new state as "true" or "false".
                EventKind::Input { value } => {
                    if let Some(i) = self.find(|r| r.check, event.target) {
                        self.set_done(&mut patch, i, value == "true");
                    }
                }
                EventKind::Activate => {
                    if let Some(i) = self.find(|r| r.remove, event.target) {
                        self.remove(&mut patch, i);
                    }
                }
                _ => {}
            }
        }
        self.show_counts(&mut patch);
        screen.apply(&patch)?;
        screen.render()
    }

    /// Adds a row at the end of the list. Every node gets a fresh id.
    fn add(&mut self, patch: &mut Patch, ids: &mut Ids, title: &str) {
        let row = Row {
            item: ids.next_id(),
            check: ids.next_id(),
            title: ids.next_id(),
            remove: ids.next_id(),
        };
        let (title_text, remove_text) = (ids.next_id(), ids.next_id());
        patch
            .create_element(row.item, "li")
            .set_attribute(row.item, "class", "task")
            .create_element(row.check, "input")
            .set_attribute(row.check, "type", "checkbox")
            .set_attribute(row.check, "aria-label", &format!("Done: {title}"))
            .create_element(row.title, "span")
            .set_attribute(row.title, "class", "task__title")
            .create_text(title_text, title)
            .append(row.title, title_text)
            .create_element(row.remove, "button")
            .set_attribute(row.remove, "type", "button")
            .set_attribute(row.remove, "class", "btn btn--plain btn--small")
            .set_attribute(row.remove, "aria-label", &format!("Remove {title}"))
            .create_text(remove_text, "×")
            .append(row.remove, remove_text)
            .append(row.item, row.check)
            .append(row.item, row.title)
            .append(row.item, row.remove)
            .append(self.list, row.item);
        self.tasks.push(Task {
            title: title.to_string(),
            done: false,
            row,
        });
    }

    /// Marks a task done or not. The checkbox already shows the new state;
    /// the document records it too, so it says what the user sees.
    fn set_done(&mut self, patch: &mut Patch, index: usize, done: bool) {
        let task = &mut self.tasks[index];
        if task.done == done {
            return;
        }
        task.done = done;
        let row = task.row;
        if done {
            patch.set_attribute(row.check, "checked", "").set_attribute(
                row.item,
                "class",
                "task task--done",
            );
            self.status = format!("Done: “{}”.", task.title);
        } else {
            patch
                .remove_attribute(row.check, "checked")
                .set_attribute(row.item, "class", "task");
            self.status = format!("Not done yet: “{}”.", task.title);
        }
    }

    /// Removes a row. Its ids are retired: no later patch may use them again.
    fn remove(&mut self, patch: &mut Patch, index: usize) {
        let task = self.tasks.remove(index);
        patch.remove(task.row.item);
        self.status = format!("Removed “{}”.", task.title);
    }

    fn show_counts(&self, patch: &mut Patch) {
        let count = format!("{} of {} left", self.left(), self.tasks.len());
        patch
            .set_text(self.count_text, &count)
            .set_text(self.status_text, &self.status);
    }
}
