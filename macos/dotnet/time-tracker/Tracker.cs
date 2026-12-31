// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using Jinn;

namespace TimeTracker;

/// <summary>
/// The application: its window, its state, and the patches that show it.
/// Jinn has no event loop and calls nothing back. <see cref="Turn"/> is the
/// whole loop: the window waits for the system and feeds input to the
/// renderer, the program handles the renderer's events and patches the
/// document, and one present shows the result.
/// </summary>
sealed class Tracker : IDisposable
{
    const long FiveMinutes = 5 * 60;

    /// <summary>An entry and the nodes of its row; <c>Time</c> is the text node that shows the time.</summary>
    internal sealed record Row(ulong Node, ulong Time, ulong Less, ulong More, ulong Remove)
    {
        public required Entry Entry { get; set; }
    }

    readonly string _file;
    readonly Window _window;
    readonly Renderer _renderer = new();
    readonly Document _doc;
    readonly Ids _ids; // every new node id: the library never picks ids
    readonly List<Row> _rows = [];
    readonly Stopwatch _watch = Stopwatch.StartNew();

    // The page's nodes that the program reads events from or writes to.
    readonly ulong _timer, _client, _work, _entries, _empty, _copy;
    // Text nodes, added to the elements the page leaves empty.
    readonly ulong _total, _clock, _toggle, _status;

    TimeSpan? _started;
    string _shownClock = "";

    public Tracker(string file)
    {
        _file = file;
        _window = new Window("Time tracker", 640, 560);
        _renderer.AddFont(File.ReadAllBytes(Beside("NotoSans-Regular.ttf")));
        _renderer.AddFont(File.ReadAllBytes(Beside("NotoSans-Bold.ttf")));
        Kit.InstallIcons(_renderer);
        // The kit's rules first, then the application's own.
        _renderer.BindStylesheet(Kit.Stylesheet());
        _renderer.BindStylesheet(File.ReadAllText(Beside("app.css")));

        _doc = Document.Parse(File.ReadAllText(Beside("page.xml")));
        _ids = new Ids(_doc.NextId);
        _timer = Node("timer");
        _client = Node("client");
        _work = Node("work");
        _entries = Node("entries");
        _empty = Node("empty");
        _copy = Node("copy");
        var patch = new Patch();
        _total = AddText(patch, Node("total"), "");
        _clock = AddText(patch, Node("clock"), "");
        _toggle = AddText(patch, Node("toggle"), "");
        _status = AddText(patch, Node("status"), "");
        _doc.Apply(patch);

        ApplyTheme();
        ShowRunning("");
        ShowEntries();
    }

    public void Dispose()
    {
        _window.Dispose();
        _doc.Dispose();
        _renderer.Dispose();
    }

    public void Run()
    {
        Load();
        // While a job runs, wake up to move the clock; otherwise sleep until
        // the user does something.
        while (Turn(IsRunning ? TimeSpan.FromMilliseconds(250) : null))
        {
        }
        Stop(); // closing the window ends a running job
    }

    /// <summary>
    /// One turn: show what changed, wait for something to happen, handle it.
    /// Returns false once the user closes the window.
    /// </summary>
    public bool Turn(TimeSpan? wait)
    {
        ShowClock();
        _window.Present(_renderer, _doc);
        var happened = _window.Poll(_renderer, _doc, wait);
        while (_renderer.PollEvent() is { } e)
        {
            Handle(e.Target, e.Kind);
        }
        if (happened.HasFlag(WindowEvents.Appearance))
        {
            ApplyTheme();
        }
        return !happened.HasFlag(WindowEvents.Close);
    }

    void Handle(ulong target, EventKind kind)
    {
        switch (kind)
        {
            // Start or Stop, or Enter in the text field.
            case EventKind.Submit when target == _timer && IsRunning:
                Stop();
                break;
            case EventKind.Submit when target == _timer:
                _started = Now;
                ShowRunning("");
                break;
            case EventKind.Input input when target == _work:
                Work = input.Value;
                break;
            case EventKind.Input input when target == _client:
                Choose(input.Value);
                break;
            case EventKind.Activate when target == _copy:
                _window.SetClipboard(Timesheet);
                ShowStatus("Timesheet copied. Paste it into an email or an invoice.");
                break;
            case EventKind.Activate:
                RowButton(target);
                break;
        }
    }

    // ---- what the user can do ----

    void Stop()
    {
        if (_started is not { } started)
        {
            return;
        }
        Add(new Entry(Client, Work == "" ? "Unnamed work" : Work, (long)(Now - started).TotalSeconds));
        _started = null;
        Work = "";
        // Writing the attribute replaces what the field shows.
        _doc.Apply(new Patch().SetAttribute(_work, "value", ""));
        ShowRunning("Entry added.");
        EntriesChanged();
    }

    /// <summary>The document says which option is chosen, so the program moves it.</summary>
    void Choose(string client)
    {
        if (client == Client)
        {
            return;
        }
        _doc.Apply(new Patch()
            .RemoveAttribute(Option(Client), "selected")
            .SetAttribute(Option(client), "selected", ""));
        Client = client;
    }

    void RowButton(ulong button)
    {
        var row = _rows.Find(r => button == r.Less || button == r.More || button == r.Remove);
        if (row is null)
        {
            return;
        }
        if (button == row.Remove)
        {
            _rows.Remove(row);
            _doc.Apply(new Patch().Remove(row.Node).SetText(_status, "Entry removed."));
        }
        else
        {
            var change = button == row.More ? FiveMinutes : -FiveMinutes;
            row.Entry = row.Entry with { Seconds = Math.Max(row.Entry.Seconds + change, 0) };
            _doc.Apply(new Patch().SetText(row.Time, Entry.FormatTime(row.Entry.Seconds)));
        }
        EntriesChanged();
    }

    // ---- the entries ----

    public void Load()
    {
        foreach (var entry in Entry.Load(_file))
        {
            Add(entry);
        }
        ShowEntries();
    }

    void EntriesChanged()
    {
        try
        {
            Entry.Save(_file, Entries);
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException)
        {
            ShowStatus($"The timesheet could not be saved: {e.Message}");
        }
        ShowEntries();
    }

    /// <summary>Adds an entry and its row.</summary>
    void Add(Entry entry)
    {
        var patch = new Patch();
        var row = AddElement(patch, _entries, "li", ("class", "entry"));
        var what = AddElement(patch, row, "div", ("class", "entry__what"));
        AddText(patch, AddElement(patch, what, "span"), entry.Work);
        AddText(patch, AddElement(patch, what, "span", ("class", "entry__client")), entry.Client);
        var less = AddButton(patch, row, "−5", $"5 minutes less for {entry.Work}");
        var time = AddText(patch, AddElement(patch, row, "span", ("class", "entry__time")), Entry.FormatTime(entry.Seconds));
        var more = AddButton(patch, row, "+5", $"5 minutes more for {entry.Work}");
        var remove = AddButton(patch, row, "Remove", $"Remove {entry.Work}");
        _doc.Apply(patch);
        _rows.Add(new Row(row, time, less, more, remove) { Entry = entry });
    }

    // ---- showing the state ----

    /// <summary>The total, the hint for an empty list, and whether there is anything to copy.</summary>
    void ShowEntries()
    {
        var patch = new Patch().SetText(_total, Entry.Total(Entries));
        SetFlag(patch, _empty, "hidden", _rows.Count > 0);
        SetFlag(patch, _copy, "disabled", _rows.Count == 0);
        _doc.Apply(patch);
    }

    static void SetFlag(Patch patch, ulong node, string name, bool on)
    {
        // Removing an attribute that is not there would fail the patch.
        patch.SetAttribute(node, name, "");
        if (!on)
        {
            patch.RemoveAttribute(node, name);
        }
    }

    void ShowRunning(string status) => _doc.Apply(new Patch()
        .SetAttribute(_timer, "class", IsRunning ? "timer is-running" : "timer")
        .SetText(_toggle, IsRunning ? "Stop" : "Start")
        .SetText(_status, status));

    void ShowStatus(string status) => _doc.Apply(new Patch().SetText(_status, status));

    /// <summary>Changes the document only when the clock reads differently.</summary>
    void ShowClock()
    {
        var s = _started is { } started ? (long)(Now - started).TotalSeconds : 0;
        var clock = $"{s / 3600}:{s / 60 % 60:00}:{s % 60:00}";
        if (clock != _shownClock)
        {
            _doc.Apply(new Patch().SetText(_clock, clock));
            _shownClock = clock;
        }
    }

    /// <summary>The kit's look for this platform, light or dark as the window is.</summary>
    void ApplyTheme() => Kit.ApplyTheme(_doc, Node("app"), "auto", _window.IsDark ? "dark" : "light");

    // ---- nodes ----

    static string Beside(string name) => Path.Combine(AppContext.BaseDirectory, name);

    ulong Node(string id) =>
        _doc.ElementById(id) ?? throw new InvalidDataException($"the page has no element with id=\"{id}\"");

    ulong Option(string client) =>
        _doc.FindByAttribute("value", client) ?? throw new InvalidDataException($"no client \"{client}\"");

    ulong AddElement(Patch patch, ulong parent, string tag, params ReadOnlySpan<(string Name, string Value)> attributes)
    {
        var id = _ids.Next();
        patch.CreateElement(id, tag);
        foreach (var (name, value) in attributes)
        {
            patch.SetAttribute(id, name, value);
        }
        patch.Append(parent, id);
        return id;
    }

    ulong AddText(Patch patch, ulong parent, string text)
    {
        var id = _ids.Next();
        patch.CreateText(id, text).Append(parent, id);
        return id;
    }

    ulong AddButton(Patch patch, ulong parent, string label, string description)
    {
        var id = AddElement(patch, parent, "button",
            ("type", "button"), ("class", "btn btn--plain btn--small"), ("aria-label", description));
        AddText(patch, id, label);
        return id;
    }

    // ---- what the check reads and does ----

    TimeSpan Now => _watch.Elapsed + Skipped;

    /// <summary>The check's clock runs ahead by this much.</summary>
    internal TimeSpan Skipped { get; set; }
    internal bool IsRunning => _started is not null;
    internal string Client { get; private set; } = "Harbour House";
    internal string Work { get; private set; } = "";
    internal string Clock => _shownClock;
    internal IReadOnlyList<Row> Rows => _rows;
    internal IReadOnlyCollection<Entry> Entries => [.. _rows.Select(r => r.Entry)];
    internal string Timesheet => Entry.Timesheet(Entries);
    internal Renderer Renderer => _renderer;
    internal double Scale => _window.Size.Scale;
    internal ulong Find(string id) => Node(id);

    /// <summary>Forgets the entries on the screen; the file keeps them.</summary>
    internal void Clear()
    {
        var patch = new Patch();
        _rows.ForEach(r => patch.Remove(r.Node));
        _rows.Clear();
        _doc.Apply(patch);
        ShowEntries();
    }
}
