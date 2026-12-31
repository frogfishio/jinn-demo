// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

// A counting session on a phone-sized screen, played through the calls the
// host makes, on a clock of its own. No phone is needed.

using System;
using System.IO;
using StockCount;

var file = Path.Combine(Path.GetTempPath(), $"stock-count-{Environment.ProcessId}.txt");
var failed = 0;
void Check(string what, bool holds)
{
    Console.WriteLine($"{(holds ? "ok  " : "FAIL")} {what}");
    failed += holds ? 0 : 1;
}

try
{
    using (var phone = new Phone(file))
    {
        Check("starts with nothing counted", phone.Reads("0 of 26 items counted"));
        for (var i = 0; i < 3; i++)
        {
            phone.Tap("aria-label", "One more: Espresso beans");
        }
        phone.Tap("aria-label", "One less: Decaf beans");
        Check("two items are counted", phone.Reads("2 of 26 items counted"));
        Check("the row says what to order", phone.Reads("Order 5 · 1 kg bags") && phone.Reads("To order 2"));
        Check("the file keeps the count", File.ReadAllText(file) == "3\tEspresso beans\n0\tDecaf beans\n");
    }

    using (var phone = new Phone(file))
    {
        Check("the app starts again with the count", phone.Reads("2 of 26 items counted"));

        phone.Tap("id", "uncounted");
        Check("a filter hides counted items", !phone.Reads("Espresso beans") && phone.Reads("Drinking chocolate"));
        phone.Tap("aria-label", "One more: Drinking chocolate");
        Check("a row just counted stays", phone.Reads("To count 23") && phone.Reads("Drinking chocolate"));
        phone.Tap("aria-label", "One less: Drinking chocolate");
        phone.Tap("aria-label", "One less: Drinking chocolate");
        phone.Tap("id", "all");

        phone.Tap("id", "clear");
        Check("clearing asks first", phone.Reads("Clear the count?"));
        phone.Tap("id", "all");
        phone.Tap("id", "clear");
        Check("another tap forgets the question", phone.Reads("2 of 26 items counted"));
        phone.Tap("id", "clear");
        Check("the second tap clears", phone.Reads("0 of 26 items counted") && File.ReadAllText(file) == "");

        Check("no keyboard yet", !phone.Screen.WantsKeyboard);
        phone.Tap("id", "search");
        Check("the search field brings the keyboard", phone.Screen.WantsKeyboard);
        phone.Type("milkk");
        Check("a search can find nothing", phone.Reads("No item here has that name."));
        phone.Key("Backspace");
        Check("a search finds milk", phone.Reads("Oat milk") && !phone.Reads("Butter"));
        phone.Key("Enter");
        Check("Enter puts the keyboard away", !phone.Screen.WantsKeyboard && !phone.Reads("Butter"));
    }

    using (var phone = new Phone(file))
    {
        // It starts on a button, which must not count anything.
        var (x, y) = phone.Screen.Center("aria-label", "One more: Sugar sticks");
        phone.Touch(TouchPhase.Began, x, y);
        for (var i = 0; i < 6; i++)
        {
            phone.Touch(TouchPhase.Moved, x, y -= 60);
        }
        var dragged = phone.Screen.Scrolled;
        Check("the list follows the finger", Math.Abs(dragged - 360 / Phone.Scale) < 1);
        phone.Touch(TouchPhase.Ended, x, y);
        phone.Pass(16);
        Check("a thrown list goes on", phone.Screen.Scrolled > dragged);
        phone.Touch(TouchPhase.Began, x, y);
        var caught = phone.Screen.Scrolled;
        phone.Pass(200);
        phone.Touch(TouchPhase.Ended, x, y);
        Check("a finger stops it and counts nothing",
            phone.Screen.Scrolled == caught && phone.Reads("0 of 26 items counted"));
        var turns = 0;
        while (phone.Pass(16) is not null && turns < 200)
        {
            turns++;
        }
        var frames = phone.Frames;
        phone.Pass(1000);
        Check("then it rests, drawing nothing", turns < 200 && phone.Frames == frames);
    }
}
finally
{
    File.Delete(file);
}
Console.WriteLine(failed == 0 ? "all checks passed" : $"{failed} failed");
return failed == 0 ? 0 : 1;

/// <summary>A phone with a finger, a keyboard and a clock, but no glass.</summary>
sealed class Phone : IDisplay, IDisposable
{
    public const float Scale = 2.625f;
    uint[] _pixels = [];
    double _now = 1000;

    public Phone(string file)
    {
        Screen = new Screen("material", dark: false, file);
        Screen.SetViewport(1080, 2160, Scale, new Insets(24, 0, 16, 0));
        Pass(16);
    }

    public Screen Screen { get; }
    public int Frames { get; private set; }

    public void Dispose() => Screen.Dispose();

    Span<uint> IDisplay.Pixels(int width, int height) =>
        _pixels.Length == width * height ? _pixels : _pixels = new uint[width * height];

    void IDisplay.Show() => Frames++;

    /// <summary>Lets time pass; returns when the screen wants to be called again.</summary>
    public double? Pass(double ms) => Screen.Update(_now += ms, this);

    public void Touch(TouchPhase phase, float x, float y)
    {
        Screen.Touch(phase, x, y, _now);
        Pass(16);
    }

    public void Tap(string name, string value)
    {
        var (x, y) = Screen.Center(name, value);
        Touch(TouchPhase.Began, x, y);
        Touch(TouchPhase.Ended, x, y);
    }

    public void Type(string text)
    {
        Screen.Type(text);
        Pass(16);
    }

    public void Key(string key)
    {
        Screen.Key(key, _now);
        Pass(16);
    }

    /// <summary>Whether something visible on the page has this text.</summary>
    public bool Reads(string text) => Screen.Snapshot.Contains(text, StringComparison.Ordinal);
}
