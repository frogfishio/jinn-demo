// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT
//
// The check: counting sessions on a phone-sized screen, played through the
// calls the host makes. It runs on the Mac that builds the app; no phone needed.
//
// Usage: check <fonts-dir> <file>; the file is overwritten.

#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>

#include "screen.hpp"

namespace {

std::string read(const std::filesystem::path &file) {
  std::ifstream in(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

const std::uint8_t *bytes(std::string_view s) { return reinterpret_cast<const std::uint8_t *>(s.data()); }

} // namespace

struct Phone {
  std::string regular, bold;
  Screen screen;
  double now = 1000;
  int frames = 0;

  Phone(const std::filesystem::path &fonts, const std::filesystem::path &file)
      : regular(read(fonts / "NotoSans-Regular.ttf")), bold(read(fonts / "NotoSans-Bold.ttf")),
        screen({{regular.data(), regular.size()}, {bold.data(), bold.size()}}, "material", false, file) {
    screen.set_viewport(1080, 2160, 2.625f, Insets{24, 0, 16, 0});
    pass(16);
  }

  // Lets time pass; returns when the screen wants to be called again.
  std::optional<double> pass(double ms) {
    now += ms;
    return screen.update(now, [&](const JinnFrame &) { frames++; });
  }

  void touch(TouchPhase phase, float x, float y) {
    screen.touch(phase, x, y, now);
    pass(16);
  }

  std::uint64_t node(std::string_view id) {
    std::uint64_t found = 0;
    if (jinn_document_find_by_attribute(screen.doc_.get(), bytes("id"), 2, bytes(id), id.size(), &found) !=
        JINN_STATUS_OK)
      throw std::runtime_error("not on the page: " + std::string(id));
    return found;
  }

  std::pair<float, float> at(std::string_view id) {
    JinnRect box{};
    if (jinn_renderer_node_rect(screen.renderer_.get(), node(id), &box) != JINN_STATUS_OK)
      throw std::runtime_error("has no place: " + std::string(id));
    return {(box.x + box.w / 2) * screen.scale_, (box.y + box.h / 2) * screen.scale_};
  }

  void tap(std::string_view id) {
    const auto [x, y] = at(id);
    touch(TouchPhase::Began, x, y);
    touch(TouchPhase::Ended, x, y);
  }

  float scrolled() {
    float x = 0, y = 0;
    jinn_renderer_scroll_offset(screen.renderer_.get(), node("items"), &x, &y);
    return y;
  }

  // Whether the page says this, as a screen reader would find it.
  bool reads(std::string_view text) {
    const std::uint8_t *tree = nullptr;
    std::size_t len = 0;
    if (jinn_renderer_accessibility_snapshot_json(screen.renderer_.get(), screen.doc_.get(), &tree, &len) !=
        JINN_STATUS_OK)
      return false;
    return std::string_view(reinterpret_cast<const char *>(tree), len).find(text) != std::string_view::npos;
  }
};

int main(int argc, char **argv) {
  if (argc != 3) {
    std::cerr << "usage: check <fonts-dir> <file>\n";
    return 2;
  }
  const std::filesystem::path fonts = argv[1], file = argv[2];
  int failures = 0;
  const auto expect = [&](bool good, const char *what) {
    std::cout << (good ? "ok   " : "FAIL ") << what << '\n';
    failures += !good;
  };
  const auto fresh = [&] { std::filesystem::remove(file); };

  try {
    fresh();
    {
      Phone phone(fonts, file);
      expect(phone.reads("0 of 26 items counted"), "starts without a count");
      for (int i = 0; i < 3; i++) phone.tap("more-Espresso beans");
      phone.tap("less-Decaf beans");
      expect(phone.reads("2 of 26 items counted") && phone.reads("Order 5 · 1 kg bags") && phone.reads("To order 2"),
             "taps count, and what is short is to order");
      expect(read(file) == "3\tEspresso beans\n0\tDecaf beans\n", "the file keeps the count");
    }
    {
      Phone phone(fonts, file);
      expect(phone.reads("2 of 26 items counted"), "the app starts again with it");
      phone.tap("clear");
      expect(phone.reads("Clear the count?"), "a new count asks first");
      phone.tap("all");
      phone.tap("clear");
      expect(phone.reads("2 of 26 items counted"), "any other tap takes the question back");
      phone.tap("clear");
      expect(phone.reads("0 of 26 items counted") && read(file).empty(), "the second tap clears it");

      phone.tap("uncounted");
      phone.tap("more-Espresso beans");
      expect(phone.reads("To count 25") && phone.reads("Espresso beans"), "a counted row stays under the finger");
      phone.tap("uncounted");
      expect(!phone.reads("Espresso beans"), "until the filter is chosen again");
    }
    fresh();
    {
      Phone phone(fonts, file);
      expect(!phone.screen.wants_keyboard(), "starts without the keyboard");
      phone.tap("search");
      expect(phone.screen.wants_keyboard(), "the search brings it up");
      phone.screen.type("milkk");
      phone.pass(16);
      expect(phone.reads("No item here has that name."), "a search can find nothing");
      phone.screen.key("Backspace", phone.now);
      phone.pass(16);
      expect(phone.reads("Oat milk") && !phone.reads("Butter"), "or what has the name");
      phone.screen.key("Enter", phone.now);
      phone.pass(16);
      expect(!phone.screen.wants_keyboard() && !phone.reads("Butter"), "Enter puts the keyboard away");
    }
    {
      // It starts on a button, which must not count anything.
      Phone phone(fonts, file);
      auto [x, y] = phone.at("more-Sugar sticks");
      phone.touch(TouchPhase::Began, x, y);
      for (int i = 0; i < 6; i++) phone.touch(TouchPhase::Moved, x, y -= 60);
      const float dragged = phone.scrolled();
      expect(std::fabs(dragged - 360 / 2.625f) < 1, "the list follows the finger");
      phone.touch(TouchPhase::Ended, x, y);
      phone.pass(16);
      expect(phone.scrolled() > dragged, "and goes on when it is thrown");
      phone.touch(TouchPhase::Began, x, y);
      const float caught = phone.scrolled();
      phone.pass(200);
      phone.touch(TouchPhase::Ended, x, y);
      expect(phone.scrolled() == caught && phone.reads("0 of 26 items counted"), "a finger stops it and taps nothing");
      int turns = 0;
      while (phone.pass(16) && turns < 200) turns++;
      const int frames = phone.frames;
      phone.pass(1000);
      expect(turns < 200 && phone.frames == frames, "left alone, the screen rests");
    }
  } catch (const std::exception &e) {
    std::cout << "FAIL " << e.what() << '\n';
    failures++;
  }
  std::cout << (failures ? "FAILED\n" : "all checks passed\n");
  return failures ? 1 : 0;
}
