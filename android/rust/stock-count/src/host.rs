// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! The Android host: a NativeActivity, in Rust alone.
//!
//! Android calls [`android_main`] on a thread of its own. Everything happens
//! there: the loop waits for the activity's events, gives them to the screen,
//! and copies each new frame into the window. A screen with nothing to do
//! draws nothing.

use std::time::{Duration, Instant};

use android_activity::input::{InputEvent, KeyAction, KeyEvent, KeyMapChar, Keycode};
use android_activity::input::{MotionAction, MotionEvent};
use android_activity::{AndroidApp, InputStatus, MainEvent, PollEvent};
use jinn::Frame;
use ndk::hardware_buffer_format::HardwareBufferFormat;
use ndk::native_window::NativeWindow;

use crate::screen::{Insets, Screen, TouchPhase};
use crate::AppResult;

const FRAME_MS: f64 = 16.0;
/// Android does not tell native code that the bars or the keyboard moved, so
/// the host looks: often while the keyboard is up or moving, else seldom.
const LOOK_OFTEN_MS: f64 = 100.0;
const LOOK_SELDOM_MS: f64 = 500.0;

#[no_mangle]
fn android_main(app: AndroidApp) {
    // What is printed goes to the log, under the tag RustStdoutStderr.
    if let Err(e) = Host::new(app.clone()).and_then(|mut host| host.run()) {
        eprintln!("stock-count: {e}");
        java::finish(&app);
    }
}

struct Host {
    app: AndroidApp,
    screen: Screen,
    window: Option<NativeWindow>,
    resumed: bool,
    quit: bool,
    /// The finger that began the touch; others do not count.
    finger: Option<i32>,
    keyboard: bool,
    tapped: bool,
    insets: [i32; 4],
    looked_at: f64,
    look_often_until: f64,
    drawn_at: f64,
    started: Instant,
}

impl Host {
    fn new(app: AndroidApp) -> AppResult<Self> {
        let mut fonts = Vec::new();
        for name in [c"NotoSans-Regular.ttf", c"NotoSans-Bold.ttf"] {
            let mut asset = app
                .asset_manager()
                .open(name)
                .ok_or_else(|| format!("{name:?} is missing from the APK"))?;
            fonts.push(asset.buffer()?.to_vec());
        }
        let fonts: Vec<&[u8]> = fonts.iter().map(Vec::as_slice).collect();
        let folder = app
            .internal_data_path()
            .ok_or("the app has no folder of its own")?;
        std::fs::create_dir_all(&folder)?;
        let dark = java::is_night(&app)?;
        Ok(Host {
            screen: Screen::new(&fonts, "material", dark, folder.join("count.txt"))?,
            app,
            window: None,
            resumed: false,
            quit: false,
            finger: None,
            keyboard: false,
            tapped: false,
            insets: [0; 4],
            looked_at: f64::MIN,
            look_often_until: 0.0,
            drawn_at: 0.0,
            started: Instant::now(),
        })
    }

    fn now(&self) -> f64 {
        self.started.elapsed().as_secs_f64() * 1000.0
    }

    fn run(&mut self) -> AppResult<()> {
        let mut wake: Option<f64> = None;
        while !self.quit {
            let app = self.app.clone();
            let mut result = Ok(());
            let timeout = wake.map(|ms| Duration::from_secs_f64(ms / 1000.0));
            app.poll_events(timeout, |event| {
                if let PollEvent::Main(event) = event {
                    result = self.on_event(event);
                }
            });
            result?;
            self.on_input()?;
            wake = self.turn()?;
        }
        Ok(())
    }

    /// Draws what changed. Returns how long to sleep: None is until something
    /// happens.
    fn turn(&mut self) -> AppResult<Option<f64>> {
        let Some(window) = self.window.clone().filter(|_| self.resumed) else {
            return Ok(None);
        };
        let now = self.now();
        let often = self.keyboard || now < self.look_often_until;
        let look = if often { LOOK_OFTEN_MS } else { LOOK_SELDOM_MS };
        if now - self.looked_at >= look {
            self.look(&window)?;
        }
        let (mut drawn, mut shown) = (false, Ok(()));
        let next = self.screen.update(now, &mut |frame| {
            drawn = true;
            shown = present(&window, frame);
        })?;
        shown?;
        if drawn {
            self.drawn_at = now;
        }
        self.follow_keyboard()?;
        // No sooner than the next refresh, no later than the next look.
        let frame_due = self.drawn_at + FRAME_MS - self.now();
        let next = next.map_or(look, |ms| ms.max(frame_due).max(0.0));
        Ok(Some(next.min(look)))
    }

    /// The window's size and what covers its edges.
    fn look(&mut self, window: &NativeWindow) -> AppResult<()> {
        self.looked_at = self.now();
        if let Some(insets) = java::insets(&self.app)? {
            self.insets = insets;
        }
        let dpi = self.app.config().density().unwrap_or(160);
        let scale = dpi as f32 / 160.0;
        let [left, top, right, bottom] = self.insets.map(|px| px as f32 / scale);
        let insets = Insets {
            top,
            right,
            bottom,
            left,
        };
        let (width, height) = (window.width() as u32, window.height() as u32);
        self.screen.set_viewport(width, height, scale, insets)
    }

    fn on_event(&mut self, event: MainEvent) -> AppResult<()> {
        match event {
            MainEvent::InitWindow { .. } => {
                let window = self.app.native_window().ok_or("there is no window")?;
                window.set_buffers_geometry(0, 0, Some(HardwareBufferFormat::R8G8B8X8_UNORM))?;
                self.look(&window)?;
                self.screen.redraw();
                self.window = Some(window);
            }
            // The window must not be used once this returns.
            MainEvent::TerminateWindow { .. } => self.window = None,
            MainEvent::WindowResized { .. }
            | MainEvent::ContentRectChanged { .. }
            | MainEvent::RedrawNeeded { .. } => {
                self.looked_at = f64::MIN;
                self.screen.redraw();
            }
            MainEvent::ConfigChanged { .. } => {
                let dark = java::is_night(&self.app)?;
                self.screen.set_dark(dark)?;
                java::set_bar_icons(&self.app, dark)?;
                self.looked_at = f64::MIN;
            }
            MainEvent::Resume { .. } => self.resumed = true,
            MainEvent::Pause => self.resumed = false,
            MainEvent::Destroy => self.quit = true,
            _ => {}
        }
        Ok(())
    }

    fn on_input(&mut self) -> AppResult<()> {
        let app = self.app.clone();
        let mut events = app.input_events_iter()?;
        let mut result = Ok(());
        while events.next(|event| {
            let handled = match event {
                InputEvent::MotionEvent(motion) => self.on_motion(motion).map(|()| true),
                InputEvent::KeyEvent(key) => self.on_key(key),
                _ => Ok(false),
            };
            match handled {
                Ok(true) => InputStatus::Handled,
                // Back and the volume keys, among others, are Android's.
                Ok(false) => InputStatus::Unhandled,
                Err(e) => {
                    result = Err(e);
                    InputStatus::Handled
                }
            }
        }) {}
        result
    }

    fn on_motion(&mut self, event: &MotionEvent) -> AppResult<()> {
        let index = event.pointer_index();
        let phase = match event.action() {
            MotionAction::Down => {
                self.finger = Some(event.pointer_at_index(0).pointer_id());
                TouchPhase::Began
            }
            MotionAction::Move => TouchPhase::Moved,
            MotionAction::Up => TouchPhase::Ended,
            MotionAction::PointerUp
                if Some(event.pointer_at_index(index).pointer_id()) == self.finger =>
            {
                TouchPhase::Ended
            }
            MotionAction::Cancel => TouchPhase::Cancelled,
            _ => return Ok(()),
        };
        let Some(finger) = event
            .pointers()
            .find(|p| Some(p.pointer_id()) == self.finger)
        else {
            return Ok(());
        };
        // Android's events and `now` do not share a clock: what counts is how
        // long ago the event was, compared with the newest one.
        let (now, newest) = (self.now(), event.event_time());
        let at = |ns: i64| now - (newest - ns) as f64 / 1e6;
        // Moves arrive in batches, the older ones as the finger's history.
        if phase == TouchPhase::Moved {
            for old in finger.history() {
                let ms = at(old.event_time());
                self.screen.touch(phase, old.x(), old.y(), ms)?;
            }
        }
        self.screen.touch(phase, finger.x(), finger.y(), now)?;
        if matches!(phase, TouchPhase::Ended | TouchPhase::Cancelled) {
            self.finger = None;
            self.tapped = true;
        }
        Ok(())
    }

    /// A NativeActivity gets the keyboard's keys, not its text: no
    /// suggestions, no composition.
    fn on_key(&mut self, event: &KeyEvent) -> AppResult<bool> {
        let name = match event.key_code() {
            Keycode::Del => "Backspace",
            Keycode::ForwardDel => "Delete",
            Keycode::Enter | Keycode::NumpadEnter | Keycode::Search => "Enter",
            Keycode::DpadLeft => "ArrowLeft",
            Keycode::DpadRight => "ArrowRight",
            Keycode::Back | Keycode::VolumeUp | Keycode::VolumeDown => return Ok(false),
            code => {
                let keys = self.app.device_key_character_map(event.device_id())?;
                let KeyMapChar::Unicode(c) = keys.get(code, event.meta_state())? else {
                    return Ok(false);
                };
                if event.action() == KeyAction::Down && !c.is_control() {
                    self.screen.type_text(c.encode_utf8(&mut [0; 4]))?;
                }
                return Ok(true);
            }
        };
        if event.action() == KeyAction::Down {
            self.screen.key(name, self.now())?;
        }
        Ok(true)
    }

    /// The keyboard is up while the search has the focus. A tap asks for it
    /// again, in case Back put it away.
    fn follow_keyboard(&mut self) -> AppResult<()> {
        let wanted = self.screen.wants_keyboard();
        let tapped = std::mem::take(&mut self.tapped);
        if wanted != self.keyboard || (wanted && tapped) {
            self.keyboard = wanted;
            java::show_keyboard(&self.app, wanted)?;
            self.look_often_until = self.now() + 1500.0;
        }
        Ok(())
    }
}

/// Copies a frame into the window: 0x00RRGGBB words to R, G, B, X bytes.
fn present(window: &NativeWindow, frame: &Frame) -> AppResult<()> {
    let mut buffer = window.lock(None)?;
    let lines = buffer.lines().ok_or("the window has no plain pixels")?;
    for (y, line) in lines.enumerate().take(frame.height() as usize) {
        for (to, from) in line.chunks_exact_mut(4).zip(frame.row(y as u32)) {
            let [b, g, r, _] = from.to_le_bytes();
            for (to, byte) in to.iter_mut().zip([r, g, b, 0xff]) {
                to.write(byte);
            }
        }
    }
    Ok(())
}

/// What Android offers to Java only.
mod java {
    use android_activity::AndroidApp;
    use jni::errors::Error;
    use jni::objects::JObject;
    use jni::refs::Global;
    use jni::{jni_sig, jni_str, Env, JValue, JavaVM};

    type Result<T> = std::result::Result<T, Error>;

    fn with_activity<T>(
        app: &AndroidApp,
        call: impl FnOnce(&mut Env, &JObject) -> Result<T>,
    ) -> Result<T> {
        // SAFETY: the pointers are the running app's and outlive the call.
        let vm = unsafe { JavaVM::from_raw(app.vm_as_ptr().cast()) };
        vm.attach_current_thread(|env| {
            let raw = app.activity_as_ptr() as jni::sys::jobject;
            let activity = unsafe { env.as_cast_raw::<Global<JObject>>(&raw)? };
            call(env, &activity)
        })
    }

    pub fn finish(app: &AndroidApp) {
        let _ = with_activity(app, |env, activity| {
            env.call_method(activity, jni_str!("finish"), jni_sig!("()V"), &[])?;
            Ok(())
        });
    }

    fn window<'a>(env: &mut Env<'a>, activity: &JObject) -> Result<JObject<'a>> {
        let sig = jni_sig!("()Landroid/view/Window;");
        env.call_method(activity, jni_str!("getWindow"), sig, &[])?
            .l()
    }

    fn decor<'a>(env: &mut Env<'a>, activity: &JObject) -> Result<JObject<'a>> {
        let window = window(env, activity)?;
        let sig = jni_sig!("()Landroid/view/View;");
        env.call_method(&window, jni_str!("getDecorView"), sig, &[])?
            .l()
    }

    /// Whether the system is in its dark mode. The configuration that native
    /// code can read is still the old one when the mode changes.
    pub fn is_night(app: &AndroidApp) -> Result<bool> {
        with_activity(app, |env, activity| {
            let sig = jni_sig!("()Landroid/content/res/Resources;");
            let resources = env
                .call_method(activity, jni_str!("getResources"), sig, &[])?
                .l()?;
            let sig = jni_sig!("()Landroid/content/res/Configuration;");
            let config = env
                .call_method(&resources, jni_str!("getConfiguration"), sig, &[])?
                .l()?;
            let mode = env
                .get_field(&config, jni_str!("uiMode"), jni_sig!("I"))?
                .i()?;
            Ok(mode & 0x30 == 0x20) // UI_MODE_NIGHT_MASK, UI_MODE_NIGHT_YES
        })
    }

    /// What the bars, the cut-out and the keyboard cover: left, top, right and
    /// bottom, in device px. None before the window is on the screen.
    pub fn insets(app: &AndroidApp) -> Result<Option<[i32; 4]>> {
        with_activity(app, |env, activity| {
            let decor = decor(env, activity)?;
            let sig = jni_sig!("()Landroid/view/WindowInsets;");
            let all = env
                .call_method(&decor, jni_str!("getRootWindowInsets"), sig, &[])?
                .l()?;
            if all.is_null() {
                return Ok(None);
            }
            if AndroidApp::sdk_version() < 30 {
                let mut side = |name| env.call_method(&all, name, jni_sig!("()I"), &[])?.i();
                return Ok(Some([
                    side(jni_str!("getSystemWindowInsetLeft"))?,
                    side(jni_str!("getSystemWindowInsetTop"))?,
                    side(jni_str!("getSystemWindowInsetRight"))?,
                    side(jni_str!("getSystemWindowInsetBottom"))?,
                ]));
            }
            let mut kinds = 0;
            for name in [
                jni_str!("systemBars"),
                jni_str!("displayCutout"),
                jni_str!("ime"),
            ] {
                let class = jni_str!("android/view/WindowInsets$Type");
                kinds |= env
                    .call_static_method(class, name, jni_sig!("()I"), &[])?
                    .i()?;
            }
            let sig = jni_sig!("(I)Landroid/graphics/Insets;");
            let insets = env
                .call_method(&all, jni_str!("getInsets"), sig, &[JValue::Int(kinds)])?
                .l()?;
            let mut side = |name| env.get_field(&insets, name, jni_sig!("I"))?.i();
            Ok(Some([
                side(jni_str!("left"))?,
                side(jni_str!("top"))?,
                side(jni_str!("right"))?,
                side(jni_str!("bottom"))?,
            ]))
        })
    }

    /// Asks for the keyboard on the decor view: the content view, where
    /// ANativeActivity_showSoftInput asks, is not one it serves.
    pub fn show_keyboard(app: &AndroidApp, show: bool) -> Result<()> {
        with_activity(app, |env, activity| {
            let name = env.new_string("input_method")?;
            let sig = jni_sig!("(Ljava/lang/String;)Ljava/lang/Object;");
            let keyboard = env
                .call_method(
                    activity,
                    jni_str!("getSystemService"),
                    sig,
                    &[JValue::Object(&name)],
                )?
                .l()?;
            let decor = decor(env, activity)?;
            if show {
                let sig = jni_sig!("(Landroid/view/View;I)Z");
                let args = [JValue::Object(&decor), JValue::Int(0)];
                env.call_method(&keyboard, jni_str!("showSoftInput"), sig, &args)?;
            } else {
                let sig = jni_sig!("()Landroid/os/IBinder;");
                let token = env
                    .call_method(&decor, jni_str!("getWindowToken"), sig, &[])?
                    .l()?;
                let sig = jni_sig!("(Landroid/os/IBinder;I)Z");
                let args = [JValue::Object(&token), JValue::Int(0)];
                env.call_method(&keyboard, jni_str!("hideSoftInputFromWindow"), sig, &args)?;
            }
            Ok(())
        })
    }

    /// Dark icons on the system bars over a light page, and the reverse. The
    /// theme in `res/` does this at the start; this is for a change later.
    pub fn set_bar_icons(app: &AndroidApp, dark_page: bool) -> Result<()> {
        if AndroidApp::sdk_version() < 30 {
            return Ok(());
        }
        with_activity(app, |env, activity| {
            let window = window(env, activity)?;
            let sig = jni_sig!("()Landroid/view/WindowInsetsController;");
            let bars = env
                .call_method(&window, jni_str!("getInsetsController"), sig, &[])?
                .l()?;
            const LIGHT_BARS: i32 = 8 | 16; // APPEARANCE_LIGHT_{STATUS,NAVIGATION}_BARS
            let wanted = if dark_page { 0 } else { LIGHT_BARS };
            let args = [JValue::Int(wanted), JValue::Int(LIGHT_BARS)];
            env.call_method(
                &bars,
                jni_str!("setSystemBarsAppearance"),
                jni_sig!("(II)V"),
                &args,
            )?;
            Ok(())
        })
    }
}
