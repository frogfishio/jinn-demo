// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! A counting session on a phone-sized screen, played through the calls the
//! host makes. It runs on the computer that builds the app; no phone needed.

use std::path::Path;

use super::*;

struct Phone {
    screen: Screen,
    now: f64,
    frames: usize,
}

impl Phone {
    fn new(file: &Path) -> Self {
        let fonts = Path::new(&std::env::var("JINN_SDK_DIR").unwrap()).join("sdk/share/jinn/fonts");
        let font = |name| std::fs::read(fonts.join(name)).unwrap();
        let (regular, bold) = (font("NotoSans-Regular.ttf"), font("NotoSans-Bold.ttf"));
        let mut screen =
            Screen::new(&[&regular, &bold], "material", false, file.to_path_buf()).unwrap();
        let insets = Insets {
            top: 24.0,
            bottom: 16.0,
            ..Insets::default()
        };
        screen.set_viewport(1080, 2160, 2.625, insets).unwrap();
        let mut phone = Phone {
            screen,
            now: 1000.0,
            frames: 0,
        };
        phone.pass(16.0);
        phone
    }

    /// Lets time pass; returns when the screen wants to be called again.
    fn pass(&mut self, ms: f64) -> Option<f64> {
        self.now += ms;
        let frames = &mut self.frames;
        self.screen.update(self.now, &mut |_| *frames += 1).unwrap()
    }

    fn touch(&mut self, phase: TouchPhase, (x, y): (f32, f32)) {
        self.screen.touch(phase, x, y, self.now).unwrap();
        self.pass(16.0);
    }

    fn at(&self, name: &str, value: &str) -> (f32, f32) {
        let node = self.screen.doc.find_by_attribute(name, value).unwrap();
        let rect = self.screen.renderer.node_rect(node.unwrap()).unwrap();
        let (x, y) = rect.unwrap().center();
        (x * self.screen.scale, y * self.screen.scale)
    }

    fn tap(&mut self, name: &str, value: &str) {
        let at = self.at(name, value);
        self.touch(TouchPhase::Began, at);
        self.touch(TouchPhase::Ended, at);
    }

    /// Everything on the page that is not hidden, as text.
    fn reads(&mut self, text: &str) -> bool {
        let doc = &self.screen.doc;
        let tree = self.screen.renderer.accessibility_snapshot_json(doc);
        tree.unwrap().contains(text)
    }
}

/// A file of its own for each test, gone before and after.
struct TempFile(PathBuf);

impl TempFile {
    fn new(name: &str) -> Self {
        let file =
            std::env::temp_dir().join(format!("stock-count-{}-{name}.txt", std::process::id()));
        let _ = std::fs::remove_file(&file);
        TempFile(file)
    }
}

impl Drop for TempFile {
    fn drop(&mut self) {
        let _ = std::fs::remove_file(&self.0);
    }
}

#[test]
fn counting_is_shown_and_kept() {
    let file = TempFile::new("counting");
    let mut phone = Phone::new(&file.0);
    assert!(phone.reads("0 of 26 items counted"));
    for _ in 0..3 {
        phone.tap("aria-label", "One more: Espresso beans");
    }
    phone.tap("aria-label", "One less: Decaf beans");
    assert!(phone.reads("2 of 26 items counted"));
    assert!(phone.reads("Order 5 · 1 kg bags"));
    assert!(phone.reads("To order 2"));
    let kept = std::fs::read_to_string(&file.0).unwrap();
    assert_eq!(kept, "3\tEspresso beans\n0\tDecaf beans\n");

    // The app starts again.
    let mut phone = Phone::new(&file.0);
    assert!(phone.reads("2 of 26 items counted"));

    // Clearing takes two taps, and any other tap in between forgets the first.
    phone.tap("id", "clear");
    assert!(phone.reads("Clear the count?"));
    phone.tap("id", "all");
    phone.tap("id", "clear");
    assert!(phone.reads("2 of 26 items counted"));
    phone.tap("id", "clear");
    assert!(phone.reads("0 of 26 items counted"));
    assert_eq!(std::fs::read_to_string(&file.0).unwrap(), "");
}

#[test]
fn a_counted_row_stays_until_the_filter_is_chosen_again() {
    let file = TempFile::new("filter");
    let mut phone = Phone::new(&file.0);
    phone.tap("id", "uncounted");
    phone.tap("aria-label", "One more: Espresso beans");
    assert!(phone.reads("To count 25"));
    assert!(phone.reads("Espresso beans"));
    phone.tap("id", "uncounted");
    assert!(!phone.reads("Espresso beans"));
}

#[test]
fn searching_brings_the_keyboard_and_enter_puts_it_away() {
    let file = TempFile::new("search");
    let mut phone = Phone::new(&file.0);
    assert!(!phone.screen.wants_keyboard());
    phone.tap("id", "search");
    assert!(phone.screen.wants_keyboard());
    phone.screen.type_text("milkk").unwrap();
    phone.pass(16.0);
    assert!(phone.reads("No item here has that name."));
    phone.screen.key("Backspace", phone.now).unwrap();
    phone.pass(16.0);
    assert!(phone.reads("Oat milk") && !phone.reads("Butter"));
    phone.screen.key("Enter", phone.now).unwrap();
    phone.pass(16.0);
    assert!(!phone.screen.wants_keyboard());
    assert!(phone.reads("Oat milk") && !phone.reads("Butter"));
}

#[test]
fn a_drag_scrolls_and_a_throw_glides_to_rest() {
    let file = TempFile::new("drag");
    let mut phone = Phone::new(&file.0);
    let list = phone.screen.doc.element_by_id("items").unwrap().unwrap();
    let offset = |p: &Phone| p.screen.renderer.scroll_offset(list).unwrap().unwrap().1;
    // It starts on a button, which must not count anything.
    let (x, mut y) = phone.at("aria-label", "One more: Sugar sticks");
    phone.touch(TouchPhase::Began, (x, y));
    for _ in 0..6 {
        y -= 60.0;
        phone.touch(TouchPhase::Moved, (x, y));
    }
    let dragged = offset(&phone);
    assert!((dragged - 360.0 / 2.625).abs() < 1.0, "dragged {dragged}");
    phone.touch(TouchPhase::Ended, (x, y));
    phone.pass(16.0);
    assert!(offset(&phone) > dragged);

    // A finger stops it, and that is all this finger does.
    phone.touch(TouchPhase::Began, (x, y));
    let caught = offset(&phone);
    phone.pass(200.0);
    phone.touch(TouchPhase::Ended, (x, y));
    assert_eq!(offset(&phone), caught);
    assert!(phone.reads("0 of 26 items counted"));

    // Left alone, the screen comes to rest and asks for nothing more.
    let mut turns = 0;
    while phone.pass(16.0).is_some() {
        turns += 1;
        assert!(turns < 200, "still busy");
    }
    let frames = phone.frames;
    phone.pass(1000.0);
    assert_eq!(phone.frames, frames);
}
