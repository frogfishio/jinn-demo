// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! The storeroom: what is on the shelves, how much of it was counted, and the
//! file that keeps the count. Nothing here knows about the screen.

use std::path::Path;
use std::{fs, io};

pub struct Item {
    pub shelf: &'static str,
    pub name: &'static str,
    pub unit: &'static str,
    /// Order more when fewer than this are left.
    pub keep: u32,
    /// None until somebody has counted it; 0 means there is none left.
    pub counted: Option<u32>,
}

impl Item {
    /// How many to order, once it is counted.
    pub fn short(&self) -> u32 {
        self.counted.map_or(0, |n| self.keep.saturating_sub(n))
    }

    pub fn more(&mut self) {
        self.counted = Some(self.counted.map_or(1, |n| (n + 1).min(999)));
    }

    /// One less. Below none is "not counted", and below that is none again:
    /// an empty shelf takes one tap, and so does taking that tap back.
    pub fn less(&mut self) {
        self.counted = match self.counted {
            None => Some(0),
            Some(0) => None,
            Some(n) => Some(n - 1),
        };
    }
}

/// Name, unit and how many to keep.
type Line = (&'static str, &'static str, u32);

#[rustfmt::skip]
const STOREROOM: &[(&str, &[Line])] = &[
    ("Dry store", &[
        ("Espresso beans", "1 kg bags", 8), ("Decaf beans", "1 kg bags", 2),
        ("Drinking chocolate", "2 kg tubs", 2), ("Breakfast tea", "boxes of 100", 3),
        ("Peppermint tea", "boxes of 50", 2), ("Caster sugar", "5 kg bags", 2),
        ("Sugar sticks", "boxes of 1000", 1), ("Plain flour", "10 kg sacks", 2),
        ("Rolled oats", "3 kg bags", 2), ("Vanilla syrup", "1 l bottles", 3),
    ]),
    ("Fridge", &[
        ("Whole milk", "2 l bottles", 12), ("Oat milk", "cartons", 10),
        ("Butter", "250 g packs", 6), ("Eggs", "trays of 30", 2),
        ("Cheddar", "1 kg blocks", 2), ("Orange juice", "1 l bottles", 6),
    ]),
    ("Freezer", &[
        ("Croissants", "boxes of 40", 3), ("Sourdough loaves", "loaves", 6),
        ("Mixed berries", "1 kg bags", 2), ("Ice cubes", "2 kg bags", 4),
    ]),
    ("Under the counter", &[
        ("Paper cups", "sleeves of 50", 10), ("Cup lids", "sleeves of 100", 6),
        ("Napkins", "packs of 500", 4), ("Till rolls", "rolls", 5),
        ("Washing-up liquid", "5 l bottles", 1), ("Bin bags", "rolls of 20", 2),
    ]),
];

pub fn storeroom() -> Vec<Item> {
    let item = |shelf, &(name, unit, keep): &Line| Item {
        shelf,
        name,
        unit,
        keep,
        counted: None,
    };
    STOREROOM
        .iter()
        .flat_map(|&(shelf, items)| items.iter().map(move |i| item(shelf, i)))
        .collect()
}

/// Reads a saved count into `items`. No file yet is an empty count.
pub fn load(file: &Path, items: &mut [Item]) -> io::Result<()> {
    let text = match fs::read_to_string(file) {
        Err(e) if e.kind() == io::ErrorKind::NotFound => return Ok(()),
        other => other?,
    };
    for line in text.lines() {
        let Some((count, name)) = line.split_once('\t') else {
            continue;
        };
        if let Some(item) = items.iter_mut().find(|i| i.name == name) {
            item.counted = count.parse().ok();
        }
    }
    Ok(())
}

/// Writes the count beside the old one, then replaces it, so that a phone
/// that dies halfway keeps the old one.
pub fn save(file: &Path, items: &[Item]) -> io::Result<()> {
    let lines = items
        .iter()
        .filter_map(|i| Some(format!("{}\t{}\n", i.counted?, i.name)));
    let new = file.with_extension("new");
    fs::write(&new, lines.collect::<String>())?;
    fs::rename(&new, file)
}
