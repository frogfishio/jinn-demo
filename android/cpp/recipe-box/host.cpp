// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT
//
// The Android host: a NativeActivity in C++, with no Java source.
//
// android_native_app_glue runs android_main on a thread of its own and hands
// it the activity's commands and input through a looper; everything here
// happens on that thread. The host gives the screen the window's size, the
// density, what the bars and the keyboard cover, night mode, one finger and
// the keys, and copies each frame into the window.
//
// What NativeActivity has no C function for (insets, night mode, the on-screen
// keyboard, characters of keys) is asked of the Java objects through JNI.

#include <android/configuration.h>
#include <android/log.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>
#include <jni.h>

#include <algorithm>
#include <cmath>
#include <ctime>
#include <string>
#include <string_view>

#include "screen.hpp"

namespace {

constexpr const char *TAG = "recipe-box";

double now_ms() {
  timespec t{};
  clock_gettime(CLOCK_MONOTONIC, &t); // the clock of the input events
  return static_cast<double>(t.tv_sec) * 1000 + static_cast<double>(t.tv_nsec) / 1e6;
}

// ---- Java ----

// The Java objects a call makes, freed together at the end of a scope. A Java
// exception makes the result 0 or null and is forgotten: every use below has a
// sensible answer without it.
class Java {
public:
  explicit Java(JNIEnv *env) : env_(env) { env_->PushLocalFrame(32); }
  ~Java() { env_->PopLocalFrame(nullptr); }
  Java(const Java &) = delete;
  Java &operator=(const Java &) = delete;

  template <class... Args> jobject object(jobject on, const char *name, const char *signature, Args... args) {
    if (!on) return nullptr;
    const auto method = find(env_->GetObjectClass(on), name, signature);
    return method ? checked(env_->CallObjectMethod(on, method, args...)) : nullptr;
  }
  template <class... Args> jint number(jobject on, const char *name, const char *signature, Args... args) {
    if (!on) return 0;
    const auto method = find(env_->GetObjectClass(on), name, signature);
    return method ? checked(env_->CallIntMethod(on, method, args...)) : 0;
  }
  template <class... Args> void call(jobject on, const char *name, const char *signature, Args... args) {
    if (!on) return;
    if (const auto method = find(env_->GetObjectClass(on), name, signature)) {
      env_->CallVoidMethod(on, method, args...);
      checked(0);
    }
  }
  template <class... Args> void ask(jobject on, const char *name, const char *signature, Args... args) {
    if (!on) return;
    if (const auto method = find(env_->GetObjectClass(on), name, signature)) {
      env_->CallBooleanMethod(on, method, args...);
      checked(0);
    }
  }
  jint field(jobject on, const char *name) {
    if (!on) return 0;
    const auto id = checked(env_->GetFieldID(env_->GetObjectClass(on), name, "I"));
    return id ? env_->GetIntField(on, id) : 0;
  }
  jint number_of(const char *type, const char *name) { // a static method without arguments
    const auto owner = checked(env_->FindClass(type));
    const auto method = owner ? checked(env_->GetStaticMethodID(owner, name, "()I")) : nullptr;
    return method ? checked(env_->CallStaticIntMethod(owner, method)) : 0;
  }
  jobject key_event(jint action, jint code) {
    const auto type = checked(env_->FindClass("android/view/KeyEvent"));
    const auto make = type ? find(type, "<init>", "(II)V") : nullptr;
    return make ? checked(env_->NewObject(type, make, action, code)) : nullptr;
  }
  jstring string(const char *s) { return env_->NewStringUTF(s); }

private:
  jmethodID find(jclass type, const char *name, const char *signature) {
    return checked(env_->GetMethodID(type, name, signature));
  }
  template <class T> T checked(T result) {
    if (!env_->ExceptionCheck()) return result;
    env_->ExceptionClear();
    return T{};
  }

  JNIEnv *env_;
};

std::string utf8(int c) {
  std::string out;
  const auto put = [&](int byte) { out += static_cast<char>(byte); };
  if (c < 0x80) put(c);
  else if (c < 0x800) put(0xc0 | c >> 6), put(0x80 | (c & 0x3f));
  else if (c < 0x10000) put(0xe0 | c >> 12), put(0x80 | (c >> 6 & 0x3f)), put(0x80 | (c & 0x3f));
  else put(0xf0 | c >> 18), put(0x80 | (c >> 12 & 0x3f)), put(0x80 | (c >> 6 & 0x3f)), put(0x80 | (c & 0x3f));
  return out;
}

// ---- fonts from the APK's assets ----

class Asset {
public:
  Asset(AAssetManager *assets, const char *name) : asset_(AAssetManager_open(assets, name, AASSET_MODE_BUFFER)) {
    if (!asset_) throw std::runtime_error(std::string("not in the APK: ") + name);
  }
  ~Asset() { AAsset_close(asset_); }
  Asset(const Asset &) = delete;
  Asset &operator=(const Asset &) = delete;
  operator Font() const { return {AAsset_getBuffer(asset_), static_cast<std::size_t>(AAsset_getLength(asset_))}; }

private:
  AAsset *asset_;
};

// ---- the host ----

class Host {
public:
  Host(android_app *android, JNIEnv *env)
      : android_(android), env_(env), dark_(night()),
        screen_({Asset(assets(), "NotoSans-Regular.ttf"), Asset(assets(), "NotoSans-Bold.ttf")}, "material", dark_,
                std::filesystem::path(android->activity->internalDataPath) / "recipes.txt") {
    android_->userData = this;
    android_->onAppCmd = [](android_app *a, std::int32_t command) { of(a).command(command); };
    android_->onInputEvent = [](android_app *a, AInputEvent *event) { return of(a).input(event); };
  }

  void run() {
    while (!android_->destroyRequested) {
      wait();
      if (android_->destroyRequested || !android_->window) continue;
      // Nothing tells native code that the insets changed: the keyboard slides
      // in and out, and the bars can turn up after the window does.
      if (watching() || now_ms() - measured_at_ >= 500) measure();
      const auto next = screen_.update(now_ms(), [this](const JinnFrame &frame) { present(frame); });
      next_ = next ? now_ms() + *next : INFINITY;
      sync_keyboard();
    }
  }

private:
  static Host &of(android_app *a) { return *static_cast<Host *>(a->userData); }
  AAssetManager *assets() const { return android_->activity->assetManager; }
  jobject activity() const { return android_->activity->clazz; } // the object, whatever its name says
  bool watching() const { return keyboard_ || now_ms() < watch_until_; }

  // Sleeps until there is input, a command, or something to do.
  void wait() {
    int timeout = -1;
    if (android_->window) {
      const double due = next_ - now_ms();
      if (due <= 0) timeout = 0;
      else if (due < 60'000) timeout = static_cast<int>(std::ceil(due));
      const int look = watching() ? 100 : resumed_ ? 500 : -1;
      if (look > 0 && (timeout < 0 || timeout > look)) timeout = look;
    }
    android_poll_source *source = nullptr;
    while (ALooper_pollOnce(timeout, nullptr, nullptr, reinterpret_cast<void **>(&source)) >= 0) {
      if (source) source->process(android_, source);
      if (android_->destroyRequested) return;
      source = nullptr;
      timeout = 0; // take what else is there, then draw
    }
  }

  void command(std::int32_t command) {
    switch (command) {
    case APP_CMD_INIT_WINDOW:
      ANativeWindow_setBuffersGeometry(android_->window, 0, 0, WINDOW_FORMAT_RGBX_8888);
      shown_ = false;
      measure();
      break;
    case APP_CMD_WINDOW_RESIZED:
    case APP_CMD_WINDOW_REDRAW_NEEDED:
    case APP_CMD_CONTENT_RECT_CHANGED:
      shown_ = false;
      measure();
      break;
    case APP_CMD_CONFIG_CHANGED:
      if (const bool dark = night(); dark != dark_) {
        dark_ = dark;
        screen_.set_dark(dark);
        bar_icons();
      }
      measure();
      break;
    case APP_CMD_RESUME: resumed_ = true; break;
    case APP_CMD_PAUSE: resumed_ = false; break;
    default: break;
    }
    next_ = 0;
  }

  // ---- input ----

  std::int32_t input(AInputEvent *event) {
    next_ = 0;
    if (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_MOTION) return motion(event);
    if (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_KEY) return key(event);
    return 0;
  }

  // The finger that went down first is the one that counts.
  std::int32_t motion(const AInputEvent *e) {
    const auto action = AMotionEvent_getAction(e);
    const auto kind = action & AMOTION_EVENT_ACTION_MASK;
    const auto changed = static_cast<std::size_t>((action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >>
                                                  AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
    const auto ms = [](std::int64_t ns) { return static_cast<double>(ns) / 1e6; };
    const double time = ms(AMotionEvent_getEventTime(e));
    if (kind == AMOTION_EVENT_ACTION_DOWN) {
      finger_ = AMotionEvent_getPointerId(e, 0);
      screen_.touch(TouchPhase::Began, AMotionEvent_getX(e, 0), AMotionEvent_getY(e, 0), time);
      return 1;
    }
    std::size_t i = 0;
    while (i < AMotionEvent_getPointerCount(e) && AMotionEvent_getPointerId(e, i) != finger_) i++;
    if (i == AMotionEvent_getPointerCount(e)) return 1;
    const float x = AMotionEvent_getX(e, i), y = AMotionEvent_getY(e, i);
    switch (kind) {
    case AMOTION_EVENT_ACTION_MOVE: // Android hands over several moves at once
      for (std::size_t h = 0; h < AMotionEvent_getHistorySize(e); h++)
        screen_.touch(TouchPhase::Moved, AMotionEvent_getHistoricalX(e, i, h), AMotionEvent_getHistoricalY(e, i, h),
                      ms(AMotionEvent_getHistoricalEventTime(e, h)));
      screen_.touch(TouchPhase::Moved, x, y, time);
      break;
    case AMOTION_EVENT_ACTION_POINTER_UP:
      if (changed != i) break;
      [[fallthrough]];
    case AMOTION_EVENT_ACTION_UP:
      screen_.touch(TouchPhase::Ended, x, y, time);
      finger_ = -1;
      touched_ = true;
      break;
    case AMOTION_EVENT_ACTION_CANCEL:
      screen_.touch(TouchPhase::Cancelled, x, y, time);
      finger_ = -1;
      break;
    default: break;
    }
    return 1;
  }

  // The on-screen keyboard sends key events to a NativeActivity, as a hardware
  // keyboard does.
  std::int32_t key(const AInputEvent *e) {
    const auto code = AKeyEvent_getKeyCode(e);
    const bool down = AKeyEvent_getAction(e) == AKEY_EVENT_ACTION_DOWN;
    const char *name = code == AKEYCODE_DEL                                        ? "Backspace"
                       : code == AKEYCODE_ENTER || code == AKEYCODE_NUMPAD_ENTER ? "Enter"
                       : code == AKEYCODE_DPAD_LEFT                               ? "ArrowLeft"
                       : code == AKEYCODE_DPAD_RIGHT                              ? "ArrowRight"
                                                                                  : nullptr;
    if (name) {
      if (down) screen_.key(name, static_cast<double>(AKeyEvent_getEventTime(e)) / 1e6);
      return 1;
    }
    if (code == AKEYCODE_BACK) { // from a recipe to the list; from the list, out of the app
      if (!screen_.can_go_back()) return 0;
      if (!down) screen_.go_back();
      return 1;
    }
    Java java(env_);
    const int c = java.number(java.key_event(AKeyEvent_getAction(e), code), "getUnicodeChar", "(I)I",
                              AKeyEvent_getMetaState(e));
    if (c < 0x20) return 0; // the volume keys and the rest belong to Android
    if (down) screen_.type(utf8(c));
    return 1;
  }

  // ---- the system ----

  // The window's size, the density, and what the system covers. From Android 15
  // the window is the whole screen, and the page keeps clear of the bars itself.
  void measure() {
    if (!android_->window) return;
    measured_at_ = now_ms();
    std::int32_t dpi = AConfiguration_getDensity(android_->config);
    if (dpi <= 0 || dpi >= ACONFIGURATION_DENSITY_ANY) dpi = 160;
    const float scale = static_cast<float>(dpi) / 160;

    Java java(env_);
    const auto all = java.object(decor(java), "getRootWindowInsets", "()Landroid/view/WindowInsets;");
    jint l = 0, t = 0, r = 0, b = 0;
    if (AConfiguration_getSdkVersion(android_->config) >= 30) {
      const char *type = "android/view/WindowInsets$Type";
      const jint which =
          java.number_of(type, "systemBars") | java.number_of(type, "displayCutout") | java.number_of(type, "ime");
      const auto insets = java.object(all, "getInsets", "(I)Landroid/graphics/Insets;", which);
      l = java.field(insets, "left"), t = java.field(insets, "top");
      r = java.field(insets, "right"), b = java.field(insets, "bottom");
    } else {
      l = java.number(all, "getSystemWindowInsetLeft", "()I"), t = java.number(all, "getSystemWindowInsetTop", "()I");
      r = java.number(all, "getSystemWindowInsetRight", "()I"), b = java.number(all, "getSystemWindowInsetBottom", "()I");
    }
    const auto width = ANativeWindow_getWidth(android_->window), height = ANativeWindow_getHeight(android_->window);
    // A window that is new or was resized has lost what it showed.
    if (!shown_) screen_.set_viewport(0, 0, scale, {});
    screen_.set_viewport(static_cast<std::uint32_t>(std::max(width, 0)), static_cast<std::uint32_t>(std::max(height, 0)),
                         scale, {t / scale, r / scale, b / scale, l / scale});
  }

  jobject decor(Java &java) const {
    const auto window = java.object(activity(), "getWindow", "()Landroid/view/Window;");
    return java.object(window, "getDecorView", "()Landroid/view/View;");
  }

  // Night mode as the activity's resources have it: the configuration that
  // native_app_glue reads keeps the old value while the app runs.
  bool night() const {
    Java java(env_);
    const auto resources = java.object(activity(), "getResources", "()Landroid/content/res/Resources;");
    const auto now = java.object(resources, "getConfiguration", "()Landroid/content/res/Configuration;");
    return (java.field(now, "uiMode") & 0x30) == 0x20; // UI_MODE_NIGHT_MASK, UI_MODE_NIGHT_YES
  }

  // Dark icons on the system bars over a light page, and the other way round.
  // The theme in res/ does it at the start; this does it from Android 11 when
  // night mode changes while the app runs.
  void bar_icons() const {
    if (AConfiguration_getSdkVersion(android_->config) < 30) return;
    Java java(env_);
    const auto window = java.object(activity(), "getWindow", "()Landroid/view/Window;");
    const auto bars = java.object(window, "getInsetsController", "()Landroid/view/WindowInsetsController;");
    const jint light = 8 | 16; // APPEARANCE_LIGHT_STATUS_BARS, APPEARANCE_LIGHT_NAVIGATION_BARS
    java.call(bars, "setSystemBarsAppearance", "(II)V", dark_ ? 0 : light, light);
  }

  // Shows the on-screen keyboard while a text field has the focus, and again
  // after a tap, in case Back put it away. ANativeActivity_showSoftInput asks
  // for a view that the input method does not serve, so this asks the input
  // method itself, for the view it does serve.
  void sync_keyboard() {
    const bool wanted = screen_.wants_keyboard(), again = std::exchange(touched_, false);
    if (wanted == keyboard_ && !(wanted && again)) return;
    keyboard_ = wanted;
    watch_until_ = now_ms() + 1500; // the insets follow while it slides
    Java java(env_);
    const auto input = java.object(activity(), "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;",
                                   java.string("input_method"));
    const auto view = decor(java);
    if (wanted) {
      java.ask(input, "showSoftInput", "(Landroid/view/View;I)Z", view, 0);
    } else {
      const auto token = java.object(view, "getWindowToken", "()Landroid/os/IBinder;");
      java.ask(input, "hideSoftInputFromWindow", "(Landroid/os/IBinder;I)Z", token, 0);
    }
  }

  // Jinn's pixels are 0x00RRGGBB words; the window takes the bytes R, G, B, X.
  void present(const JinnFrame &frame) {
    ANativeWindow_Buffer buffer;
    if (!frame.pixels || ANativeWindow_lock(android_->window, &buffer, nullptr) != 0) return;
    const auto width = std::min<std::size_t>(frame.width, static_cast<std::size_t>(buffer.width));
    const auto height = std::min<std::size_t>(frame.height, static_cast<std::size_t>(buffer.height));
    for (std::size_t y = 0; y < height; y++) {
      const std::uint32_t *from = frame.pixels + y * frame.stride_pixels;
      auto *to = static_cast<std::uint32_t *>(buffer.bits) + y * static_cast<std::size_t>(buffer.stride);
      std::transform(from, from + width, to, [](std::uint32_t p) {
        return 0xff000000u | (p & 0x0000ff00u) | (p >> 16 & 0xffu) | (p & 0xffu) << 16;
      });
    }
    ANativeWindow_unlockAndPost(android_->window);
    shown_ = true;
  }

  android_app *android_;
  JNIEnv *env_;
  bool dark_;
  Screen screen_;
  std::int32_t finger_ = -1;
  bool resumed_ = false;
  bool shown_ = false;    // the window has a frame
  bool touched_ = false;  // a finger lifted since the keyboard was looked at
  bool keyboard_ = false; // it was asked for
  double next_ = 0;       // when the screen wants to be called again
  double measured_at_ = 0, watch_until_ = 0;
};

} // namespace

void android_main(android_app *android) {
  JavaVM *vm = android->activity->vm;
  JNIEnv *env = nullptr;
  if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK) return;
  try {
    Host(android, env).run();
  } catch (const std::exception &e) {
    __android_log_print(ANDROID_LOG_ERROR, TAG, "%s", e.what());
    ANativeActivity_finish(android->activity);
    // Android ends the thread when it has taken the activity down.
    android->userData = nullptr;
    android->onAppCmd = nullptr;
    android->onInputEvent = nullptr;
    android_poll_source *source = nullptr;
    while (!android->destroyRequested)
      if (ALooper_pollOnce(-1, nullptr, nullptr, reinterpret_cast<void **>(&source)) >= 0 && source)
        source->process(android, source);
  }
  vm->DetachCurrentThread();
}
