// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! The iPhone host: one UIView that shows Jinn's frames and tells the screen
//! what the phone does. Everything about the page is in the library.
//!
//! - The view's size, the safe areas and the keyboard become the viewport.
//! - The first finger goes to `Screen::touch`; UIKit's gestures are not used.
//! - While a text field on the page has the focus, the view is the first
//!   responder, and the keyboard types into it through `UIKeyInput`.
//! - A display link runs only while something moves. Otherwise the app sleeps,
//!   or sets one timer when the page wants to be called later.

use std::cell::{Cell, RefCell};
use std::error::Error;
use std::path::PathBuf;

use objc2::rc::{Allocated, Retained};
use objc2::runtime::{AnyObject, NSObjectProtocol};
use objc2::{
    define_class, msg_send, sel, ClassType, DefinedClass, MainThreadMarker, MainThreadOnly,
};
use objc2_core_foundation::{CFData, CGFloat, CGRect};
use objc2_core_graphics::{
    kCGColorSpaceSRGB, CGBitmapInfo, CGColorRenderingIntent, CGColorSpace, CGDataProvider, CGImage,
    CGImageAlphaInfo, CGImageByteOrderInfo,
};
use objc2_foundation::{
    NSNotification, NSNotificationCenter, NSRunLoop, NSRunLoopCommonModes, NSSet, NSString, NSValue,
};
use objc2_quartz_core::{kCAGravityTopLeft, CACurrentMediaTime, CADisplayLink, CATransaction};
use objc2_ui_kit::*;

use stock_count::screen::{Insets, Screen, TouchPhase};

/// Waits up to this many ms are spent on the display link, longer ones asleep.
const SOON_MS: f64 = 20.0;

fn log(what: &str, error: impl std::fmt::Display) {
    eprintln!("stock-count: {what}: {error}");
}

/// The time UIKit stamps touches with, in ms.
fn now() -> f64 {
    CACurrentMediaTime() * 1000.0
}

/// The page, with the fonts from the app bundle and the count in Documents.
fn open_screen(dark: bool) -> Result<Screen, Box<dyn Error>> {
    let program = std::env::current_exe()?;
    let fonts = program.parent().ok_or("no app bundle")?.join("fonts");
    let font = |name: &str| {
        let path = fonts.join(name);
        std::fs::read(&path).map_err(|e| format!("{}: {e}", path.display()))
    };
    let (regular, bold) = (font("NotoSans-Regular.ttf")?, font("NotoSans-Bold.ttf")?);
    let home = std::env::var_os("HOME").ok_or("the app has no home folder")?;
    let file = PathBuf::from(home).join("Documents/stock-count.txt");
    Screen::new(&[&regular, &bold], "ios", dark, file)
}

#[derive(Default)]
struct ViewState {
    screen: RefCell<Option<Screen>>,
    link: RefCell<Option<Retained<CADisplayLink>>>,
    /// The finger that counts.
    finger: RefCell<Option<Retained<UITouch>>>,
    /// How much of the view the keyboard covers, in points.
    keyboard: Cell<CGFloat>,
}

define_class!(
    // SAFETY: UIView may be subclassed, and StockView does not implement Drop.
    #[unsafe(super(UIView))]
    #[thread_kind = MainThreadOnly]
    #[name = "StockView"]
    #[ivars = ViewState]
    struct StockView;

    // SAFETY: each method has the signature UIKit gives it.
    impl StockView {
        /// Size, scale, safe areas or the keyboard changed.
        #[unsafe(method(layoutSubviews))]
        fn layout_subviews(&self) {
            let _: () = unsafe { msg_send![super(self), layoutSubviews] };
            let (size, safe, scale) = (self.bounds().size, self.safeAreaInsets(), self.scale());
            self.layer().setContentsScale(scale);
            let insets = Insets {
                top: safe.top as f32,
                right: safe.right as f32,
                bottom: safe.bottom.max(self.ivars().keyboard.get()) as f32,
                left: safe.left as f32,
            };
            let px = |points: CGFloat| (points * scale).round() as u32;
            self.tell(|s| s.set_viewport(px(size.width), px(size.height), scale as f32, insets));
        }

        #[unsafe(method(safeAreaInsetsDidChange))]
        fn safe_area_changed(&self) {
            let _: () = unsafe { msg_send![super(self), safeAreaInsetsDidChange] };
            self.setNeedsLayout();
        }

        /// The system went light or dark.
        #[unsafe(method(traitCollectionDidChange:))]
        fn traits_changed(&self, previous: Option<&UITraitCollection>) {
            let _: () = unsafe { msg_send![super(self), traitCollectionDidChange: previous] };
            self.tell(|s| s.set_dark(is_dark(&self.traitCollection())));
        }

        #[unsafe(method(keyboardWillChange:))]
        fn keyboard_will_change(&self, note: &NSNotification) {
            self.keyboard_moved(note);
        }

        #[unsafe(method(tick:))]
        fn tick(&self, _link: Option<&AnyObject>) {
            self.update();
        }

        // ---- touches: the first finger only ----

        #[unsafe(method(touchesBegan:withEvent:))]
        fn touches_began(&self, touches: &NSSet<UITouch>, _event: Option<&UIEvent>) {
            if self.ivars().finger.borrow().is_none() {
                self.ivars().finger.replace(touches.anyObject());
                self.touch(TouchPhase::Began, touches);
            }
        }

        #[unsafe(method(touchesMoved:withEvent:))]
        fn touches_moved(&self, touches: &NSSet<UITouch>, _event: Option<&UIEvent>) {
            self.touch(TouchPhase::Moved, touches);
        }

        #[unsafe(method(touchesEnded:withEvent:))]
        fn touches_ended(&self, touches: &NSSet<UITouch>, _event: Option<&UIEvent>) {
            self.touch(TouchPhase::Ended, touches);
        }

        #[unsafe(method(touchesCancelled:withEvent:))]
        fn touches_cancelled(&self, touches: &NSSet<UITouch>, _event: Option<&UIEvent>) {
            self.touch(TouchPhase::Cancelled, touches);
        }

        #[unsafe(method(canBecomeFirstResponder))]
        fn can_become_first_responder(&self) -> bool {
            true
        }
    }

    // SAFETY: NSObjectProtocol has no requirements.
    unsafe impl NSObjectProtocol for StockView {}

    // SAFETY: the methods have the protocol's signatures.
    unsafe impl UITextInputTraits for StockView {
        #[unsafe(method(autocorrectionType))]
        fn autocorrection_type(&self) -> UITextAutocorrectionType {
            UITextAutocorrectionType::No
        }

        #[unsafe(method(returnKeyType))]
        fn return_key_type(&self) -> UIReturnKeyType {
            UIReturnKeyType::Search
        }
    }

    // SAFETY: the methods have the protocol's signatures.
    unsafe impl UIKeyInput for StockView {
        /// Always, so that Backspace reaches the page, which knows the text.
        #[unsafe(method(hasText))]
        fn has_text(&self) -> bool {
            true
        }

        #[unsafe(method(insertText:))]
        fn insert_text(&self, text: &NSString) {
            match text.to_string().as_str() {
                "\n" => self.tell(|s| s.key("Enter", now())),
                text => self.tell(|s| s.type_text(text)),
            }
        }

        #[unsafe(method(deleteBackward))]
        fn delete_backward(&self) {
            self.tell(|s| s.key("Backspace", now()));
        }
    }
);

impl StockView {
    fn new(frame: CGRect, dark: bool, mtm: MainThreadMarker) -> Retained<Self> {
        let this = Self::alloc(mtm).set_ivars(ViewState::default());
        // SAFETY: UIView's designated initialiser.
        let this: Retained<Self> = unsafe { msg_send![super(this), initWithFrame: frame] };
        match open_screen(dark) {
            Ok(screen) => drop(this.ivars().screen.replace(Some(screen))),
            Err(e) => log("the page could not be opened", e),
        }
        // Seen only while a frame catches up, as when the phone is turned.
        this.setBackgroundColor(Some(&UIColor::systemBackgroundColor()));
        // SAFETY: a constant of the system.
        this.layer()
            .setContentsGravity(unsafe { kCAGravityTopLeft });
        // SAFETY: the view lives as long as the app and has these methods.
        unsafe {
            let link = CADisplayLink::displayLinkWithTarget_selector(&this, sel!(tick:));
            link.addToRunLoop_forMode(&NSRunLoop::mainRunLoop(), NSRunLoopCommonModes);
            this.ivars().link.replace(Some(link));
            for name in [
                UIKeyboardWillChangeFrameNotification,
                UIKeyboardWillHideNotification,
            ] {
                NSNotificationCenter::defaultCenter().addObserver_selector_name_object(
                    &this,
                    sel!(keyboardWillChange:),
                    Some(name),
                    None,
                );
            }
        }
        this
    }

    /// Device px per point. 1 while the view is in no window; it is laid out
    /// again when it gets one.
    fn scale(&self) -> CGFloat {
        self.window().map_or(1.0, |w| w.screen().scale())
    }

    /// Passes something on to the screen and has it drawn at the next refresh.
    fn tell(&self, what: impl FnOnce(&mut Screen) -> Result<(), Box<dyn Error>>) {
        if let Some(screen) = self.ivars().screen.borrow_mut().as_mut() {
            if let Err(e) = what(screen) {
                log("input", e);
            }
        }
        self.run_link(true);
    }

    fn run_link(&self, run: bool) {
        if let Some(link) = self.ivars().link.borrow().as_ref() {
            link.setPaused(!run);
        }
    }

    fn touch(&self, phase: TouchPhase, touches: &NSSet<UITouch>) {
        let Some(finger) = self.ivars().finger.borrow().clone() else {
            return;
        };
        if !touches.containsObject(&finger) {
            return;
        }
        if matches!(phase, TouchPhase::Ended | TouchPhase::Cancelled) {
            self.ivars().finger.replace(None);
        }
        let (at, scale) = (finger.locationInView(Some(self)), self.scale());
        let (x, y) = ((at.x * scale) as f32, (at.y * scale) as f32);
        self.tell(|s| s.touch(phase, x, y, finger.timestamp() * 1000.0));
    }

    /// The part of the view the keyboard covers becomes the bottom inset.
    fn keyboard_moved(&self, note: &NSNotification) {
        // SAFETY: constants of the system.
        let (hide, key) = unsafe {
            (
                UIKeyboardWillHideNotification,
                UIKeyboardFrameEndUserInfoKey,
            )
        };
        let end = note
            .userInfo()
            .and_then(|info| info.objectForKey(key))
            .and_then(|value| value.downcast::<NSValue>().ok())
            .and_then(|value| value.get_rect());
        let covered = match (end, self.window()) {
            (Some(end), Some(window)) if &*note.name() != hide => {
                let space = window.screen().coordinateSpace();
                // SAFETY: the method's own signature.
                let mine: CGRect =
                    unsafe { msg_send![self, convertRect: end, fromCoordinateSpace: &*space] };
                (self.bounds().size.height - mine.origin.y).max(0.0)
            }
            _ => 0.0,
        };
        if covered != self.ivars().keyboard.replace(covered) {
            self.setNeedsLayout();
        }
    }

    /// One turn: bring the page up to date, show it, match the keyboard to
    /// it, and sleep until it is needed again.
    fn update(&self) {
        let (next, typing) = {
            let mut screen = self.ivars().screen.borrow_mut();
            let Some(screen) = screen.as_mut() else {
                return self.run_link(false);
            };
            let next = screen.update(now(), &mut |frame| self.show(frame));
            (next, screen.wants_keyboard())
        };
        let next = next.unwrap_or_else(|e| {
            log("update", e);
            None
        });
        self.run_link(next.is_some_and(|ms| ms <= SOON_MS));
        // SAFETY: `tick:` takes any object or none; one timer at most is set.
        unsafe {
            let _: () = msg_send![
                Self::class(),
                cancelPreviousPerformRequestsWithTarget: self,
                selector: sel!(tick:),
                object: None::<&AnyObject>
            ];
            if let Some(ms) = next.filter(|ms| *ms > SOON_MS) {
                let _: () = msg_send![
                    self,
                    performSelector: sel!(tick:),
                    withObject: None::<&AnyObject>,
                    afterDelay: ms / 1000.0
                ];
            }
        }
        // Last, and outside the borrow: UIKit may lay out the view from here.
        if typing != self.isFirstResponder() {
            if typing {
                self.becomeFirstResponder();
            } else {
                self.resignFirstResponder();
            }
        }
    }

    /// The frame's pixels are 0RGB words: on this little-endian CPU, BGRX bytes.
    fn show(&self, frame: &jinn::Frame) {
        let bytes_per_row = frame.stride() as usize * 4;
        let pixels = frame.pixels();
        // SAFETY: the pixels are plain words, and CFData copies them.
        let data = unsafe {
            CFData::new(
                None,
                pixels.as_ptr().cast(),
                std::mem::size_of_val(pixels) as isize,
            )
        };
        // SAFETY: a constant of the system.
        let space = CGColorSpace::with_name(Some(unsafe { kCGColorSpaceSRGB }));
        let provider = CGDataProvider::with_cf_data(data.as_deref());
        // SAFETY: no decode array; the provider holds every row.
        let image = unsafe {
            CGImage::new(
                frame.width() as usize,
                frame.height() as usize,
                8,
                32,
                bytes_per_row,
                space.as_deref(),
                CGBitmapInfo(
                    CGImageByteOrderInfo::Order32Little.0 | CGImageAlphaInfo::NoneSkipFirst.0,
                ),
                provider.as_deref(),
                std::ptr::null(),
                false,
                CGColorRenderingIntent::RenderingIntentDefault,
            )
        };
        let Some(image) = image else {
            return log("frame", "no image could be made of it");
        };
        CATransaction::begin();
        CATransaction::setDisableActions(true); // no cross-fade between frames
                                                // SAFETY: a layer's contents may be a CGImage.
        unsafe { self.layer().setContents(Some(image.as_ref())) };
        CATransaction::commit();
    }
}

fn is_dark(traits: &UITraitCollection) -> bool {
    // SAFETY: read on the main thread, as every caller here is.
    unsafe { traits.userInterfaceStyle() == UIUserInterfaceStyle::Dark }
}

define_class!(
    // SAFETY: UIResponder may be subclassed; AppDelegate does not implement Drop.
    #[unsafe(super(UIResponder))]
    #[thread_kind = MainThreadOnly]
    #[name = "AppDelegate"]
    struct AppDelegate;

    // SAFETY: NSObjectProtocol has no requirements.
    unsafe impl NSObjectProtocol for AppDelegate {}

    // SAFETY: every method of the protocol is optional.
    unsafe impl UIApplicationDelegate for AppDelegate {}
);

define_class!(
    // SAFETY: UIResponder may be subclassed; SceneDelegate does not implement Drop.
    /// Info.plist names this class; UIKit makes one for the app's one scene.
    #[unsafe(super(UIResponder))]
    #[thread_kind = MainThreadOnly]
    #[name = "SceneDelegate"]
    #[ivars = RefCell<Option<Retained<UIWindow>>>]
    struct SceneDelegate;

    // SAFETY: the signature of NSObject's init.
    impl SceneDelegate {
        #[unsafe(method_id(init))]
        fn init(this: Allocated<Self>) -> Retained<Self> {
            let this = this.set_ivars(RefCell::new(None));
            unsafe { msg_send![super(this), init] }
        }
    }

    // SAFETY: NSObjectProtocol has no requirements.
    unsafe impl NSObjectProtocol for SceneDelegate {}

    // SAFETY: the method has the protocol's signature.
    unsafe impl UISceneDelegate for SceneDelegate {
        #[unsafe(method(scene:willConnectToSession:options:))]
        fn will_connect(
            &self,
            scene: &UIScene,
            _session: &UISceneSession,
            _options: &UISceneConnectionOptions,
        ) {
            let Some(scene) = scene.downcast_ref::<UIWindowScene>() else {
                return;
            };
            let mtm = self.mtm();
            let window = UIWindow::initWithWindowScene(UIWindow::alloc(mtm), scene);
            let controller = UIViewController::new(mtm);
            let dark = is_dark(&window.traitCollection());
            controller.setView(Some(&StockView::new(window.bounds(), dark, mtm)));
            window.setRootViewController(Some(&controller));
            window.makeKeyAndVisible();
            self.ivars().replace(Some(window));
        }
    }

    // SAFETY: every method of the protocol is optional.
    unsafe impl UIWindowSceneDelegate for SceneDelegate {}
);

fn main() {
    let mtm = MainThreadMarker::new().expect("main runs on the main thread");
    // Registers the class before UIKit looks for it by name.
    SceneDelegate::class();
    let delegate = NSString::from_class(AppDelegate::class());
    UIApplication::main(None, Some(&delegate), mtm);
}
