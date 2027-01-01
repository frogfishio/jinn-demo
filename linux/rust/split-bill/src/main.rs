// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT
use jinn::window::{Window, WindowOptions};
use jinn::{kit, Document, EventKind, Ids, NodeId, Patch, Renderer};
use std::error::Error;

const FONTS: &str = "packages/jinn-sdk/x86_64-unknown-linux-gnu/sdk/share/jinn/fonts";

/// The application: work out what each person pays.
fn split(total: &str, tip: &str, people: &str) -> Result<String, Box<dyn Error>> {
    let (total, tip, people): (f64, f64, f64) = (total.parse()?, tip.parse()?, people.parse()?);
    if !(0.0..1e9).contains(&total) {
        return Ok("?".into());
    }
    Ok(format!("{:.2}", total * (100.0 + tip) / 100.0 / people))
}

fn main() -> Result<(), Box<dyn Error>> {
    // The renderer, with the fonts, icons and style that come with Jinn.
    let mut renderer = Renderer::new()?;
    for font in ["NotoSans-Regular.ttf", "NotoSans-Bold.ttf"] {
        renderer.add_font(&std::fs::read(format!("{FONTS}/{font}"))?)?;
    }
    kit::install_icons(&mut renderer)?;

    renderer.bind_stylesheet(kit::stylesheet()?)?;
    renderer.bind_stylesheet(include_str!("../app.css"))?;

    // The page: the elements the program listens to, and the texts it changes.
    let mut page = Document::parse(include_str!("../page.xml"))?;
    let root = page.root().ok_or("the page is empty")?;
    let mut ids = Ids::starting_at(page.next_id());
    let total_field = element(&page, "total")?;
    let tip_slider = element(&page, "tip")?;
    let people_slider = element(&page, "people")?;
    let tip_text = add_text(&mut page, &mut ids, "tip-label")?;
    let people_text = add_text(&mut page, &mut ids, "people-label")?;
    let each_text = add_text(&mut page, &mut ids, "each")?;

    // What the program remembers.
    let mut total = String::from("84.50");
    let mut tip = String::from("10");
    let mut people = String::from("3");

    let mut window = Window::open("Split the bill", 380, 430, WindowOptions::default())?;
    follow_system(&window, &mut page, root)?;

    // The loop is yours: work out, draw, wait, and handle what happened.
    loop {
        let each = split(&total, &tip, &people).unwrap_or("?".into());
        let mut patch = Patch::new();
        patch
            .set_text(tip_text, &format!("Tip: {tip}%"))
            .set_text(people_text, &format!("People: {people}"))
            .set_text(each_text, &each);
        page.apply(&patch)?;

        window.present(&mut renderer, &mut page)?;
        let happened = window.poll(&mut renderer, &mut page, None)?;
        while let Some(event) = renderer.poll_event()? {
            match event.kind {
                EventKind::Input { value } if event.target == total_field => total = value,
                EventKind::Input { value } if event.target == tip_slider => tip = value,
                EventKind::Input { value } if event.target == people_slider => people = value,
                _ => {}
            }
        }
        if happened.appearance {
            follow_system(&window, &mut page, root)?;
        }
        if happened.close {
            return Ok(());
        }
    }
}

fn element(page: &Document, id: &str) -> Result<NodeId, Box<dyn Error>> {
    Ok(page
        .element_by_id(id)?
        .ok_or(format!("no {id} in page.xml"))?)
}

/// An empty text inside an element of the page, for the program to fill.
fn add_text(page: &mut Document, ids: &mut Ids, inside: &str) -> Result<NodeId, Box<dyn Error>> {
    let (parent, text) = (element(page, inside)?, ids.next_id());
    page.apply(Patch::new().create_text(text, "").append(parent, text))?;
    Ok(text)
}

/// The system's own look, light or dark as the window is.
fn follow_system(window: &Window, page: &mut Document, root: NodeId) -> jinn::Result<()> {
    let scheme = if window.is_dark() { "dark" } else { "light" };
    kit::apply_theme(page, root, "auto", scheme)?;
    Ok(())
}
