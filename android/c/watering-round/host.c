/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * The NativeActivity host (see host.h). One thread: android_native_app_glue
 * runs android_main on its own thread and hands it the activity's commands
 * and input through a looper; everything jinn does happens on that thread.
 *
 * Pixels: jinn renders 0RGB words at device pixels; the window takes
 * RGBX_8888 (bytes R, G, B, X), so each word is swizzled while it is copied
 * into the locked window buffer. The page is laid out inside the system bars
 * (their insets come from the decor view through JNI, re-read while the app is
 * resumed); the bars' strips are filled with the page's own edge colour.
 *
 * Touch: jinn takes pointer input, and a finger is not a mouse, so the host
 * decides what a gesture is. The first finger is the primary button. A move
 * past 10 CSS px turns the gesture into a scroll: the press is cancelled
 * (no activation) and the finger's movement is fed as scroll deltas; on
 * release the scroll keeps going with the finger's speed and decays. A
 * finger that stays within 10 CSS px is a tap at the place it went down. On a
 * slider's input the press waits for the first move past 10 CSS px: sideways
 * it becomes the slider's drag (pressed where the finger went down), up or
 * down a scroll that leaves the slider alone; no move at all is a tap.
 *
 * Redraw: a frame is rendered and posted only when the document's revision
 * changed, the renderer needs a redraw, the window changed, or a fling is
 * moving; otherwise the loop sleeps in the looper until input or a command
 * arrives.
 */
#include <android/configuration.h>
#include <android/input.h>
#include <android/log.h>
#include <android/native_activity.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>
#include <jni.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "host.h"
#include "jinn_kit.h"
#include "jinn_sdk.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, demo_config.log_tag, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, demo_config.log_tag, __VA_ARGS__)

#define TAP_SLOP_CSS 10.0f   /* CSS px a finger may wander and still tap */
#define FLING_DECAY_MS 325.0 /* time constant of the fling's exponential decay */
#define FLING_MIN_CSS 0.05f  /* CSS px per ms below which a fling stops */
#define FRAME_MS 16.0
#define INSETS_MS 500      /* how often the insets are re-read while resumed */

typedef struct {
  struct android_app *android;
  JinnRenderer *r;
  JinnDocument *doc;
  jinn_ids ids;
  app *page;
  const char *scheme; /* the scheme applied to the page */

  ANativeWindow *window;
  int32_t win_w, win_h;                 /* the window, device px */
  int32_t in_l, in_t, in_r, in_b;        /* system bar insets, device px */
  float scale;                           /* device px per CSS px */
  int resumed, focused;
  int dirty;                             /* render at the next step */
  int rendered;                          /* a frame exists for hit testing */

  /* The finger that owns the gesture. */
  int touching, panning, capture, range_pending;
  int32_t pointer;
  float down_x, down_y, last_x, last_y;  /* content px */
  double last_t;
  float vx, vy;                          /* device px per ms, scroll direction */

  /* A fling after a pan. */
  int flinging, fling_moved;
  int caught; /* this touch stopped a fling: it is not a tap */
  float fling_x, fling_y, fling_vx, fling_vy;
  double fling_t;

  int keyboard_shown, tapped, reveal_focus;
  double watch_insets_until; /* poll the insets while the keyboard moves */
  double insets_read_at;

  /* Frame timing, for the log. */
  double last_frame;
  int frames;
  double render_ms_total, present_ms_total, render_ms_max;
} Host;

static double now_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

static void report(const char *what, JinnStatus s) {
  const uint8_t *err = NULL;
  size_t len = 0;
  jinn_last_error_json(&err, &len);
  LOGE("%s failed (status %u): %.*s", what, (unsigned)s, (int)len, err ? (const char *)err : "");
}

static int ok(JinnStatus s, const char *what) {
  if (s == JINN_STATUS_OK) return 1;
  report(what, s);
  return 0;
}

/* ---- fonts from the APK's assets --------------------------------------------------- */

static void add_font_asset(Host *h, const char *name) {
  AAsset *a = AAssetManager_open(h->android->activity->assetManager, name, AASSET_MODE_BUFFER);
  uint32_t id = 0;
  if (!a) {
    LOGE("asset %s is missing from the APK", name);
    return;
  }
  if (ok(jinn_renderer_add_font(h->r, (const uint8_t *)AAsset_getBuffer(a), (size_t)AAsset_getLength(a), &id),
         name))
    LOGI("font %s: %ld bytes, id %u", name, (long)AAsset_getLength(a), id);
  AAsset_close(a);
}

/* ---- the system: scale, insets, scheme ------------------------------------------------ */

static float density_scale(Host *h) {
  int32_t dpi = AConfiguration_getDensity(h->android->config);
  if (dpi <= 0 || dpi == ACONFIGURATION_DENSITY_ANY || dpi == ACONFIGURATION_DENSITY_NONE) dpi = 160;
  return dpi / 160.0f;
}

static int jni_failed(JNIEnv *env) {
  if (!(*env)->ExceptionCheck(env)) return 0;
  (*env)->ExceptionClear(env);
  return 1;
}

/* Light or dark, from the system's night mode. When night mode changes while
 * the app runs, the configuration native_app_glue reads from the asset manager
 * still has the old value (seen on Android 16), so this asks the activity's
 * resources, and falls back on the glue's copy. */
static const char *system_scheme(Host *h) {
  ANativeActivity *act = h->android->activity;
  JNIEnv *env = NULL;
  int night = AConfiguration_getUiModeNight(h->android->config) == ACONFIGURATION_UI_MODE_NIGHT_YES;
  if ((*act->vm)->AttachCurrentThread(act->vm, &env, NULL) == JNI_OK) {
    jobject res, conf;
    (*env)->PushLocalFrame(env, 8);
    res = (*env)->CallObjectMethod(
        env, act->clazz,
        (*env)->GetMethodID(env, (*env)->GetObjectClass(env, act->clazz), "getResources", "()Landroid/content/res/Resources;"));
    if (!jni_failed(env) && res) {
      conf = (*env)->CallObjectMethod(
          env, res,
          (*env)->GetMethodID(env, (*env)->GetObjectClass(env, res), "getConfiguration",
                              "()Landroid/content/res/Configuration;"));
      if (!jni_failed(env) && conf) {
        jint mode = (*env)->GetIntField(
            env, conf, (*env)->GetFieldID(env, (*env)->GetObjectClass(env, conf), "uiMode", "I"));
        if (!jni_failed(env)) night = (mode & 0x30) == 0x20; /* UI_MODE_NIGHT_MASK, UI_MODE_NIGHT_YES */
      }
    }
    (*env)->PopLocalFrame(env, NULL);
    (*act->vm)->DetachCurrentThread(act->vm);
  }
  return night ? "dark" : "light";
}

/* The system bars' (and display cutout's) insets of the decor view, in window
 * pixels. Edge-to-edge is the rule from Android 15, so the window covers the
 * whole screen and the page has to keep clear of the bars itself. */
static void query_insets(Host *h) {
  ANativeActivity *act = h->android->activity;
  JNIEnv *env = NULL;
  jobject window, decor, insets;
  jclass c;
  int l = 0, t = 0, r = 0, b = 0;
  h->insets_read_at = now_ms();
  if ((*act->vm)->AttachCurrentThread(act->vm, &env, NULL) != JNI_OK) return;
  (*env)->PushLocalFrame(env, 16);
  c = (*env)->GetObjectClass(env, act->clazz);
  window = (*env)->CallObjectMethod(env, act->clazz,
                                    (*env)->GetMethodID(env, c, "getWindow", "()Landroid/view/Window;"));
  if (jni_failed(env) || !window) goto done;
  c = (*env)->GetObjectClass(env, window);
  decor = (*env)->CallObjectMethod(env, window,
                                   (*env)->GetMethodID(env, c, "getDecorView", "()Landroid/view/View;"));
  if (jni_failed(env) || !decor) goto done;
  c = (*env)->FindClass(env, "android/view/View");
  insets = (*env)->CallObjectMethod(
      env, decor, (*env)->GetMethodID(env, c, "getRootWindowInsets", "()Landroid/view/WindowInsets;"));
  if (jni_failed(env) || !insets) goto done; /* not attached yet */
  c = (*env)->FindClass(env, "android/view/WindowInsets");
  if (AConfiguration_getSdkVersion(h->android->config) >= 30) {
    jclass type = (*env)->FindClass(env, "android/view/WindowInsets$Type");
    jint bars = (*env)->CallStaticIntMethod(env, type, (*env)->GetStaticMethodID(env, type, "systemBars", "()I"));
    jint cut = (*env)->CallStaticIntMethod(env, type, (*env)->GetStaticMethodID(env, type, "displayCutout", "()I"));
    jint ime = (*env)->CallStaticIntMethod(env, type, (*env)->GetStaticMethodID(env, type, "ime", "()I"));
    jobject in = (*env)->CallObjectMethod(
        env, insets, (*env)->GetMethodID(env, c, "getInsets", "(I)Landroid/graphics/Insets;"), bars | cut | ime);
    jclass ic;
    if (jni_failed(env) || !in) goto done;
    ic = (*env)->FindClass(env, "android/graphics/Insets");
    l = (*env)->GetIntField(env, in, (*env)->GetFieldID(env, ic, "left", "I"));
    t = (*env)->GetIntField(env, in, (*env)->GetFieldID(env, ic, "top", "I"));
    r = (*env)->GetIntField(env, in, (*env)->GetFieldID(env, ic, "right", "I"));
    b = (*env)->GetIntField(env, in, (*env)->GetFieldID(env, ic, "bottom", "I"));
  } else {
    l = (*env)->CallIntMethod(env, insets, (*env)->GetMethodID(env, c, "getSystemWindowInsetLeft", "()I"));
    t = (*env)->CallIntMethod(env, insets, (*env)->GetMethodID(env, c, "getSystemWindowInsetTop", "()I"));
    r = (*env)->CallIntMethod(env, insets, (*env)->GetMethodID(env, c, "getSystemWindowInsetRight", "()I"));
    b = (*env)->CallIntMethod(env, insets, (*env)->GetMethodID(env, c, "getSystemWindowInsetBottom", "()I"));
  }
  if (jni_failed(env)) goto done;
  if (l != h->in_l || t != h->in_t || r != h->in_r || b != h->in_b) {
    if (b > h->in_b) h->reveal_focus = 1; /* the keyboard came up: keep the field in view */
    h->in_l = l, h->in_t = t, h->in_r = r, h->in_b = b;
    h->dirty = 1;
    LOGI("insets: left %d top %d right %d bottom %d", l, t, r, b);
  }
done:
  jni_failed(env);
  (*env)->PopLocalFrame(env, NULL);
  (*act->vm)->DetachCurrentThread(act->vm);
}

/* Show or hide the on-screen keyboard. ANativeActivity_showSoftInput asks
 * for it on NativeActivity's content view, which the input method does not
 * serve ("Ignoring showSoftInput() ... is not served" in the log), so this
 * asks InputMethodManager directly for the decor view, which it does serve.
 * The keyboard then sends key events, which on_key feeds to jinn. */
static void soft_keyboard(Host *h, int show) {
  ANativeActivity *act = h->android->activity;
  JNIEnv *env = NULL;
  jobject imm, window, decor;
  jclass c;
  if ((*act->vm)->AttachCurrentThread(act->vm, &env, NULL) != JNI_OK) return;
  (*env)->PushLocalFrame(env, 16);
  c = (*env)->GetObjectClass(env, act->clazz);
  imm = (*env)->CallObjectMethod(env, act->clazz,
                                 (*env)->GetMethodID(env, c, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;"),
                                 (*env)->NewStringUTF(env, "input_method"));
  if (jni_failed(env) || !imm) goto done;
  window = (*env)->CallObjectMethod(env, act->clazz,
                                    (*env)->GetMethodID(env, c, "getWindow", "()Landroid/view/Window;"));
  if (jni_failed(env) || !window) goto done;
  decor = (*env)->CallObjectMethod(
      env, window, (*env)->GetMethodID(env, (*env)->GetObjectClass(env, window), "getDecorView", "()Landroid/view/View;"));
  if (jni_failed(env) || !decor) goto done;
  c = (*env)->FindClass(env, "android/view/inputmethod/InputMethodManager");
  if (show) {
    (*env)->CallBooleanMethod(env, imm, (*env)->GetMethodID(env, c, "showSoftInput", "(Landroid/view/View;I)Z"), decor, 0);
  } else {
    jobject token = (*env)->CallObjectMethod(
        env, decor,
        (*env)->GetMethodID(env, (*env)->FindClass(env, "android/view/View"), "getWindowToken", "()Landroid/os/IBinder;"));
    if (!jni_failed(env) && token)
      (*env)->CallBooleanMethod(env, imm,
                                (*env)->GetMethodID(env, c, "hideSoftInputFromWindow", "(Landroid/os/IBinder;I)Z"),
                                token, 0);
  }
done:
  if (jni_failed(env)) LOGE("the on-screen keyboard could not be %s", show ? "shown" : "hidden");
  (*env)->PopLocalFrame(env, NULL);
  (*act->vm)->DetachCurrentThread(act->vm);
}

/* The content area: the window inside the insets, device px. */
static int32_t content_w(const Host *h) {
  int32_t w = h->win_w - h->in_l - h->in_r;
  return w > 0 ? w : 0;
}
static int32_t content_h(const Host *h) {
  int32_t v = h->win_h - h->in_t - h->in_b;
  return v > 0 ? v : 0;
}

/* Dark icons on the system bars over a light page, light icons over a dark
 * one. The theme resources (values/, values-night/) set this when the activity
 * starts; a scheme change while it runs (the manifest keeps the activity
 * through uiMode changes) is applied here, from Android 11 on. */
static void bar_icons(Host *h, int dark) {
  ANativeActivity *act = h->android->activity;
  JNIEnv *env = NULL;
  jobject window, controller;
  jclass c;
  const jint light_bars = 8 | 16; /* APPEARANCE_LIGHT_STATUS_BARS | APPEARANCE_LIGHT_NAVIGATION_BARS */
  if (AConfiguration_getSdkVersion(h->android->config) < 30) return;
  if ((*act->vm)->AttachCurrentThread(act->vm, &env, NULL) != JNI_OK) return;
  (*env)->PushLocalFrame(env, 16);
  c = (*env)->GetObjectClass(env, act->clazz);
  window = (*env)->CallObjectMethod(env, act->clazz, (*env)->GetMethodID(env, c, "getWindow", "()Landroid/view/Window;"));
  if (jni_failed(env) || !window) goto done;
  controller = (*env)->CallObjectMethod(
      env, window,
      (*env)->GetMethodID(env, (*env)->GetObjectClass(env, window), "getInsetsController",
                          "()Landroid/view/WindowInsetsController;"));
  if (jni_failed(env) || !controller) goto done;
  (*env)->CallVoidMethod(env, controller,
                         (*env)->GetMethodID(env, (*env)->FindClass(env, "android/view/WindowInsetsController"),
                                             "setSystemBarsAppearance", "(II)V"),
                         dark ? 0 : light_bars, light_bars);
done:
  if (jni_failed(env)) LOGE("the system bars' icon colour could not be set");
  (*env)->PopLocalFrame(env, NULL);
  (*act->vm)->DetachCurrentThread(act->vm);
}

static void apply_scheme(Host *h) {
  const char *want = demo_config.follow_system_scheme ? system_scheme(h) : demo_config.scheme;
  int ops = 0;
  if (h->scheme && strcmp(h->scheme, want) == 0) return;
  if (ok(jinn_kit_apply_theme(h->doc, app_root(h->page), demo_config.theme, want, &ops), "apply theme")) {
    LOGI("theme %s, scheme %s (%d attribute ops)", demo_config.theme, want, ops);
    if (h->scheme) bar_icons(h, strcmp(want, "dark") == 0);
    h->scheme = want;
    h->dirty = 1;
  }
}

/* ---- the page -------------------------------------------------------------------------- */

/* Whether the library is from the same SDK build as the headers (jinn_sdk.h). */
#define IDENTITY_STR2(x) #x
#define IDENTITY_STR(x) IDENTITY_STR2(x)
static int sdk_identity_matches(void) {
  const char *id = jinn_sdk_identity_json();
  int abi = 0;
  if (!strstr(id, "\"build_id\":\"" JINN_SDK_BUILD_ID "\"") ||
      !strstr(id, "\"public_version\":\"" JINN_SDK_VERSION "\""))
    return 0;
#define IDENTITY_ABI(NAME)                                                    \
  if (strstr(id, "\"" #NAME "\":" IDENTITY_STR(NAME) ",") ||                  \
      strstr(id, "\"" #NAME "\":" IDENTITY_STR(NAME) "}"))                    \
    abi++;
  JINN_SDK_FOR_EACH_ABI(IDENTITY_ABI)
#undef IDENTITY_ABI
  return abi == JINN_SDK_ABI_COUNT;
}

/* jinn_kit.h's order: fonts and icons, mount and flush, stylesheet, theme. */
static int boot(Host *h) {
  if (jinn_abi_version() != JINN_ABI_VERSION) {
    LOGE("library ABI %u, header ABI %u", (unsigned)jinn_abi_version(), (unsigned)JINN_ABI_VERSION);
    return 0;
  }
  if (!sdk_identity_matches()) {
    LOGE("library and headers are from different SDK builds: %s", jinn_sdk_identity_json());
    return 0;
  }
  LOGI("jinn SDK %s (build %.12s, %s), platform theme \"%s\"", JINN_SDK_VERSION, JINN_SDK_BUILD_ID,
       JINN_SDK_TARGET, jinn_kit_platform_theme());
  h->r = jinn_renderer_new();
  h->doc = jinn_document_new();
  if (!h->r || !h->doc) return 0;
  add_font_asset(h, "NotoSans-Regular.ttf"); /* first: the default family */
  add_font_asset(h, "NotoSans-Bold.ttf");
  if (!ok(jinn_kit_install(h->r), "install Kit icons")) return 0;
  if (!ok(jinn_ids_after(&h->ids, h->doc), "ids")) return 0;
  h->page = demo_create(&h->ids);
  if (!h->page) return 0;
  app_mount(h->page, 0, 0);
  if (!ok(demo_flush(h->page, h->doc, NULL), "mount")) return 0;
  if (!ok(jinn_kit_install_style(h->doc, app_root(h->page), jinn_ids_next(&h->ids), jinn_ids_next(&h->ids)),
          "install Kit style"))
    return 0;
  h->scale = density_scale(h);
  ok(jinn_renderer_set_scale(h->r, h->scale), "set scale");
  apply_scheme(h);
  h->dirty = 1;
  return 1;
}

/* ---- events, flush, render ------------------------------------------------------------- */

/* Ask for the on-screen keyboard while an editable text control has focus
 * (again after each tap, in case Back dismissed it); put it away when focus
 * leaves text. */
static void sync_keyboard(Host *h) {
  const uint8_t *p = NULL;
  size_t len = 0;
  int wants = jinn_renderer_text_input_state_json(h->r, &p, &len) == JINN_STATUS_OK;
  int tapped = h->tapped;
  h->tapped = 0;
  if (wants == h->keyboard_shown && !(wants && tapped)) return;
  h->keyboard_shown = wants;
  LOGI("on-screen keyboard: %s", wants ? "show" : "hide");
  soft_keyboard(h, wants);
  /* The keyboard's inset arrives with no command to the native side, so the
   * loop polls the insets while it slides. */
  h->watch_insets_until = now_ms() + 1500;
}

/* After the keyboard came up, scroll the focused field into what is left. */
static void reveal_focus(Host *h) {
  uint64_t node = 0;
  char json[64];
  h->reveal_focus = 0;
  if (jinn_renderer_focused(h->r, &node) != JINN_STATUS_OK || node == 0) return;
  snprintf(json, sizeof json, "{\"node\":%llu,\"align\":\"nearest\"}", (unsigned long long)node);
  if (jinn_renderer_scroll_into_view_json(h->r, (const uint8_t *)json, strlen(json)) == JINN_STATUS_OK) h->dirty = 1;
}

/* Drain jinn's events into the page; a fling notes whether it still moves. */
static void drain(Host *h) {
  const uint8_t *ev = NULL;
  size_t len = 0;
  JinnStatus s;
  while ((s = jinn_renderer_poll_event_json(h->r, &ev, &len)) == JINN_STATUS_OK) {
    jinn_event parsed;
    if (jinn_event_parse(&parsed, ev, len) == JINN_STATUS_OK && parsed.type == JINN_EVENT_SCROLL)
      h->fling_moved = 1;
    jinn_event_free(&parsed);
    app_dispatch(h->page, ev, len);
  }
  if (s != JINN_STATUS_EMPTY) report("poll_event_json", s);
}

/* Copy the frame into the window inside the insets, swizzling 0RGB to RGBX,
 * and fill the bars' strips with the page's edge colours. */
static void present(Host *h, const JinnFrame *f) {
  ANativeWindow_Buffer buf;
  int32_t x, y;
  uint32_t top, bottom;
  if (ANativeWindow_lock(h->window, &buf, NULL) != 0) return;
#define RGBX(p) (0xff000000u | ((p) & 0x0000ff00u) | (((p) >> 16) & 0xffu) | (((p) & 0xffu) << 16))
  top = f->pixels ? RGBX(f->pixels[0]) : 0xffffffffu;
  bottom = f->pixels ? RGBX(f->pixels[(size_t)(f->height - 1) * f->stride_pixels]) : 0xffffffffu;
  for (y = 0; y < buf.height; y++) {
    uint32_t *row = (uint32_t *)buf.bits + (size_t)y * buf.stride;
    int32_t fy = y - h->in_t;
    if (fy < 0 || fy >= (int32_t)f->height || !f->pixels) {
      uint32_t fill = fy < 0 ? top : bottom;
      for (x = 0; x < buf.width; x++) row[x] = fill;
      continue;
    }
    {
      const uint32_t *src = f->pixels + (size_t)fy * f->stride_pixels;
      uint32_t edge_l = RGBX(src[0]), edge_r = RGBX(src[f->width - 1]);
      for (x = 0; x < buf.width; x++) {
        int32_t fx = x - h->in_l;
        if (fx < 0) row[x] = edge_l;
        else if (fx >= (int32_t)f->width) row[x] = edge_r;
        else row[x] = RGBX(src[fx]);
      }
    }
  }
#undef RGBX
  ANativeWindow_unlockAndPost(h->window);
}

static void render(Host *h) {
  JinnFrame f;
  const uint8_t *d = NULL;
  size_t dlen = 0;
  double t0 = now_ms(), t1, t2;
  if (!ok(jinn_renderer_render(h->r, h->doc, (uint32_t)content_w(h), (uint32_t)content_h(h), &f), "render"))
    return;
  t1 = now_ms();
  if (jinn_renderer_diagnostics_json(h->r, &d, &dlen) == JINN_STATUS_OK && !(dlen == 2 && memcmp(d, "[]", 2) == 0))
    LOGI("render diagnostics: %.*s", (int)dlen, (const char *)d);
  present(h, &f);
  t2 = now_ms();
  h->last_frame = t2;
  h->rendered = 1;
  h->frames++;
  h->render_ms_total += t1 - t0;
  h->present_ms_total += t2 - t1;
  if (t1 - t0 > h->render_ms_max) h->render_ms_max = t1 - t0;
  if (h->frames <= 3 || h->frames % 60 == 0 || t1 - t0 > 32)
    LOGI("frame %d: %ux%u at scale %.3f, render %.1f ms, present %.1f ms (mean %.1f / %.1f, worst render %.1f)",
         h->frames, f.width, f.height, h->scale, t1 - t0, t2 - t1, h->render_ms_total / h->frames,
         h->present_ms_total / h->frames, h->render_ms_max);
}

/* Drain, flush, render; until the document and the renderer are at rest. */
static void settle(Host *h) {
  int rounds;
  for (rounds = 0; rounds < 8; rounds++) {
    uint64_t before = jinn_document_revision(h->doc), rev = 0;
    JinnStatus s;
    drain(h);
    s = demo_flush(h->page, h->doc, &rev);
    if (s != JINN_STATUS_OK) LOGE("flush failed: %s", app_flush_error(h->page));
    if (jinn_document_revision(h->doc) != before || jinn_renderer_needs_redraw(h->r)) h->dirty = 1;
    if (!h->dirty) break;
    if (!h->window || content_w(h) == 0 || content_h(h) == 0) break; /* render when a window comes */
    h->dirty = 0;
    render(h);
    if (h->reveal_focus) reveal_focus(h);
  }
  sync_keyboard(h);
}

/* ---- touch ----------------------------------------------------------------------------- */

static const JinnModifiers no_mods = {false, false, false, false};

/* Whether the element under (x, y) content px is a slider's input: a finger
 * that goes down there drives the slider instead of scrolling the page. */
static int on_range_input(Host *h, float x, float y) {
  uint64_t node = 0;
  const uint8_t *p = NULL;
  size_t len = 0;
  jinn_json_doc d;
  const jinn_json *tag, *attrs;
  int range = 0;
  size_t i;
  if (!h->rendered || jinn_renderer_hit_test(h->r, x / h->scale, y / h->scale, &node) != JINN_STATUS_OK) return 0;
  if (jinn_document_node_json(h->doc, node, &p, &len) != JINN_STATUS_OK) return 0;
  if (jinn_json_parse(&d, p, len) != JINN_STATUS_OK) return 0;
  tag = jinn_json_get(&d.root, "tag");
  attrs = jinn_json_get(&d.root, "attrs");
  if (tag && strcmp(tag->string, "input") == 0)
    for (i = 0; attrs && i < attrs->length; i++) {
      const jinn_json *pair = jinn_json_at(attrs, i);
      if (strcmp(jinn_json_at(pair, 0)->string, "type") == 0 && strcmp(jinn_json_at(pair, 1)->string, "range") == 0)
        range = 1;
    }
  jinn_json_free(&d);
  return range;
}

static void pointer(Host *h, float x, float y, int32_t button, JinnPointerPhase phase, double t) {
  ok(jinn_renderer_feed_pointer_with(h->r, x, y, button, phase, no_mods, t), "feed pointer");
}

/* A finger has no hover: once it lifts, the pointer leaves the page. */
static void lift(Host *h, double t) { pointer(h, -1000, -1000, -1, JINN_POINTER_PHASE_MOVE, t); }

static void scroll_by(Host *h, float x, float y, float dx, float dy) {
  ok(jinn_renderer_feed_scroll(h->r, x, y, dx, dy), "feed scroll");
}

/* One sample of the gesture's finger, in content px at time t (ms). Android
 * batches moves, so every historical sample of a move event comes here. */
static void track(Host *h, float x, float y, double t) {
  float slop = TAP_SLOP_CSS * h->scale;
  double dt = t - h->last_t;
  if (x == h->last_x && y == h->last_y) return;
  if (h->capture) {
    pointer(h, x, y, 0, JINN_POINTER_PHASE_MOVE, t);
  } else if (h->panning) {
    scroll_by(h, x, y, h->last_x - x, h->last_y - y);
  } else if (h->range_pending && (fabsf(x - h->down_x) > slop || fabsf(y - h->down_y) > slop)) {
    /* A slider decides by the direction of the first real move. */
    h->range_pending = 0;
    if (fabsf(x - h->down_x) >= fabsf(y - h->down_y)) {
      h->capture = 1;
      pointer(h, h->down_x, h->down_y, 0, JINN_POINTER_PHASE_DOWN, h->last_t);
      pointer(h, x, y, 0, JINN_POINTER_PHASE_MOVE, t);
    } else {
      h->panning = 1; /* nothing was pressed, so nothing to cancel */
      scroll_by(h, x, y, h->down_x - x, h->down_y - y);
    }
  } else if (h->range_pending) {
    return; /* jitter */
  } else if (fabsf(x - h->down_x) > slop || fabsf(y - h->down_y) > slop) {
    /* A pan: the press is cancelled, so nothing is activated. */
    h->panning = 1;
    if (!h->caught) pointer(h, h->down_x, h->down_y, 0, JINN_POINTER_PHASE_CANCEL, t);
    scroll_by(h, x, y, h->down_x - x, h->down_y - y);
  } else {
    return; /* jitter of a tap */
  }
  if (dt > 0) {
    float ivx = (float)((h->last_x - x) / dt), ivy = (float)((h->last_y - y) / dt);
    h->vx = 0.6f * ivx + 0.4f * h->vx;
    h->vy = 0.6f * ivy + 0.4f * h->vy;
  }
  h->last_x = x, h->last_y = y, h->last_t = t;
}

static int32_t on_motion(Host *h, const AInputEvent *e) {
  int32_t action = AMotionEvent_getAction(e);
  int32_t kind = action & AMOTION_EVENT_ACTION_MASK;
  size_t idx = (size_t)((action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
  double t = AMotionEvent_getEventTime(e) / 1e6, rested;
  float x, y;
  size_t i, k, n = AMotionEvent_getPointerCount(e), history = AMotionEvent_getHistorySize(e);

  if (!h->rendered) return 1;
  if (kind == AMOTION_EVENT_ACTION_DOWN) {
    h->caught = h->flinging;
    h->flinging = 0;
    h->touching = 1;
    h->panning = 0;
    h->pointer = AMotionEvent_getPointerId(e, 0);
    x = AMotionEvent_getX(e, 0) - h->in_l;
    y = AMotionEvent_getY(e, 0) - h->in_t;
    h->down_x = h->last_x = x;
    h->down_y = h->last_y = y;
    h->last_t = t;
    h->vx = h->vy = 0;
    h->capture = 0;
    h->range_pending = !h->caught && on_range_input(h, x, y);
    pointer(h, x, y, -1, JINN_POINTER_PHASE_MOVE, t);
    if (!h->range_pending && !h->caught) pointer(h, x, y, 0, JINN_POINTER_PHASE_DOWN, t);
    return 1;
  }
  if (!h->touching) return 1;
  /* Only the finger that started the gesture counts. */
  for (i = 0; i < n; i++)
    if (AMotionEvent_getPointerId(e, i) == h->pointer) break;
  if (i == n) return 1;
  x = AMotionEvent_getX(e, i) - h->in_l;
  y = AMotionEvent_getY(e, i) - h->in_t;

  switch (kind) {
    case AMOTION_EVENT_ACTION_MOVE:
      for (k = 0; k < history; k++)
        track(h, AMotionEvent_getHistoricalX(e, i, k) - h->in_l, AMotionEvent_getHistoricalY(e, i, k) - h->in_t,
              AMotionEvent_getHistoricalEventTime(e, k) / 1e6);
      track(h, x, y, t);
      return 1;
    case AMOTION_EVENT_ACTION_UP:
    case AMOTION_EVENT_ACTION_POINTER_UP:
      if (kind == AMOTION_EVENT_ACTION_POINTER_UP && AMotionEvent_getPointerId(e, idx) != h->pointer) return 1;
      h->touching = 0;
      rested = t - h->last_t;
      track(h, x, y, t); /* the last stretch before the finger lifted */
      if (h->panning) {
        float min = FLING_MIN_CSS * h->scale;
        if (rested > 60) h->vx = h->vy = 0; /* the finger rested before it lifted */
        if (fabsf(h->vx) > min || fabsf(h->vy) > min) {
          h->flinging = 1;
          h->fling_x = x, h->fling_y = y;
          h->fling_vx = fabsf(h->vx) > min ? h->vx : 0;
          h->fling_vy = fabsf(h->vy) > min ? h->vy : 0;
          h->fling_t = now_ms();
        }
      } else if (h->capture) {
        pointer(h, x, y, 0, JINN_POINTER_PHASE_UP, t);
      } else if (h->range_pending) {
        h->range_pending = 0; /* a tap on a slider: press and release where it went down */
        pointer(h, h->down_x, h->down_y, 0, JINN_POINTER_PHASE_DOWN, h->last_t);
        pointer(h, h->down_x, h->down_y, 0, JINN_POINTER_PHASE_UP, t);
      } else if (!h->caught) {
        pointer(h, h->down_x, h->down_y, 0, JINN_POINTER_PHASE_UP, t); /* a tap where it went down */
        h->tapped = 1;
      }
      lift(h, t);
      return 1;
    case AMOTION_EVENT_ACTION_CANCEL:
      h->touching = 0;
      if (!h->panning && !h->caught) pointer(h, x, y, 0, JINN_POINTER_PHASE_CANCEL, t);
      lift(h, t);
      return 1;
    default:
      return 1;
  }
}

/* One frame of a fling: move by the decayed velocity; stop when it is slow or
 * nothing scrolled any more. */
static void fling_step(Host *h) {
  double t = now_ms(), dt = t - h->fling_t;
  float decay, min = FLING_MIN_CSS * h->scale;
  if (dt <= 0) return;
  decay = (float)exp(-dt / FLING_DECAY_MS);
  h->fling_vx *= decay;
  h->fling_vy *= decay;
  h->fling_t = t;
  if (fabsf(h->fling_vx) < min && fabsf(h->fling_vy) < min) {
    h->flinging = 0;
    return;
  }
  h->fling_moved = 0;
  scroll_by(h, h->fling_x, h->fling_y, (float)(h->fling_vx * dt), (float)(h->fling_vy * dt));
  drain(h);
  if (!h->fling_moved) h->flinging = 0; /* reached the end */
}

/* ---- keys ------------------------------------------------------------------------------ */

/* Android key codes to DOM key names, or a character. A NativeActivity gets
 * key events, not an input connection: hardware keys and `adb shell input
 * text` arrive here; on-screen keyboards that commit whole words do not
 * reliably (see README). */
static int32_t on_key(Host *h, const AInputEvent *e) {
  int32_t code = AKeyEvent_getKeyCode(e), meta = AKeyEvent_getMetaState(e);
  int32_t action = AKeyEvent_getAction(e);
  int shift = (meta & AMETA_SHIFT_ON) != 0;
  const char *name = NULL;
  char ch[2] = {0, 0};
  JinnModifiers mods = {shift, (meta & AMETA_CTRL_ON) != 0, (meta & AMETA_ALT_ON) != 0, (meta & AMETA_META_ON) != 0};
  JinnKeyPhase phase;

  if (action == AKEY_EVENT_ACTION_DOWN) phase = JINN_KEY_PHASE_DOWN;
  else if (action == AKEY_EVENT_ACTION_UP) phase = JINN_KEY_PHASE_UP;
  else return 0;
  if (code >= AKEYCODE_A && code <= AKEYCODE_Z) ch[0] = (char)((shift ? 'A' : 'a') + (code - AKEYCODE_A));
  else if (code >= AKEYCODE_0 && code <= AKEYCODE_9 && !shift) ch[0] = (char)('0' + (code - AKEYCODE_0));
  else switch (code) {
      case AKEYCODE_SPACE: ch[0] = ' '; break;
      case AKEYCODE_PERIOD: ch[0] = '.'; break;
      case AKEYCODE_COMMA: ch[0] = ','; break;
      case AKEYCODE_MINUS: ch[0] = '-'; break;
      case AKEYCODE_DEL: name = "Backspace"; break;
      case AKEYCODE_FORWARD_DEL: name = "Delete"; break;
      case AKEYCODE_ENTER: case AKEYCODE_NUMPAD_ENTER: name = "Enter"; break;
      case AKEYCODE_TAB: name = "Tab"; break;
      case AKEYCODE_ESCAPE: name = "Escape"; break;
      case AKEYCODE_DPAD_LEFT: name = "ArrowLeft"; break;
      case AKEYCODE_DPAD_RIGHT: name = "ArrowRight"; break;
      case AKEYCODE_DPAD_UP: name = "ArrowUp"; break;
      case AKEYCODE_DPAD_DOWN: name = "ArrowDown"; break;
      case AKEYCODE_MOVE_HOME: name = "Home"; break;
      case AKEYCODE_MOVE_END: name = "End"; break;
      case AKEYCODE_PAGE_UP: name = "PageUp"; break;
      case AKEYCODE_PAGE_DOWN: name = "PageDown"; break;
      default: return 0; /* Back and the rest belong to Android */
    }
  if (!h->rendered) return 1;
  if (ch[0]) {
    ok(jinn_renderer_feed_key_at(h->r, (const uint8_t *)ch, 1, phase, mods, AKeyEvent_getRepeatCount(e) > 0,
                                 AKeyEvent_getEventTime(e) / 1e6),
       "feed key");
    if (phase == JINN_KEY_PHASE_DOWN) ok(jinn_renderer_feed_text(h->r, (const uint8_t *)ch, 1), "feed text");
  } else {
    ok(jinn_renderer_feed_key_at(h->r, (const uint8_t *)name, strlen(name), phase, mods,
                                 AKeyEvent_getRepeatCount(e) > 0, AKeyEvent_getEventTime(e) / 1e6),
       "feed key");
  }
  return 1;
}

static int32_t on_input(struct android_app *a, AInputEvent *e) {
  Host *h = (Host *)a->userData;
  if (!h->page) return 0;
  if (AInputEvent_getType(e) == AINPUT_EVENT_TYPE_MOTION) return on_motion(h, e);
  if (AInputEvent_getType(e) == AINPUT_EVENT_TYPE_KEY) return on_key(h, e);
  return 0;
}

/* ---- the activity's commands ----------------------------------------------------------- */

static void window_changed(Host *h) {
  if (!h->window) return;
  ANativeWindow_setBuffersGeometry(h->window, 0, 0, WINDOW_FORMAT_RGBX_8888);
  h->win_w = ANativeWindow_getWidth(h->window);
  h->win_h = ANativeWindow_getHeight(h->window);
  query_insets(h);
  LOGI("window %dx%d, content %dx%d device px (%.0fx%.0f CSS px)", h->win_w, h->win_h, content_w(h), content_h(h),
       content_w(h) / h->scale, content_h(h) / h->scale);
  h->dirty = 1;
}

static void on_cmd(struct android_app *a, int32_t cmd) {
  Host *h = (Host *)a->userData;
  if (!h->page) return;
  switch (cmd) {
    case APP_CMD_INIT_WINDOW:
      h->window = a->window;
      window_changed(h);
      break;
    case APP_CMD_TERM_WINDOW:
      h->window = NULL;
      h->flinging = 0;
      break;
    case APP_CMD_WINDOW_RESIZED:
    case APP_CMD_CONTENT_RECT_CHANGED:
    case APP_CMD_WINDOW_REDRAW_NEEDED:
      window_changed(h);
      break;
    case APP_CMD_CONFIG_CHANGED: {
      float scale = density_scale(h);
      LOGI("configuration changed: system scheme %s, density %d", system_scheme(h), AConfiguration_getDensity(h->android->config));
      if (scale != h->scale) {
        h->scale = scale;
        ok(jinn_renderer_set_scale(h->r, scale), "set scale");
      }
      apply_scheme(h);
      window_changed(h);
      break;
    }
    case APP_CMD_GAINED_FOCUS: h->focused = 1; h->dirty = 1; break;
    case APP_CMD_LOST_FOCUS: h->focused = 0; h->flinging = 0; break;
    case APP_CMD_RESUME: h->resumed = 1; h->dirty = 1; break;
    case APP_CMD_PAUSE: h->resumed = 0; h->flinging = 0; break;
    default: break;
  }
}

/* ---- the loop -------------------------------------------------------------------------- */

void android_main(struct android_app *a) {
  Host h;
  memset(&h, 0, sizeof h);
  h.android = a;
  a->userData = &h;
  a->onAppCmd = on_cmd;
  a->onInputEvent = on_input;
  if (!boot(&h)) {
    LOGE("start-up failed; finishing");
    ANativeActivity_finish(a->activity);
  }

  for (;;) {
    struct android_poll_source *src = NULL;
    int events = 0, timeout, id, watching;
    double next = NAN;
    if (h.r) next = jinn_renderer_advance_time(h.r, now_ms());
    /* Sleep until input or a command, unless a frame is due. */
    if (h.flinging && h.window) timeout = (int)fmax(0, FRAME_MS - (now_ms() - h.last_frame));
    else if (h.dirty && h.window) timeout = 0;
    else if (!isnan(next)) timeout = (int)ceil(next);
    else timeout = -1;
    /* Nothing tells native code that the insets changed (the status bar can
     * turn up after the window does, and the content rect stays the same), so
     * the loop re-reads them: slowly while resumed, faster while the keyboard
     * moves. */
    watching = h.keyboard_shown || now_ms() < h.watch_insets_until;
    if ((watching || h.resumed) && h.window && (timeout < 0 || timeout > (watching ? 100 : INSETS_MS)))
      timeout = watching ? 100 : INSETS_MS;
    id = ALooper_pollOnce(timeout, NULL, &events, (void **)&src);
    while (id >= 0 || id == ALOOPER_POLL_CALLBACK) {
      if (src) src->process(a, src);
      if (a->destroyRequested) break;
      src = NULL;
      id = ALooper_pollOnce(0, NULL, &events, (void **)&src);
    }
    if (a->destroyRequested) break;
    if (!h.page) continue;
    if (h.window && (h.keyboard_shown || now_ms() < h.watch_insets_until ||
                     (h.resumed && now_ms() - h.insets_read_at >= INSETS_MS)))
      query_insets(&h);
    if (h.flinging && h.window && now_ms() - h.last_frame >= FRAME_MS - 1) {
      fling_step(&h);
      h.dirty = 1;
    }
    settle(&h);
  }

  LOGI("%d frames; mean render %.1f ms, mean present %.1f ms, worst render %.1f ms", h.frames,
       h.frames ? h.render_ms_total / h.frames : 0, h.frames ? h.present_ms_total / h.frames : 0, h.render_ms_max);
  if (h.page) {
    app_unmount(h.page);
    demo_flush(h.page, h.doc, NULL);
    demo_destroy(h.page);
  }
  jinn_document_free(h.doc);
  jinn_renderer_free(h.r);
}
