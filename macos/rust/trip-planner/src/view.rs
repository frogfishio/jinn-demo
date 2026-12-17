// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! Makes the page match the `Trip`. Each batch of events changes the model;
//! `sync` then writes one patch with only the differences: cards that left
//! the filter are removed, cards that arrived are created in their place,
//! cards that stayed keep their nodes and change in place.

use jinn::{EventKind, Ids, NodeId, Patch};

use crate::screen::{AppResult, Screen};
use crate::trip::{Activity, Filter, Trip, SECTIONS};

/// One activity's card, keyed by the activity's key.
#[derive(Debug, Clone, Copy)]
pub struct Card {
    pub key: &'static str,
    pub section: NodeId,
    pub book: NodeId,
    book_text: NodeId,
    booked_badge: NodeId,
    booked: bool,
}

pub struct TripView {
    /// The cards on the page, in page order.
    cards: Vec<Card>,
    grid: NodeId,
    /// The weather alert and its dismiss button, until it is removed.
    weather: Option<(NodeId, NodeId)>,
    chips: Vec<(Filter, NodeId)>,
    chips_show: Filter,
    summary_text: NodeId,
    note_text: NodeId,
    /// Each packing section's `details` and whether the document says open.
    sections: Vec<(NodeId, bool)>,
}

impl TripView {
    pub fn attach(screen: &mut Screen, trip: &Trip) -> AppResult<Self> {
        let (summary_text, note_text) = (screen.ids.next_id(), screen.ids.next_id());
        let mut patch = Patch::new();
        patch
            .create_text(summary_text, "")
            .append(screen.node("summary")?, summary_text)
            .create_text(note_text, "")
            .append(screen.node("packing-note")?, note_text);
        let mut chips = Vec::new();
        for filter in Filter::ALL {
            let id = format!("filter-{}", filter.label().to_lowercase());
            chips.push((filter, screen.node(&id)?));
        }
        let mut sections = Vec::new();
        for i in 0..SECTIONS.len() {
            // page.xml opens the first section; the model agrees.
            sections.push((screen.node(&format!("pack-{i}"))?, i == 0));
        }
        let mut view = TripView {
            cards: Vec::new(),
            grid: screen.node("cards")?,
            weather: Some((screen.node("weather")?, screen.node("weather-dismiss")?)),
            chips,
            chips_show: Filter::All,
            summary_text,
            note_text,
            sections,
        };
        view.sync(trip, &mut patch, &mut screen.ids);
        screen.apply(&patch)?;
        screen.render()?;
        Ok(view)
    }

    /// The card of the activity with `key`, while it is on the page.
    pub fn card(&self, key: &str) -> Option<Card> {
        self.cards.iter().find(|c| c.key == key).copied()
    }

    /// The keys of the cards on the page, in page order.
    pub fn keys(&self) -> Vec<&'static str> {
        self.cards.iter().map(|c| c.key).collect()
    }

    /// Drains the events of the last input into the model, then syncs.
    pub fn handle(&mut self, screen: &mut Screen, trip: &mut Trip) -> AppResult<()> {
        for event in screen.events()? {
            let target = event.target;
            match event.kind {
                EventKind::Activate => {
                    if let Some(&(filter, _)) = self.chips.iter().find(|(_, n)| *n == target) {
                        trip.filter = filter;
                    } else if let Some(card) = self.cards.iter().find(|c| c.book == target) {
                        trip.toggle_booking(card.key);
                    } else if self.weather.is_some_and(|(_, dismiss)| dismiss == target) {
                        trip.weather_shown = false;
                    }
                }
                // A details element opens and closes itself; the model
                // decides what that means for the other sections.
                EventKind::Toggle { open } => {
                    if let Some(i) = self.sections.iter().position(|(n, _)| *n == target) {
                        trip.section_toggled(i, open);
                    }
                }
                _ => {}
            }
        }
        let mut patch = Patch::new();
        self.sync(trip, &mut patch, &mut screen.ids);
        screen.apply(&patch)?;
        screen.render()
    }

    /// Adds to `patch` whatever makes the page show `trip`.
    fn sync(&mut self, trip: &Trip, patch: &mut Patch, ids: &mut Ids) {
        // Cards whose activity the filter hides leave the document; their
        // ids are retired, and a card that comes back is a new node.
        self.cards.retain(|card| {
            let keep = trip
                .activities
                .iter()
                .any(|a| a.key == card.key && trip.is_shown(a));
            if !keep {
                patch.remove(card.section);
            }
            keep
        });
        // Walk the visible activities from the last: a missing card goes
        // before the card that follows it, so the page keeps model order.
        let mut next: Option<NodeId> = None;
        let mut cards = Vec::new();
        for activity in trip.shown().collect::<Vec<_>>().into_iter().rev() {
            let card = match self.card(activity.key) {
                Some(mut card) => {
                    update_card(&mut card, activity, patch);
                    card
                }
                None => {
                    let card = create_card(activity, patch, ids);
                    patch.insert(Some(self.grid), card.section, next);
                    card
                }
            };
            next = Some(card.section);
            cards.push(card);
        }
        cards.reverse();
        self.cards = cards;

        if self.chips_show != trip.filter {
            for &(filter, chip) in &self.chips {
                let on = filter == trip.filter;
                patch
                    .set_attribute(chip, "class", if on { "chip chip--on" } else { "chip" })
                    .set_attribute(chip, "aria-pressed", if on { "true" } else { "false" });
            }
            self.chips_show = trip.filter;
        }

        if !trip.weather_shown {
            if let Some((alert, _)) = self.weather.take() {
                patch.remove(alert);
            }
        }

        for (i, (details, doc_open)) in self.sections.iter_mut().enumerate() {
            let open = trip.open_section == Some(i);
            if open && !*doc_open {
                patch.set_attribute(*details, "open", "");
            } else if !open && *doc_open {
                patch.remove_attribute(*details, "open");
            }
            *doc_open = open;
        }

        patch
            .set_text(self.summary_text, &trip.summary())
            .set_text(self.note_text, &trip.packing_note());
    }
}

/// Builds a detached card for `activity`; the caller inserts it.
fn create_card(activity: &Activity, patch: &mut Patch, ids: &mut Ids) -> Card {
    let mut element = |patch: &mut Patch, parent: Option<NodeId>, tag: &str, class: &str| {
        let id = ids.next_id();
        patch.create_element(id, tag);
        if !class.is_empty() {
            patch.set_attribute(id, "class", class);
        }
        if let Some(parent) = parent {
            patch.append(parent, id);
        }
        id
    };
    let section = element(patch, None, "section", "card");
    let title = element(patch, Some(section), "h3", "card__title");
    let detail = element(patch, Some(section), "p", "");
    let footer = element(patch, Some(section), "div", "trip__card-footer");
    let length = element(patch, Some(footer), "span", "badge badge--neutral");
    let booked_badge = element(patch, Some(footer), "span", "badge badge--accent");
    let book = element(patch, Some(footer), "button", "");
    patch.set_attribute(book, "type", "button");
    if !activity.booked {
        patch.set_attribute(booked_badge, "hidden", "");
    }
    let mut text = |patch: &mut Patch, parent: NodeId, text: &str| {
        let id = ids.next_id();
        patch.create_text(id, text).append(parent, id);
        id
    };
    text(patch, title, activity.title);
    text(patch, detail, activity.detail);
    text(patch, length, activity.length);
    text(patch, booked_badge, "Booked");
    let book_text = text(patch, book, "");
    let card = Card {
        key: activity.key,
        section,
        book,
        book_text,
        booked_badge,
        booked: activity.booked,
    };
    write_button(&card, patch);
    card
}

/// Shows a changed booking on a card that is already on the page.
fn update_card(card: &mut Card, activity: &Activity, patch: &mut Patch) {
    if card.booked == activity.booked {
        return;
    }
    card.booked = activity.booked;
    if card.booked {
        patch.remove_attribute(card.booked_badge, "hidden");
    } else {
        patch.set_attribute(card.booked_badge, "hidden", "");
    }
    write_button(card, patch);
}

/// A booked card offers to cancel; the others offer to book.
fn write_button(card: &Card, patch: &mut Patch) {
    let (class, label) = if card.booked {
        ("btn btn--plain btn--regular", "Cancel booking")
    } else {
        ("btn btn--primary btn--regular", "Book")
    };
    patch
        .set_attribute(card.book, "class", class)
        .set_text(card.book_text, label);
}
