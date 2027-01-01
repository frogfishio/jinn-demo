// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT
//
// The page on a phone's screen: fonts, theme, safe areas, touch, typing and
// drawing. The host tells it what the phone does and shows the frames. Nothing
// here belongs to one platform, or knows about recipes: that is in box.c.
//
// Failures are exceptions. The host catches them: the systems' own code, which
// calls the host, is not C++ and must not see one.
#ifndef SCREEN_HPP
#define SCREEN_HPP

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "box.h" // the application, in C

// Jinn's interface is C; unique_ptrs hold its handles.
template <auto Free> struct Deleter {
  template <class T> void operator()(T *p) const { Free(p); }
};
using Renderer = std::unique_ptr<JinnRenderer, Deleter<jinn_renderer_free>>;
using Document = std::unique_ptr<JinnDocument, Deleter<jinn_document_free>>;
using Page = std::unique_ptr<app, Deleter<app_free>>;

struct Font {
  const void *bytes;
  std::size_t size;
};

enum class TouchPhase { Began, Moved, Ended, Cancelled };

// What the system covers at each edge, in CSS px.
struct Insets {
  double top = 0, right = 0, bottom = 0, left = 0;
};

class Screen {
public:
  // `fonts`: the first is the default family. `theme`: a kit theme. `file`:
  // where the recipes are kept.
  Screen(const std::vector<Font> &fonts, std::string theme, bool dark, std::filesystem::path file);

  // The page's handlers hold a pointer to this object: it stays where it is.
  Screen(const Screen &) = delete;
  Screen &operator=(const Screen &) = delete;

  // ---- what the phone does ----

  // The whole screen in device px, and device px per CSS px.
  void set_viewport(std::uint32_t width, std::uint32_t height, float scale, const Insets &insets);
  void set_dark(bool dark);
  // The one finger that counts, in device px, at a monotonic time in ms.
  void touch(TouchPhase phase, float x, float y, double ms);
  void type(std::string_view text);
  // A key that is not text, by its DOM name: "Backspace", "Enter". Enter puts
  // the keyboard away, except in a field of several lines.
  void key(std::string_view name, double ms);
  // Whether a text field has the focus, so the keyboard should be up.
  bool wants_keyboard();
  // Android's Back: closes the question, or goes from a recipe to the list.
  bool can_go_back() const { return app_open(page_.get()); }
  void go_back();

  // Brings the page up to `now` and draws it if it looks different. `show`
  // gets each new frame. Returns after how many ms to call again if nothing
  // happens; empty means never.
  std::optional<double> update(double now, const std::function<void(const JinnFrame &)> &show);

private:
  friend struct Phone; // the check

  // What the finger is doing.
  enum class Gesture {
    None,
    Waiting, // down, not yet known whether it taps or drags
    Pressed,
    Dragging,
    Caught, // it stopped a thrown list; it can drag, but does not tap
    Thrown, // lifted; the list goes on by itself
  };
  struct Point {
    float x = 0, y = 0;
  };

  app *page() const { return page_.get(); }
  void apply_theme();
  void flush();
  std::string keyboard_kind();

  void drag(Point to, double ms);
  void press(double ms);
  void pointer(JinnPointerPhase phase, double ms);
  void lift(Gesture next);
  bool moving() const;
  void glide(double now);

  std::unique_ptr<Book> book_ = std::make_unique<Book>();
  std::string file_; // the book points to it

  Renderer renderer_{jinn_renderer_new()};
  Document doc_{jinn_document_new()};
  jinn_ids ids_{};
  Page page_;
  std::string theme_;
  bool dark_;
  bool dirty_ = true;
  std::uint32_t width_ = 0, height_ = 0;
  float scale_ = 1;
  double covered_ = 0; // the bottom inset
  bool reveal_ = false; // the keyboard came up: keep the field in view

  Gesture gesture_ = Gesture::None;
  Point start_, last_; // device px
  Point speed_;        // device px per ms, the way the finger moves
  double since_ = 0;   // Waiting: when it went down. Thrown: last moved on.
  double last_ms_ = 0;
};

#endif
