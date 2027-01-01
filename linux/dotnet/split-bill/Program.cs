// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT
using System;
using System.IO;
using Jinn;

static class Program
{
    // The application: work out what each person pays.
    static string Split(string total, string tip, string people)
    {
        var valid = decimal.TryParse(total, out var amount) && amount is >= 0 and < 1_000_000_000;
        return valid ? $"{amount * (100 + int.Parse(tip)) / 100 / int.Parse(people):F2}" : "?";
    }

    [STAThread] // Windows needs this before it opens a window.
    static void Main()
    {
        // The renderer, with the fonts, icons and style that come with Jinn.
        using var renderer = new Renderer();
        renderer.AddFont(File.ReadAllBytes(Beside("NotoSans-Regular.ttf")));
        renderer.AddFont(File.ReadAllBytes(Beside("NotoSans-Bold.ttf")));
        Kit.InstallIcons(renderer);

        renderer.BindStylesheet(Kit.Stylesheet());
        renderer.BindStylesheet(File.ReadAllText(Beside("app.css")));

        // The page: the elements the program listens to, and the texts it changes.
        using var page = Document.Parse(File.ReadAllText(Beside("page.xml")));
        var root = page.Root!.Value;
        var ids = new Ids(page.NextId);
        var totalField = Element(page, "total");
        var tipSlider = Element(page, "tip");
        var peopleSlider = Element(page, "people");
        var tipText = AddText(page, ids, "tip-label");
        var peopleText = AddText(page, ids, "people-label");
        var eachText = AddText(page, ids, "each");

        // What the program remembers.
        string total = "84.50", tip = "10", people = "3";

        using var window = new Window("Split the bill", 380, 430);
        FollowSystem(window, page, root);

        // The loop is yours: work out, draw, wait, and handle what happened.
        while (true)
        {
            page.Apply(new Patch()
                .SetText(tipText, $"Tip: {tip}%")
                .SetText(peopleText, $"People: {people}")
                .SetText(eachText, Split(total, tip, people)));

            window.Present(renderer, page);
            var happened = window.Poll(renderer, page);
            while (renderer.PollEvent() is { } e)
            {
                if (e.Kind is not EventKind.Input input) continue;
                if (e.Target == totalField) total = input.Value;
                if (e.Target == tipSlider) tip = input.Value;
                if (e.Target == peopleSlider) people = input.Value;
            }
            if (happened.HasFlag(WindowEvents.Appearance)) FollowSystem(window, page, root);
            if (happened.HasFlag(WindowEvents.Close)) return;
        }
    }

    static ulong Element(Document page, string id) =>
        page.ElementById(id) ?? throw new InvalidDataException($"no {id} in page.xml");

    // An empty text inside an element of the page, for the program to fill.
    static ulong AddText(Document page, Ids ids, string inside)
    {
        var text = ids.Next();
        page.Apply(new Patch().CreateText(text, "").Append(Element(page, inside), text));
        return text;
    }

    // The system's own look, light or dark as the window is.
    static void FollowSystem(Window window, Document page, ulong root) =>
        Kit.ApplyTheme(page, root, "auto", window.IsDark ? "dark" : "light");

    static string Beside(string file) => Path.Combine(AppContext.BaseDirectory, file);
}
