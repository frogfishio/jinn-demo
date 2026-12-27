// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! Trip planner: a weekend by the lake, on the document API.
//!
//! `trip.rs` is the plan (activities, bookings, filter, packing sections);
//! `view.rs` keeps the page in step with it, one patch per batch of input.
//! This file plays the session of the C example: book, dismiss the warning,
//! filter, work the packing list, then do the same on a phone-sized surface
//! and back. It renders offscreen, checks the document and the layout after
//! each step and writes seven frames. Exit status 0 means every check passed.
//!
//! Usage: trip-planner <fonts-dir> <out-dir>

mod screen;
mod trip;
mod view;

use std::path::Path;
use std::process::ExitCode;

use screen::{AppResult, Checks, Screen};
use trip::Trip;
use view::TripView;

const PAGE: &str = include_str!("../page.xml");
const CSS: &str = include_str!("../app.css");

const DESKTOP: (u32, u32) = (1100, 900);
const PHONE: (u32, u32) = (390, 844);

/// The plan, its page and the surface they are shown on.
struct Session {
    trip: Trip,
    view: TripView,
    screen: Screen,
}

impl Session {
    /// Clicks an element of the page by its `id` attribute and handles the result.
    fn click_id(&mut self, id: &str) -> AppResult<()> {
        let node = self.screen.node(id)?;
        self.screen.reveal(node)?;
        self.screen.click(node)?;
        self.view.handle(&mut self.screen, &mut self.trip)
    }

    /// Presses the Book or Cancel booking button of an activity's card.
    fn press_book(&mut self, key: &str) -> AppResult<()> {
        let card = self
            .view
            .card(key)
            .ok_or_else(|| format!("no card for {key} on the page"))?;
        self.screen.reveal(card.book)?;
        self.screen.click(card.book)?;
        self.view.handle(&mut self.screen, &mut self.trip)
    }

    fn text(&mut self, id: &str) -> AppResult<String> {
        let node = self.screen.node(id)?;
        self.screen.text(node)
    }

    /// Whether the body of packing section `i` has a box (is open).
    fn section_open(&self, i: usize) -> AppResult<bool> {
        let body = self.screen.node(&format!("pack-{i}-body"))?;
        Ok(self.screen.renderer.node_rect(body)?.is_some())
    }

    fn open_sections(&self) -> AppResult<Vec<usize>> {
        let mut open = Vec::new();
        for i in 0..trip::SECTIONS.len() {
            if self.section_open(i)? {
                open.push(i);
            }
        }
        Ok(open)
    }

    /// The boxes of the cards on the page, in page order.
    fn card_rects(&self) -> AppResult<Vec<jinn::Rect>> {
        self.view
            .keys()
            .into_iter()
            .map(|key| {
                let card = self.view.card(key).ok_or("card vanished")?;
                self.screen.rect(card.section)
            })
            .collect()
    }
}

fn run(fonts: &Path, out: &Path) -> AppResult<Checks> {
    let identity = jinn::sdk_identity()?;
    println!(
        "jinn SDK {} (build {:.12})",
        identity.public_version, identity.build_id
    );
    let mut checks = Checks::default();
    let mut screen = Screen::open(PAGE, CSS, fonts, DESKTOP.0, DESKTOP.1)?;
    let trip = Trip::lakeside_weekend();
    let view = TripView::attach(&mut screen, &trip)?;
    let mut s = Session { trip, view, screen };
    let all = vec!["boat", "hike", "kayak", "pottery", "museum", "cooking"];

    // 1. The plan as it opens.
    println!(
        "opened: {} activities, {}x{}",
        s.view.keys().len(),
        DESKTOP.0,
        DESKTOP.1
    );
    checks.equal("cards at start", s.view.keys(), all.clone());
    checks.equal(
        "summary at start",
        s.text("summary")?,
        "0 booked · 6 shown".to_string(),
    );
    checks.equal("open sections at start", s.open_sections()?, vec![0]);
    s.screen.save(out, "01-plan.ppm")?;

    // 2. Book the boat trip and the pottery workshop.
    s.press_book("boat")?;
    s.press_book("pottery")?;
    println!("> booked boat and pottery");
    checks.equal(
        "summary after booking",
        s.text("summary")?,
        "2 booked · 6 shown".to_string(),
    );
    let boat = s.view.card("boat").ok_or("no boat card")?;
    checks.equal(
        "boat card button",
        s.screen.text(boat.book)?,
        "Cancel booking".to_string(),
    );
    s.screen.save(out, "02-booked.ppm")?;

    // 3. Dismiss the weather warning: the alert leaves the document.
    s.click_id("weather-dismiss")?;
    println!("> dismissed the weather warning");
    checks.equal(
        "weather alert in the document",
        s.screen.doc.element_by_id("weather")?,
        None,
    );

    // 4. Indoors: the outdoor cards are removed, the indoor ones keep their nodes.
    let pottery_before = s.view.card("pottery").ok_or("no pottery card")?.section;
    s.click_id("filter-indoors")?;
    println!("> Indoors");
    checks.equal(
        "cards shown indoors",
        s.view.keys(),
        vec!["pottery", "museum", "cooking"],
    );
    checks.that(
        "the boat card's node to be gone from the document",
        s.screen.doc.node_json(boat.section).is_err(),
    );
    checks.equal(
        "pottery card node kept across the filter",
        s.view.card("pottery").map(|c| c.section),
        Some(pottery_before),
    );
    checks.that(
        "the Indoors chip to be pressed",
        s.screen
            .doc
            .node_json(s.screen.node("filter-indoors")?)?
            .contains(r#"["aria-pressed","true"]"#),
    );
    s.screen.save(out, "03-indoors.ppm")?;

    // 5. Cancel the pottery booking from the filtered view, then All,
    //    Outdoors and All again.
    s.press_book("pottery")?;
    s.click_id("filter-all")?;
    checks.equal("cards after All", s.view.keys(), all.clone());
    let boat_again = s.view.card("boat").ok_or("no boat card")?;
    checks.that(
        "the boat card to come back as a new node with a fresh id",
        boat_again.section > boat.section,
    );
    checks.equal(
        "boat still booked on its new card",
        s.screen.text(boat_again.book)?,
        "Cancel booking".to_string(),
    );
    s.click_id("filter-outdoors")?;
    checks.equal(
        "cards shown outdoors",
        s.view.keys(),
        vec!["boat", "hike", "kayak"],
    );
    s.click_id("filter-all")?;
    checks.equal(
        "summary after filters",
        s.text("summary")?,
        "1 booked · 6 shown".to_string(),
    );

    // 6. The packing list keeps one section open.
    s.click_id("pack-2-header")?;
    println!("> opened Shared gear");
    checks.equal("open after Shared gear", s.open_sections()?, vec![2]);
    s.click_id("pack-2-header")?;
    checks.equal("open after pressing it again", s.open_sections()?, vec![]);
    checks.equal(
        "packing note with nothing open",
        s.text("packing-note")?,
        "Open a section to see what to bring.".to_string(),
    );
    s.click_id("pack-1-header")?;
    checks.equal("open after Food and kitchen", s.open_sections()?, vec![1]);
    checks.equal(
        "packing note",
        s.text("packing-note")?,
        "Showing: Food and kitchen".to_string(),
    );
    s.screen.save(out, "04-packing.ppm")?;

    // 7. A phone: one column, every card inside the surface's width.
    s.screen.resize(PHONE.0, PHONE.1)?;
    println!("> resized to {}x{}", PHONE.0, PHONE.1);
    let rects = s.card_rects()?;
    checks.that(
        "one column of cards on the phone",
        rects
            .windows(2)
            .all(|w| w[0].x == w[1].x && w[1].y > w[0].y),
    );
    checks.that(
        "every card inside the phone's width",
        rects
            .iter()
            .all(|r| r.x >= 0.0 && r.x + r.w <= PHONE.0 as f32),
    );
    s.screen.save(out, "05-phone-plan.ppm")?;
    s.press_book("kayak")?;
    s.click_id("pack-0-header")?;
    println!("> booked kayak and opened Clothes on the phone");
    checks.equal(
        "summary on the phone",
        s.text("summary")?,
        "2 booked · 6 shown".to_string(),
    );
    checks.equal("open on the phone", s.open_sections()?, vec![0]);
    s.screen.save(out, "06-phone-packing.ppm")?;

    // 8. Back to the desktop: three columns again.
    s.screen.resize(DESKTOP.0, DESKTOP.1)?;
    let rects = s.card_rects()?;
    checks.that(
        "three cards in the first row on the desktop",
        rects[0].y == rects[1].y && rects[1].y == rects[2].y && rects[3].y > rects[0].y,
    );
    s.screen.save(out, "07-desktop-again.ppm")?;

    for activity in &s.trip.activities {
        println!(
            "[{}] {}",
            if activity.booked { "booked" } else { "      " },
            activity.title
        );
    }
    checks.equal(
        "renders with style diagnostics",
        s.screen.diagnostics.len(),
        0,
    );
    println!(
        "{} renders, 7 frames written; {} checks, {} failed",
        s.screen.renders, checks.run, checks.failed
    );
    Ok(checks)
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().collect();
    if args.len() != 3 {
        eprintln!("usage: trip-planner <fonts-dir> <out-dir>");
        return ExitCode::from(2);
    }
    match run(Path::new(&args[1]), Path::new(&args[2])) {
        Ok(checks) if checks.passed() => {
            println!("all checks passed");
            ExitCode::SUCCESS
        }
        Ok(_) => ExitCode::FAILURE,
        Err(e) => {
            eprintln!("trip-planner: {e}");
            ExitCode::FAILURE
        }
    }
}
