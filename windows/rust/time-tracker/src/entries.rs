// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! What was worked on: plain data, its file and its text form. Nothing here
//! knows about the screen.

use std::fs;
use std::io;
use std::path::Path;

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Entry {
    pub client: String,
    pub work: String,
    pub seconds: u64,
}

/// `"1 h 05 min"`.
pub fn format_time(seconds: u64) -> String {
    let minutes = seconds / 60;
    format!("{} h {:02} min", minutes / 60, minutes % 60)
}

pub fn total<'a>(entries: impl Iterator<Item = &'a Entry>) -> String {
    format_time(entries.map(|e| e.seconds).sum())
}

/// The timesheet as text, for an email or an invoice.
pub fn timesheet<'a>(entries: impl Iterator<Item = &'a Entry> + Clone) -> String {
    let mut out = String::new();
    for e in entries.clone() {
        out += &format!("{}  {}: {}\n", format_time(e.seconds), e.client, e.work);
    }
    out + &format!("Total {}\n", total(entries))
}

/// One line per entry: seconds, client and work, separated by tabs.
pub fn save<'a>(path: &Path, entries: impl Iterator<Item = &'a Entry>) -> io::Result<()> {
    let lines: String = entries
        .map(|e| format!("{}\t{}\t{}\n", e.seconds, e.client, e.work))
        .collect();
    fs::write(path, lines)
}

/// The entries in the file; none when there is no file yet.
pub fn load(path: &Path) -> io::Result<Vec<Entry>> {
    let text = match fs::read_to_string(path) {
        Err(e) if e.kind() == io::ErrorKind::NotFound => return Ok(Vec::new()),
        other => other?,
    };
    Ok(text.lines().filter_map(parse).collect())
}

fn parse(line: &str) -> Option<Entry> {
    let mut fields = line.splitn(3, '\t');
    let seconds = fields.next()?.parse().ok()?;
    let client = fields.next()?.to_string();
    let work = fields.next()?.to_string();
    Some(Entry {
        client,
        work,
        seconds,
    })
}
