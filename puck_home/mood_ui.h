// Mood page (v14): "Rate your mood" -> "Feeling" (multi-select pills) -> "Saved!" + 7-day dots.
// Stored per day in NVS (Preferences "mood"): tier 1..5 (Terrible..Great = 1,3,5,7,9 /10),
// feelings bitmask, time of day. Drawn only with LVGL primitives (no images). Included after notes_ui.h.
#pragma once
#include <Preferences.h>

#define MD_GREEN   0x2FB36B
#define MD_GREEN_L 0xE6F7EE
#define MD_GREY    0x9AA1AB
#define MD_GREY_L  0xB4BAC3
#define MD_INK     0x23272E
#define MD_BG      0xE9ECF0
#define MD_PILL    0xF4B6DC
#define MD_PILL_TX 0x7A2A57
#define MD_PILL_ON 0xE0529E
#define MD_NF      20

enum { MV_RATE = 0, MV_FEEL, MV_SAVED };
static const char *md_tier_name[5] = {"Terrible", "Meh", "Fine", "Good", "Great"};
static const int md_tier_score[5] = {1, 3, 5, 7, 9};
static const uint32_t md_tier_col[5] = {0xF08A8A, 0xF5B27A, 0xF3D77A, 0x9ED98F, 0x35B56D};
static const char *md_feel_name[MD_NF] = {"Calm", "Confident", "Content", "Excited", "Fulfilled", "Grateful", "Happy",
  "Hopeful", "Inspired", "Loved", "Motivated", "Peaceful", "Proud", "Relieved",
  "Tired", "Stressed", "Anxious", "Sad", "Lonely", "Angry"};
static const uint8_t md_pos_set[14] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13};
static const uint8_t md_low_set[10] = {14, 15, 16, 17, 18, 19, 0, 2, 7, 13};   // low mood: negatives + a few gentle ones

struct MoodRec { uint8_t tier; uint8_t pad; uint16_t mins; uint32_t feel; };   // tier 0 = no entry; mins 0xFFFF = clock not set
struct MoodLog { uint32_t magic; uint32_t last_day; MoodRec r[7]; };
static MoodLog md_log;
static bool md_loaded = false;
static uint32_t md_pseudo_day = 1;

static lv_obj_t *md_rate, *md_feelv, *md_done, *md_badge, *md_badge_l, *md_next, *md_next_l, *md_list, *md_ok;
static lv_obj_t *md_face[5], *md_flbl[5], *md_part[5][3];
static uint8_t md_part_kind[5][3];   // 0 dot, 1 arc, 2 line
static lv_obj_t *md_sum_l, *md_time_l, *md_dot[7], *md_dotl[7];
static int md_view = MV_RATE, md_sel = -1;
static uint32_t md_mask = 0, md_shown = 0;
static bool md_need_enter = true;
static uint32_t md_last_chk = 0;

static bool md_clock_ok() { return time(nullptr) > (time_t)EPOCH_2026; }
static uint32_t md_real_day() {
  ensure_tz(); time_t t = time(nullptr); struct tm tm; localtime_r(&t, &tm);
  int y = tm.tm_year + 1900, m = tm.tm_mon + 1, d = tm.tm_mday;   // local civil date -> days since 1970-01-01
  y -= m <= 2; int era = y / 400; int yoe = y - era * 400;
  int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return (uint32_t)(era * 146097 + doe - 719468);
}
static void md_load() {
  if (md_loaded) return;
  md_loaded = true;
  Preferences p; p.begin("mood", true);
  size_t n = p.getBytes("log", &md_log, sizeof md_log);
  p.end();
  if (n != sizeof md_log || md_log.magic != 0x4D4F4F44) { memset(&md_log, 0, sizeof md_log); md_log.magic = 0x4D4F4F44; }
  // no usable clock: each restart counts as the next day (counter mode), so the 7-day row still moves
  if (!md_clock_ok()) md_pseudo_day = (md_log.last_day > 0 && md_log.last_day < 10000) ? md_log.last_day + 1 : (md_log.last_day ? md_log.last_day : 1);
}
static void md_save_log() { Preferences p; p.begin("mood", false); p.putBytes("log", &md_log, sizeof md_log); p.end(); }
static uint32_t md_today() {   // rolls the 7-day window and returns today's day number
  md_load();
  uint32_t today = md_clock_ok() ? md_real_day() : md_pseudo_day;
  if (md_log.last_day == 0) { md_log.last_day = today; return today; }
  if (md_log.last_day < 10000 && today >= 10000) { md_log.last_day = today; return today; }   // counter -> real clock
  if (today > md_log.last_day) {
    uint32_t d = today - md_log.last_day;
    if (d >= 7) memset(md_log.r, 0, sizeof md_log.r);
    else { memmove(&md_log.r[0], &md_log.r[d], (7 - d) * sizeof(MoodRec)); memset(&md_log.r[7 - d], 0, d * sizeof(MoodRec)); }
    md_log.last_day = today;
  }
  return md_log.last_day;   // clock moved back: keep the last known day
}
static void md_fmt_time(char *o, size_t n, uint16_t mins) {
  if (mins == 0xFFFF) { snprintf(o, n, "Today"); return; }
  int h = mins / 60, m = mins % 60; const char *ap = h >= 12 ? "PM" : "AM"; h %= 12; if (!h) h = 12;
  snprintf(o, n, "%d:%02d %s", h, m, ap);
}

// ---------- small widget helpers ----------
static lv_obj_t *md_lbl(lv_obj_t *p, const lv_font_t *f, uint32_t col, int x, int y, int w, const char *t) {
  lv_obj_t *l = lv_label_create(p);
  lv_obj_set_style_text_font(l, f, 0); lv_obj_set_style_text_color(l, lv_color_hex(col), 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_long_mode(l, LV_LABEL_LONG_CLIP); lv_obj_set_width(l, w);
  lv_label_set_text(l, t); lv_obj_set_pos(l, x, y);
  lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
  return l;
}
static lv_obj_t *md_circle(lv_obj_t *p, int x, int y, int d, uint32_t col) {
  lv_obj_t *o = lv_obj_create(p); lv_obj_remove_style_all(o);
  lv_obj_set_size(o, d, d); lv_obj_set_pos(o, x, y);
  lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(o, lv_color_hex(col), 0); lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
  return o;
}
static lv_obj_t *md_arc(lv_obj_t *p, int x, int y, int s, int a0, int a1, uint32_t col) {   // stroke-only arc, angles clockwise from 3 o'clock
  lv_obj_t *a = lv_arc_create(p); lv_obj_remove_style_all(a);
  lv_obj_set_size(a, s, s); lv_obj_set_pos(a, x, y);
  lv_arc_set_rotation(a, 0); lv_arc_set_bg_angles(a, a0, a1); lv_arc_set_range(a, 0, 100); lv_arc_set_value(a, 0);
  lv_obj_set_style_arc_width(a, 3, LV_PART_MAIN); lv_obj_set_style_arc_color(a, lv_color_hex(col), LV_PART_MAIN);
  lv_obj_set_style_arc_opa(a, LV_OPA_COVER, LV_PART_MAIN); lv_obj_set_style_arc_rounded(a, true, LV_PART_MAIN);
  lv_obj_set_style_arc_opa(a, LV_OPA_TRANSP, LV_PART_INDICATOR); lv_obj_set_style_arc_width(a, 0, LV_PART_INDICATOR);
  lv_obj_set_style_arc_opa(a, LV_OPA_TRANSP, LV_PART_KNOB); lv_obj_set_style_pad_all(a, 0, LV_PART_KNOB);
  lv_obj_clear_flag(a, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
  return a;
}
static lv_obj_t *md_pill(lv_obj_t *p, int x, int y, int w, int h, uint32_t bg, uint32_t border, uint32_t tx, const char *t, lv_event_cb_t cb) {
  lv_obj_t *b = lv_btn_create(p); lv_obj_remove_style_all(b);
  lv_obj_set_size(b, w, h); lv_obj_set_pos(b, x, y);
  lv_obj_set_style_radius(b, h / 2, 0);
  lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0); lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  if (border) { lv_obj_set_style_border_width(b, 2, 0); lv_obj_set_style_border_color(b, lv_color_hex(border), 0); }
  lv_obj_t *l = lv_label_create(b);
  lv_obj_set_style_text_font(l, &lv_font_montserrat_16, 0); lv_obj_set_style_text_color(l, lv_color_hex(tx), 0);
  lv_label_set_text(l, t); lv_obj_center(l);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
  return b;
}
static void md_bounce(lv_obj_t *o, int rise) {
  lv_anim_t a; lv_anim_init(&a); lv_anim_set_var(&a, o);
  int y = lv_obj_get_y(o);
  lv_anim_set_values(&a, y - rise, y); lv_anim_set_time(&a, 520);
  lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);
  lv_anim_set_path_cb(&a, lv_anim_path_bounce);
  lv_anim_start(&a);
}

// ---------- step 1: rate ----------
static void md_style_faces() {
  for (int i = 0; i < 5; i++) {
    bool on = (i == md_sel); uint32_t c = on ? MD_GREEN : MD_GREY;
    lv_obj_set_style_outline_color(md_face[i], lv_color_hex(on ? MD_GREEN : MD_GREY_L), 0);
    lv_obj_set_style_bg_color(md_face[i], lv_color_hex(on ? MD_GREEN_L : 0xFFFFFF), 0);
    for (int k = 0; k < 3; k++) {
      lv_obj_t *o = md_part[i][k]; if (!o) continue;
      if (md_part_kind[i][k] == 1) lv_obj_set_style_arc_color(o, lv_color_hex(c), LV_PART_MAIN);
      else lv_obj_set_style_bg_color(o, lv_color_hex(c), 0);
    }
    lv_obj_set_style_text_color(md_flbl[i], lv_color_hex(on ? MD_GREEN : MD_GREY), 0);
  }
  if (md_sel >= 0) {
    char b[24]; snprintf(b, sizeof b, "%s %d/10", md_tier_name[md_sel], md_tier_score[md_sel]);
    lv_label_set_text(md_badge_l, b); lv_obj_clear_flag(md_badge, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(md_next, lv_color_hex(MD_GREEN), 0); lv_obj_add_flag(md_next, LV_OBJ_FLAG_CLICKABLE);
  } else {
    lv_obj_add_flag(md_badge, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(md_next, lv_color_hex(0xC9CED6), 0); lv_obj_clear_flag(md_next, LV_OBJ_FLAG_CLICKABLE);
  }
}
static void md_face_cb(lv_event_t *e) {
  md_sel = (int)(intptr_t)lv_event_get_user_data(e);
  Serial.printf("[mood] rate %d\n", md_sel);
  md_style_faces();
}

// ---------- step 2: feeling ----------
static void md_pill_style(lv_obj_t *b, int idx) {
  bool on = (md_mask >> idx) & 1;
  lv_obj_set_style_bg_color(b, lv_color_hex(on ? MD_PILL_ON : MD_PILL), 0);
  lv_obj_set_style_border_width(b, on ? 2 : 0, 0);
  lv_obj_set_style_border_color(b, lv_color_hex(0x9C2A6B), 0);
  lv_obj_t *l = lv_obj_get_child(b, 0);
  char t[28]; if (on) snprintf(t, sizeof t, LV_SYMBOL_OK " %s", md_feel_name[idx]); else snprintf(t, sizeof t, "%s", md_feel_name[idx]);
  lv_label_set_text(l, t);
  lv_obj_set_style_text_color(l, lv_color_hex(on ? 0xFFFFFF : MD_PILL_TX), 0);
}
static void md_pill_cb(lv_event_t *e) {
  int idx = (int)(intptr_t)lv_event_get_user_data(e);
  md_mask ^= (1u << idx);
  md_pill_style(lv_event_get_target(e), idx);
}
static void md_build_pills() {
  lv_obj_clean(md_list);
  md_shown = 0;
  bool low = (md_sel >= 0 && md_sel <= 2);
  int n = low ? 10 : 14;
  for (int k = 0; k < n; k++) {
    int idx = low ? md_low_set[k] : md_pos_set[k];
    md_shown |= (1u << idx);
    lv_obj_t *b = lv_btn_create(md_list); lv_obj_remove_style_all(b);
    lv_obj_set_height(b, 32); lv_obj_set_width(b, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_hor(b, 14, 0); lv_obj_set_style_radius(b, 16, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_t *l = lv_label_create(b); lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0); lv_obj_center(l);
    lv_label_set_text(l, md_feel_name[idx]);
    lv_obj_add_event_cb(b, md_pill_cb, LV_EVENT_CLICKED, (void *)(intptr_t)idx);
    md_pill_style(b, idx);
  }
  lv_obj_scroll_to_y(md_list, 0, LV_ANIM_OFF);
}

// ---------- step 3: saved ----------
static void md_refresh_dots() {
  uint32_t today = md_today();
  bool real = md_clock_ok();
  for (int i = 0; i < 7; i++) {
    const MoodRec &r = md_log.r[i];
    bool has = r.tier >= 1 && r.tier <= 5;
    lv_obj_set_style_bg_color(md_dot[i], lv_color_hex(has ? md_tier_col[r.tier - 1] : 0xF2F3F5), 0);
    lv_obj_set_style_outline_width(md_dot[i], i == 6 ? 3 : (has ? 0 : 2), 0);
    lv_obj_set_style_outline_color(md_dot[i], lv_color_hex(i == 6 ? MD_INK : 0xC9CED6), 0);
    char b[4] = "";
    if (real) { uint32_t d = today - (6 - i); b[0] = "SMTWTFS"[(d + 4) % 7]; b[1] = 0; }
    else if (i == 6) strcpy(b, "*");
    lv_label_set_text(md_dotl[i], b);
    lv_obj_set_style_text_color(md_dotl[i], lv_color_hex(i == 6 ? MD_INK : MD_GREY), 0);
  }
}
static void md_show(int v) {
  md_view = v;
  if (v == MV_RATE) lv_obj_clear_flag(md_rate, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(md_rate, LV_OBJ_FLAG_HIDDEN);
  if (v == MV_FEEL) lv_obj_clear_flag(md_feelv, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(md_feelv, LV_OBJ_FLAG_HIDDEN);
  if (v == MV_SAVED) lv_obj_clear_flag(md_done, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(md_done, LV_OBJ_FLAG_HIDDEN);
}
static void md_fill_saved() {
  const MoodRec &r = md_log.r[6];
  char b[40], t[16];
  md_fmt_time(t, sizeof t, r.mins);
  snprintf(b, sizeof b, "%s", t); lv_label_set_text(md_time_l, b);
  if (r.tier >= 1) snprintf(b, sizeof b, "%s  %d/10", md_tier_name[r.tier - 1], md_tier_score[r.tier - 1]); else b[0] = 0;
  lv_label_set_text(md_sum_l, b);
  md_refresh_dots();
}
static void md_next_cb(lv_event_t *e) {
  if (md_sel < 0) return;
  md_build_pills(); md_show(MV_FEEL);
}
static void md_back_cb(lv_event_t *e) { md_show(MV_RATE); }
static void md_save_cb(lv_event_t *e) {
  md_today();
  MoodRec &r = md_log.r[6];
  r.tier = (uint8_t)(md_sel + 1); r.feel = md_mask & md_shown;
  if (md_clock_ok()) { time_t t = time(nullptr); struct tm tm; ensure_tz(); localtime_r(&t, &tm); r.mins = tm.tm_hour * 60 + tm.tm_min; }
  else r.mins = 0xFFFF;
  md_save_log();
  Serial.printf("[mood] saved tier=%d feel=0x%lx mins=%u day=%lu\n", r.tier, (unsigned long)r.feel, r.mins, (unsigned long)md_log.last_day);
  md_fill_saved(); md_show(MV_SAVED); md_bounce(md_ok, 34);
}
static void md_change_cb(lv_event_t *e) { md_show(MV_RATE); md_style_faces(); }

static void md_enter() {   // each visit: Saved if today has an entry, else a fresh Rate step
  md_today();
  const MoodRec &r = md_log.r[6];
  if (r.tier >= 1 && r.tier <= 5) { md_sel = r.tier - 1; md_mask = r.feel; md_style_faces(); md_fill_saved(); md_show(MV_SAVED); }
  else { md_sel = -1; md_mask = 0; md_style_faces(); md_show(MV_RATE); }
  md_need_enter = false;
}

static void md_build_face(lv_obj_t *p, int i) {
  int cx = 180 + (i - 2) * 62, d = (i - 2) * (i - 2) * 7, cy = 146 + d;
  lv_obj_t *f = md_circle(p, cx - 23, cy - 23, 46, 0xFFFFFF);
  lv_obj_set_style_outline_width(f, 3, 0); lv_obj_set_style_outline_opa(f, LV_OPA_COVER, 0);
  lv_obj_add_flag(f, LV_OBJ_FLAG_CLICKABLE); lv_obj_set_ext_click_area(f, 8);
  lv_obj_add_event_cb(f, md_face_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
  md_face[i] = f;
  for (int k = 0; k < 3; k++) { md_part[i][k] = NULL; md_part_kind[i][k] = 0; }
  if (i == 4) {   // Great: ^ ^ eyes + big smile
    md_part[i][0] = md_arc(f, 9, 13, 10, 200, 340, MD_GREY); md_part_kind[i][0] = 1;
    md_part[i][1] = md_arc(f, 27, 13, 10, 200, 340, MD_GREY); md_part_kind[i][1] = 1;
    md_part[i][2] = md_arc(f, 11, 9, 24, 20, 160, MD_GREY); md_part_kind[i][2] = 1;
  } else {
    md_part[i][0] = md_circle(f, 11, 15, 6, MD_GREY);
    md_part[i][1] = md_circle(f, 29, 15, 6, MD_GREY);
    if (i == 3) { md_part[i][2] = md_arc(f, 14, 15, 18, 30, 150, MD_GREY); md_part_kind[i][2] = 1; }
    else if (i == 2) { md_part[i][2] = md_circle(f, 16, 31, 14, MD_GREY); lv_obj_set_height(md_part[i][2], 3); lv_obj_set_style_radius(md_part[i][2], 2, 0); md_part_kind[i][2] = 2; }
    else if (i == 1) { md_part[i][2] = md_arc(f, 15, 32, 16, 215, 325, MD_GREY); md_part_kind[i][2] = 1; }
    else { md_part[i][2] = md_arc(f, 12, 32, 22, 205, 335, MD_GREY); md_part_kind[i][2] = 1; }
  }
  md_flbl[i] = md_lbl(p, &lv_font_montserrat_12, MD_GREY, cx - 30, cy + 29, 60, md_tier_name[i]);
}

static void mood_build(lv_obj_t *t) {
  lv_obj_set_style_bg_color(t, lv_color_hex(MD_BG), 0); lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
  lv_obj_clear_flag(t, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *card = md_circle(t, 6, 6, 348, 0xFFFFFF);   // white round card on the light grey page
  (void)card;
  auto view = [&](void) { lv_obj_t *v = lv_obj_create(t); lv_obj_remove_style_all(v); lv_obj_set_size(v, 360, 360); lv_obj_set_pos(v, 0, 0);
    lv_obj_clear_flag(v, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE); return v; };
  md_rate = view(); md_feelv = view(); md_done = view();

  // step 1
  md_lbl(md_rate, &lv_font_montserrat_20, MD_INK, 60, 24, 240, "Rate your mood");
  md_lbl(md_rate, &lv_font_montserrat_12, MD_GREY, 60, 52, 240, "How are you feeling today?");
  for (int i = 0; i < 5; i++) md_build_face(md_rate, i);
  md_badge = md_pill(md_rate, 220, 74, 92, 26, MD_GREEN, 0, 0xFFFFFF, "", NULL);
  md_badge_l = lv_obj_get_child(md_badge, 0); lv_obj_set_style_text_font(md_badge_l, &lv_font_montserrat_12, 0);
  lv_obj_clear_flag(md_badge, LV_OBJ_FLAG_CLICKABLE);
  md_next = md_pill(md_rate, 110, 262, 140, 40, 0xC9CED6, 0, 0xFFFFFF, "Next", md_next_cb);
  md_next_l = lv_obj_get_child(md_next, 0);

  // step 2
  md_lbl(md_feelv, &lv_font_montserrat_20, MD_INK, 60, 24, 240, "Feeling");
  md_lbl(md_feelv, &lv_font_montserrat_12, MD_GREY, 60, 52, 240, "Pick all that fit");
  md_list = lv_obj_create(md_feelv); lv_obj_remove_style_all(md_list);
  lv_obj_set_size(md_list, 280, 178); lv_obj_set_pos(md_list, 40, 74);
  lv_obj_set_flex_flow(md_list, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_flex_align(md_list, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
  lv_obj_set_style_pad_row(md_list, 8, 0); lv_obj_set_style_pad_column(md_list, 8, 0); lv_obj_set_style_pad_all(md_list, 4, 0);
  lv_obj_add_flag(md_list, LV_OBJ_FLAG_SCROLLABLE); lv_obj_set_scroll_dir(md_list, LV_DIR_VER);   // vertical only: horizontal drags chain to the tileview
  lv_obj_set_scrollbar_mode(md_list, LV_SCROLLBAR_MODE_OFF);
  md_pill(md_feelv, 66, 264, 84, 38, 0xFFFFFF, MD_GREY_L, MD_GREY, "Back", md_back_cb);
  md_pill(md_feelv, 158, 264, 136, 38, MD_GREEN, 0, 0xFFFFFF, "Save", md_save_cb);

  // step 3
  md_ok = md_circle(md_done, 148, 34, 64, MD_GREEN);
  { lv_obj_t *c = lv_label_create(md_ok); lv_obj_set_style_text_font(c, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(c, lv_color_hex(0xFFFFFF), 0); lv_label_set_text(c, LV_SYMBOL_OK); lv_obj_center(c); }
  md_lbl(md_done, &lv_font_montserrat_28, MD_INK, 60, 106, 240, "Saved!");
  md_time_l = md_lbl(md_done, &lv_font_montserrat_16, MD_GREEN, 60, 142, 240, "");
  md_sum_l = md_lbl(md_done, &lv_font_montserrat_14, MD_GREY, 60, 164, 240, "");
  md_lbl(md_done, &lv_font_montserrat_12, MD_GREY, 60, 190, 240, "Last 7 days");
  for (int i = 0; i < 7; i++) {
    int cx = 180 + (i - 3) * 36;
    md_dot[i] = md_circle(md_done, cx - 11, 212, 22, 0xF2F3F5);
    md_dotl[i] = md_lbl(md_done, &lv_font_montserrat_12, MD_GREY, cx - 14, 240, 28, "");
  }
  md_pill(md_done, 105, 268, 150, 38, 0xFFFFFF, MD_GREEN, MD_GREEN, "Change", md_change_cb);
  md_style_faces();
  md_show(MV_RATE);
}

static void mood_tick(uint32_t now, int page) {
  if (page != PG_MOOD) { md_need_enter = true; return; }
  if (md_need_enter && ui_settled) { md_enter(); md_last_chk = now; }
  if (now - md_last_chk > 5000) {   // midnight / clock sync: re-roll the window
    md_last_chk = now;
    if (md_view == MV_SAVED) md_refresh_dots();
  }
}
