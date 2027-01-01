// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

#include "screen.hpp"

#include <algorithm>
#include <cmath>
#include <new>
#include <stdexcept>
#include <utility>

#include "jinn_kit.h" // the kit's stylesheet, icons and themes

namespace {

constexpr float SLOP = 10;             // CSS px a finger may wander and still tap
constexpr double PRESS_AFTER_MS = 90;  // a finger that rests this long presses
constexpr double FLING_MS = 325;       // time constant of a thrown list's speed
constexpr float SLOWEST = 0.05f;       // CSS px per ms below which it stops

const std::uint8_t *bytes(std::string_view s) { return reinterpret_cast<const std::uint8_t *>(s.data()); }

void ok(JinnStatus status, const char *what) {
  if (status == JINN_STATUS_OK) return;
  const std::uint8_t *why = nullptr;
  std::size_t len = 0;
  jinn_last_error_json(&why, &len);
  throw std::runtime_error(std::string(what) + ": " +
                           (why ? std::string(reinterpret_cast<const char *>(why), len) : ""));
}

void mem_ok(bool done) {
  if (!done) throw std::bad_alloc();
}

} // namespace

Screen::Screen(const std::vector<Font> &fonts, std::string theme, bool dark, std::filesystem::path file)
    : file_(file.string()), theme_(std::move(theme)), dark_(dark) {
  for (const auto &font : fonts) {
    std::uint32_t id = 0;
    ok(jinn_renderer_add_font(renderer_.get(), static_cast<const std::uint8_t *>(font.bytes), font.size, &id),
       "font");
  }
  ok(jinn_kit_install(renderer_.get()), "icons");
  book_read(book_.get(), file_.c_str());

  ok(jinn_ids_after(&ids_, doc_.get()), "ids");
  page_.reset(app_new(&ids_, nullptr, book_.get())); // the handlers in box.c receive the book
  mem_ok(page_ != nullptr);
  box_start(page(), book_.get());
  app_mount(page(), 0, 0);
  flush();
  const auto style = jinn_ids_next(&ids_), style_text = jinn_ids_next(&ids_);
  ok(jinn_kit_install_style(doc_.get(), app_root(page()), style, style_text), "stylesheet");
  apply_theme();
}

void Screen::apply_theme() {
  ok(jinn_kit_apply_theme(doc_.get(), app_root(page()), theme_.c_str(), dark_ ? "dark" : "light", nullptr),
     "theme");
  dirty_ = true;
}

void Screen::flush() {
  if (app_flush(page(), doc_.get(), nullptr) != JINN_STATUS_OK)
    throw std::runtime_error(std::string("flush: ") + app_flush_error(page()));
}

// ---- what the phone does ----

void Screen::set_viewport(std::uint32_t width, std::uint32_t height, float scale, const Insets &insets) {
  if (scale != scale_) ok(jinn_renderer_set_scale(renderer_.get(), scale), "scale");
  if (width != width_ || height != height_ || scale != scale_) dirty_ = true;
  width_ = width;
  height_ = height;
  scale_ = scale;
  if (insets.bottom > covered_) reveal_ = true;
  covered_ = insets.bottom;
  app_set_inset_top(page(), insets.top);
  app_set_inset_right(page(), insets.right);
  app_set_inset_bottom(page(), insets.bottom);
  app_set_inset_left(page(), insets.left);
}

void Screen::set_dark(bool dark) {
  if (std::exchange(dark_, dark) != dark) apply_theme();
}

// Jinn knows a pointer that presses and a wheel that scrolls; which of the two
// a finger means is decided here.
void Screen::touch(TouchPhase phase, float x, float y, double ms) {
  switch (phase) {
  case TouchPhase::Began:
    gesture_ = gesture_ == Gesture::Thrown ? Gesture::Caught : Gesture::Waiting;
    start_ = last_ = {x, y};
    since_ = last_ms_ = ms;
    speed_ = {};
    break;
  case TouchPhase::Moved: drag({x, y}, ms); break;
  case TouchPhase::Ended: {
    drag({x, y}, ms);
    if (gesture_ == Gesture::Waiting) press(ms);
    if (gesture_ == Gesture::Pressed) pointer(JINN_POINTER_PHASE_UP, ms);
    // A finger that rested before it lifted does not throw.
    const bool thrown = gesture_ == Gesture::Dragging && ms - last_ms_ < 60 && moving();
    since_ = ms;
    lift(thrown ? Gesture::Thrown : Gesture::None);
    break;
  }
  case TouchPhase::Cancelled:
    if (gesture_ == Gesture::Pressed) pointer(JINN_POINTER_PHASE_CANCEL, ms);
    lift(Gesture::None);
    break;
  }
}

void Screen::drag(Point to, double ms) {
  if (gesture_ == Gesture::None || gesture_ == Gesture::Thrown) return;
  if (gesture_ != Gesture::Dragging) {
    if (std::hypot(to.x - start_.x, to.y - start_.y) <= SLOP * scale_) return;
    // It drags after all: whatever it pressed is let go unused.
    if (gesture_ == Gesture::Pressed) pointer(JINN_POINTER_PHASE_CANCEL, ms);
    gesture_ = Gesture::Dragging;
  }
  const float dx = to.x - last_.x, dy = to.y - last_.y;
  if (dx == 0 && dy == 0) return;
  // The list follows the finger: up reveals what is further down.
  ok(jinn_renderer_feed_scroll(renderer_.get(), start_.x, start_.y, -dx, -dy), "scroll");
  if (const auto dt = static_cast<float>(ms - last_ms_); dt > 0)
    speed_ = {0.6f * dx / dt + 0.4f * speed_.x, 0.6f * dy / dt + 0.4f * speed_.y};
  last_ = to;
  last_ms_ = ms;
}

void Screen::press(double ms) {
  gesture_ = Gesture::Pressed;
  pointer(JINN_POINTER_PHASE_DOWN, ms);
}

// Always where the finger went down: a tap does not wander.
void Screen::pointer(JinnPointerPhase phase, double ms) {
  ok(jinn_renderer_feed_pointer_with(renderer_.get(), start_.x, start_.y, 0, phase, JinnModifiers{}, ms), "pointer");
}

// A finger does not hover: once it lifts, there is no pointer.
void Screen::lift(Gesture next) {
  ok(jinn_renderer_pointer_leave(renderer_.get()), "pointer");
  gesture_ = next;
}

bool Screen::moving() const { return std::hypot(speed_.x, speed_.y) > SLOWEST * scale_; }

// Moves a thrown list on, slower and slower.
void Screen::glide(double now) {
  const double dt = now - since_;
  if (gesture_ != Gesture::Thrown || dt <= 0) return;
  const auto left = static_cast<float>(std::exp(-dt / FLING_MS));
  // The distance covered while the speed falls to `left` of what it was.
  const float far = static_cast<float>(FLING_MS) * (1 - left);
  ok(jinn_renderer_feed_scroll(renderer_.get(), start_.x, start_.y, -speed_.x * far, -speed_.y * far), "scroll");
  speed_ = {speed_.x * left, speed_.y * left};
  since_ = now;
  // Nothing scrolled any more: it is at the end.
  if (!jinn_renderer_needs_redraw(renderer_.get()) || !moving()) gesture_ = Gesture::None;
}

void Screen::type(std::string_view text) {
  ok(jinn_renderer_feed_text(renderer_.get(), bytes(text), text.size()), "type");
}

void Screen::key(std::string_view name, double ms) {
  for (const auto phase : {JINN_KEY_PHASE_DOWN, JINN_KEY_PHASE_UP})
    ok(jinn_renderer_feed_key_at(renderer_.get(), bytes(name), name.size(), phase, JinnModifiers{}, false, ms), "key");
  if (name == "Enter" && keyboard_kind() != "multiline") ok(jinn_renderer_request_focus(renderer_.get(), doc_.get(), 0, 0), "focus");
}

// What the focused field takes ("text", "search", "multiline"...); empty when
// no field has the focus.
std::string Screen::keyboard_kind() {
  const std::uint8_t *state = nullptr;
  std::size_t len = 0;
  jinn_json_doc json;
  std::string kind;
  if (jinn_renderer_text_input_state_json(renderer_.get(), &state, &len) != JINN_STATUS_OK) return kind;
  if (jinn_json_parse(&json, state, len) == JINN_STATUS_OK)
    if (const auto *hint = jinn_json_get(&json.root, "hint")) kind = hint->string;
  jinn_json_free(&json);
  return kind;
}

bool Screen::wants_keyboard() { return !keyboard_kind().empty(); }

void Screen::go_back() {
  if (app_deleting(page())) app_on_keep(page(), book_.get());
  else app_on_back(page(), book_.get());
}

// ---- drawing ----

std::optional<double> Screen::update(double now, const std::function<void(const JinnFrame &)> &show) {
  const double wait = jinn_renderer_advance_time(renderer_.get(), now);
  if (gesture_ == Gesture::Waiting && now - since_ >= PRESS_AFTER_MS) press(now);
  glide(now);
  // An event can change the page, and a changed page can bring events.
  for (int round = 0; round < 8; round++) {
    const auto revision = jinn_document_revision(doc_.get());
    const std::uint8_t *event = nullptr;
    std::size_t len = 0;
    JinnStatus status;
    while ((status = jinn_renderer_poll_event_json(renderer_.get(), &event, &len)) == JINN_STATUS_OK)
      app_dispatch(page(), event, len); // runs the handlers in box.c
    if (status != JINN_STATUS_EMPTY) ok(status, "events");
    flush(); // one patch with everything that changed
    if (jinn_document_revision(doc_.get()) != revision || jinn_renderer_needs_redraw(renderer_.get())) dirty_ = true;
    if (!dirty_ || width_ == 0 || height_ == 0) break;
    dirty_ = false;
    JinnFrame frame{};
    ok(jinn_renderer_render(renderer_.get(), doc_.get(), width_, height_, &frame), "render");
    show(frame);
    std::uint64_t field = 0;
    if (std::exchange(reveal_, false) && jinn_renderer_focused(renderer_.get(), &field) == JINN_STATUS_OK && field) {
      const std::string where = "{\"node\":" + std::to_string(field) + ",\"align\":\"nearest\"}";
      jinn_renderer_scroll_into_view_json(renderer_.get(), bytes(where), where.size());
      dirty_ = true;
    }
  }
  if (gesture_ == Gesture::Thrown) return 0;
  if (gesture_ == Gesture::Waiting) return std::max(since_ + PRESS_AFTER_MS - now, 0.0);
  if (std::isnan(wait)) return std::nullopt;
  return wait;
}
