// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

#include "stock.hpp"

#include <algorithm>
#include <fstream>
#include <system_error>

int Item::to_order() const { return counted ? std::max(keep - *counted, 0) : 0; }

void Item::more() { counted = std::min(counted.value_or(0) + 1, 999); }

void Item::less() {
  if (!counted) counted = 0;
  else if (*counted == 0) counted.reset();
  else --*counted;
}

std::vector<Item> storeroom() {
  struct Goods {
    const char *name, *unit;
    int keep;
  };
  static const struct {
    const char *name;
    std::vector<Goods> goods;
  } shelves[] = {
      {"Dry store",
       {{"Espresso beans", "1 kg bags", 8},
        {"Decaf beans", "1 kg bags", 2},
        {"Drinking chocolate", "2 kg tubs", 2},
        {"Breakfast tea", "boxes of 100", 3},
        {"Peppermint tea", "boxes of 50", 2},
        {"Caster sugar", "5 kg bags", 2},
        {"Sugar sticks", "boxes of 1000", 1},
        {"Plain flour", "10 kg sacks", 2},
        {"Rolled oats", "3 kg bags", 2},
        {"Vanilla syrup", "1 l bottles", 3}}},
      {"Fridge",
       {{"Whole milk", "2 l bottles", 12},
        {"Oat milk", "cartons", 10},
        {"Butter", "250 g packs", 6},
        {"Eggs", "trays of 30", 2},
        {"Cheddar", "1 kg blocks", 2},
        {"Orange juice", "1 l bottles", 6}}},
      {"Freezer",
       {{"Croissants", "boxes of 40", 3},
        {"Sourdough loaves", "loaves", 6},
        {"Mixed berries", "1 kg bags", 2},
        {"Ice cubes", "2 kg bags", 4}}},
      {"Under the counter",
       {{"Paper cups", "sleeves of 50", 10},
        {"Cup lids", "sleeves of 100", 6},
        {"Napkins", "packs of 500", 4},
        {"Till rolls", "rolls", 5},
        {"Washing-up liquid", "5 l bottles", 1},
        {"Bin bags", "rolls of 20", 2}}},
  };
  std::vector<Item> items;
  for (const auto &shelf : shelves)
    for (const auto &g : shelf.goods) items.push_back({shelf.name, g.name, g.unit, g.keep, {}});
  return items;
}

bool load(const std::filesystem::path &file, std::vector<Item> &items) {
  std::error_code error;
  if (!std::filesystem::exists(file, error)) return !error;
  std::ifstream in(file, std::ios::binary);
  if (!in) return false;
  // One line per counted item: the count, a tab and the name.
  int count = 0;
  for (std::string name; in >> count && in.ignore() && std::getline(in, name);)
    for (auto &item : items)
      if (item.name == name) item.counted = count;
  return !in.bad();
}

bool save(const std::filesystem::path &file, const std::vector<Item> &items) {
  auto fresh = file;
  fresh += ".new";
  std::ofstream out(fresh, std::ios::binary);
  for (const auto &item : items)
    if (item.counted) out << *item.counted << '\t' << item.name << '\n';
  out.close();
  std::error_code error;
  if (!out.fail()) std::filesystem::rename(fresh, file, error);
  return !out.fail() && !error;
}
