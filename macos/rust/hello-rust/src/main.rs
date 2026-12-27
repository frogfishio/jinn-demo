// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! Hello: the smallest complete jinn program in Rust.
//!
//! `page.xml` (a name field, a Save button and a line of text) is loaded as a
//! document; this program registers the SDK's fonts, installs the kit's
//! stylesheet and theme, then plays a short headless session: type a name,
//! press Save twice, render each state offscreen and write the final frame.
//! Every change to the page is a patch the program builds itself. Exit status
//! 0 means the page behaved as expected.
//!
//! Usage: hello-rust <fonts-dir> <out-dir>

mod screen;

use std::path::Path;
use std::process::ExitCode;

use jinn::{EventKind, NodeId, Patch};
use screen::{AppResult, Checks, Screen};

const PAGE: &str = include_str!("../page.xml");
const CSS: &str = include_str!("../app.css");

/// What the program knows about the page: its own state and the nodes it
/// changes.
struct Hello {
    name: String,
    saved: u32,
    field: NodeId,
    save: NodeId,
    /// The summary's text node, created by this program so it knows the id.
    summary_text: NodeId,
}

impl Hello {
    fn attach(screen: &mut Screen) -> AppResult<Self> {
        let summary = screen.node("summary")?;
        let summary_text = screen.ids.next_id();
        let mut patch = Patch::new();
        patch
            .create_text(summary_text, "")
            .append(summary, summary_text);
        screen.apply(&patch)?;
        let hello = Hello {
            name: String::new(),
            saved: 0,
            field: screen.node("name")?,
            save: screen.node("save")?,
            summary_text,
        };
        hello.show(screen)?;
        screen.render()?;
        Ok(hello)
    }

    /// Reacts to what the input produced: the field reports its whole value
    /// on every edit, the button reports `activate`.
    fn handle(&mut self, screen: &mut Screen) -> AppResult<()> {
        for event in screen.events()? {
            match event.kind {
                EventKind::Input { value } if event.target == self.field => self.name = value,
                EventKind::Activate if event.target == self.save => self.saved += 1,
                _ => {}
            }
        }
        self.show(screen)?;
        screen.render()
    }

    /// Writes the summary line from the state: one patch, one text node.
    fn show(&self, screen: &mut Screen) -> AppResult<()> {
        let mut patch = Patch::new();
        patch.set_text(self.summary_text, &self.summary());
        screen.apply(&patch)
    }

    fn summary(&self) -> String {
        let times = if self.saved == 1 { "time" } else { "times" };
        if self.name.is_empty() {
            format!("Saved {} {times}", self.saved)
        } else {
            format!("Saved {} {times}, {}", self.saved, self.name)
        }
    }
}

fn run(fonts: &Path, out: &Path) -> AppResult<Checks> {
    let identity = jinn::sdk_identity()?;
    println!(
        "jinn SDK {} for {} (build {:.12}), library {}",
        identity.public_version,
        identity.target,
        identity.build_id,
        jinn::library_version()?
    );
    let mut checks = Checks::default();
    // sdk_identity() has already refused a library from another build; these
    // two lines show which build the crate was written for.
    checks.equal(
        "SDK version",
        identity.public_version.as_str(),
        jinn::sys::JINN_SDK_VERSION,
    );
    checks.equal(
        "SDK build",
        identity.build_id.as_str(),
        jinn::sys::JINN_SDK_BUILD_ID,
    );

    let mut screen = Screen::open(PAGE, CSS, fonts, 400, 300)?;
    let mut hello = Hello::attach(&mut screen)?;
    println!(
        "theme: {} / {}",
        jinn::kit::resolve_theme("auto")?,
        jinn::kit::resolve_scheme("auto")?
    );
    let summary = screen.node("summary")?;
    checks.equal(
        "summary at start",
        screen.text(summary)?,
        "Saved 0 times".to_string(),
    );

    // Type a name: click into the field, then commit text as a keyboard or
    // input method would.
    screen.click(hello.field)?;
    screen.renderer.feed_text("Ada")?;
    hello.handle(&mut screen)?;
    println!("name: {:?}", hello.name);
    checks.equal(
        "name from the field's input events",
        hello.name.as_str(),
        "Ada",
    );
    checks.equal(
        "focused element",
        screen.renderer.focused()?,
        Some(hello.field),
    );

    // Press Save twice.
    screen.click(hello.save)?;
    hello.handle(&mut screen)?;
    checks.equal(
        "summary after one save",
        screen.text(summary)?,
        "Saved 1 time, Ada".to_string(),
    );
    screen.click(hello.save)?;
    hello.handle(&mut screen)?;
    checks.equal(
        "summary after two saves",
        screen.text(summary)?,
        "Saved 2 times, Ada".to_string(),
    );

    screen.save(out, "hello.ppm")?;
    checks.equal(
        "renders with style diagnostics",
        screen.diagnostics.len(),
        0,
    );
    println!(
        "saved {} times; {} renders; {} checks, {} failed",
        hello.saved, screen.renders, checks.run, checks.failed
    );
    Ok(checks)
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().collect();
    if args.len() != 3 {
        eprintln!("usage: hello-rust <fonts-dir> <out-dir>");
        return ExitCode::from(2);
    }
    match run(Path::new(&args[1]), Path::new(&args[2])) {
        Ok(checks) if checks.passed() => {
            println!("all checks passed");
            ExitCode::SUCCESS
        }
        Ok(_) => ExitCode::FAILURE,
        Err(e) => {
            eprintln!("hello-rust: {e}");
            ExitCode::FAILURE
        }
    }
}
