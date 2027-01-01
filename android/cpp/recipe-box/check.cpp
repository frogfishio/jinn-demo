// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT
//
// The check: cooking and shopping on a phone-sized screen, played through the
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

  float top_of(std::string_view id) {
    JinnRect box{};
    return jinn_renderer_node_rect(screen.renderer_.get(), node(id), &box) == JINN_STATUS_OK ? box.y : -1;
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

  try {
    std::filesystem::remove(file);
    {
      Phone phone(fonts, file);
      expect(phone.reads("Chickpea curry") && !phone.screen.can_go_back(), "starts with the list");
      phone.tap("card-3");
      phone.tap("serves-increase");
      phone.tap("serves-increase");
      expect(phone.reads("1.2 kg") && !phone.reads("Buttermilk"), "a tap opens a recipe, for six people");

      const float before = phone.top_of("serves");
      phone.touch(TouchPhase::Began, 500, 1500);
      for (int i = 1; i <= 6; i++) phone.touch(TouchPhase::Moved, 500, 1500.0f - 60 * i);
      expect(std::fabs(before - phone.top_of("serves") - 360 / 2.625f) < 1, "it follows the finger");
      phone.touch(TouchPhase::Ended, 500, 1140);
      int turns = 0;
      while (phone.pass(16) && turns < 200) turns++;
      const int frames = phone.frames;
      phone.pass(1000);
      expect(turns < 200 && phone.frames == frames, "glides on, and rests");
      phone.tap("delete");
      const bool asked = phone.reads("Delete this recipe?");
      phone.screen.go_back();
      phone.pass(16);
      expect(asked && !phone.reads("Delete this recipe?") && phone.reads("1.2 kg"), "Back closes the question first");
      phone.screen.go_back();
      phone.pass(16);
      expect(phone.reads("Buttermilk") && !phone.screen.can_go_back(), "Back returns to the list");
    }
    {
      Phone phone(fonts, file);
      phone.tap("query");
      expect(phone.screen.wants_keyboard(), "the search brings up the keyboard");
      phone.screen.type("limee");
      phone.pass(16);
      expect(phone.reads("No recipe here matches."), "it can find nothing");
      for (int i = 0; i < 5; i++) phone.screen.key("Backspace", phone.now);
      phone.screen.type("lemon");
      phone.screen.key("Enter", phone.now);
      phone.pass(16);
      expect(phone.reads("Summer salad") && !phone.reads("curry") && !phone.screen.wants_keyboard(),
             "or an ingredient, and Enter puts the keyboard away");
    }
    {
      Phone phone(fonts, file);
      phone.tap("new");
      phone.tap("new-title");
      phone.screen.type("Toast");
      phone.tap("new-ingredients");
      phone.screen.type("2 slice of bread");
      phone.screen.key("Enter", phone.now);
      phone.screen.type("butter");
      phone.pass(16);
      expect(phone.screen.wants_keyboard(), "Enter starts a line in a long field");
      phone.tap("new-steps");
      phone.screen.set_viewport(1080, 2160, 2.625f, Insets{24, 0, 330, 0}); // the keyboard
      phone.pass(16);
      const float top = phone.top_of("new-steps");
      expect(top >= 24 && top < 2160 / 2.625f - 330, "the keyboard does not hide the field");
      phone.screen.set_viewport(1080, 2160, 2.625f, Insets{24, 0, 16, 0});
      phone.pass(16);
      phone.tap("save");
      expect(phone.reads("slice of bread") && read(file).find("= Toast\n") != std::string::npos, "a recipe is kept");
    }
    expect(Phone(fonts, file).reads("Toast"), "and there the next time");
  } catch (const std::exception &e) {
    std::cout << "FAIL " << e.what() << '\n';
    failures++;
  }
  std::cout << (failures ? "FAILED\n" : "all checks passed\n");
  return failures ? 1 : 0;
}
