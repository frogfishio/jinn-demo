// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

using System;
using System.IO;
using System.Linq;

namespace TimeTracker;

/// <summary><c>--check</c>: a session played in the window, at the places where the page laid its controls out.</summary>
sealed class Check(Tracker t)
{
    int _failures;

    void Expect(bool good, string what)
    {
        Console.WriteLine($"{(good ? "ok  " : "FAIL")} {what}");
        _failures += good ? 0 : 1;
    }

    void Settle()
    {
        for (var i = 0; i < 4; i++)
        {
            t.Turn(TimeSpan.FromMilliseconds(10));
        }
    }

    void Click(string id) => Click(t.Find(id));

    void Click(ulong node)
    {
        var box = t.Renderer.NodeRect(node) ?? throw new InvalidDataException("nothing to click");
        // Boxes are in CSS px, fed input in device px.
        var scale = (float)t.Scale;
        t.Renderer.Click(box.Center.X * scale, box.Center.Y * scale);
        Settle();
    }

    void Press(string key)
    {
        t.Renderer.PressKey(key);
        Settle();
    }

    void Type(string text)
    {
        t.Renderer.FeedText(text);
        Settle();
    }

    /// <summary>Plays the session; true when every check passed.</summary>
    public bool Run()
    {
        Settle();
        Expect(t.Rows.Count == 0, "starts without entries");

        Click("work");
        Type("Sketch the booking page");
        Press("Enter");
        Expect(t.IsRunning, "Enter starts the clock");
        t.Skipped += TimeSpan.FromMinutes(25);
        Settle();
        Expect(t.Clock.StartsWith("0:25:0", StringComparison.Ordinal), "the clock shows 25 minutes");
        Click("toggle");
        Expect(!t.IsRunning && t.Rows.Count == 1, "Stop adds an entry");
        Expect(t.Work == "", "and clears the field");

        Click("client");
        Press("ArrowDown");
        Press("Enter");
        Expect(t.Client == "Northwind Studio", "another client is chosen");
        Click("work");
        Type("Call about the invoices");
        Click("toggle");
        t.Skipped += TimeSpan.FromMinutes(10);
        Click("toggle");
        Click(t.Rows[1].More);
        Expect(Entry.Total(t.Entries) == "0 h 40 min", "5 minutes more: 40 minutes in all");
        Click(t.Rows[0].Remove);
        Expect(t.Rows.Count == 1, "an entry is removed");

        t.Clear();
        t.Load(); // what the program would find when it starts again
        Expect(t.Entries.FirstOrDefault() is { Client: "Northwind Studio", Work: "Call about the invoices" },
            "the file keeps the entry");
        Expect(t.Timesheet == "0 h 15 min  Northwind Studio: Call about the invoices\nTotal 0 h 15 min\n",
            "the timesheet reads right");
        Console.WriteLine(_failures == 0 ? "all checks passed" : "FAILED");
        return _failures == 0;
    }
}
