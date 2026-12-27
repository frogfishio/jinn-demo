// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! Guest check-in: a hotel front desk form on the document API.
//!
//! `page.xml` is the form; `form.rs` holds the check-in rules; `desk.rs`
//! answers events with patches (error lines, the problem summary, the
//! confirmation, the arrivals list, the reset). This file plays two
//! arrivals at the desk, renders offscreen and checks the document after
//! each step. Exit status 0 means every check passed.
//!
//! Usage: guest-checkin <fonts-dir> <out-dir>

mod desk;
mod form;
mod screen;

use std::path::Path;
use std::process::ExitCode;

use desk::FrontDesk;
use form::Field;
use screen::{AppResult, Checks, Screen};

const PAGE: &str = include_str!("../page.xml");
const CSS: &str = include_str!("../app.css");

/// The fields that have a problem, in order.
fn problem_fields(desk: &FrontDesk) -> Vec<Field> {
    desk.problems.iter().map(|p| p.field).collect()
}

/// Whether the element with `id` carries `hidden`.
fn hidden(screen: &mut Screen, id: &str) -> AppResult<bool> {
    let node = screen.node(id)?;
    Ok(screen.doc.node_json(node)?.contains(r#"["hidden",""]"#))
}

/// Clicks into a field, selects what it holds and types over it.
fn retype(screen: &mut Screen, id: &str, text: &str) -> AppResult<()> {
    let node = screen.node(id)?;
    screen.click(node)?;
    screen.renderer.select_all()?;
    screen.type_text(text)
}

fn run(fonts: &Path, out: &Path) -> AppResult<Checks> {
    let identity = jinn::sdk_identity()?;
    println!(
        "jinn SDK {} (build {:.12})",
        identity.public_version, identity.build_id
    );
    let mut checks = Checks::default();
    let mut screen = Screen::open(PAGE, CSS, fonts, 640, 900)?;
    let mut desk = FrontDesk::attach(&mut screen)?;
    let submit = screen.node("submit")?;
    let arrivals = screen.node("arrivals")?;

    // 1. An empty form, nobody checked in yet.
    checks.equal(
        "arrivals at start",
        screen.text(arrivals)?,
        "0 checked in".to_string(),
    );
    checks.equal(
        "summary hidden at start",
        hidden(&mut screen, "problems")?,
        true,
    );
    screen.save(out, "01-empty.ppm")?;

    // 2. Check in with nothing filled: the engine submits anyway (it does not
    //    validate); the rules find three problems.
    screen.click(submit)?;
    desk.handle(&mut screen)?;
    println!("> Check in with an empty form");
    checks.equal(
        "problems on an empty form",
        problem_fields(&desk),
        vec![Field::Name, Field::Email, Field::Rules],
    );
    checks.equal("summary shown", hidden(&mut screen, "problems")?, false);
    let name_error = screen.node("name-error")?;
    checks.equal(
        "name error line",
        screen.text(name_error)?,
        "Enter the guest's full name.".to_string(),
    );
    let name_field = screen.node("name-field")?;
    checks.that(
        "the name field to carry field--error",
        screen
            .doc
            .node_json(name_field)?
            .contains(r#"["class","field field--text field--error"]"#),
    );
    let problem_list = screen.node("problem-list")?;
    checks.equal(
        "summary rows",
        screen.text(problem_list)?,
        "Full name: Enter the guest's full name.\
         Email: Enter an email address for the bill.\
         House rules: The guest must accept the house rules."
            .to_string(),
    );
    screen.save(out, "02-problems.ppm")?;

    // 3. The summary's Email row moves focus to the email field; typing
    //    there clears that problem at once.
    let email_row = desk
        .problem_button(Field::Email)
        .ok_or("the summary has no Email row")?;
    screen.click(email_row)?;
    desk.handle(&mut screen)?;
    let email = screen.node("email")?;
    checks.equal(
        "focus after the Email row",
        screen.renderer.focused()?,
        Some(email),
    );
    screen.type_text("ada.example.com")?;
    desk.handle(&mut screen)?;
    checks.equal(
        "problems once the email is edited",
        problem_fields(&desk),
        vec![Field::Name, Field::Rules],
    );

    // 4. Fill in the rest: a name, the suite, 30 nights (too many), both boxes.
    let name = screen.node("name")?;
    screen.click(name)?;
    screen.type_text("Ada Lovelace")?;
    desk.handle(&mut screen)?;
    let room = screen.node("room")?;
    screen.click(room)?;
    screen.render()?;
    screen.press("ArrowDown")?;
    screen.press("ArrowDown")?;
    screen.press("Enter")?;
    desk.handle(&mut screen)?;
    retype(&mut screen, "nights", "30")?;
    for id in ["breakfast", "rules"] {
        let node = screen.node(id)?;
        screen.click(node)?;
    }
    desk.handle(&mut screen)?;
    checks.equal(
        "problems before the second try",
        problem_fields(&desk),
        vec![],
    );
    checks.equal(
        "summary hidden again",
        hidden(&mut screen, "problems")?,
        true,
    );
    let suite = screen.node("room-suite")?;
    checks.that(
        "the suite option to carry selected=\"\"",
        screen.doc.node_json(suite)?.contains(r#"["selected",""]"#),
    );

    // 5. Second try: the email has no @ and 30 nights is too long.
    screen.click(submit)?;
    desk.handle(&mut screen)?;
    println!("> Check in with a bad email and 30 nights");
    checks.equal(
        "problems on the second try",
        problem_fields(&desk),
        vec![Field::Email, Field::Nights],
    );
    let email_error = screen.node("email-error")?;
    checks.equal(
        "email error line",
        screen.text(email_error)?,
        "An email address looks like name@example.com.".to_string(),
    );
    screen.save(out, "03-second-try.ppm")?;

    // 6. Fix both and press Enter in the email field: checked in.
    retype(&mut screen, "nights", "3")?;
    retype(&mut screen, "email", "ada@example.com")?;
    screen.press("Enter")?;
    desk.handle(&mut screen)?;
    println!("> Fix both, Enter");
    checks.equal("guests checked in", desk.guests.len(), 1);
    let done_text = screen.node("done-text")?;
    checks.equal(
        "confirmation",
        screen.text(done_text)?,
        "Ada Lovelace: Harbour suite, 3 nights, breakfast included.".to_string(),
    );
    checks.equal("confirmation shown", hidden(&mut screen, "done")?, false);
    checks.equal(
        "arrivals after one",
        screen.text(arrivals)?,
        "1 checked in".to_string(),
    );
    screen.save(out, "04-checked-in.ppm")?;

    // 7. The next guest, whose name is in Greek. Only the name, the email and
    //    the rules are filled: room, nights and breakfast must be back at
    //    their defaults after the reset.
    let name = screen.node("name")?;
    screen.click(name)?;
    screen.type_text("Νίκος Παπαδόπουλος")?;
    let rules = screen.node("rules")?;
    screen.click(rules)?;
    retype(&mut screen, "email", "nikos@example.gr")?;
    screen.press("Enter")?;
    desk.handle(&mut screen)?;
    println!("> Second guest");
    checks.equal(
        "second confirmation",
        screen.text(done_text)?,
        "Νίκος Παπαδόπουλος: Single room, 1 night, no breakfast.".to_string(),
    );
    checks.equal(
        "arrivals after two",
        screen.text(arrivals)?,
        "2 checked in".to_string(),
    );
    let guests = screen.node("guests")?;
    checks.equal(
        "arrivals list",
        screen.text(guests)?,
        "Ada Lovelace: Harbour suite, 3 nights, breakfast included.\
         Νίκος Παπαδόπουλος: Single room, 1 night, no breakfast."
            .to_string(),
    );
    screen.save(out, "05-second-guest.ppm")?;

    for guest in &desk.guests {
        println!("guest: {} <{}>", guest.summary(), guest.email);
    }
    checks.equal(
        "renders with style diagnostics",
        screen.diagnostics.len(),
        0,
    );
    println!(
        "{} renders, 5 frames written; {} checks, {} failed",
        screen.renders, checks.run, checks.failed
    );
    Ok(checks)
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().collect();
    if args.len() != 3 {
        eprintln!("usage: guest-checkin <fonts-dir> <out-dir>");
        return ExitCode::from(2);
    }
    match run(Path::new(&args[1]), Path::new(&args[2])) {
        Ok(checks) if checks.passed() => {
            println!("all checks passed");
            ExitCode::SUCCESS
        }
        Ok(_) => ExitCode::FAILURE,
        Err(e) => {
            eprintln!("guest-checkin: {e}");
            ExitCode::FAILURE
        }
    }
}
