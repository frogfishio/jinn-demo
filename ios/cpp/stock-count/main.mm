// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT
//
// The iPhone host, in Objective-C++ because UIKit is an Objective-C interface:
// one UIView that gives the screen (screen.hpp) what the phone does and shows
// its frames. It passes on
//   - the fonts from the app bundle, as bytes;
//   - the size, the scale and the safe areas; the keyboard, while it is up, is
//     part of the bottom one;
//   - one finger;
//   - text, Backspace and Return from the keyboard (UIKeyInput);
//   - light or dark, when the system switches.
// A CADisplayLink runs only while something moves.

#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>

#include <algorithm>
#include <cmath>

#include "screen.hpp"

@interface StockView : UIView <UIKeyInput>
@property(nonatomic) UIKeyboardType keyboardType;
@property(nonatomic) UIReturnKeyType returnKeyType;
@property(nonatomic) UITextAutocorrectionType autocorrectionType;
@property(nonatomic) UITextAutocapitalizationType autocapitalizationType;
@end

@implementation StockView {
  std::unique_ptr<Screen> _screen;
  CADisplayLink *_link;
  NSTimer *_later;
  UITouch *_finger;
  CGFloat _keyboard; // how much of the view the keyboard covers, in points
}

// UIKit calls this view, and an exception must not reach it.
template <class F> static void guarded(F &&f) {
  try {
    f();
  } catch (const std::exception &e) {
    NSLog(@"stock-count: %s", e.what());
  }
}

static BOOL isDark(UITraitCollection *traits) { return traits.userInterfaceStyle == UIUserInterfaceStyleDark; }

static double nowMs() { return CACurrentMediaTime() * 1000; } // the clock of UITouch

- (instancetype)initWithFrame:(CGRect)frame {
  self = [super initWithFrame:frame];
  if (!self) return nil;
  guarded([&] {
    NSMutableArray<NSData *> *data = [NSMutableArray array];
    std::vector<Font> fonts;
    for (NSString *name in @[ @"NotoSans-Regular", @"NotoSans-Bold" ]) {
      NSString *path = [NSBundle.mainBundle pathForResource:name ofType:@"ttf" inDirectory:@"fonts"];
      NSData *font = path ? [NSData dataWithContentsOfFile:path] : nil;
      if (!font) throw std::runtime_error("a font is missing from the app bundle");
      [data addObject:font];
      fonts.push_back({font.bytes, font.length});
    }
    NSURL *documents = [NSFileManager.defaultManager URLsForDirectory:NSDocumentDirectory
                                                            inDomains:NSUserDomainMask].firstObject;
    const std::filesystem::path file = documents.fileSystemRepresentation;
    _screen = std::make_unique<Screen>(fonts, "ios", isDark(UIScreen.mainScreen.traitCollection), file / "count.txt");
  });
  self.backgroundColor = UIColor.systemBackgroundColor; // behind the frame while it catches up
  self.layer.contentsGravity = kCAGravityTopLeft;
  self.returnKeyType = UIReturnKeyDone;
  self.autocorrectionType = UITextAutocorrectionTypeNo;
  self.autocapitalizationType = UITextAutocapitalizationTypeNone;
  _link = [CADisplayLink displayLinkWithTarget:self selector:@selector(tick)];
  _link.paused = YES;
  [_link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
  for (NSNotificationName name in @[ UIKeyboardWillChangeFrameNotification, UIKeyboardWillHideNotification ])
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(keyboardMoves:) name:name object:nil];
  return self;
}

- (void)wake {
  _link.paused = NO;
}

// ---- size, safe areas, keyboard, appearance ----

- (void)layoutSubviews {
  [super layoutSubviews];
  if (!_screen) return;
  const CGFloat scale = self.contentScale;
  const CGSize size = self.bounds.size;
  const UIEdgeInsets safe = self.safeAreaInsets;
  self.layer.contentsScale = scale;
  guarded([&] {
    _screen->set_viewport(static_cast<std::uint32_t>(std::lround(size.width * scale)),
                          static_cast<std::uint32_t>(std::lround(size.height * scale)), static_cast<float>(scale),
                          {safe.top, safe.right, std::max(safe.bottom, _keyboard), safe.left});
  });
  [self wake];
}

- (CGFloat)contentScale {
  return self.window ? self.window.screen.scale : UIScreen.mainScreen.scale;
}

- (void)safeAreaInsetsDidChange {
  [super safeAreaInsetsDidChange];
  [self setNeedsLayout];
}

- (void)keyboardMoves:(NSNotification *)note {
  const CGRect end = [note.userInfo[UIKeyboardFrameEndUserInfoKey] CGRectValue];
  const CGRect mine = [self convertRect:end fromCoordinateSpace:self.window.screen.coordinateSpace];
  const BOOL hides = [note.name isEqualToString:UIKeyboardWillHideNotification];
  _keyboard = hides ? 0 : std::max<CGFloat>(0, CGRectGetMaxY(self.bounds) - CGRectGetMinY(mine));
  [self setNeedsLayout];
}

- (void)traitCollectionDidChange:(UITraitCollection *)previous {
  [super traitCollectionDidChange:previous];
  if (!_screen) return;
  guarded([&] { _screen->set_dark(isDark(self.traitCollection)); });
  [self wake];
}

// ---- drawing ----

// One display refresh: update the screen, bring the keyboard up or put it away,
// and sleep until the screen wants to be called again.
- (void)tick {
  if (!_screen) return;
  std::optional<double> next;
  guarded([&] {
    next = _screen->update(nowMs(), [self](const JinnFrame &frame) { [self present:frame]; });
    if (_screen->wants_keyboard() != self.isFirstResponder)
      _screen->wants_keyboard() ? [self becomeFirstResponder] : [self resignFirstResponder];
  });
  [_later invalidate];
  _later = nil;
  if (next && *next < 20) return; // the next refresh
  _link.paused = YES;
  if (next)
    _later = [NSTimer scheduledTimerWithTimeInterval:*next / 1000 target:self selector:@selector(wake)
                                            userInfo:nil repeats:NO];
}

// Jinn's pixels are 0x00RRGGBB words, which this CPU stores as B, G, R, X.
- (void)present:(const JinnFrame &)frame {
  if (!frame.pixels) return;
  const std::size_t row = std::size_t{frame.stride_pixels} * 4;
  // The frame is Jinn's until the next call, so the layer gets a copy.
  NSData *pixels = [NSData dataWithBytes:frame.pixels length:row * frame.height];
  CGDataProviderRef provider = CGDataProviderCreateWithCFData((__bridge CFDataRef)pixels);
  CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  const CGBitmapInfo layout = static_cast<CGBitmapInfo>(kCGBitmapByteOrder32Little) |
                              static_cast<CGBitmapInfo>(kCGImageAlphaNoneSkipFirst);
  CGImageRef image = CGImageCreate(frame.width, frame.height, 8, 32, row, space, layout, provider, nullptr, false,
                                   kCGRenderingIntentDefault);
  [CATransaction begin];
  [CATransaction setDisableActions:YES];
  self.layer.contents = (__bridge id)image;
  [CATransaction commit];
  CGImageRelease(image);
  CGColorSpaceRelease(space);
  CGDataProviderRelease(provider);
}

// ---- the keyboard (UIKeyInput) ----

- (BOOL)canBecomeFirstResponder {
  return YES;
}

- (BOOL)hasText {
  return YES; // so that Backspace always comes here: the page knows the text
}

- (void)insertText:(NSString *)text {
  guarded([&] {
    if ([text isEqualToString:@"\n"]) _screen->key("Enter", nowMs());
    else _screen->type(text.UTF8String);
  });
  [self wake];
}

- (void)deleteBackward {
  guarded([&] { _screen->key("Backspace", nowMs()); });
  [self wake];
}

// ---- touch: the finger that went down first ----

- (void)finger:(TouchPhase)phase in:(NSSet<UITouch *> *)touches {
  if (!_screen || ![touches containsObject:_finger]) return;
  const CGFloat scale = self.contentScale;
  const CGPoint at = [_finger locationInView:self];
  guarded([&] {
    _screen->touch(phase, static_cast<float>(at.x * scale), static_cast<float>(at.y * scale), _finger.timestamp * 1000);
  });
  if (phase == TouchPhase::Ended || phase == TouchPhase::Cancelled) _finger = nil;
  [self wake];
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
  if (_finger) return;
  _finger = touches.anyObject;
  [self finger:TouchPhase::Began in:touches];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
  [self finger:TouchPhase::Moved in:touches];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
  [self finger:TouchPhase::Ended in:touches];
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
  [self finger:TouchPhase::Cancelled in:touches];
}

@end

// ---- the application and its one scene, which Info.plist names ----

@interface StockController : UIViewController
@end

@implementation StockController
- (void)loadView {
  self.view = [[StockView alloc] initWithFrame:UIScreen.mainScreen.bounds];
}
@end

@interface AppDelegate : UIResponder <UIApplicationDelegate>
@end

@implementation AppDelegate
@end

@interface SceneDelegate : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow *window;
@end

@implementation SceneDelegate
- (void)scene:(UIScene *)scene
    willConnectToSession:(UISceneSession *)session
                 options:(UISceneConnectionOptions *)options {
  if (![scene isKindOfClass:UIWindowScene.class]) return;
  self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
  self.window.rootViewController = [[StockController alloc] init];
  [self.window makeKeyAndVisible];
}
@end

int main(int argc, char *argv[]) {
  @autoreleasepool {
    return UIApplicationMain(argc, argv, nil, NSStringFromClass(AppDelegate.class));
  }
}
