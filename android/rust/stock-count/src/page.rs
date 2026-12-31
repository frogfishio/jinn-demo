// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! The page: the storeroom shown in a document, and what the user can do.
//! Events come in, patches go out; the renderer and the phone are elsewhere.

use std::path::PathBuf;

use jinn::{Document, EventKind, Ids, NodeId, Patch};

use crate::stock::{self, Item};
use crate::AppResult;

#[derive(Clone, Copy, PartialEq)]
enum Filter {
    All,
    Uncounted,
    ToOrder,
}

/// The nodes of one item's row.
struct Row {
    row: NodeId,
    detail: NodeId,
    detail_text: NodeId,
    count: NodeId,
    less: NodeId,
    more: NodeId,
    hidden: bool,
}

/// A shelf's heading.
struct Shelf {
    name: &'static str,
    node: NodeId,
    hidden: bool,
}

/// The page's own nodes. Those named `*_text` are text nodes.
struct View {
    root: NodeId,
    clear: NodeId,
    clear_text: NodeId,
    progress_text: NodeId,
    progress: NodeId,
    progress_fill: NodeId,
    search: NodeId,
    filters: [(Filter, NodeId, NodeId); 3],
    list: NodeId,
    empty: NodeId,
    empty_text: NodeId,
}

pub struct Page {
    view: View,
    items: Vec<Item>,
    rows: Vec<Row>,
    shelves: Vec<Shelf>,
    file: PathBuf,
    filter: Filter,
    query: String,
    /// "Clear" was pressed once; pressing it again clears the count.
    sure: bool,
    /// Why the count is not on disk, if it is not.
    trouble: Option<String>,
}

impl Page {
    pub fn new(doc: &mut Document, file: PathBuf) -> AppResult<Self> {
        // Every new node id comes from here: the library never picks ids.
        let mut ids = Ids::starting_at(doc.next_id());
        let mut items = stock::storeroom();
        let trouble = stock::load(&file, &mut items)
            .err()
            .map(|e| format!("The last count could not be read: {e}"));
        let view = View::find(doc, &mut ids)?;
        let mut b = Builder {
            patch: Patch::new(),
            ids: &mut ids,
        };
        let mut shelves: Vec<Shelf> = Vec::new();
        let mut rows = Vec::new();
        for item in &items {
            if shelves.last().map(|s| s.name) != Some(item.shelf) {
                let node = b.element(view.list, "li", &[("class", "stock__shelf")]);
                b.text(node, item.shelf);
                shelves.push(Shelf {
                    name: item.shelf,
                    node,
                    hidden: false,
                });
            }
            rows.push(b.row(view.list, item));
        }
        doc.apply(&b.patch)?;
        let mut page = Page {
            view,
            items,
            rows,
            shelves,
            file,
            filter: Filter::All,
            query: String::new(),
            sure: false,
            trouble,
        };
        for i in 0..page.items.len() {
            page.show_item(doc, i)?;
        }
        page.show_header(doc)?;
        page.show_list(doc)?;
        Ok(page)
    }

    pub fn root(&self) -> NodeId {
        self.view.root
    }

    pub fn handle(
        &mut self,
        doc: &mut Document,
        target: NodeId,
        kind: &EventKind,
    ) -> AppResult<()> {
        match kind {
            EventKind::Input { value } if target == self.view.search => {
                self.query = value.trim().to_lowercase();
                self.show_list(doc)
            }
            EventKind::Activate => {
                let was_sure = std::mem::take(&mut self.sure);
                if target == self.view.clear {
                    if was_sure {
                        return self.clear(doc);
                    }
                    self.sure = true;
                } else if let Some(f) = self.view.filters.iter().find(|f| f.1 == target) {
                    self.filter = f.0;
                    self.show_list(doc)?;
                } else if let Some(i) = self
                    .rows
                    .iter()
                    .position(|r| r.less == target || r.more == target)
                {
                    if self.rows[i].more == target {
                        self.items[i].more();
                    } else {
                        self.items[i].less();
                    }
                    self.save();
                    // The row stays where it is, whatever the filter: it must
                    // not jump out from under the finger that is counting.
                    self.show_item(doc, i)?;
                }
                self.show_header(doc)
            }
            _ => Ok(()),
        }
    }

    fn clear(&mut self, doc: &mut Document) -> AppResult<()> {
        for i in 0..self.items.len() {
            if self.items[i].counted.take().is_some() {
                self.show_item(doc, i)?;
            }
        }
        self.save();
        self.show_header(doc)?;
        self.show_list(doc)
    }

    fn save(&mut self) {
        self.trouble = stock::save(&self.file, &self.items)
            .err()
            .map(|e| format!("The count could not be saved: {e}"));
    }

    fn show_item(&self, doc: &mut Document, i: usize) -> AppResult<()> {
        let (item, row) = (&self.items[i], &self.rows[i]);
        let count = item.counted.map_or("–".into(), |n| n.to_string());
        let (class, detail) = match item.short() {
            0 => (
                "item__detail",
                format!("{} · keep {}", item.unit, item.keep),
            ),
            n => (
                "item__detail item__detail--order",
                format!("Order {n} · {}", item.unit),
            ),
        };
        doc.apply(
            Patch::new()
                .set_text(row.count, &count)
                .set_attribute(row.detail, "class", class)
                .set_text(row.detail_text, &detail),
        )?;
        Ok(())
    }

    fn show_header(&self, doc: &mut Document) -> AppResult<()> {
        let (v, all) = (&self.view, self.items.len());
        let counted = self.items.iter().filter(|i| i.counted.is_some()).count();
        let to_order = self.items.iter().filter(|i| i.short() > 0).count();
        let percent = counted * 100 / all;
        let progress = match &self.trouble {
            Some(trouble) => trouble.clone(),
            None if counted == all => format!("All {all} items counted"),
            None => format!("{counted} of {all} items counted"),
        };
        let mut patch = Patch::new();
        patch
            .set_text(v.progress_text, &progress)
            .set_attribute(v.progress, "aria-valuenow", &percent.to_string())
            .set_attribute(v.progress_fill, "style", &format!("width: {percent}%"))
            .set_text(
                v.clear_text,
                if self.sure {
                    "Clear the count?"
                } else {
                    "New count"
                },
            );
        set_flag(&mut patch, v.clear, "disabled", counted == 0);
        for (filter, chip, text) in v.filters {
            let on = filter == self.filter;
            let label = match filter {
                Filter::All => format!("All {all}"),
                Filter::Uncounted => format!("To count {}", all - counted),
                Filter::ToOrder => format!("To order {to_order}"),
            };
            patch
                .set_attribute(chip, "class", if on { "chip chip--on" } else { "chip" })
                .set_attribute(chip, "aria-pressed", if on { "true" } else { "false" })
                .set_text(text, &label);
        }
        doc.apply(&patch)?;
        Ok(())
    }

    /// Chooses the rows again: after a filter or an edit of the search.
    fn show_list(&mut self, doc: &mut Document) -> AppResult<()> {
        let mut patch = Patch::new();
        for (item, row) in self.items.iter().zip(&mut self.rows) {
            let wanted = match self.filter {
                Filter::All => true,
                Filter::Uncounted => item.counted.is_none(),
                Filter::ToOrder => item.short() > 0,
            } && item.name.to_lowercase().contains(&self.query);
            if row.hidden == wanted {
                row.hidden = !wanted;
                set_flag(&mut patch, row.row, "hidden", row.hidden);
            }
        }
        let shown = |shelf: &str| {
            let mut rows = self.items.iter().zip(&self.rows);
            rows.any(|(i, r)| i.shelf == shelf && !r.hidden)
        };
        for shelf in &mut self.shelves {
            shelf.hidden = !shown(shelf.name);
            set_flag(&mut patch, shelf.node, "hidden", shelf.hidden);
        }
        let none = self.shelves.iter().all(|s| s.hidden);
        set_flag(&mut patch, self.view.empty, "hidden", !none);
        let why = if !self.query.is_empty() {
            "No item here has that name."
        } else if self.filter == Filter::ToOrder {
            "Nothing to order so far."
        } else {
            "Everything is counted."
        };
        patch.set_text(self.view.empty_text, why);
        doc.apply(&patch)?;
        Ok(())
    }
}

/// Sets or removes an attribute that is there or not. Removing one that is not
/// there would fail the patch, so it is set first.
fn set_flag(patch: &mut Patch, node: NodeId, name: &str, on: bool) {
    patch.set_attribute(node, name, "");
    if !on {
        patch.remove_attribute(node, name);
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
        let view = View {
            root: node("app")?,
            clear: node("clear")?,
            clear_text: text("clear")?,
            progress_text: text("progress-text")?,
            progress: node("progress")?,
            progress_fill: node("progress-fill")?,
            search: node("search")?,
            filters: [
                (Filter::All, node("all")?, text("all-text")?),
                (
                    Filter::Uncounted,
                    node("uncounted")?,
                    text("uncounted-text")?,
                ),
                (Filter::ToOrder, node("order")?, text("order-text")?),
            ],
            list: node("items")?,
            empty: node("empty")?,
            empty_text: text("empty")?,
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

    fn row(&mut self, list: NodeId, item: &Item) -> Row {
        let row = self.element(list, "li", &[("class", "item")]);
        let what = self.element(row, "div", &[("class", "item__what")]);
        let name = self.element(what, "span", &[("class", "item__name")]);
        self.text(name, item.name);
        let detail = self.element(what, "span", &[("class", "item__detail")]);
        let detail_text = self.text(detail, "");
        let less = self.button(row, "−", &format!("One less: {}", item.name));
        let shown = self.element(row, "span", &[("class", "item__count")]);
        let count = self.text(shown, "");
        let more = self.button(row, "+", &format!("One more: {}", item.name));
        Row {
            row,
            detail,
            detail_text,
            count,
            less,
            more,
            hidden: false,
        }
    }

    fn button(&mut self, parent: NodeId, label: &str, description: &str) -> NodeId {
        let attributes = [
            ("type", "button"),
            ("class", "btn"),
            ("aria-label", description),
        ];
        let id = self.element(parent, "button", &attributes);
        self.text(id, label);
        id
    }
}
