// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

using System;
using System.Globalization;
using System.IO;
using Jinn;
using Jinn.Interop;

namespace StockCount;

enum TouchPhase
{
    Began,
    Moved,
    Ended,
    Cancelled,
}

/// <summary>What the system covers at each edge, in CSS px.</summary>
readonly record struct Insets(float Top, float Right, float Bottom, float Left);

/// <summary>Where frames go: the host's memory, then the phone's screen.</summary>
interface IDisplay
{
    /// <summary>Room for one frame of 0x00RRGGBB words, row after row.</summary>
    Span<uint> Pixels(int width, int height);

    /// <summary>The frame is complete.</summary>
    void Show();
}

/// <summary>
/// The page on a phone's screen: fonts, theme, safe areas, touch, typing and
/// drawing. The host tells it what the phone does and shows the frames; there
/// is nothing here that belongs to one platform.
/// </summary>
sealed class Screen : IDisposable
{
    /// <summary>CSS px a finger may wander and still tap.</summary>
    const float Slop = 10;
    /// <summary>A finger that rests this long presses what is under it.</summary>
    const double PressAfterMs = 90;
    /// <summary>A thrown list loses its speed with this time constant.</summary>
    const double FlingMs = 325;
    /// <summary>CSS px per ms below which a thrown list stops.</summary>
    const float Slowest = 0.05f;

    enum Gesture
    {
        None,
        /// <summary>Down, not yet known whether it taps or drags.</summary>
        Waiting,
        Pressed,
        Dragging,
        /// <summary>It stopped a thrown list; it can drag, but does not tap.</summary>
        Caught,
        /// <summary>Lifted; the list goes on by itself.</summary>
        Thrown,
    }

    readonly Renderer _renderer = new();
    readonly Document _doc;
    readonly Page _page;
    readonly string _theme;
    bool _dark;
    int _width, _height;
    float _scale = 1;
    Insets _insets;
    bool _dirty = true;

    // The finger, in device px and ms.
    Gesture _gesture;
    /// <summary>When it went down, or when the thrown list last moved.</summary>
    double _since;
    (float X, float Y) _start, _last;
    double _lastMs;
    /// <summary>Device px per ms, in the direction the finger moves.</summary>
    (float X, float Y) _speed;

    /// <param name="theme">A kit theme.</param>
    /// <param name="dark">Whether the phone is dark.</param>
    /// <param name="file">Where the count is kept.</param>
    public Screen(string theme, bool dark, string file)
    {
        _theme = theme;
        _dark = dark;
        _renderer.AddFont(Resource("NotoSans-Regular.ttf")); // the first is the default family
        _renderer.AddFont(Resource("NotoSans-Bold.ttf"));
        Kit.InstallIcons(_renderer);
        // The kit's rules first, then the application's own.
        _renderer.BindStylesheet(Kit.Stylesheet());
        _renderer.BindStylesheet(Text("app.css"));
        _doc = Document.Parse(Text("page.xml"));
        _page = new Page(_doc, file);
        ApplyTheme();
    }

    public void Dispose()
    {
        _doc.Dispose();
        _renderer.Dispose();
    }

    /// <summary>A file the project embeds in the program.</summary>
    static byte[] Resource(string name)
    {
        using var stream = typeof(Screen).Assembly.GetManifestResourceStream(name)
            ?? throw new FileNotFoundException($"{name} is not in the program");
        var bytes = new byte[stream.Length];
        stream.ReadExactly(bytes);
        return bytes;
    }

    static string Text(string name) => System.Text.Encoding.UTF8.GetString(Resource(name));

    // ---- what the phone does ----

    /// <summary>
    /// The whole screen in device px, device px per CSS px, and what the system
    /// bars, the camera cut-out and the keyboard cover.
    /// </summary>
    public void SetViewport(int width, int height, float scale, Insets insets)
    {
        if ((width, height, scale, insets) == (_width, _height, _scale, _insets))
        {
            return;
        }
        (_width, _height, _scale, _insets) = (width, height, scale, insets);
        _renderer.SetScale(scale);
        _doc.Apply(new Patch().SetAttribute(_page.Root, "style", string.Create(CultureInfo.InvariantCulture,
            $"padding: {insets.Top}px {insets.Right}px {insets.Bottom}px {insets.Left}px")));
        _dirty = true;
    }

    public void SetDark(bool dark)
    {
        if (dark != _dark)
        {
            _dark = dark;
            ApplyTheme();
        }
    }

    void ApplyTheme()
    {
        Kit.ApplyTheme(_doc, _page.Root, _theme, _dark ? "dark" : "light");
        _dirty = true;
    }

    /// <summary>
    /// The one finger that counts, in device px, at a monotonic time in ms.
    /// Jinn knows a pointer that presses and a wheel that scrolls; which of the
    /// two a finger means is decided here.
    /// </summary>
    public void Touch(TouchPhase phase, float x, float y, double ms)
    {
        switch (phase)
        {
            case TouchPhase.Began:
                _gesture = _gesture == Gesture.Thrown ? Gesture.Caught : Gesture.Waiting;
                _since = _lastMs = ms;
                _start = _last = (x, y);
                _speed = (0, 0);
                break;
            case TouchPhase.Moved:
                Drag(x, y, ms);
                break;
            case TouchPhase.Ended:
                Drag(x, y, ms);
                if (_gesture == Gesture.Waiting)
                {
                    Press(ms);
                }
                if (_gesture == Gesture.Pressed)
                {
                    Pointer(PointerPhase.Up, ms);
                }
                // A finger that rested before it lifted does not throw.
                var thrown = _gesture == Gesture.Dragging && ms - _lastMs < 60 && IsMoving;
                _since = ms;
                Lift(thrown ? Gesture.Thrown : Gesture.None);
                break;
            case TouchPhase.Cancelled:
                if (_gesture == Gesture.Pressed)
                {
                    Pointer(PointerPhase.Cancel, ms);
                }
                Lift(Gesture.None);
                break;
        }
    }

    void Drag(float x, float y, double ms)
    {
        var (dx, dy) = (x - _last.X, y - _last.Y);
        switch (_gesture)
        {
            case Gesture.None or Gesture.Thrown:
            case Gesture.Dragging when (dx, dy) == (0, 0):
                return;
            case Gesture.Waiting or Gesture.Pressed or Gesture.Caught:
                if (float.Hypot(x - _start.X, y - _start.Y) <= Slop * _scale)
                {
                    return;
                }
                // It drags after all: whatever it pressed is let go unused.
                if (_gesture == Gesture.Pressed)
                {
                    Pointer(PointerPhase.Cancel, ms);
                }
                _gesture = Gesture.Dragging;
                break;
        }
        // The list follows the finger: up reveals what is further down.
        _renderer.FeedScroll(_start.X, _start.Y, -dx, -dy);
        var dt = (float)(ms - _lastMs);
        if (dt > 0)
        {
            _speed = (0.6f * dx / dt + 0.4f * _speed.X, 0.6f * dy / dt + 0.4f * _speed.Y);
        }
        _last = (x, y);
        _lastMs = ms;
    }

    void Press(double ms)
    {
        _gesture = Gesture.Pressed;
        Pointer(PointerPhase.Down, ms);
    }

    /// <summary>Always where the finger went down: a tap does not wander.</summary>
    void Pointer(PointerPhase phase, double ms) =>
        _renderer.FeedPointer(_start.X, _start.Y, Button.Primary, phase, Modifiers.None, ms);

    /// <summary>A finger does not hover: once it lifts, there is no pointer.</summary>
    void Lift(Gesture next)
    {
        _renderer.PointerLeave();
        _gesture = next;
    }

    bool IsMoving => float.Hypot(_speed.X, _speed.Y) > Slowest * _scale;

    /// <summary>Text from the keyboard.</summary>
    public void Type(string text) => _renderer.FeedText(text);

    /// <summary>
    /// A key that is not text, by its DOM name: "Backspace", "Enter". Enter
    /// ends the search, which puts the keyboard away.
    /// </summary>
    public void Key(string key, double ms)
    {
        _renderer.FeedKey(key, KeyPhase.Down, timeMs: ms);
        _renderer.FeedKey(key, KeyPhase.Up, timeMs: ms);
        if (key == "Enter")
        {
            _renderer.RequestFocus(_doc, null);
        }
    }

    /// <summary>Whether a text field has the focus, so the keyboard should be up.</summary>
    public unsafe bool WantsKeyboard
    {
        get
        {
            // The wrapper has no call for this yet; this is the library's own.
            byte* text;
            nuint length;
            var renderer = (JinnRenderer*)_renderer.Handle.DangerousGetHandle();
            return Native.jinn_renderer_text_input_state_json(renderer, &text, &length) == JinnStatus.JINN_STATUS_OK;
        }
    }

    // ---- drawing ----

    /// <summary>
    /// Brings the page up to <paramref name="now"/> and draws it if it looks
    /// different. Returns when to call again if nothing happens: after that
    /// many ms, or never.
    /// </summary>
    public double? Update(double now, IDisplay display)
    {
        var wait = _renderer.AdvanceTime(now);
        if (_gesture == Gesture.Waiting && now - _since >= PressAfterMs)
        {
            Press(now);
        }
        Glide(now);
        // An event can change the page, and a changed page can bring events.
        for (var round = 0; round < 8; round++)
        {
            var revision = _doc.Revision;
            while (_renderer.PollEvent() is { } e)
            {
                _page.Handle(e.Target, e.Kind);
            }
            _dirty |= _doc.Revision != revision || _renderer.NeedsRedraw;
            if (!_dirty || _width <= 0 || _height <= 0)
            {
                break;
            }
            _dirty = false;
            _renderer.RenderInto(_doc, (uint)_width, (uint)_height, display.Pixels(_width, _height));
            display.Show();
        }
        return _gesture switch
        {
            Gesture.Thrown => 0,
            Gesture.Waiting => Math.Max(_since + PressAfterMs - now, 0),
            _ => wait,
        };
    }

    /// <summary>Moves a thrown list on, slower and slower.</summary>
    void Glide(double now)
    {
        var dt = now - _since;
        if (_gesture != Gesture.Thrown || dt <= 0)
        {
            return;
        }
        var left = (float)Math.Exp(-dt / FlingMs);
        // The distance covered while the speed falls to `left` of what it was.
        var far = (float)FlingMs * (1 - left);
        _renderer.FeedScroll(_start.X, _start.Y, -_speed.X * far, -_speed.Y * far);
        _speed = (_speed.X * left, _speed.Y * left);
        _since = now;
        // Nothing scrolled any more: it is at the end.
        if (!_renderer.NeedsRedraw || !IsMoving)
        {
            _gesture = Gesture.None;
        }
    }

    // ---- what the check reads ----

    internal string Snapshot => _renderer.AccessibilitySnapshotJson(_doc);

    internal (float X, float Y) Center(string name, string value)
    {
        var (x, y) = _renderer.NodeRect(_doc.FindByAttribute(name, value)!.Value)!.Value.Center;
        return (x * _scale, y * _scale);
    }

    internal float Scrolled => _renderer.ScrollOffset(_doc.ElementById("items")!.Value)!.Value.Y;
}
