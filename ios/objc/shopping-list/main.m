/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * The iOS host: one UIView that shows jinn's CPU frame, feeds it touches and
 * the software keyboard's input, and follows the system's light or dark mode.
 *
 * Everything about the page lives in C (screen.c, shopping.c, and app.c that
 * jinnc generates). This file only does what needs UIKit:
 *
 *   - reads the fonts from the app bundle and hands them over as bytes;
 *   - reports the view's size in device pixels, the screen scale and the
 *     safe-area insets whenever the layout changes; while the keyboard is up
 *     the bottom inset is the keyboard's height, so the page stays above it;
 *   - passes the primary touch on, converted to device pixels;
 *   - is the keyboard's first responder (UIKeyInput) while a text field has
 *     focus in the page, and passes on what is typed, Backspace and Return;
 *   - tells the page when the system switches between light and dark;
 *   - runs a CADisplayLink only while something is happening, and shows each
 *     new frame as the layer's contents (a CGImage of the frame's pixels).
 *
 * Launched with `-replay N`, the app plays the first N steps of a scripted
 * session: taps and a drag through the same touch method UIKit's touch
 * callbacks use, and typing through the same UIKeyInput methods the keyboard
 * calls. Each step is logged.
 */
#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>
#include <string.h>

#include "screen.h"

/* ---- the view ----------------------------------------------------------------------- */

@interface JinnView : UIView <UIKeyInput>
@property(nonatomic) UIKeyboardType keyboardType;
@property(nonatomic) UIReturnKeyType returnKeyType;
@property(nonatomic) UITextAutocorrectionType autocorrectionType;
@property(nonatomic) UITextAutocapitalizationType autocapitalizationType;
- (void)touchPhase:(int)phase at:(CGPoint)point time:(NSTimeInterval)time;
- (BOOL)centerOf:(const char *)attr value:(const char *)value tag:(const char *)tag
            text:(const char *)text point:(CGPoint *)point;
@end

@implementation JinnView {
  Screen *_screen;
  CADisplayLink *_link;
  UITouch *_primary;
  CGColorSpaceRef _space;
  CGFloat _keyboard; /* how much of the view the keyboard covers, in points */
  int _frames;
}

static NSData *bundleFont(NSString *name) {
  NSString *path = [[NSBundle mainBundle] pathForResource:name ofType:@"ttf" inDirectory:@"fonts"];
  NSData *data = path ? [NSData dataWithContentsOfFile:path] : nil;
  if (!data) NSLog(@"shopping-list: font %@ is missing from the app bundle", name);
  return data;
}

- (instancetype)initWithFrame:(CGRect)frame {
  self = [super initWithFrame:frame];
  if (!self) return nil;
  BOOL dark = UIScreen.mainScreen.traitCollection.userInterfaceStyle == UIUserInterfaceStyleDark;
  /* Noto Sans Regular first: it is the default family. Bold for headings. */
  NSData *regular = bundleFont(@"NotoSans-Regular"), *bold = bundleFont(@"NotoSans-Bold");
  if (regular && bold) {
    ScreenFont fonts[2] = {{regular.bytes, regular.length}, {bold.bytes, bold.length}};
    _screen = screen_new(fonts, 2, dark);
  }
  if (!_screen) NSLog(@"shopping-list: the screen could not be created");
  _space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  /* Behind the frame while it catches up (rotation, keyboard): the page's
   * header colour in each appearance. */
  self.backgroundColor = [UIColor colorWithDynamicProvider:^UIColor *(UITraitCollection *t) {
    return t.userInterfaceStyle == UIUserInterfaceStyleDark
               ? [UIColor colorWithRed:0x2c / 255.0 green:0x2c / 255.0 blue:0x2e / 255.0 alpha:1]
               : UIColor.whiteColor;
  }];
  self.layer.contentsGravity = kCAGravityTopLeft;
  self.keyboardType = UIKeyboardTypeDefault;
  self.returnKeyType = UIReturnKeyDone;
  self.autocorrectionType = UITextAutocorrectionTypeNo;
  self.autocapitalizationType = UITextAutocapitalizationTypeSentences;
  _link = [CADisplayLink displayLinkWithTarget:self selector:@selector(tick:)];
  _link.paused = YES;
  [_link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
  NSNotificationCenter *nc = NSNotificationCenter.defaultCenter;
  [nc addObserver:self
         selector:@selector(keyboardWillChange:)
             name:UIKeyboardWillChangeFrameNotification
           object:nil];
  [nc addObserver:self
         selector:@selector(keyboardWillChange:)
             name:UIKeyboardWillHideNotification
           object:nil];
  return self;
}

- (void)dealloc {
  [NSNotificationCenter.defaultCenter removeObserver:self];
  [_link invalidate];
  screen_free(_screen);
  CGColorSpaceRelease(_space);
}

- (CGFloat)scale {
  return self.window ? self.window.screen.scale : UIScreen.mainScreen.scale;
}

/* Size, scale, insets or the keyboard changed: tell the screen. */
- (void)layoutSubviews {
  [super layoutSubviews];
  if (!_screen) return;
  CGFloat scale = self.scale;
  UIEdgeInsets in = self.safeAreaInsets;
  self.layer.contentsScale = scale;
  screen_set_viewport(_screen, (uint32_t)lround(self.bounds.size.width * scale),
                      (uint32_t)lround(self.bounds.size.height * scale), (float)scale,
                      (float)in.top, (float)in.right, (float)MAX(in.bottom, _keyboard),
                      (float)in.left);
  [self wake];
}

- (void)safeAreaInsetsDidChange {
  [super safeAreaInsetsDidChange];
  [self setNeedsLayout];
}

/* The system switched between light and dark. */
- (void)traitCollectionDidChange:(UITraitCollection *)previous {
  [super traitCollectionDidChange:previous];
  if (!_screen) return;
  screen_set_dark(_screen, self.traitCollection.userInterfaceStyle == UIUserInterfaceStyleDark);
  NSLog(@"shopping-list: appearance %@",
        self.traitCollection.userInterfaceStyle == UIUserInterfaceStyleDark ? @"dark" : @"light");
  [self wake];
}

/* The keyboard moved: the part of this view it covers becomes the bottom inset. */
- (void)keyboardWillChange:(NSNotification *)note {
  CGRect end = [note.userInfo[UIKeyboardFrameEndUserInfoKey] CGRectValue];
  CGRect mine = [self convertRect:end fromCoordinateSpace:self.window.screen.coordinateSpace];
  CGFloat covered = [note.name isEqualToString:UIKeyboardWillHideNotification]
                        ? 0
                        : MAX(0, CGRectGetMaxY(self.bounds) - CGRectGetMinY(mine));
  if (covered == _keyboard) return;
  _keyboard = covered;
  NSLog(@"shopping-list: keyboard covers %.0f pt", covered);
  [self setNeedsLayout];
  [self layoutIfNeeded];
  /* Once the page has been laid out above the keyboard, bring the field back into view. */
  dispatch_async(dispatch_get_main_queue(), ^{
    [self tick:self->_link];
    screen_reveal_focus(self->_screen);
    [self wake];
  });
}

- (void)wake {
  _link.paused = NO;
}

/* One display refresh: update the screen, show or hide the keyboard to match
 * the page's focus, and sleep again once it is idle. */
- (void)tick:(CADisplayLink *)link {
  JinnFrame frame;
  const char *hint = NULL;
  if (screen_update(_screen, CACurrentMediaTime() * 1000.0, &frame)) [self present:&frame];
  if (screen_wants_keyboard(_screen, &hint)) {
    if (!self.isFirstResponder) {
      self.keyboardType = strcmp(hint, "email") == 0    ? UIKeyboardTypeEmailAddress
                          : strcmp(hint, "number") == 0 ? UIKeyboardTypeDecimalPad
                          : strcmp(hint, "tel") == 0    ? UIKeyboardTypePhonePad
                          : strcmp(hint, "url") == 0    ? UIKeyboardTypeURL
                                                        : UIKeyboardTypeDefault;
      [self becomeFirstResponder];
      NSLog(@"shopping-list: keyboard requested (%s)", hint);
    }
  } else if (self.isFirstResponder) {
    [self resignFirstResponder];
    NSLog(@"shopping-list: keyboard dismissed");
  }
  if (!screen_busy(_screen)) _link.paused = YES;
}

/* The frame's pixels are 0RGB words: on this little-endian CPU, BGRX bytes. */
- (void)present:(const JinnFrame *)frame {
  if (!frame->pixels) return;
  size_t bytes_per_row = (size_t)frame->stride_pixels * 4;
  CFDataRef data = CFDataCreate(NULL, (const UInt8 *)frame->pixels, bytes_per_row * frame->height);
  CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
  CGImageRef image = CGImageCreate(frame->width, frame->height, 8, 32, bytes_per_row, _space,
                                   kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst,
                                   provider, NULL, false, kCGRenderingIntentDefault);
  [CATransaction begin];
  [CATransaction setDisableActions:YES];
  self.layer.contents = (__bridge id)image;
  [CATransaction commit];
  CGImageRelease(image);
  CGDataProviderRelease(provider);
  CFRelease(data);
  if (_frames++ == 0)
    NSLog(@"shopping-list: first frame %ux%u px at scale %.0f", frame->width, frame->height,
          self.scale);
}

/* ---- the keyboard (UIKeyInput) ------------------------------------------------------ */

- (BOOL)canBecomeFirstResponder {
  return YES;
}

- (BOOL)hasText {
  return YES; /* so that Backspace always reaches the page, which knows the text */
}

- (void)insertText:(NSString *)text {
  if ([text isEqualToString:@"\n"])
    screen_key(_screen, "Enter", CACurrentMediaTime() * 1000.0);
  else
    screen_type(_screen, text.UTF8String);
  [self wake];
}

- (void)deleteBackward {
  screen_key(_screen, "Backspace", CACurrentMediaTime() * 1000.0);
  [self wake];
}

/* ---- touches: the primary finger only ----------------------------------------------- */

/* The one entry for touches, real or replayed: a point in this view's
 * coordinates (UIKit points, which are CSS px) and a time in seconds. */
- (void)touchPhase:(int)phase at:(CGPoint)point time:(NSTimeInterval)time {
  CGFloat scale = self.scale;
  screen_touch(_screen, phase, (float)(point.x * scale), (float)(point.y * scale), time * 1000.0);
  [self wake];
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
  if (_primary) return;
  _primary = touches.anyObject;
  [self touchPhase:SCREEN_TOUCH_BEGAN at:[_primary locationInView:self] time:_primary.timestamp];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
  if (![touches containsObject:_primary]) return;
  [self touchPhase:SCREEN_TOUCH_MOVED at:[_primary locationInView:self] time:_primary.timestamp];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
  if (![touches containsObject:_primary]) return;
  [self touchPhase:SCREEN_TOUCH_ENDED at:[_primary locationInView:self] time:_primary.timestamp];
  _primary = nil;
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
  if (![touches containsObject:_primary]) return;
  [self touchPhase:SCREEN_TOUCH_CANCELLED at:[_primary locationInView:self]
              time:_primary.timestamp];
  _primary = nil;
}

/* For the replay: where an element is now. After a stall of the main thread the
 * next step can run before the display link does, so first let the page act on
 * the input it already has: that input may move, enable or remove elements. */
- (BOOL)centerOf:(const char *)attr value:(const char *)value tag:(const char *)tag
            text:(const char *)text point:(CGPoint *)point {
  float x = 0, y = 0;
  [self tick:_link];
  if (!screen_find(_screen, attr, value, tag, text, &x, &y)) return NO;
  *point = CGPointMake(x, y);
  return YES;
}

@end

/* ---- the controller ----------------------------------------------------------------- */

@interface ShoppingController : UIViewController
@end

@implementation ShoppingController
- (void)loadView {
  self.view = [[JinnView alloc] initWithFrame:UIScreen.mainScreen.bounds];
}
- (UIInterfaceOrientationMask)supportedInterfaceOrientations {
  return UIInterfaceOrientationMaskAllButUpsideDown;
}
@end

/* ---- the scripted replay ------------------------------------------------------------ */

typedef enum { STEP_TAP, STEP_DRAG, STEP_TYPE } StepKind;

typedef struct {
  StepKind kind;
  const char *what;
  const char *attr, *value; /* STEP_TAP: the element, an attribute and its value */
  const char *text;         /* STEP_TYPE: what the keyboard sends ("\n" is Return) */
  CGFloat dy;               /* STEP_DRAG: how far the finger moves, in points */
} Step;

static const Step replay_steps[] = {
    {STEP_TAP, "tap the Add to the list field", "id", "new-item", NULL, 0},
    {STEP_TYPE, "type Firewood", NULL, NULL, "Firewood", 0},
    {STEP_TYPE, "press Return", NULL, NULL, "\n", 0},
    {STEP_TYPE, "type Marshmallows", NULL, NULL, "Marshmallows", 0},
    {STEP_TAP, "tap Add", "id", "add", NULL, 0},
    {STEP_TAP, "tick Milk", "id", "item-1", NULL, 0},
    {STEP_TAP, "tick Eggs", "id", "item-3", NULL, 0},
    {STEP_DRAG, "drag the list up", NULL, NULL, NULL, -420},
    {STEP_TAP, "remove the ticked items", "id", "clear", NULL, 0},
};

@interface Replay : NSObject
- (instancetype)initWithView:(JinnView *)view steps:(NSInteger)count;
- (void)start;
@end

@implementation Replay {
  JinnView *_view;
  NSInteger _count, _next;
}

- (instancetype)initWithView:(JinnView *)view steps:(NSInteger)count {
  self = [super init];
  _view = view;
  _count = MIN(count, (NSInteger)(sizeof replay_steps / sizeof replay_steps[0]));
  return self;
}

- (void)start {
  NSLog(@"replay: %ld of %zu steps", (long)_count, sizeof replay_steps / sizeof replay_steps[0]);
  [self after:1.0 run:^{ [self step]; }];
}

- (void)after:(NSTimeInterval)seconds run:(dispatch_block_t)block {
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(seconds * NSEC_PER_SEC)),
                 dispatch_get_main_queue(), block);
}

/* A touch phase through the view's touch method, stamped now. */
- (void)touch:(int)phase at:(CGPoint)p {
  [_view touchPhase:phase at:p time:CACurrentMediaTime()];
}

- (void)step {
  if (_next >= _count) {
    NSLog(@"replay: done after %ld steps", (long)_count);
    return;
  }
  const Step *s = &replay_steps[_next++];
  NSInteger n = _next;
  switch (s->kind) {
  case STEP_TAP: {
    CGPoint p;
    if (![_view centerOf:s->attr value:s->value tag:NULL text:NULL point:&p]) {
      NSLog(@"replay %ld: %s: NOT FOUND on screen; stopping", (long)n, s->what);
      return;
    }
    NSLog(@"replay %ld: %s: tap at (%.1f, %.1f)", (long)n, s->what, p.x, p.y);
    [self touch:SCREEN_TOUCH_BEGAN at:p];
    [self after:0.12 run:^{ [self touch:SCREEN_TOUCH_ENDED at:p]; }];
    break;
  }
  case STEP_DRAG: {
    CGSize size = _view.bounds.size;
    CGPoint from = CGPointMake(size.width / 2, size.height * 0.75);
    NSLog(@"replay %ld: %s: drag from (%.1f, %.1f) by %.0f", (long)n, s->what, from.x, from.y,
          s->dy);
    [self touch:SCREEN_TOUCH_BEGAN at:from];
    for (int i = 1; i <= 12; i++) {
      CGPoint at = CGPointMake(from.x, from.y + s->dy * i / 12);
      [self after:0.016 * i run:^{ [self touch:SCREEN_TOUCH_MOVED at:at]; }];
    }
    CGPoint to = CGPointMake(from.x, from.y + s->dy);
    [self after:0.016 * 12 + 0.008 run:^{ [self touch:SCREEN_TOUCH_ENDED at:to]; }];
    break;
  }
  case STEP_TYPE: {
    /* One keyboard call per character, as the keyboard sends them. */
    NSString *text = @(s->text);
    NSLog(@"replay %ld: %s (first responder: %@)", (long)n, s->what,
          _view.isFirstResponder ? @"yes" : @"no");
    for (NSUInteger i = 0; i < text.length; i++) {
      NSString *one = [text substringWithRange:NSMakeRange(i, 1)];
      [self after:0.06 * i run:^{ [self->_view insertText:one]; }];
    }
    break;
  }
  }
  [self after:1.4 run:^{ [self step]; }];
}

@end

/* ---- the application and its scene -------------------------------------------------- */

/* UIKit's scene life cycle: the application delegate has nothing to set up; the
 * window belongs to the one scene that Info.plist names SceneDelegate for. */
@interface AppDelegate : UIResponder <UIApplicationDelegate>
@end

@implementation AppDelegate
@end

@interface SceneDelegate : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow *window;
@property(nonatomic, strong) Replay *replay;
@end

@implementation SceneDelegate
- (void)scene:(UIScene *)scene
    willConnectToSession:(UISceneSession *)session
                 options:(UISceneConnectionOptions *)options {
  if (![scene isKindOfClass:UIWindowScene.class]) return;
  ShoppingController *controller = [[ShoppingController alloc] init];
  self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
  self.window.rootViewController = controller;
  [self.window makeKeyAndVisible];
  NSInteger steps = [NSUserDefaults.standardUserDefaults integerForKey:@"replay"];
  if (steps > 0) {
    self.replay = [[Replay alloc] initWithView:(JinnView *)controller.view steps:steps];
    [self.replay start];
  }
}
@end

int main(int argc, char *argv[]) {
  @autoreleasepool {
    return UIApplicationMain(argc, argv, nil, NSStringFromClass([AppDelegate class]));
  }
}
