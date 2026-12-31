// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! Time tracker: a desktop application with a window, in Rust.
//!
//! Pick a client, say what you are doing and press Start; the clock runs until
//! you press Stop, and the work becomes an entry you can correct, remove and
//! copy as a timesheet. The entries are kept in a text file.
//!
//! Usage: `time-tracker <fonts-dir> <timesheet-file> [--check]`
//!
//! `--check` plays a short session in the window and checks it; it starts
//! without entries and overwrites the file.

mod check;
mod entries;
mod tracker;

use std::path::PathBuf;
use std::process::ExitCode;
use std::time::Duration;

use tracker::{AppResult, Tracker};

fn run(fonts: PathBuf, file: PathBuf, checking: bool) -> AppResult<bool> {
    let mut tracker = Tracker::open(&fonts, file)?;
    if checking {
        return check::session(&mut tracker);
    }
    tracker.load()?;
    // While a job runs, wake up to move the clock; otherwise sleep until the
    // user does something.
    loop {
        let wait = tracker.is_running().then(|| Duration::from_millis(250));
        if !tracker.turn(wait)? {
            break;
        }
    }
    if tracker.is_running() {
        tracker.stop()?; // closing the window ends the job
    }
    Ok(true)
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let (fonts, file, checking) = match args.as_slice() {
        [fonts, file] => (fonts, file, false),
        [fonts, file, flag] if flag == "--check" => (fonts, file, true),
        _ => {
            eprintln!("usage: time-tracker <fonts-dir> <timesheet-file> [--check]");
            return ExitCode::from(2);
        }
    };
    match run(fonts.into(), file.into(), checking) {
        Ok(true) => ExitCode::SUCCESS,
        Ok(false) => ExitCode::FAILURE,
        Err(e) => {
            eprintln!("time-tracker: {e}");
            ExitCode::FAILURE
        }
    }
}
