// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;

namespace StockCount;

/// <summary>One thing on a shelf: order more when fewer than <c>Keep</c> are left.</summary>
sealed class Item(string shelf, string name, string unit, int keep)
{
    public string Shelf => shelf;
    public string Name => name;
    public string Unit => unit;
    public int Keep => keep;

    /// <summary>Null until somebody has counted it; 0 means there is none left.</summary>
    public int? Counted { get; set; }

    /// <summary>How many to order, once it is counted.</summary>
    public int Short => Counted is { } n ? Math.Max(Keep - n, 0) : 0;

    public void More() => Counted = Math.Min((Counted ?? 0) + 1, 999);

    /// <summary>
    /// One less. Below none is "not counted", and below that is none again:
    /// an empty shelf takes one tap, and so does taking that tap back.
    /// </summary>
    public void Less() => Counted = Counted switch
    {
        null => 0,
        0 => null,
        { } n => n - 1,
    };
}

/// <summary>
/// The storeroom: what is on the shelves, how much of it was counted, and the
/// file that keeps the count. Nothing here knows about the screen.
/// </summary>
static class Stock
{
    public static List<Item> Storeroom() =>
    [
        new("Dry store", "Espresso beans", "1 kg bags", 8),
        new("Dry store", "Decaf beans", "1 kg bags", 2),
        new("Dry store", "Drinking chocolate", "2 kg tubs", 2),
        new("Dry store", "Breakfast tea", "boxes of 100", 3),
        new("Dry store", "Peppermint tea", "boxes of 50", 2),
        new("Dry store", "Caster sugar", "5 kg bags", 2),
        new("Dry store", "Sugar sticks", "boxes of 1000", 1),
        new("Dry store", "Plain flour", "10 kg sacks", 2),
        new("Dry store", "Rolled oats", "3 kg bags", 2),
        new("Dry store", "Vanilla syrup", "1 l bottles", 3),
        new("Fridge", "Whole milk", "2 l bottles", 12),
        new("Fridge", "Oat milk", "cartons", 10),
        new("Fridge", "Butter", "250 g packs", 6),
        new("Fridge", "Eggs", "trays of 30", 2),
        new("Fridge", "Cheddar", "1 kg blocks", 2),
        new("Fridge", "Orange juice", "1 l bottles", 6),
        new("Freezer", "Croissants", "boxes of 40", 3),
        new("Freezer", "Sourdough loaves", "loaves", 6),
        new("Freezer", "Mixed berries", "1 kg bags", 2),
        new("Freezer", "Ice cubes", "2 kg bags", 4),
        new("Under the counter", "Paper cups", "sleeves of 50", 10),
        new("Under the counter", "Cup lids", "sleeves of 100", 6),
        new("Under the counter", "Napkins", "packs of 500", 4),
        new("Under the counter", "Till rolls", "rolls", 5),
        new("Under the counter", "Washing-up liquid", "5 l bottles", 1),
        new("Under the counter", "Bin bags", "rolls of 20", 2),
    ];

    /// <summary>Reads a saved count into <paramref name="items"/>. No file yet is an empty count.</summary>
    public static void Load(string file, List<Item> items)
    {
        if (!File.Exists(file))
        {
            return;
        }
        foreach (var line in File.ReadLines(file))
        {
            var parts = line.Split('\t', 2);
            if (parts.Length == 2 && items.Find(i => i.Name == parts[1]) is { } item)
            {
                item.Counted = int.TryParse(parts[0], NumberStyles.None, CultureInfo.InvariantCulture, out var n) ? n : null;
            }
        }
    }

    /// <summary>
    /// Writes the count beside the old one, then replaces it, so that a phone
    /// that dies halfway keeps the old one.
    /// </summary>
    public static void Save(string file, List<Item> items)
    {
        var lines = items
            .Where(i => i.Counted is not null)
            .Select(i => string.Create(CultureInfo.InvariantCulture, $"{i.Counted}\t{i.Name}\n"));
        File.WriteAllText(file + ".new", string.Concat(lines));
        File.Move(file + ".new", file, overwrite: true);
    }
}
