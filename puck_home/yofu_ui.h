// Yofu face flow (v8): consent, listening, mic off, demo time.
// Included from puck_home.ino after recorder_ui.h / settings_ui.h.
// Gestures are touch-only (the side buttons are glued). OTA / Wi-Fi are untouched.
#pragma once
#include <math.h>
#include "yofu_art.h"

#define C_IVORY  0xF7F2FB
#define C_INK    0x16101F
#define C_YPINK  0xFFB0C8
#define C_YMAG   0xFF3D9A
#define C_YVIO   0x9B4DFF
#define C_YORC   0xD08CFF

#define YF_HOLD_MS   1500
#define YF_DTAP_MS   380
#define YF_TAP_MOVE  14
#define YF_SWIPE_MIN 54    // 15% of 360
#define YF_SWIPE_MS  900

enum { YF_CONSENT = 0, YF_LISTEN, YF_MICOFF, YF_TIME };

static int yf_state = YF_CONSENT, yf_before_time = YF_CONSENT;
static lv_obj_t *yf_page, *yf_consent, *yf_listen, *yf_micoff, *yf_time;
static lv_obj_t *yf_hold, *yf_dot, *yf_pulse, *yf_glow, *yf_tdot;
static bool yf_pressing = false, yf_moved = false, yf_hold_fired = false, yf_was_down = false;
static uint32_t yf_press_t = 0, yf_last_tap = 0;
static int yf_press_x = 0, yf_press_y = 0;

static lv_obj_t *yf_put(lv_obj_t *p, const lv_img_dsc_t *src, int x, int y, uint32_t col, bool tint) {
  lv_obj_t *o = lv_img_create(p);
  lv_img_set_src(o, src);
  if (tint) {
    lv_obj_set_style_img_recolor(o, lv_color_hex(col), 0);
    lv_obj_set_style_img_recolor_opa(o, LV_OPA_COVER, 0);
  }
  lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_pos(o, x, y);
  return o;
}

static lv_obj_t *yf_panel(lv_obj_t *p) {
  lv_obj_t *s = lv_obj_create(p);
  lv_obj_remove_style_all(s);
  lv_obj_set_size(s, 360, 360);
  lv_obj_set_pos(s, 0, 0);
  lv_obj_set_style_bg_color(s, lv_color_hex(C_IVORY), 0);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
  lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(s, LV_OBJ_FLAG_CLICKABLE);  // tileview / our poll handle input
  return s;
}

static void yf_show(int s);

static void yf_start_listen() {
  if (rec.state == REC_IDLE) rec_start();     // real capture (same recorder as the Recorder page)
  yf_show(YF_LISTEN);
}

static void yf_stop_listen() {
  if (rec.state == REC_RECORDING || rec.state == REC_PAUSED) rec_stop();
  yf_show(YF_MICOFF);
}

static void yf_yes(lv_event_t *e) { (void)e; yf_start_listen(); }
static void yf_no(lv_event_t *e)  { (void)e; yf_stop_listen(); }   // mic stays / goes off; no rec_start

static lv_obj_t *yf_pill_btn(lv_obj_t *p, int x, int y, int w, int h,
                             uint32_t fill, uint32_t border, uint32_t ink,
                             const lv_img_dsc_t *label, int lx, int ly,
                             lv_event_cb_t cb) {
  lv_obj_t *b = lv_btn_create(p);
  lv_obj_remove_style_all(b);
  lv_obj_set_size(b, w, h);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_style_radius(b, h / 2, 0);
  lv_obj_set_style_bg_color(b, lv_color_hex(fill), 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(b, 3, 0);
  lv_obj_set_style_border_color(b, lv_color_hex(border), 0);
  lv_obj_set_style_border_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(b, lv_color_hex(fill), LV_STATE_PRESSED);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
  yf_put(b, label, lx - x, ly - y, ink, true);
  return b;
}

static void yf_build_consent(lv_obj_t *s) {
  yf_put(s, &yf_bow,          YF_bow_X,          YF_bow_Y,          0, false);
  yf_put(s, &yf_consent_face, YF_consent_face_X, YF_consent_face_Y, 0, false);
  yf_put(s, &yf_txt_listen,   YF_txt_listen_X,   YF_txt_listen_Y,   C_INK, true);
  // Yes / No (SVG 118x50 at (76,276) / (206,276) -> puck +(-20,-20))
  yf_pill_btn(s, 56, 256, 118, 50, C_YMAG, C_INK, 0xFFFFFF, &yf_txt_yes, YF_txt_yes_X, YF_txt_yes_Y, yf_yes);
  yf_pill_btn(s, 186, 256, 118, 50, 0xFFFFFF, C_YVIO, C_YVIO, &yf_txt_no, YF_txt_no_X, YF_txt_no_Y, yf_no);
}

static void yf_build_listen(lv_obj_t *s) {
  yf_put(s, &yf_classic_face, YF_classic_face_X, YF_classic_face_Y, 0, false);
  // soft magenta edge glow (breathes in yofu_tick)
  yf_glow = lv_obj_create(s);
  lv_obj_remove_style_all(yf_glow);
  lv_obj_set_size(yf_glow, 360, 360);
  lv_obj_set_pos(yf_glow, 0, 0);
  lv_obj_set_style_radius(yf_glow, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(yf_glow, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(yf_glow, 7, 0);
  lv_obj_set_style_border_color(yf_glow, lv_color_hex(C_YMAG), 0);
  lv_obj_set_style_border_opa(yf_glow, LV_OPA_30, 0);
  lv_obj_clear_flag(yf_glow, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
  // slightly bigger listening pill, centred
  const int pw = 200, ph = 56, px = 180 - pw / 2, py = 291 - ph / 2;
  lv_obj_t *pill = lv_obj_create(s);
  lv_obj_remove_style_all(pill);
  lv_obj_set_size(pill, pw, ph);
  lv_obj_set_pos(pill, px, py);
  lv_obj_set_style_radius(pill, ph / 2, 0);
  lv_obj_set_style_bg_color(pill, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_bg_opa(pill, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(pill, 3, 0);
  lv_obj_set_style_border_color(pill, lv_color_hex(C_YPINK), 0);
  lv_obj_clear_flag(pill, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
  // pulse ring + solid dot
  yf_pulse = lv_obj_create(s);
  lv_obj_remove_style_all(yf_pulse);
  lv_obj_set_size(yf_pulse, 20, 20);
  lv_obj_set_style_radius(yf_pulse, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(yf_pulse, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(yf_pulse, 3, 0);
  lv_obj_set_style_border_color(yf_pulse, lv_color_hex(C_YMAG), 0);
  lv_obj_clear_flag(yf_pulse, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
  yf_dot = lv_obj_create(s);
  lv_obj_remove_style_all(yf_dot);
  lv_obj_set_size(yf_dot, 20, 20);
  lv_obj_set_style_radius(yf_dot, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(yf_dot, lv_color_hex(C_YMAG), 0);
  lv_obj_set_style_bg_opa(yf_dot, LV_OPA_COVER, 0);
  lv_obj_clear_flag(yf_dot, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
  int dx = px + 28, dy = py + ph / 2;
  lv_obj_set_pos(yf_dot, dx - 10, dy - 10);
  lv_obj_set_pos(yf_pulse, dx - 10, dy - 10);
  yf_put(s, &yf_txt_listening, YF_txt_listening_X, YF_txt_listening_Y, C_INK, true);
}

static void yf_build_micoff(lv_obj_t *s) {
  yf_put(s, &yf_mic,           YF_mic_X,           YF_mic_Y,           0, false);
  yf_put(s, &yf_txt_micoff,    YF_txt_micoff_X,    YF_txt_micoff_Y,    C_INK, true);
  yf_put(s, &yf_txt_notlisten, YF_txt_notlisten_X, YF_txt_notlisten_Y, C_YVIO, true);
  yf_put(s, &yf_txt_hint,      YF_txt_hint_X,      YF_txt_hint_Y,      C_INK, true);
}

static void yf_build_time(lv_obj_t *s) {
  yf_put(s, &yf_time_ring,    YF_time_ring_X,    YF_time_ring_Y,    C_YPINK, true);
  yf_put(s, &yf_time_face,    YF_time_face_X,    YF_time_face_Y,    0, false);
  yf_put(s, &yf_txt_1215,     YF_txt_1215_X,     YF_txt_1215_Y,     C_INK, true);
  lv_obj_t *pm = lv_obj_create(s);
  lv_obj_remove_style_all(pm);
  lv_obj_set_size(pm, 60, 30);
  lv_obj_set_pos(pm, 150, 242);
  lv_obj_set_style_radius(pm, 15, 0);
  lv_obj_set_style_bg_color(pm, lv_color_hex(C_YMAG), 0);
  lv_obj_set_style_bg_opa(pm, LV_OPA_COVER, 0);
  lv_obj_clear_flag(pm, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
  yf_put(s, &yf_txt_pm,       YF_txt_pm_X,       YF_txt_pm_Y,       0xFFFFFF, true);
  yf_put(s, &yf_heart_pink,   YF_heart_pink_X,   YF_heart_pink_Y,   0, false);
  yf_put(s, &yf_heart_orchid, YF_heart_orchid_X, YF_heart_orchid_Y, 0, false);
  yf_tdot = lv_obj_create(s);
  lv_obj_remove_style_all(yf_tdot);
  lv_obj_set_size(yf_tdot, 12, 12);
  lv_obj_set_pos(yf_tdot, 174, 296);
  lv_obj_set_style_radius(yf_tdot, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(yf_tdot, lv_color_hex(C_YMAG), 0);
  lv_obj_set_style_bg_opa(yf_tdot, LV_OPA_COVER, 0);
  lv_obj_clear_flag(yf_tdot, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
}

static void yf_show(int s) {
  yf_state = s;
  lv_obj_add_flag(yf_consent, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(yf_listen,  LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(yf_micoff,  LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(yf_time,    LV_OBJ_FLAG_HIDDEN);
  if (s == YF_CONSENT) lv_obj_clear_flag(yf_consent, LV_OBJ_FLAG_HIDDEN);
  if (s == YF_LISTEN)  lv_obj_clear_flag(yf_listen,  LV_OBJ_FLAG_HIDDEN);
  if (s == YF_MICOFF)  lv_obj_clear_flag(yf_micoff,  LV_OBJ_FLAG_HIDDEN);
  if (s == YF_TIME)    lv_obj_clear_flag(yf_time,    LV_OBJ_FLAG_HIDDEN);
  if (yf_tdot) {
    if (s == YF_TIME && rec.state == REC_RECORDING) lv_obj_clear_flag(yf_tdot, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(yf_tdot, LV_OBJ_FLAG_HIDDEN);
  }
  lv_arc_set_value(yf_hold, 0);
  lv_obj_add_flag(yf_hold, LV_OBJ_FLAG_HIDDEN);
}

static void yf_go_time() {
  if (yf_state != YF_TIME) { yf_before_time = yf_state; yf_show(YF_TIME); }
}
static void yf_leave_time() {
  if (yf_state == YF_TIME) yf_show(yf_before_time);
}

static void yofu_build(lv_obj_t *t) {
  yf_page = t;
  lv_obj_set_style_bg_color(t, lv_color_hex(C_IVORY), 0);
  lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
  yf_consent = yf_panel(t);
  yf_listen  = yf_panel(t);
  yf_micoff  = yf_panel(t);
  yf_time    = yf_panel(t);
  yf_build_consent(yf_consent);
  yf_build_listen(yf_listen);
  yf_build_micoff(yf_micoff);
  yf_build_time(yf_time);
  // hold-to-stop progress ring around the edge (hidden until a hold starts)
  yf_hold = lv_arc_create(t);
  lv_obj_remove_style_all(yf_hold);
  lv_obj_set_size(yf_hold, 356, 356);
  lv_obj_center(yf_hold);
  lv_arc_set_rotation(yf_hold, 270);
  lv_arc_set_bg_angles(yf_hold, 0, 360);
  lv_arc_set_range(yf_hold, 0, 100);
  lv_arc_set_value(yf_hold, 0);
  lv_obj_set_style_arc_width(yf_hold, 8, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(yf_hold, lv_color_hex(C_YMAG), LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(yf_hold, true, LV_PART_INDICATOR);
  lv_obj_set_style_arc_opa(yf_hold, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_arc_opa(yf_hold, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_arc_opa(yf_hold, LV_OPA_TRANSP, LV_PART_KNOB);
  lv_obj_set_style_pad_all(yf_hold, 0, LV_PART_KNOB);
  lv_obj_clear_flag(yf_hold, LV_OBJ_FLAG_CLICKABLE);
  yf_show(YF_CONSENT);
}

static void yofu_leave_tile() {   // leaving the Face tile: drop the demo time overlay
  if (yf_state == YF_TIME) yf_leave_time();
  yf_pressing = false;
  lv_obj_add_flag(yf_hold, LV_OBJ_FLAG_HIDDEN);
}

static void yofu_home() {   // screen-button long press: back to consent (if not mid-recording)
  if (rec.state == REC_IDLE) yf_show(YF_CONSENT);
}

static void yofu_tick(uint32_t now, int page) {
  // --- touch poll (long-press, double-tap, vertical swipe) ---
  lv_indev_t *in = lv_indev_get_next(NULL);
  lv_point_t p = {0, 0};
  bool down = false;
  if (in) {
    down = (in->proc.state == LV_INDEV_STATE_PRESSED);
    lv_indev_get_point(in, &p);
  }
  bool on_face = (page == PG_FACE);
  if (on_face && down && !yf_was_down) {
    yf_pressing = true; yf_moved = false; yf_hold_fired = false;
    yf_press_t = now; yf_press_x = p.x; yf_press_y = p.y;
  }
  if (yf_pressing && down) {
    int dx = p.x - yf_press_x, dy = p.y - yf_press_y;
    if (dx * dx + dy * dy > YF_TAP_MOVE * YF_TAP_MOVE) yf_moved = true;
    bool can_hold = (yf_state == YF_LISTEN) || (yf_state == YF_TIME && rec.state == REC_RECORDING);
    if (on_face && can_hold && !yf_moved && !yf_hold_fired) {
      uint32_t el = now - yf_press_t;
      int pct = (int)((el >= YF_HOLD_MS) ? 100 : (el * 100) / YF_HOLD_MS);
      lv_arc_set_value(yf_hold, pct);
      if (pct >= 4) lv_obj_clear_flag(yf_hold, LV_OBJ_FLAG_HIDDEN);
      if (el >= YF_HOLD_MS) { yf_hold_fired = true; yf_pressing = false; yf_stop_listen(); }
    } else if (yf_moved) {
      lv_obj_add_flag(yf_hold, LV_OBJ_FLAG_HIDDEN);
      lv_arc_set_value(yf_hold, 0);
    }
  }
  if (yf_was_down && !down) {
    // release
    if (on_face && yf_pressing && !yf_hold_fired) {
      int dx = p.x - yf_press_x, dy = p.y - yf_press_y;
      uint32_t el = now - yf_press_t;
      if (yf_moved && (dy < 0 ? -dy : dy) >= YF_SWIPE_MIN && (dy < 0 ? -dy : dy) > ((dx < 0 ? -dx : dx) * 6) / 5 && el < YF_SWIPE_MS) {
        if (yf_state == YF_LISTEN) yf_go_time();
        else if (yf_state == YF_TIME) yf_leave_time();
      } else if (!yf_moved && yf_state == YF_MICOFF) {
        if (now - yf_last_tap < YF_DTAP_MS && yf_last_tap) { yf_last_tap = 0; yf_start_listen(); }
        else yf_last_tap = now;
      }
    }
    yf_pressing = false;
    lv_obj_add_flag(yf_hold, LV_OBJ_FLAG_HIDDEN);
    lv_arc_set_value(yf_hold, 0);
  }
  if (!on_face && yf_state == YF_TIME) yofu_leave_tile();
  yf_was_down = down;

  // --- listening pulse ---
  if (yf_state == YF_LISTEN && yf_dot) {
    uint32_t ph = now % 1600;
    int r = 10 + (int)(ph * 20 / 1600);
    int opa = (int)((1600 - ph) * 90 / 1600);
    lv_obj_set_size(yf_pulse, r * 2, r * 2);
    lv_obj_set_style_border_opa(yf_pulse, opa, 0);
    // keep the ring centred on the same point as the dot
    lv_obj_set_pos(yf_pulse, lv_obj_get_x(yf_dot) + 10 - r, lv_obj_get_y(yf_dot) + 10 - r);
    int beat = 9 + (int)(2.2f * (0.5f + 0.5f * sinf(now / 255.0f)));
    lv_obj_set_size(yf_dot, beat * 2, beat * 2);
    lv_obj_set_pos(yf_dot, (180 - 100 + 28) - beat, (291) - beat);
    int gopa = 18 + (int)(32 * (0.5f + 0.5f * sinf(now / 700.0f)));
    lv_obj_set_style_border_opa(yf_glow, gopa, 0);
  }
}
