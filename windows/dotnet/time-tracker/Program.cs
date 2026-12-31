// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

// Time tracker: a desktop application with a window, in C#.
//
// Pick a client, say what you are doing and press Start; the clock runs until
// you press Stop, and the work becomes an entry you can correct, remove and
// copy as a timesheet. The entries are kept in a text file.
//
// Usage: time-tracker <timesheet-file> [--check]
//   --check plays a short session in the window and checks it; it starts
//   without entries and overwrites the file.

using System;
using System.IO;
using Jinn;

namespace TimeTracker;

static class Program
{
    // Windows needs a single-threaded apartment for a window; macOS and Linux
    // ignore the attribute.
    [STAThread]
    static int Main(string[] args)
    {
        var checking = args.Length == 2 && args[1] == "--check";
        if (args.Length != 1 && !checking)
        {
            Console.Error.WriteLine("usage: time-tracker <timesheet-file> [--check]");
            return 2;
        }
        try
        {
            using var tracker = new Tracker(args[0]);
            if (checking)
            {
                return new Check(tracker).Run() ? 0 : 1;
            }
            tracker.Run();
            return 0;
        }
        catch (Exception e) when (e is JinnException or IOException or UnauthorizedAccessException)
        {
            Console.Error.WriteLine($"time-tracker: {e.Message}");
            return 1;
        }
    }
}
