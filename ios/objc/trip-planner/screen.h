/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/*
 * The screen: the jinn half of the app, in portable C. It owns the renderer,
 * the document and the page, turns one-finger touches into taps and
 * scrolling, and renders a frame when something changed. The host (main.m)
 * owns the window, the clock and the display; it hands fonts in as bytes,
 * reports the view's size, scale and safe-area insets, feeds touches and
 * presents the frames.
 *
 * Units: positions fed in are device pixels (the frame's pixels); sizes are
 * device pixels; insets and the rectangles returned are CSS px (UIKit points).
 */
#ifndef SCREEN_H
#define SCREEN_H

#include <stddef.h>
#include <stdint.h>

#include "jinn.h"

typedef struct Screen Screen;

typedef struct {
  const uint8_t *bytes;
  size_t len;
} ScreenFont;

enum { SCREEN_TOUCH_BEGAN, SCREEN_TOUCH_MOVED, SCREEN_TOUCH_ENDED, SCREEN_TOUCH_CANCELLED };

/* Create the screen: fonts in registration order (the first is the default
 * family). NULL on failure, with the reason on stderr. */
Screen *screen_new(const ScreenFont *fonts, size_t n_fonts);
void screen_free(Screen *s);

/* The view's size in device pixels, device pixels per CSS px, and the
 * safe-area insets in CSS px. */
void screen_set_viewport(Screen *s, uint32_t width_px, uint32_t height_px, float scale,
                         float inset_top, float inset_right, float inset_bottom,
                         float inset_left);

/* One phase of the primary touch at device pixel (x, y); `time_ms` on the
 * host's monotonic clock. Other fingers are not fed. */
void screen_touch(Screen *s, int phase, float x, float y, double time_ms);

/* Advance timers and scrolling momentum to `now_ms`, then bring the page
 * up to date and render if anything changed. Returns 1 when `*frame` holds a
 * new frame (valid until the next call), else 0. */
int screen_update(Screen *s, double now_ms, JinnFrame *frame);

/* Whether the screen wants another update soon (a touch is down, momentum is
 * running, or the engine has a deadline). While false, the host may sleep
 * until the next input. */
int screen_busy(const Screen *s);

/* For the scripted replay: the centre, in CSS px, of the first element whose
 * attribute `attr` is `value`, or of the first `tag` element inside it whose
 * text is `text` (tag NULL: the element itself). Returns 0 when there is no
 * such element or its centre is off screen. */
int screen_find(Screen *s, const char *attr, const char *value, const char *tag,
                const char *text, float *x, float *y);

#endif
