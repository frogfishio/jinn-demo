// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! `--check`: a session played in the window, at the places where the page
//! laid its controls out.

use std::time::Duration;

use jinn::NodeId;

use crate::tracker::{AppResult, Tracker};

struct Player<'a> {
    t: &'a mut Tracker,
    failures: usize,
}

impl Player<'_> {
    fn expect(&mut self, good: bool, what: &str) {
        println!("{} {what}", if good { "ok  " } else { "FAIL" });
        self.failures += usize::from(!good);
    }

    fn settle(&mut self) -> AppResult<()> {
        for _ in 0..4 {
            self.t.turn(Some(Duration::from_millis(10)))?;
        }
        Ok(())
    }

    fn click(&mut self, id: &str) -> AppResult<()> {
        let node = self.t.doc.element_by_id(id)?.ok_or("no such element")?;
        self.click_node(node)
    }

    fn click_node(&mut self, node: NodeId) -> AppResult<()> {
        let (x, y) = self
            .t
            .renderer
            .node_rect(node)?
            .ok_or("nothing to click")?
            .center();
        // Boxes are in CSS px, fed input in device px.
        let scale = self.t.scale()?;
        self.t.renderer.click(x * scale, y * scale, None)?;
        self.settle()
    }

    fn press(&mut self, key: &str) -> AppResult<()> {
        self.t.renderer.press_key(key)?;
        self.settle()
    }

    fn type_text(&mut self, text: &str) -> AppResult<()> {
        self.t.renderer.feed_text(text)?;
        self.settle()
    }
}

/// Plays the session; true when every check passed.
pub fn session(tracker: &mut Tracker) -> AppResult<bool> {
    let mut p = Player {
        t: tracker,
        failures: 0,
    };
    p.settle()?;
    let empty = p.t.entries().count() == 0;
    p.expect(empty, "starts without entries");

    p.click("work")?;
    p.type_text("Sketch the booking page")?;
    p.press("Enter")?;
    p.expect(p.t.is_running(), "Enter starts the clock");
    p.t.skipped += Duration::from_secs(25 * 60);
    p.settle()?;
    p.expect(
        p.t.clock().starts_with("0:25:0"),
        "the clock shows 25 minutes",
    );
    p.click("toggle")?;
    let added = !p.t.is_running() && p.t.entries().count() == 1;
    p.expect(added, "Stop adds an entry");
    p.expect(p.t.work().is_empty(), "and clears the field");

    p.click("client")?;
    p.press("ArrowDown")?;
    p.press("Enter")?;
    p.expect(
        p.t.client() == "Northwind Studio",
        "another client is chosen",
    );
    p.click("work")?;
    p.type_text("Call about the invoices")?;
    p.click("toggle")?;
    p.t.skipped += Duration::from_secs(10 * 60);
    p.click("toggle")?;
    let [_, more, _] = p.t.row_buttons(1);
    p.click_node(more)?;
    let total = p.t.timesheet().ends_with("Total 0 h 40 min\n");
    p.expect(total, "5 minutes more: 40 minutes in all");
    let [_, _, remove] = p.t.row_buttons(0);
    p.click_node(remove)?;
    let removed = p.t.entries().count() == 1;
    p.expect(removed, "an entry is removed");

    p.t.clear()?;
    p.t.load()?; // what the program would find when it starts again
    let kept =
        p.t.entries()
            .next()
            .is_some_and(|e| e.client == "Northwind Studio" && e.work == "Call about the invoices");
    p.expect(kept, "the file keeps the entry");
    let sheet = "0 h 15 min  Northwind Studio: Call about the invoices\nTotal 0 h 15 min\n";
    p.expect(p.t.timesheet() == sheet, "the timesheet reads right");
    println!(
        "{}",
        if p.failures == 0 {
            "all checks passed"
        } else {
            "FAILED"
        }
    );
    Ok(p.failures == 0)
}
