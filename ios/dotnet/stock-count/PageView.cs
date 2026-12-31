// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

using System;
using System.Runtime.InteropServices;
using CoreAnimation;
using CoreGraphics;
using Foundation;
using UIKit;

namespace StockCount;

/// <summary>
/// The page in a UIKit view. The view tells the screen what the phone does
/// (touch, keyboard, size, safe areas, appearance), shows its frames, and
/// calls it again when it asks for it; an untouched page costs nothing.
/// </summary>
[Register("PageView")]
sealed class PageView : UIView, IUIKeyInput, IDisplay
{
    readonly Screen _screen;
    readonly CADisplayLink _link;
    readonly CGColorSpace _colors = CGColorSpace.CreateSrgb()!;
    NSTimer? _later;
    UITouch? _finger;
    /// <summary>How much of the view the keyboard covers, in points.</summary>
    nfloat _covered;
    IntPtr _pixels;
    int _width, _height;

    public PageView(string file)
    {
        _screen = new Screen("ios", IsDark(UITraitCollection.CurrentTraitCollection), file);
        BackgroundColor = UIColor.SystemBackground; // behind the frame while the phone turns
        Layer.ContentsGravity = CALayer.GravityTopLeft;
        _link = CADisplayLink.Create(Step);
        _link.Paused = true;
        _link.AddToRunLoop(NSRunLoop.Main, NSRunLoopMode.Common);
        UIKeyboard.Notifications.ObserveWillChangeFrame((_, e) => KeyboardMoves(e.FrameEnd));
        UIKeyboard.Notifications.ObserveWillHide((_, _) => KeyboardMoves(null));
    }

    // ---- the clock ----

    static double Now => CAAnimation.CurrentMediaTime() * 1000;

    /// <summary>Asks for a turn at the next display refresh.</summary>
    void Wake() => _link.Paused = false;

    void Step()
    {
        _later?.Invalidate();
        _later = null;
        var next = _screen.Update(Now, this);
        var wanted = _screen.WantsKeyboard;
        if (wanted && !IsFirstResponder)
        {
            BecomeFirstResponder();
        }
        else if (!wanted && IsFirstResponder)
        {
            ResignFirstResponder();
        }
        // Refreshes go on only while something moves; a caret that blinks
        // twice a second needs a timer, and a page at rest needs nothing.
        _link.Paused = next is not < 20;
        if (next is >= 20 and { } ms)
        {
            _later = NSTimer.CreateScheduledTimer(ms / 1000, _ => Wake());
        }
    }

    // ---- frames ----

    /// <summary>Each frame has its own memory: the system reads it after this returns.</summary>
    unsafe Span<uint> IDisplay.Pixels(int width, int height)
    {
        (_width, _height) = (width, height);
        _pixels = Marshal.AllocHGlobal(width * height * 4);
        return new Span<uint>((void*)_pixels, width * height);
    }

    void IDisplay.Show()
    {
        // 0x00RRGGBB words are, on this processor, bytes of blue, green, red
        // and one to skip. The last image to use the memory frees it.
        using var memory = new CGDataProvider(_pixels, _width * _height * 4, Marshal.FreeHGlobal);
        using var image = new CGImage(_width, _height, 8, 32, _width * 4, _colors,
            CGBitmapFlags.ByteOrder32Little | CGBitmapFlags.NoneSkipFirst, memory, null, false,
            CGColorRenderingIntent.Default);
        CATransaction.Begin();
        CATransaction.DisableActions = true;
        Layer.Contents = image;
        CATransaction.Commit();
    }

    // ---- size, safe areas, appearance ----

    public override void LayoutSubviews()
    {
        base.LayoutSubviews();
        if (Window is null)
        {
            return; // no screen yet, so no scale
        }
        var scale = Window.Screen.Scale;
        var safe = SafeAreaInsets;
        Layer.ContentsScale = scale;
        _screen.SetViewport((int)Math.Round(Bounds.Width * scale), (int)Math.Round(Bounds.Height * scale), (float)scale,
            new Insets((float)safe.Top, (float)safe.Right, (float)Math.Max(safe.Bottom, _covered), (float)safe.Left));
        Wake();
    }

    public override void SafeAreaInsetsDidChange()
    {
        base.SafeAreaInsetsDidChange();
        SetNeedsLayout();
    }

#pragma warning disable CA1422 // its successor needs iOS 17
    public override void TraitCollectionDidChange(UITraitCollection? previous)
    {
        base.TraitCollectionDidChange(previous);
        _screen.SetDark(IsDark(TraitCollection));
        Wake();
    }
#pragma warning restore CA1422

    static bool IsDark(UITraitCollection traits) => traits.UserInterfaceStyle == UIUserInterfaceStyle.Dark;

    /// <summary>The part of the view under the keyboard becomes the bottom inset.</summary>
    void KeyboardMoves(CGRect? to)
    {
        _covered = to is { } frame && Window is { } window
            ? (nfloat)Math.Max(0, Bounds.GetMaxY() - ConvertRectFromCoordinateSpace(frame, window.Screen.CoordinateSpace).GetMinY())
            : 0;
        SetNeedsLayout();
    }

    // ---- touch: the first finger only ----

    public override void TouchesBegan(NSSet touches, UIEvent? evt)
    {
        if (_finger is null)
        {
            _finger = (UITouch)touches.AnyObject!;
            Touch(TouchPhase.Began, touches);
        }
    }

    public override void TouchesMoved(NSSet touches, UIEvent? evt) => Touch(TouchPhase.Moved, touches);

    public override void TouchesEnded(NSSet touches, UIEvent? evt) => Touch(TouchPhase.Ended, touches);

    public override void TouchesCancelled(NSSet touches, UIEvent? evt) => Touch(TouchPhase.Cancelled, touches);

    void Touch(TouchPhase phase, NSSet touches)
    {
        if (_finger is null || !touches.Contains(_finger))
        {
            return;
        }
        var at = _finger.LocationInView(this);
        var scale = Layer.ContentsScale;
        _screen.Touch(phase, (float)(at.X * scale), (float)(at.Y * scale), _finger.Timestamp * 1000);
        if (phase is TouchPhase.Ended or TouchPhase.Cancelled)
        {
            _finger = null;
        }
        Wake();
    }

    // ---- the keyboard ----

    public override bool CanBecomeFirstResponder => true;

    /// <summary>Always, so that Backspace reaches the page, which knows the text.</summary>
    [Export("hasText")]
    public bool HasText => true;

    [Export("insertText:")]
    public void InsertText(string text)
    {
        if (text == "\n")
        {
            _screen.Key("Enter", Now);
        }
        else
        {
            _screen.Type(text);
        }
        Wake();
    }

    [Export("deleteBackward")]
    public void DeleteBackward()
    {
        _screen.Key("Backspace", Now);
        Wake();
    }

    [Export("autocorrectionType")]
    public UITextAutocorrectionType AutocorrectionType { get; set; } = UITextAutocorrectionType.No;

    [Export("autocapitalizationType")]
    public UITextAutocapitalizationType AutocapitalizationType { get; set; } = UITextAutocapitalizationType.None;

    [Export("returnKeyType")]
    public UIReturnKeyType ReturnKeyType { get; set; } = UIReturnKeyType.Search;

    [Export("spellCheckingType")]
    public UITextSpellCheckingType SpellCheckingType { get; set; } = UITextSpellCheckingType.No;
}
