// Scripted Wisp quick-note demo (v12). Same every time, no real recording.
// 1) Save a note? + Tap to talk  2) listening... (~3 s, live ring)  3) Saved! (tap -> 1)
// Included from puck_home.ino after page constants and yofu_ui.h.
#pragma once
#include "notes_art.h"

#define QN_LISTEN_MS 3000
#define QN_TAP_MOVE  14
#define C_QN_LILAC   0xD9B8FF
#define C_QN_PINK    0xFFB3C8
#define C_QN_TRACK   0x21162F

enum { QN_PROMPT = 0, QN_LISTEN, QN_SAVED };

static int qn_state = QN_PROMPT;
static lv_obj_t *qn_page, *qn_img, *qn_arc;
static uint32_t qn_listen_t = 0;
static bool qn_pressing = false, qn_moved = false, qn_was_down = false;
static int qn_press_x = 0, qn_press_y = 0;

static void qn_set_img(int i) {
  if (!notes_art_load(i) || !qn_img) return;
  lv_img_set_src(qn_img, &notes_dsc);
  lv_obj_invalidate(qn_img);
}

static void qn_show(int s) {
  qn_state = s;
  qn_set_img(s);
  if (s == QN_LISTEN) {
    qn_listen_t = millis();
    if (qn_arc) {
      lv_arc_set_value(qn_arc, 0);
      lv_obj_set_style_arc_color(qn_arc, lv_color_hex(C_QN_LILAC), LV_PART_INDICATOR);
      lv_obj_clear_flag(qn_arc, LV_OBJ_FLAG_HIDDEN);
    }
  } else {
    qn_listen_t = 0;
    if (qn_arc) {
      lv_arc_set_value(qn_arc, 0);
      lv_obj_add_flag(qn_arc, LV_OBJ_FLAG_HIDDEN);
    }
  }
}

static void notes_reset(void) {   // same demo every visit
  qn_pressing = false;
  qn_show(QN_PROMPT);
}

static void notes_build(lv_obj_t *t) {
  qn_page = t;
  lv_obj_set_style_bg_color(t, lv_color_hex(0x16101F), 0);
  lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
  lv_obj_clear_flag(t, LV_OBJ_FLAG_SCROLLABLE);

  qn_img = lv_img_create(t);
  lv_obj_set_pos(qn_img, 0, 0);
  lv_obj_clear_flag(qn_img, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

  // Slim lilac-to-pink ring over the listening face (image has no baked ring).
  // Path radius 149 = 166 in the 400 viewBox, scaled to 360.
  qn_arc = lv_arc_create(t);
  lv_obj_remove_style_all(qn_arc);
  lv_obj_set_size(qn_arc, 304, 304);
  lv_obj_center(qn_arc);
  lv_arc_set_rotation(qn_arc, 270);
  lv_arc_set_bg_angles(qn_arc, 0, 360);
  lv_arc_set_range(qn_arc, 0, 100);
  lv_arc_set_value(qn_arc, 0);
  lv_obj_set_style_arc_width(qn_arc, 6, LV_PART_MAIN);
  lv_obj_set_style_arc_width(qn_arc, 6, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(qn_arc, lv_color_hex(C_QN_TRACK), LV_PART_MAIN);
  lv_obj_set_style_arc_opa(qn_arc, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_arc_color(qn_arc, lv_color_hex(C_QN_LILAC), LV_PART_INDICATOR);
  lv_obj_set_style_arc_opa(qn_arc, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(qn_arc, true, LV_PART_INDICATOR);
  lv_obj_set_style_arc_opa(qn_arc, LV_OPA_TRANSP, LV_PART_KNOB);
  lv_obj_set_style_bg_opa(qn_arc, LV_OPA_TRANSP, LV_PART_KNOB);
  lv_obj_set_style_pad_all(qn_arc, 0, LV_PART_KNOB);
  lv_obj_clear_flag(qn_arc, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(qn_arc, LV_OBJ_FLAG_HIDDEN);

  qn_show(QN_PROMPT);
}

static void notes_tick(uint32_t now, int page) {
  if (page != PG_NOTES) {
    if (qn_state != QN_PROMPT || qn_pressing) notes_reset();
    qn_was_down = false;
    return;
  }

  if (qn_state == QN_LISTEN && qn_listen_t) {
    uint32_t el = now - qn_listen_t;
    int pct = (el >= QN_LISTEN_MS) ? 100 : (int)(el * 100 / QN_LISTEN_MS);
    if (qn_arc) {
      lv_arc_set_value(qn_arc, pct);
      // lerp lilac -> pink
      int r = 0xD9 + (0xFF - 0xD9) * pct / 100;
      int g = 0xB8 + (0xB3 - 0xB8) * pct / 100;
      int b = 0xFF + (0xC8 - 0xFF) * pct / 100;
      lv_obj_set_style_arc_color(qn_arc, lv_color_hex((r << 16) | (g << 8) | b), LV_PART_INDICATOR);
    }
    if (el >= QN_LISTEN_MS) qn_show(QN_SAVED);
  }

  // Tap: prompt -> listening, saved -> prompt. Ignore movement so a page swipe isn't a tap.
  lv_indev_t *in = lv_indev_get_next(NULL);
  lv_point_t p = {0, 0};
  bool down = false;
  if (in) {
    down = (in->proc.state == LV_INDEV_STATE_PRESSED);
    lv_indev_get_point(in, &p);
  }
  if (down && !qn_was_down) {
    qn_pressing = true; qn_moved = false;
    qn_press_x = p.x; qn_press_y = p.y;
  }
  if (qn_pressing && down) {
    int dx = p.x - qn_press_x, dy = p.y - qn_press_y;
    if (dx * dx + dy * dy > QN_TAP_MOVE * QN_TAP_MOVE) qn_moved = true;
  }
  if (qn_was_down && !down) {
    if (qn_pressing && !qn_moved && qn_state != QN_LISTEN) {
      if (qn_state == QN_PROMPT) qn_show(QN_LISTEN);
      else qn_show(QN_PROMPT);
    }
    qn_pressing = false;
  }
  qn_was_down = down;
}
