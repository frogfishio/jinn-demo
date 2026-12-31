// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using Jinn;

namespace StockCount;

/// <summary>
/// The page: the storeroom shown in a document, and what the user can do.
/// Events come in, patches go out; the renderer and the phone are elsewhere.
/// </summary>
sealed class Page
{
    enum Filter
    {
        All,
        Uncounted,
        ToOrder,
    }

    /// <summary>An item and the nodes of its row; <c>DetailText</c> and <c>Count</c> are text nodes.</summary>
    sealed record Row(Item Item, ulong Node, ulong Detail, ulong DetailText, ulong Count, ulong Less, ulong More)
    {
        public bool Hidden { get; set; }
    }

    readonly Document _doc;
    readonly Ids _ids; // every new node id: the library never picks ids
    readonly string _file;
    readonly List<Item> _items = Stock.Storeroom();
    readonly List<Row> _rows = [];
    readonly Dictionary<string, ulong> _shelves = [];

    // The page's nodes that the program reads events from or writes to.
    readonly ulong _clear, _progress, _progressFill, _search, _list, _empty;
    readonly (Filter Filter, ulong Chip, ulong Text)[] _filters;
    // Text nodes, added to the elements the page leaves empty.
    readonly ulong _clearText, _progressText, _emptyText;

    Filter _filter = Filter.All;
    string _query = "";
    /// <summary>"New count" was pressed once; pressing it again clears the count.</summary>
    bool _sure;
    /// <summary>Why the count is not on disk, if it is not.</summary>
    string? _trouble;

    public Page(Document doc, string file)
    {
        _doc = doc;
        _file = file;
        _ids = new Ids(doc.NextId);
        try
        {
            Stock.Load(file, _items);
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException)
        {
            _trouble = $"The last count could not be read: {e.Message}";
        }

        Root = Node("app");
        _clear = Node("clear");
        _progress = Node("progress");
        _progressFill = Node("progress-fill");
        _search = Node("search");
        _list = Node("items");
        _empty = Node("empty");
        var patch = new Patch();
        _clearText = AddText(patch, _clear, "");
        _progressText = AddText(patch, Node("progress-text"), "");
        _emptyText = AddText(patch, _empty, "");
        _filters =
        [
            (Filter.All, Node("all"), AddText(patch, Node("all-text"), "")),
            (Filter.Uncounted, Node("uncounted"), AddText(patch, Node("uncounted-text"), "")),
            (Filter.ToOrder, Node("order"), AddText(patch, Node("order-text"), "")),
        ];
        foreach (var item in _items)
        {
            if (!_shelves.ContainsKey(item.Shelf))
            {
                var shelf = AddElement(patch, _list, "li", ("class", "stock__shelf"));
                AddText(patch, shelf, item.Shelf);
                _shelves[item.Shelf] = shelf;
            }
            _rows.Add(AddRow(patch, item));
        }
        _doc.Apply(patch);
        _rows.ForEach(ShowItem);
        ShowHeader();
        ShowList();
    }

    public ulong Root { get; }

    public void Handle(ulong target, EventKind kind)
    {
        switch (kind)
        {
            case EventKind.Input input when target == _search:
                _query = input.Value.Trim();
                ShowList();
                break;
            case EventKind.Activate:
                Press(target);
                break;
        }
    }

    void Press(ulong button)
    {
        var wasSure = _sure;
        _sure = false;
        if (button == _clear && wasSure)
        {
            Clear();
        }
        else if (button == _clear)
        {
            _sure = true;
        }
        else if (Array.Find(_filters, f => f.Chip == button) is { Chip: not 0 } chosen)
        {
            _filter = chosen.Filter;
            ShowList();
        }
        else if (_rows.Find(r => r.Less == button || r.More == button) is { } row)
        {
            if (button == row.More)
            {
                row.Item.More();
            }
            else
            {
                row.Item.Less();
            }
            Save();
            // The row stays where it is, whatever the filter: it must not
            // jump out from under the finger that is counting.
            ShowItem(row);
        }
        ShowHeader();
    }

    void Clear()
    {
        foreach (var row in _rows.Where(r => r.Item.Counted is not null))
        {
            row.Item.Counted = null;
            ShowItem(row);
        }
        Save();
        ShowList();
    }

    void Save()
    {
        try
        {
            Stock.Save(_file, _items);
            _trouble = null;
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException)
        {
            _trouble = $"The count could not be saved: {e.Message}";
        }
    }

    // ---- showing the state ----

    void ShowItem(Row row)
    {
        var item = row.Item;
        var order = item.Short > 0;
        _doc.Apply(new Patch()
            .SetText(row.Count, item.Counted is { } n ? $"{n}" : "–")
            .SetAttribute(row.Detail, "class", order ? "item__detail item__detail--order" : "item__detail")
            .SetText(row.DetailText, order ? $"Order {item.Short} · {item.Unit}" : $"{item.Unit} · keep {item.Keep}"));
    }

    void ShowHeader()
    {
        var all = _items.Count;
        var counted = _items.Count(i => i.Counted is not null);
        var percent = counted * 100 / all;
        var patch = new Patch()
            .SetText(_progressText, _trouble
                ?? (counted == all ? $"All {all} items counted" : $"{counted} of {all} items counted"))
            .SetAttribute(_progress, "aria-valuenow", $"{percent}")
            .SetAttribute(_progressFill, "style", $"width: {percent}%")
            .SetText(_clearText, _sure ? "Clear the count?" : "New count");
        SetFlag(patch, _clear, "disabled", counted == 0);
        foreach (var (filter, chip, text) in _filters)
        {
            var on = filter == _filter;
            patch
                .SetAttribute(chip, "class", on ? "chip chip--on" : "chip")
                .SetAttribute(chip, "aria-pressed", on ? "true" : "false")
                .SetText(text, filter switch
                {
                    Filter.All => $"All {all}",
                    Filter.Uncounted => $"To count {all - counted}",
                    _ => $"To order {_items.Count(i => i.Short > 0)}",
                });
        }
        _doc.Apply(patch);
    }

    /// <summary>Chooses the rows again: after a filter or an edit of the search.</summary>
    void ShowList()
    {
        var patch = new Patch();
        foreach (var row in _rows)
        {
            var wanted = _filter switch
            {
                Filter.All => true,
                Filter.Uncounted => row.Item.Counted is null,
                _ => row.Item.Short > 0,
            } && row.Item.Name.Contains(_query, StringComparison.OrdinalIgnoreCase);
            if (row.Hidden == wanted)
            {
                row.Hidden = !wanted;
                SetFlag(patch, row.Node, "hidden", row.Hidden);
            }
        }
        foreach (var (name, node) in _shelves)
        {
            SetFlag(patch, node, "hidden", _rows.TrueForAll(r => r.Hidden || r.Item.Shelf != name));
        }
        SetFlag(patch, _empty, "hidden", _rows.Exists(r => !r.Hidden));
        patch.SetText(_emptyText,
            _query != "" ? "No item here has that name."
            : _filter == Filter.ToOrder ? "Nothing to order so far."
            : "Everything is counted.");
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

    // ---- nodes ----

    ulong Node(string id) =>
        _doc.ElementById(id) ?? throw new InvalidDataException($"the page has no element with id=\"{id}\"");

    Row AddRow(Patch patch, Item item)
    {
        var row = AddElement(patch, _list, "li", ("class", "item"));
        var what = AddElement(patch, row, "div", ("class", "item__what"));
        AddText(patch, AddElement(patch, what, "span", ("class", "item__name")), item.Name);
        var detail = AddElement(patch, what, "span", ("class", "item__detail"));
        var detailText = AddText(patch, detail, "");
        var less = AddButton(patch, row, "−", $"One less: {item.Name}");
        var count = AddText(patch, AddElement(patch, row, "span", ("class", "item__count")), "");
        var more = AddButton(patch, row, "+", $"One more: {item.Name}");
        return new Row(item, row, detail, detailText, count, less, more);
    }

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
        var id = AddElement(patch, parent, "button", ("type", "button"), ("class", "btn"), ("aria-label", description));
        AddText(patch, id, label);
        return id;
    }
}
