// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;

namespace TimeTracker;

/// <summary>What was worked on. Nothing here knows about the screen.</summary>
sealed record Entry(string Client, string Work, long Seconds)
{
    /// <summary><c>"1 h 05 min"</c>.</summary>
    public static string FormatTime(long seconds) => $"{seconds / 3600} h {seconds / 60 % 60:00} min";

    public static string Total(IEnumerable<Entry> entries) => FormatTime(entries.Sum(e => e.Seconds));

    /// <summary>The timesheet as text, for an email or an invoice.</summary>
    public static string Timesheet(IReadOnlyCollection<Entry> entries) =>
        string.Concat(entries.Select(e => $"{FormatTime(e.Seconds)}  {e.Client}: {e.Work}\n"))
        + $"Total {Total(entries)}\n";

    /// <summary>One line per entry: seconds, client and work, separated by tabs.</summary>
    public static void Save(string path, IEnumerable<Entry> entries) =>
        File.WriteAllText(path, string.Concat(entries.Select(e => $"{e.Seconds}\t{e.Client}\t{e.Work}\n")));

    /// <summary>The entries in the file; none when there is no file yet.</summary>
    public static List<Entry> Load(string path)
    {
        var entries = new List<Entry>();
        if (!File.Exists(path))
        {
            return entries;
        }
        foreach (var line in File.ReadLines(path))
        {
            var fields = line.Split('\t', 3);
            if (fields.Length == 3 && long.TryParse(fields[0], out var seconds))
            {
                entries.Add(new Entry(fields[1], fields[2], seconds));
            }
        }
        return entries;
    }
}
