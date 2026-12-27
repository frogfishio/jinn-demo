// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! Notebook: a garden club's notes, with a list and an editor.
//!
//! `notebook.rs` owns the notes and answers events with patches. This file
//! plays a session at the keyboard: move through the list with the arrow
//! keys, type at the end of a note, select a line with Shift+Home, cut it,
//! paste it at the top, rename the note, and start a new one, tabbing from
//! its title to its text. It renders offscreen and checks the notes and the
//! document after each step. Exit status 0 means every check passed.
//!
//! Usage: notebook <fonts-dir> <out-dir>

mod notebook;
mod screen;

use std::path::Path;
use std::process::ExitCode;

use jinn::Modifiers;
use notebook::Notebook;
use screen::{AppResult, Checks, Screen};

const PAGE: &str = include_str!("../page.xml");
const CSS: &str = include_str!("../app.css");

const SHIFT: Modifiers = Modifiers {
    shift: true,
    ..Modifiers::NONE
};

/// The titles in the list, as the document shows them.
fn list_labels(screen: &mut Screen, book: &Notebook) -> AppResult<Vec<String>> {
    book.notes.iter().map(|n| screen.text(n.button)).collect()
}

fn run(fonts: &Path, out: &Path) -> AppResult<Checks> {
    let identity = jinn::sdk_identity()?;
    println!(
        "jinn SDK {} (build {:.12})",
        identity.public_version, identity.build_id
    );
    let mut checks = Checks::default();
    let mut screen = Screen::open(PAGE, CSS, fonts, 900, 560)?;
    let mut book = Notebook::attach(
        &mut screen,
        &[
            (
                "Seed swap",
                "Bring labelled envelopes.\nTomatoes and chillies wanted.",
            ),
            (
                "Compost rota",
                "Turn the heaps on Saturdays.\nNo cooked food.",
            ),
            (
                "Spring planting",
                "Sow broad beans in March.\nPlant potatoes at Easter.",
            ),
        ],
    )?;
    let title = screen.node("title")?;
    let body = screen.node("body")?;
    let status = screen.node("status")?;

    // 1. The first note is open.
    checks.equal(
        "open note at start",
        book.current().title.as_str(),
        "Seed swap",
    );
    checks.equal(
        "status at start",
        screen.text(status)?,
        "Seed swap · 2 lines · 7 words".to_string(),
    );
    screen.save(out, "01-open.ppm")?;

    // 2. The list from the keyboard: ArrowDown activates the next note,
    //    wraps at the end; End jumps to the last.
    let first = book.notes[0].button;
    screen.click(first)?;
    book.handle(&mut screen)?;
    let mut visited = Vec::new();
    for key in ["ArrowDown", "ArrowDown", "ArrowDown", "End"] {
        screen.press(key)?;
        book.handle(&mut screen)?;
        visited.push(book.current().title.clone());
    }
    println!("> ArrowDown x3, End: {visited:?}");
    checks.equal(
        "notes reached from the keyboard",
        visited,
        vec![
            "Compost rota".to_string(),
            "Spring planting".to_string(),
            "Seed swap".to_string(),
            "Spring planting".to_string(),
        ],
    );
    checks.equal(
        "focus on the last note's button",
        screen.renderer.focused()?,
        Some(book.notes[2].button),
    );
    checks.equal(
        "editor text after switching",
        screen.text(body)?,
        "Sow broad beans in March.\nPlant potatoes at Easter.".to_string(),
    );
    screen.save(out, "02-keyboard.ppm")?;

    // 3. Type a new line at the end: select all, then ArrowRight collapses
    //    the selection to its end.
    screen.click(body)?;
    screen.renderer.select_all()?;
    screen.press("ArrowRight")?;
    screen.type_text("\nNet the brassicas.")?;
    book.handle(&mut screen)?;
    checks.equal(
        "note after typing",
        book.current().body.as_str(),
        "Sow broad beans in March.\nPlant potatoes at Easter.\nNet the brassicas.",
    );

    // 4. Shift+Home selects the line just typed; cut it, remove the empty
    //    line it leaves, and paste it at the top.
    screen.press_with("Home", SHIFT)?;
    checks.equal(
        "selection after Shift+Home",
        screen.renderer.selected_text()?,
        Some("Net the brassicas.".to_string()),
    );
    let clipboard = screen.renderer.cut()?.ok_or("nothing was cut")?;
    screen.press("Backspace")?;
    screen.renderer.select_all()?;
    screen.press("ArrowLeft")?;
    screen.renderer.paste(&format!("{clipboard}\n"))?;
    book.handle(&mut screen)?;
    println!("> moved {clipboard:?} to the top");
    checks.equal(
        "note after cut and paste",
        book.current().body.as_str(),
        "Net the brassicas.\nSow broad beans in March.\nPlant potatoes at Easter.",
    );
    checks.equal(
        "status after editing",
        screen.text(status)?,
        "Spring planting · 3 lines · 12 words".to_string(),
    );
    screen.save(out, "03-edited.ppm")?;

    // 5. Rename the note: the list follows as the title is typed.
    screen.click(title)?;
    screen.renderer.select_all()?;
    screen.type_text("Spring jobs")?;
    book.handle(&mut screen)?;
    checks.equal(
        "list after renaming",
        list_labels(&mut screen, &book)?,
        vec![
            "Seed swap".to_string(),
            "Compost rota".to_string(),
            "Spring jobs".to_string(),
        ],
    );

    // 6. Away and back: the editor shows the edited text from the notes.
    let (seed, spring) = (book.notes[0].button, book.notes[2].button);
    screen.click(seed)?;
    book.handle(&mut screen)?;
    checks.equal(
        "editor text on Seed swap",
        screen.text(body)?,
        "Bring labelled envelopes.\nTomatoes and chillies wanted.".to_string(),
    );
    screen.click(spring)?;
    book.handle(&mut screen)?;
    checks.equal(
        "editor text back on Spring jobs",
        screen.text(body)?,
        "Net the brassicas.\nSow broad beans in March.\nPlant potatoes at Easter.".to_string(),
    );

    // 7. A new note: focus goes to its title; Tab moves on to its text.
    let new_note = screen.node("new-note")?;
    screen.click(new_note)?;
    book.handle(&mut screen)?;
    checks.equal(
        "focus after New note",
        screen.renderer.focused()?,
        Some(title),
    );
    screen.type_text("Pond")?;
    screen.press("Tab")?;
    checks.equal("focus after Tab", screen.renderer.focused()?, Some(body));
    screen.type_text("Clear the blanket weed before the frogs arrive.")?;
    book.handle(&mut screen)?;
    println!("> new note");
    checks.equal("notes after New note", book.notes.len(), 4);
    checks.equal(
        "new note",
        (book.current().title.as_str(), book.current().body.as_str()),
        ("Pond", "Clear the blanket weed before the frogs arrive."),
    );
    checks.equal(
        "list at the end",
        list_labels(&mut screen, &book)?,
        vec![
            "Seed swap".to_string(),
            "Compost rota".to_string(),
            "Spring jobs".to_string(),
            "Pond".to_string(),
        ],
    );
    screen.save(out, "04-new-note.ppm")?;

    for note in &book.notes {
        println!("note: {}", note.label());
    }
    checks.equal(
        "renders with style diagnostics",
        screen.diagnostics.len(),
        0,
    );
    println!(
        "{} renders, 4 frames written; {} checks, {} failed",
        screen.renders, checks.run, checks.failed
    );
    Ok(checks)
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().collect();
    if args.len() != 3 {
        eprintln!("usage: notebook <fonts-dir> <out-dir>");
        return ExitCode::from(2);
    }
    match run(Path::new(&args[1]), Path::new(&args[2])) {
        Ok(checks) if checks.passed() => {
            println!("all checks passed");
            ExitCode::SUCCESS
        }
        Ok(_) => ExitCode::FAILURE,
        Err(e) => {
            eprintln!("notebook: {e}");
            ExitCode::FAILURE
        }
    }
}
