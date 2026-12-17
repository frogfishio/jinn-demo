// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! The weekend being planned: activities, bookings, the filter, the weather
//! warning and which packing section is open. No jinn types here: the model
//! changes through these methods, and `view.rs` makes the page match it.

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Filter {
    All,
    Outdoors,
    Indoors,
}

impl Filter {
    pub const ALL: [Filter; 3] = [Filter::All, Filter::Outdoors, Filter::Indoors];

    pub fn label(self) -> &'static str {
        match self {
            Filter::All => "All",
            Filter::Outdoors => "Outdoors",
            Filter::Indoors => "Indoors",
        }
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Activity {
    /// Stable key: the view keeps one card per key while it stays visible.
    pub key: &'static str,
    pub title: &'static str,
    pub detail: &'static str,
    pub length: &'static str,
    pub outdoors: bool,
    pub booked: bool,
}

/// The packing list's sections, in page order.
pub const SECTIONS: [&str; 3] = ["Clothes", "Food and kitchen", "Shared gear"];

pub struct Trip {
    pub activities: Vec<Activity>,
    pub filter: Filter,
    pub weather_shown: bool,
    /// Index into `SECTIONS` of the open section, if any.
    pub open_section: Option<usize>,
}

impl Trip {
    pub fn lakeside_weekend() -> Self {
        let activity = |key, title, detail, length, outdoors| Activity {
            key,
            title,
            detail,
            length,
            outdoors,
            booked: false,
        };
        Trip {
            activities: vec![
                activity(
                    "boat",
                    "Morning boat trip",
                    "Two hours around the islands, leaving the jetty at nine.",
                    "2 hours",
                    true,
                ),
                activity(
                    "hike",
                    "Ridge hike",
                    "An eight kilometre loop with a lunch stop at the viewpoint.",
                    "4 hours",
                    true,
                ),
                activity(
                    "kayak",
                    "Kayak lessons",
                    "Beginners welcome; the club lends wetsuits.",
                    "90 minutes",
                    true,
                ),
                activity(
                    "pottery",
                    "Pottery workshop",
                    "Make a mug in the village studio, glazed and posted to you.",
                    "2 hours",
                    false,
                ),
                activity(
                    "museum",
                    "Lake museum",
                    "Boats, maps and a café with a view of the water.",
                    "1–2 hours",
                    false,
                ),
                activity(
                    "cooking",
                    "Group dinner",
                    "Cook together in the cabin kitchen on Saturday night.",
                    "Evening",
                    false,
                ),
            ],
            filter: Filter::All,
            weather_shown: true,
            open_section: Some(0),
        }
    }

    pub fn is_shown(&self, activity: &Activity) -> bool {
        match self.filter {
            Filter::All => true,
            Filter::Outdoors => activity.outdoors,
            Filter::Indoors => !activity.outdoors,
        }
    }

    pub fn shown(&self) -> impl Iterator<Item = &Activity> {
        self.activities.iter().filter(|a| self.is_shown(a))
    }

    pub fn booked(&self) -> usize {
        self.activities.iter().filter(|a| a.booked).count()
    }

    pub fn toggle_booking(&mut self, key: &str) {
        if let Some(activity) = self.activities.iter_mut().find(|a| a.key == key) {
            activity.booked = !activity.booked;
        }
    }

    /// A section was opened or closed by the user. Opening one closes the
    /// others; closing the open one leaves none open.
    pub fn section_toggled(&mut self, section: usize, open: bool) {
        if open {
            self.open_section = Some(section);
        } else if self.open_section == Some(section) {
            self.open_section = None;
        }
    }

    /// The line above the packing list.
    pub fn packing_note(&self) -> String {
        match self.open_section {
            Some(i) => format!("Showing: {}", SECTIONS[i]),
            None => "Open a section to see what to bring.".to_string(),
        }
    }

    pub fn summary(&self) -> String {
        format!("{} booked · {} shown", self.booked(), self.shown().count())
    }
}
