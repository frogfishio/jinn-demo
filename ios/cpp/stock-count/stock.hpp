// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT
//
// The storeroom: what is on the shelves, how much of it was counted, and the
// file that keeps the count. Nothing here knows about the screen.
#ifndef STOCK_HPP
#define STOCK_HPP

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

struct Item {
  std::string shelf, name, unit;
  int keep; // order more when fewer than this are left
  std::optional<int> counted; // empty until somebody counted it; 0: none left

  int to_order() const; // once it is counted
  void more();
  // One less. Below none is "not counted", and below that is none again: an
  // empty shelf takes one tap, and so does taking that tap back.
  void less();
};

std::vector<Item> storeroom();

// Reads a saved count into `items`. No file yet is an empty count.
bool load(const std::filesystem::path &file, std::vector<Item> &items);

// Writes the count beside the old one, then replaces it, so that a phone that
// dies halfway keeps the old one.
bool save(const std::filesystem::path &file, const std::vector<Item> &items);

#endif
