// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! A to-do list on the document API.
//!
//! `page.xml` holds the fixed parts of the screen; `todo.rs` owns the tasks
//! and turns every batch of events into one patch: add a row, tick it,
//! remove it, rewrite the counts. This file plays a scripted session against
//! it, renders offscreen and checks the document after each step. Exit
//! status 0 means every check passed.
//!
//! Usage: todo-rs <fonts-dir> <out-dir>

mod screen;
mod todo;

use std::path::Path;
use std::process::ExitCode;

use jinn::{ErrorKind, Patch};
use screen::{AppResult, Checks, Screen};
use todo::TodoList;

const PAGE: &str = include_str!("../page.xml");
const CSS: &str = include_str!("../app.css");

/// The titles of the rows as the document holds them, top to bottom.
fn titles_on_screen(screen: &mut Screen, todo: &TodoList) -> AppResult<Vec<String>> {
    todo.tasks
        .iter()
        .map(|task| screen.text(task.row.title))
        .collect()
}

fn run(fonts: &Path, out: &Path) -> AppResult<Checks> {
    let identity = jinn::sdk_identity()?;
    println!(
        "jinn SDK {} (build {:.12})",
        identity.public_version, identity.build_id
    );
    let mut checks = Checks::default();
    let mut screen = Screen::open(PAGE, CSS, fonts, 480, 480)?;
    let mut todo = TodoList::attach(
        &mut screen,
        &[
            "Water the tomatoes",
            "Return library books",
            "Book the car service",
        ],
    )?;
    let count = screen.node("count")?;
    let status = screen.node("status")?;
    let field = screen.node("title")?;
    let add = screen.node("add")?;

    // 1. Three tasks, none done.
    checks.equal(
        "count at start",
        screen.text(count)?,
        "3 of 3 left".to_string(),
    );
    screen.save(out, "01-start.ppm")?;

    // 2. Type a task and press Enter; then type another and click Add.
    screen.click(field)?;
    screen.type_text("Buy stamps")?;
    screen.press("Enter")?;
    todo.handle(&mut screen)?;
    screen.click(field)?;
    screen.type_text("Call the plumber")?;
    screen.click(add)?;
    todo.handle(&mut screen)?;
    println!("> added two tasks");
    checks.equal(
        "titles after adding two",
        titles_on_screen(&mut screen, &todo)?,
        vec![
            "Water the tomatoes".to_string(),
            "Return library books".to_string(),
            "Book the car service".to_string(),
            "Buy stamps".to_string(),
            // Only this title: the field was emptied after the first submit.
            "Call the plumber".to_string(),
        ],
    );
    checks.equal(
        "count after adding",
        screen.text(count)?,
        "5 of 5 left".to_string(),
    );
    screen.save(out, "02-added.ppm")?;

    // 3. Enter in the empty field adds nothing and says why.
    screen.click(field)?;
    screen.press("Enter")?;
    todo.handle(&mut screen)?;
    checks.equal("tasks after an empty submit", todo.tasks.len(), 5);
    checks.equal(
        "status after an empty submit",
        screen.text(status)?,
        "Type a task first, then press Enter.".to_string(),
    );

    // 4. Tick two tasks, untick one of them again.
    let books = todo.tasks[1].row;
    let stamps = todo.tasks[3].row;
    for check in [books.check, stamps.check, stamps.check] {
        screen.click(check)?;
        todo.handle(&mut screen)?;
    }
    println!("> ticked Return library books; ticked and unticked Buy stamps");
    checks.equal(
        "count after ticking",
        screen.text(count)?,
        "4 of 5 left".to_string(),
    );
    let books_json = screen.doc.node_json(books.item)?;
    checks.that(
        "the books row to carry class \"task task--done\"",
        books_json.contains(r#"["class","task task--done"]"#),
    );
    checks.that(
        "the books checkbox to carry checked=\"\"",
        screen
            .doc
            .node_json(books.check)?
            .contains(r#"["checked",""]"#),
    );
    checks.that(
        "the stamps row to be back to class \"task\"",
        screen
            .doc
            .node_json(stamps.item)?
            .contains(r#"["class","task"]"#),
    );

    // 5. Remove the car service with its × button.
    let car = todo.tasks[2].row;
    screen.click(car.remove)?;
    todo.handle(&mut screen)?;
    println!("> removed Book the car service");
    checks.equal("tasks after removing", todo.tasks.len(), 4);
    checks.equal(
        "count after removing",
        screen.text(count)?,
        "3 of 4 left".to_string(),
    );
    checks.that(
        "the removed row to be gone from the document",
        screen.doc.node_json(car.item).is_err(),
    );
    checks.equal(
        "status after removing",
        screen.text(status)?,
        "Removed “Book the car service”.".to_string(),
    );
    screen.save(out, "03-ticked-removed.ppm")?;

    // 6. A removed id is retired for good: reusing it is refused, and the
    //    refused patch leaves the document exactly as it was.
    let before = screen.doc.revision();
    let mut reuse = Patch::new();
    reuse.create_element(car.item, "li");
    match screen.doc.apply(&reuse) {
        Ok(_) => checks.that("a patch reusing a removed id to be refused", false),
        Err(e) => {
            println!(
                "reusing node {}: {}",
                car.item,
                e.code().unwrap_or_default()
            );
            checks.equal("error kind", e.kind(), ErrorKind::PatchRejected);
            checks.equal("error code", e.code(), Some("id_retired".to_string()));
        }
    }
    checks.equal(
        "revision after a refused patch",
        screen.doc.revision(),
        before,
    );

    // 7. A new task gets new ids, every one above the ids used so far.
    let highest_so_far = todo.tasks.iter().map(|t| t.row.remove).max().unwrap_or(0);
    screen.click(field)?;
    screen.type_text("Post the parcel")?;
    screen.press("Enter")?;
    todo.handle(&mut screen)?;
    let parcel = todo.tasks.last().map(|t| t.row).ok_or("no tasks left")?;
    checks.that(
        "the new row's ids to be fresh (above every earlier id)",
        parcel.item > highest_so_far && parcel.item > car.remove,
    );
    checks.equal(
        "count at the end",
        screen.text(count)?,
        "4 of 5 left".to_string(),
    );
    screen.save(out, "04-final.ppm")?;

    for task in &todo.tasks {
        println!("[{}] {}", if task.done { "x" } else { " " }, task.title);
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
        eprintln!("usage: todo-rs <fonts-dir> <out-dir>");
        return ExitCode::from(2);
    }
    match run(Path::new(&args[1]), Path::new(&args[2])) {
        Ok(checks) if checks.passed() => {
            println!("all checks passed");
            ExitCode::SUCCESS
        }
        Ok(_) => ExitCode::FAILURE,
        Err(e) => {
            eprintln!("todo-rs: {e}");
            ExitCode::FAILURE
        }
    }
}
