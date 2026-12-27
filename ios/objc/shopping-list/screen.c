/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * The screen (screen.h): renderer, document and page, and the touch policy.
 *
 * jinn's C API takes pointer and wheel input; a finger is neither, so this
 * file decides what a touch means, as a scroll view does:
 *
 *   - a touch that stays within 10 CSS px is a tap: the press is fed after
 *     PRESS_DELAY_MS (so a control shows it is pressed) or at the latest on
 *     release, then the release at the same place;
 *   - once it moves further, it is a pan: a pressed control gets a cancel,
 *     and every movement is fed as a scroll at the point where the finger
 *     came down, in the opposite direction (content follows the finger);
 *   - a pan released while moving keeps scrolling with decaying speed
 *     (momentum), advanced by screen_update from the host's display clock.
 *
 * A finger never hovers, so the pointer leaves the canvas after each touch.
 *
 * Keyboard input arrives as committed text (screen_type) and the two keys a
 * software keyboard sends besides text, Backspace and Return (screen_key).
 * Whether to show the keyboard is read from jinn after every update: it shows
 * while an editable text control has focus.
 */
#include "screen.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "jinn_kit.h"
#include "jinn_rt.h"
#include "jinn_sdk.h"
#include "shopping.h"

#define SLOP_CSS 10.0f       /* movement that turns a tap into a pan */
#define PRESS_DELAY_MS 90.0  /* how long a still finger waits before pressing */
#define DECAY_PER_MS 0.998   /* momentum: velocity kept per millisecond */
#define MIN_FLING 0.05f      /* device px per ms below which momentum stops */

struct Screen {
  JinnRenderer *r;
  JinnDocument *doc;
  jinn_ids ids;
  app *page;
  Shopping shopping;
  uint64_t focused;       /* the element that has focus, from focus and blur events */
  int dark;
  uint32_t width, height; /* device px */
  float scale;
  int dirty;              /* the viewport changed: render even if nothing else did */
  int diagnostics_shown;
  /* the primary touch */
  int touching, pressed, panning;
  float start_x, start_y, last_x, last_y; /* device px */
  double start_ms, last_ms;
  float vx, vy;           /* finger velocity, device px per ms */
  /* momentum after a pan */
  int flinging;
  double fling_ms;
  double wake_ms;         /* the engine's next deadline, or NAN */
};

static const JinnModifiers no_modifiers = {false, false, false, false};

static int ok(JinnStatus status, const char *what) {
  const uint8_t *err = NULL;
  size_t len = 0;
  if (status == JINN_STATUS_OK) return 1;
  jinn_last_error_json(&err, &len);
  fprintf(stderr, "shopping-list: %s failed: %.*s\n", what, (int)len,
          err ? (const char *)err : "");
  return 0;
}

static void pointer(Screen *s, float x, float y, int32_t button, JinnPointerPhase phase,
                    double time_ms) {
  ok(jinn_renderer_feed_pointer_with(s->r, x, y, button, phase, no_modifiers, time_ms), "pointer");
}

Screen *screen_new(const ScreenFont *fonts, size_t n_fonts, int dark) {
  Screen *s;
  size_t i;
  if (jinn_abi_version() != JINN_ABI_VERSION) {
    fprintf(stderr, "shopping-list: library ABI %u, headers %u\n", jinn_abi_version(),
            (unsigned)JINN_ABI_VERSION);
    return NULL;
  }
  s = calloc(1, sizeof *s);
  if (!s) return NULL;
  s->scale = 1.0f;
  s->dark = dark;
  s->wake_ms = NAN;
  s->r = jinn_renderer_new();
  s->doc = jinn_document_new();
  if (!s->r || !s->doc) goto fail;
  for (i = 0; i < n_fonts; i++) {
    uint32_t font_id = 0; /* the library refuses a NULL here, whatever jinn.h says */
    if (!ok(jinn_renderer_add_font(s->r, fonts[i].bytes, fonts[i].len, &font_id), "add font"))
      goto fail;
  }
  if (!ok(jinn_kit_install(s->r), "install Kit icons")) goto fail;

  /* One id source for everything that patches the document. The list is
   * filled before the page is mounted, so its first patch holds the items. */
  if (!ok(jinn_ids_after(&s->ids, s->doc), "ids")) goto fail;
  s->page = app_new(&s->ids, NULL, &s->shopping);
  if (!s->page) goto fail;
  shopping_init(&s->shopping, s->page);
  app_mount(s->page, 0, 0);
  if (app_flush(s->page, s->doc, NULL) != JINN_STATUS_OK) {
    fprintf(stderr, "shopping-list: first flush: %s\n", app_flush_error(s->page));
    goto fail;
  }
  /* The Kit stylesheet and theme (the order in jinn_kit.h). The page names
   * the iOS theme itself; "auto" would ask the library for its platform. */
  if (!ok(jinn_kit_install_style(s->doc, app_root(s->page), jinn_ids_next(&s->ids),
                                 jinn_ids_next(&s->ids)),
          "install Kit style") ||
      !ok(jinn_kit_apply_theme(s->doc, app_root(s->page), "ios", dark ? "dark" : "light", NULL),
             "apply theme"))
    goto fail;
  fprintf(stderr, "shopping-list: jinn SDK %s for %s, ABI %u, platform theme \"%s\"\n",
          JINN_SDK_VERSION, JINN_SDK_TARGET, jinn_abi_version(), jinn_kit_platform_theme());
  return s;
fail:
  screen_free(s);
  return NULL;
}

void screen_free(Screen *s) {
  if (!s) return;
  if (s->page) {
    app_unmount(s->page);
    app_flush(s->page, s->doc, NULL);
    app_free(s->page);
  }
  jinn_document_free(s->doc);
  jinn_renderer_free(s->r);
  free(s);
}

void screen_set_viewport(Screen *s, uint32_t width_px, uint32_t height_px, float scale,
                         float inset_top, float inset_right, float inset_bottom,
                         float inset_left) {
  if (scale != s->scale) {
    ok(jinn_renderer_set_scale(s->r, scale), "set scale");
    s->scale = scale;
  }
  s->width = width_px;
  s->height = height_px;
  app_set_inset_top(s->page, inset_top);
  app_set_inset_right(s->page, inset_right);
  app_set_inset_bottom(s->page, inset_bottom);
  app_set_inset_left(s->page, inset_left);
  s->dirty = 1;
}

/* ---- touches ------------------------------------------------------------------------ */

static void press(Screen *s, double time_ms) {
  pointer(s, s->start_x, s->start_y, 0, JINN_POINTER_PHASE_DOWN, time_ms);
  s->pressed = 1;
}

static void lift(Screen *s) {
  ok(jinn_renderer_pointer_leave(s->r), "pointer leave");
  s->touching = s->pressed = s->panning = 0;
}

void screen_touch(Screen *s, int phase, float x, float y, double time_ms) {
  jinn_renderer_advance_time(s->r, time_ms);
  switch (phase) {
  case SCREEN_TOUCH_BEGAN:
    s->flinging = 0;
    s->touching = 1;
    s->pressed = s->panning = 0;
    s->start_x = s->last_x = x;
    s->start_y = s->last_y = y;
    s->start_ms = s->last_ms = time_ms;
    s->vx = s->vy = 0;
    break;
  case SCREEN_TOUCH_MOVED:
    if (!s->touching) break;
    if (s->panning) {
      float dx = x - s->last_x, dy = y - s->last_y;
      double dt = time_ms - s->last_ms;
      /* Content follows the finger: a finger moving up reveals what is below. */
      ok(jinn_renderer_feed_scroll(s->r, s->start_x, s->start_y, -dx, -dy), "scroll");
      if (dt > 0) {
        s->vx = 0.6f * (float)(dx / dt) + 0.4f * s->vx;
        s->vy = 0.6f * (float)(dy / dt) + 0.4f * s->vy;
      }
      s->last_x = x;
      s->last_y = y;
      s->last_ms = time_ms;
    } else if (hypotf(x - s->start_x, y - s->start_y) / s->scale > SLOP_CSS) {
      s->panning = 1;
      if (s->pressed) pointer(s, x, y, 0, JINN_POINTER_PHASE_CANCEL, time_ms);
      s->pressed = 0;
      s->last_x = x;
      s->last_y = y;
      s->last_ms = time_ms;
    } else if (s->pressed) {
      pointer(s, x, y, -1, JINN_POINTER_PHASE_MOVE, time_ms);
    }
    break;
  case SCREEN_TOUCH_ENDED:
    if (!s->touching) break;
    if (s->panning) {
      /* A finger that rested before lifting does not throw the content. */
      if (time_ms - s->last_ms < 60 && hypotf(s->vx, s->vy) > MIN_FLING) {
        s->flinging = 1;
        s->fling_ms = time_ms;
      }
    } else {
      if (!s->pressed) press(s, time_ms);
      pointer(s, s->start_x, s->start_y, 0, JINN_POINTER_PHASE_UP, time_ms);
    }
    lift(s);
    break;
  default: /* SCREEN_TOUCH_CANCELLED: the system took the touch */
    if (!s->touching) break;
    if (s->pressed) pointer(s, x, y, 0, JINN_POINTER_PHASE_CANCEL, time_ms);
    lift(s);
    break;
  }
}

/* ---- the keyboard and the appearance ------------------------------------------------ */

void screen_type(Screen *s, const char *utf8) {
  ok(jinn_renderer_feed_text(s->r, (const uint8_t *)utf8, strlen(utf8)), "type");
}

void screen_key(Screen *s, const char *key, double time_ms) {
  ok(jinn_renderer_feed_key_at(s->r, (const uint8_t *)key, strlen(key), JINN_KEY_PHASE_DOWN,
                               no_modifiers, false, time_ms),
     "key down");
  ok(jinn_renderer_feed_key_at(s->r, (const uint8_t *)key, strlen(key), JINN_KEY_PHASE_UP,
                               no_modifiers, false, time_ms),
     "key up");
}

void screen_set_dark(Screen *s, int dark) {
  if (dark == s->dark) return;
  s->dark = dark;
  ok(jinn_kit_apply_theme(s->doc, app_root(s->page), "ios", dark ? "dark" : "light", NULL),
     "apply theme");
  s->dirty = 1;
}

int screen_wants_keyboard(Screen *s, const char **hint) {
  static char kind[16];
  const uint8_t *p = NULL;
  size_t len = 0;
  jinn_json_doc d;
  const jinn_json *h;
  if (jinn_renderer_text_input_state_json(s->r, &p, &len) != JINN_STATUS_OK) return 0;
  snprintf(kind, sizeof kind, "text");
  if (jinn_json_parse(&d, p, len) == JINN_STATUS_OK && (h = jinn_json_get(&d.root, "hint")) != NULL &&
      h->type == JINN_JSON_STRING)
    snprintf(kind, sizeof kind, "%s", h->string);
  jinn_json_free(&d);
  *hint = kind;
  return 1;
}

void screen_reveal_focus(Screen *s) {
  char json[64];
  if (s->focused == 0) return;
  snprintf(json, sizeof json, "{\"node\":%llu,\"align\":\"nearest\"}",
           (unsigned long long)s->focused);
  ok(jinn_renderer_scroll_into_view_json(s->r, (const uint8_t *)json, strlen(json)),
     "scroll into view");
}

/* ---- the loop ----------------------------------------------------------------------- */

/* Drain events into the page, flush its changes, render; until quiet.
 * Returns 1 if a frame was rendered; `*scrolled` counts scroll events. */
static int settle(Screen *s, JinnFrame *frame, int *scrolled) {
  int rendered = 0, rounds;
  for (rounds = 0; rounds < 8; rounds++) {
    const uint8_t *ev = NULL;
    size_t len = 0;
    JinnStatus st;
    uint64_t before = jinn_document_revision(s->doc), rev = 0;
    while ((st = jinn_renderer_poll_event_json(s->r, &ev, &len)) == JINN_STATUS_OK) {
      jinn_event parsed;
      int handled = app_dispatch(s->page, ev, len);
      if (jinn_event_parse(&parsed, ev, len) == JINN_STATUS_OK) {
        if (parsed.type == JINN_EVENT_SCROLL) (*scrolled)++;
        if (parsed.type == JINN_EVENT_FOCUS) s->focused = parsed.target;
        if (parsed.type == JINN_EVENT_BLUR && parsed.target == s->focused) s->focused = 0;
        /* Semantic events go to the log; raw pointers, scrolls and focus do not. */
        if (parsed.type != JINN_EVENT_POINTER && parsed.type != JINN_EVENT_SCROLL &&
            parsed.type != JINN_EVENT_FOCUS && parsed.type != JINN_EVENT_BLUR &&
            parsed.type != JINN_EVENT_KEY)
          fprintf(stderr, "shopping-list: event %.*s%s\n", (int)len, (const char *)ev,
                  handled ? "" : " (no handler)");
      }
      jinn_event_free(&parsed);
    }
    if (st != JINN_STATUS_EMPTY) ok(st, "poll events");
    if (app_flush(s->page, s->doc, &rev) != JINN_STATUS_OK)
      fprintf(stderr, "shopping-list: flush failed: %s\n", app_flush_error(s->page));
    if (jinn_document_revision(s->doc) == before && !jinn_renderer_needs_redraw(s->r) &&
        !s->dirty)
      break;
    s->dirty = 0;
    if (!ok(jinn_renderer_render(s->r, s->doc, s->width, s->height, frame), "render")) break;
    rendered = 1;
    {
      const uint8_t *d = NULL;
      size_t dlen = 0;
      if (jinn_renderer_diagnostics_json(s->r, &d, &dlen) == JINN_STATUS_OK &&
          !(dlen == 2 && memcmp(d, "[]", 2) == 0) && s->diagnostics_shown < 3) {
        s->diagnostics_shown++;
        fprintf(stderr, "shopping-list: render diagnostics: %.*s\n", (int)dlen, (const char *)d);
      }
    }
  }
  return rendered;
}

int screen_update(Screen *s, double now_ms, JinnFrame *frame) {
  int scrolled = 0, rendered;
  double wait;
  if (s->width == 0 || s->height == 0) return 0;
  wait = jinn_renderer_advance_time(s->r, now_ms);
  s->wake_ms = isnan(wait) ? NAN : now_ms + wait;
  /* A finger that stays put long enough presses what it is on. */
  if (s->touching && !s->pressed && !s->panning && now_ms - s->start_ms >= PRESS_DELAY_MS)
    press(s, s->start_ms + PRESS_DELAY_MS);
  if (s->flinging) {
    double dt = now_ms - s->fling_ms;
    if (dt > 0) {
      float keep = (float)pow(DECAY_PER_MS, dt);
      /* Distance covered while the speed decays over dt. */
      float travel = (float)((1.0 - keep) / -log(DECAY_PER_MS));
      ok(jinn_renderer_feed_scroll(s->r, s->start_x, s->start_y, -s->vx * travel,
                                   -s->vy * travel),
         "momentum");
      s->vx *= keep;
      s->vy *= keep;
      s->fling_ms = now_ms;
    }
  }
  rendered = settle(s, frame, &scrolled);
  /* Momentum ends when it is slow, or when the content stopped moving (an edge). */
  if (s->flinging && (hypotf(s->vx, s->vy) < MIN_FLING || scrolled == 0)) s->flinging = 0;
  return rendered;
}

int screen_busy(const Screen *s) {
  return (s->touching && !s->pressed && !s->panning) || s->flinging || !isnan(s->wake_ms);
}

/* ---- finding things for the replay -------------------------------------------------- */

static void text_of(const jinn_json *n, jinn_buf *out) {
  const jinn_json *t = jinn_json_get(n, "text"), *kids = jinn_json_get(n, "children");
  size_t i;
  if (t != NULL) jinn_buf_puts(out, t->string);
  for (i = 0; kids != NULL && i < kids->length; i++) text_of(jinn_json_at(kids, i), out);
}

/* Whether `s` is `want` with white space around it ignored. */
static int trimmed_equals(const char *s, const char *want) {
  size_t n = strlen(s), w = strlen(want);
  while (n > 0 && strchr(" \t\r\n", s[n - 1])) n--;
  while (n > 0 && strchr(" \t\r\n", *s)) s++, n--;
  return n == w && memcmp(s, want, n) == 0;
}

static uint64_t find_tag_text(const jinn_json *n, const char *tag, const char *text) {
  const jinn_json *t = jinn_json_get(n, "tag"), *kids = jinn_json_get(n, "children");
  size_t i;
  if (t != NULL && strcmp(t->string, tag) == 0) {
    jinn_buf buf;
    int same;
    jinn_buf_init(&buf);
    text_of(n, &buf);
    same = buf.p != NULL && trimmed_equals(buf.p, text);
    jinn_buf_free(&buf);
    if (same) return jinn_json_get(n, "id")->uint;
  }
  for (i = 0; kids != NULL && i < kids->length; i++) {
    uint64_t found = find_tag_text(jinn_json_at(kids, i), tag, text);
    if (found != 0) return found;
  }
  return 0;
}

int screen_find(Screen *s, const char *attr, const char *value, const char *tag,
                const char *text, float *x, float *y) {
  uint64_t node = 0;
  JinnRect rc;
  if (jinn_document_find_by_attribute(s->doc, (const uint8_t *)attr, strlen(attr),
                                      (const uint8_t *)value, strlen(value),
                                      &node) != JINN_STATUS_OK)
    return 0;
  if (tag != NULL) {
    const uint8_t *p = NULL;
    size_t len = 0;
    jinn_json_doc d;
    if (jinn_document_node_json(s->doc, node, &p, &len) != JINN_STATUS_OK) return 0;
    if (jinn_json_parse(&d, p, len) != JINN_STATUS_OK) {
      jinn_json_free(&d);
      return 0;
    }
    node = find_tag_text(&d.root, tag, text);
    jinn_json_free(&d);
    if (node == 0) return 0;
  }
  if (jinn_renderer_node_rect(s->r, node, &rc) != JINN_STATUS_OK) return 0;
  *x = rc.x + rc.w / 2;
  *y = rc.y + rc.h / 2;
  return *x >= 0 && *y >= 0 && *x < (float)s->width / s->scale && *y < (float)s->height / s->scale;
}
