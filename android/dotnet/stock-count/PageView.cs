// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

using System;
using System.Globalization;
using System.Numerics;
using System.Runtime.InteropServices;
using Android.App;
using Android.Content;
using Android.Content.Res;
using Android.Graphics;
using Android.OS;
using Android.Runtime;
using Android.Text;
using Android.Views;
using Android.Views.InputMethods;
using Java.Nio;

namespace StockCount;

/// <summary>
/// The page in an Android view. The view tells the screen what the phone does
/// (touch, keyboard, size, bars, night mode), shows its frames, and calls it
/// again when it asks for it; an untouched page costs nothing.
/// </summary>
sealed class PageView : View, IDisplay
{
    readonly Activity _activity;
    readonly Screen _screen;
    readonly Java.Lang.Runnable _step;
    ByteBuffer? _pixels;
    Bitmap? _bitmap;
    Insets _insets;
    int _finger;
    bool _keyboard, _tapped, _closed;

    public PageView(Activity activity, string file) : base(activity)
    {
        _activity = activity;
        _step = new Java.Lang.Runnable(Step);
        // SDK 1.0.4 has another look as its own choice on Android, so name it.
        _screen = new Screen("material", IsDark(Resources!.Configuration!), file);
        Focusable = true;
        FocusableInTouchMode = true;
        DefaultFocusHighlightEnabled = false;
        if (OperatingSystem.IsAndroidVersionAtLeast(30))
        {
            // The page reaches under the bars and the keyboard and keeps
            // clear of them itself. From Android 15 this is the rule.
#pragma warning disable CA1422
            activity.Window!.SetDecorFitsSystemWindows(false);
#pragma warning restore CA1422
        }
    }

    public void Close()
    {
        _closed = true;
        RemoveCallbacks(_step);
        _screen.Dispose();
    }

    // ---- the clock ----

    /// <summary>Asks for a turn at the next display refresh.</summary>
    void Wake()
    {
        RemoveCallbacks(_step);
        if (!_closed)
        {
            PostOnAnimation(_step);
        }
    }

    void Step()
    {
        if (_closed || WindowVisibility != ViewStates.Visible)
        {
            return; // becoming visible wakes it
        }
        var next = _screen.Update(SystemClock.UptimeMillis(), this);
        ShowKeyboard(_screen.WantsKeyboard);
        if (next is { } ms)
        {
            RemoveCallbacks(_step);
            PostOnAnimationDelayed(_step, (long)Math.Ceiling(ms));
        }
    }

    protected override void OnWindowVisibilityChanged(ViewStates visibility)
    {
        base.OnWindowVisibilityChanged(visibility);
        Wake();
    }

    // ---- frames ----

    /// <summary>Memory outside both heaps, which C# fills and Android reads.</summary>
    unsafe Span<uint> IDisplay.Pixels(int width, int height)
    {
        if (_bitmap is null || _bitmap.Width != width || _bitmap.Height != height)
        {
            _bitmap?.Recycle();
            _bitmap = Bitmap.CreateBitmap(width, height, Bitmap.Config.Argb8888!);
            _bitmap.HasAlpha = false;
            _pixels = ByteBuffer.AllocateDirect(width * height * 4);
        }
        return new Span<uint>((void*)_pixels!.GetDirectBufferAddress(), width * height);
    }

    unsafe void IDisplay.Show()
    {
        // From 0x00RRGGBB words to the bitmap's bytes: red, green, blue, opaque.
        var words = new Span<uint>((void*)_pixels!.GetDirectBufferAddress(), _bitmap!.Width * _bitmap.Height);
        var (red, green, alpha) = (new Vector<uint>(0xff), new Vector<uint>(0xff00), new Vector<uint>(0xff000000));
        var vectors = MemoryMarshal.Cast<uint, Vector<uint>>(words);
        foreach (ref var v in vectors)
        {
            v = alpha | (v & green) | ((v >> 16) & red) | ((v & red) << 16);
        }
        foreach (ref var w in words[(vectors.Length * Vector<uint>.Count)..])
        {
            w = 0xff000000 | (w & 0xff00) | ((w >> 16) & 0xff) | ((w & 0xff) << 16);
        }
        _pixels.Rewind();
        _bitmap.CopyPixelsFromBuffer(_pixels);
        Invalidate();
    }

    protected override void OnDraw(Canvas canvas)
    {
        if (_bitmap is not null)
        {
            canvas.DrawBitmap(_bitmap, 0, 0, null);
        }
    }

    // ---- size, bars, night mode ----

    protected override void OnSizeChanged(int w, int h, int oldw, int oldh)
    {
        base.OnSizeChanged(w, h, oldw, oldh);
        SetViewport();
    }

    public override WindowInsets? OnApplyWindowInsets(WindowInsets? insets)
    {
        if (insets is not null)
        {
            var scale = Resources!.DisplayMetrics!.Density;
            if (OperatingSystem.IsAndroidVersionAtLeast(30))
            {
                var i = insets.GetInsets(
                    WindowInsets.Type.SystemBars() | WindowInsets.Type.DisplayCutout() | WindowInsets.Type.Ime());
                _insets = new Insets(i.Top / scale, i.Right / scale, i.Bottom / scale, i.Left / scale);
            }
            else
            {
                _insets = new Insets(insets.SystemWindowInsetTop / scale, insets.SystemWindowInsetRight / scale,
                    insets.SystemWindowInsetBottom / scale, insets.SystemWindowInsetLeft / scale);
            }
            SetViewport();
        }
        return insets;
    }

    void SetViewport()
    {
        _screen.SetViewport(Width, Height, Resources!.DisplayMetrics!.Density, _insets);
        Wake();
    }

    protected override void OnAttachedToWindow()
    {
        base.OnAttachedToWindow();
        ShowBarIcons(IsDark(Resources!.Configuration!));
    }

    protected override void OnConfigurationChanged(Configuration? configuration)
    {
        base.OnConfigurationChanged(configuration);
        if (configuration is not null)
        {
            _screen.SetDark(IsDark(configuration));
            ShowBarIcons(IsDark(configuration));
            RequestApplyInsets();
            Wake();
        }
    }

    static bool IsDark(Configuration configuration) =>
        (configuration.UiMode & UiMode.NightMask) == UiMode.NightYes;

    /// <summary>Dark icons on the system's bars over a light page, light ones over a dark page.</summary>
    void ShowBarIcons(bool dark)
    {
        if (OperatingSystem.IsAndroidVersionAtLeast(30))
        {
            var bars = (int)(WindowInsetsControllerAppearance.LightStatusBars
                | WindowInsetsControllerAppearance.LightNavigationBars);
            _activity.Window!.InsetsController?.SetSystemBarsAppearance(dark ? 0 : bars, bars);
        }
        else
        {
            SystemUiFlags = dark ? SystemUiFlags.Visible : SystemUiFlags.LightStatusBar | SystemUiFlags.LightNavigationBar;
        }
    }

    // ---- touch: the first finger only ----

    public override bool OnTouchEvent(MotionEvent? e)
    {
        if (e is null)
        {
            return false;
        }
        if (e.ActionMasked == MotionEventActions.Down)
        {
            _finger = e.GetPointerId(0);
        }
        var i = e.FindPointerIndex(_finger);
        if (i < 0)
        {
            return true;
        }
        switch (e.ActionMasked)
        {
            case MotionEventActions.Down:
                Touch(TouchPhase.Began);
                break;
            case MotionEventActions.Move:
                // Android gathers the moves between two refreshes in one event.
                for (var h = 0; h < e.HistorySize; h++)
                {
                    _screen.Touch(TouchPhase.Moved, e.GetHistoricalX(i, h), e.GetHistoricalY(i, h), e.GetHistoricalEventTime(h));
                }
                Touch(TouchPhase.Moved);
                break;
            case MotionEventActions.Up:
            case MotionEventActions.PointerUp when e.ActionIndex == i:
                Touch(TouchPhase.Ended);
                _finger = -1;
                _tapped = true;
                break;
            case MotionEventActions.Cancel:
                Touch(TouchPhase.Cancelled);
                _finger = -1;
                break;
        }
        Wake();
        return true;

        void Touch(TouchPhase phase) => _screen.Touch(phase, e.GetX(i), e.GetY(i), e.EventTime);
    }

    // ---- the keyboard ----

    void ShowKeyboard(bool wanted)
    {
        var input = (InputMethodManager)_activity.GetSystemService(Context.InputMethodService)!;
        if (wanted && (!_keyboard || _tapped)) // Back may have put it away
        {
            input.RestartInput(this);
            input.ShowSoftInput(this, ShowFlags.Implicit);
        }
        else if (!wanted && _keyboard)
        {
            input.HideSoftInputFromWindow(WindowToken, HideSoftInputFlags.None);
        }
        (_keyboard, _tapped) = (wanted, false);
    }

    public override bool OnCheckIsTextEditor() => _screen.WantsKeyboard;

    public override IInputConnection? OnCreateInputConnection(EditorInfo? info)
    {
        if (info is null || !_screen.WantsKeyboard)
        {
            return null;
        }
        info.InputType = InputTypes.ClassText | InputTypes.TextFlagNoSuggestions;
        info.ImeOptions = (ImeFlags)ImeAction.Search | ImeFlags.NoFullscreen | ImeFlags.NoExtractUi;
        return new Typing(this);
    }

    void TypeText(string text)
    {
        if (text != "")
        {
            _screen.Type(text);
            Wake();
        }
    }

    void PressKey(string key)
    {
        _screen.Key(key, SystemClock.UptimeMillis());
        Wake();
    }

    /// <summary>Keys from a keyboard with keys, and from keyboards that send them.</summary>
    public override bool OnKeyDown([GeneratedEnum] Keycode code, KeyEvent? e)
    {
        switch (code)
        {
            case Keycode.Del:
                PressKey("Backspace");
                return true;
            case Keycode.Enter or Keycode.NumpadEnter:
                PressKey("Enter");
                return true;
        }
        var c = e?.UnicodeChar ?? 0;
        if (c < ' ' || e!.IsCtrlPressed)
        {
            return base.OnKeyDown(code, e); // Back and the rest belong to Android
        }
        TypeText(char.ConvertFromUtf32(c));
        return true;
    }

    /// <summary>
    /// What an on-screen keyboard talks to. A word it is still composing goes
    /// straight into the field and is corrected there.
    /// </summary>
    sealed class Typing(PageView view) : BaseInputConnection(view, fullEditor: false)
    {
        string _composed = "";

        public override bool SetComposingText(Java.Lang.ICharSequence? text, int newCursorPosition)
        {
            Replace(text?.ToString() ?? "");
            return true;
        }

        public override bool CommitText(Java.Lang.ICharSequence? text, int newCursorPosition)
        {
            Replace(text?.ToString() ?? "");
            _composed = "";
            return true;
        }

        public override bool FinishComposingText()
        {
            _composed = "";
            return true;
        }

        public override bool DeleteSurroundingText(int beforeLength, int afterLength)
        {
            for (var i = 0; i < beforeLength; i++)
            {
                view.PressKey("Backspace");
            }
            return true;
        }

        public override bool PerformEditorAction([GeneratedEnum] ImeAction action)
        {
            view.PressKey("Enter");
            return true;
        }

        void Replace(string text)
        {
            var same = _composed.AsSpan().CommonPrefixLength(text);
            var wrong = new StringInfo(_composed[same..]).LengthInTextElements;
            for (var i = 0; i < wrong; i++)
            {
                view.PressKey("Backspace");
            }
            view.TypeText(text[same..]);
            _composed = text;
        }
    }
}
