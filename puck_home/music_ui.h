// ================= Music + Add songs screens (v13; ported from Thomas's music_ui.h / files_ui.h, redrawn in Li Li's soft pink theme) =================
// Both are Settings sub-screens (Settings > Music, Settings > Add songs): same header (back arrow, title, divider), same cream/pink buttons, same fonts.
// Included from puck_home.ino after settings_ui.h (sub, ui_btn, mk_slider, theme_bar, fmt_mmss). Engine: music_player.cpp. Upload page: files_share.h.
// Music: song name, artist (or the error), tap-to-seek progress bar, prev / play-pause / next, then shuffle, repeat, volume, track list.
// No slider on the main screen (a horizontal drag there would be a swipe-back); volume has its own panel like Settings > Sound.
// Edge-tap rule (round panel): every control's hit area stays inside the 150 px circle and is at least 44 px; rows of the track list are 200x44.
#pragma once

static lv_obj_t *mu_title, *mu_artist, *mu_bar, *mu_tap, *mu_t_pos, *mu_t_dur, *mu_play_lbl, *mu_play;
static lv_obj_t *mu_shuf, *mu_rep, *mu_rep_lbl, *mu_vol_b, *mu_list_b, *mu_prev, *mu_next, *mu_up_btn;
static lv_obj_t *mu_ov = NULL;          // open panel (track list or volume), a child of `sub`; NULL when closed
static int mu_ov_kind = 0;              // 1 list, 2 volume
static int mu_lpage = 0;
#define MU_ROWS 4
static lv_obj_t *mu_row[MU_ROWS], *mu_row_lbl[MU_ROWS], *mu_pg_lbl, *mu_vol_lbl;
static uint32_t mu_tap_t = 0, mu_scan_t = 0, mu_seen_seq = 0xFFFFFFFF;
static bool mu_built = false;

static bool mu_debounce() { uint32_t n = millis(); if (n - mu_tap_t < 250) return false; mu_tap_t = n; return true; }
// the screen fonts have no accents / CJK: keep printable ASCII only
static void mu_ascii(char *o, size_t n, const char *s) { size_t j = 0; for (; *s && j < n - 1; s++) if ((uint8_t)*s >= 32 && (uint8_t)*s < 127) o[j++] = *s; o[j] = 0; }
static void mu_name(int i, char *o, size_t n, bool with_artist) {
  const MusicTrack *t = music_track(i);
  if (!t) { o[0] = 0; return; }
  char b[96];
  if (t->title[0]) snprintf(b, sizeof b, "%s", t->title);
  else { mu_ascii(b, sizeof b, t->name); char *d = strrchr(b, '.'); if (d) *d = 0; }
  if (!b[0]) snprintf(b, sizeof b, "Song %d", i + 1);
  if (with_artist && t->artist[0]) snprintf(o, n, "%s - %s", b, t->artist); else snprintf(o, n, "%s", b);
}

// ---------- panels (track list, volume): children of `sub` below the header ----------
static void mu_close_panel() {
  if (!mu_ov) return;
  lv_obj_del_async(mu_ov); mu_ov = NULL; mu_ov_kind = 0;
}
static void mu_back_cb(lv_event_t *e) { mu_close_panel(); }
static void mu_list_fill() {
  int pages = (mus.count + MU_ROWS - 1) / MU_ROWS; if (pages < 1) pages = 1;
  if (mu_lpage >= pages) mu_lpage = pages - 1; if (mu_lpage < 0) mu_lpage = 0;
  for (int r = 0; r < MU_ROWS; r++) {
    int i = mu_lpage * MU_ROWS + r;
    if (i >= mus.count) { lv_obj_add_flag(mu_row[r], LV_OBJ_FLAG_HIDDEN); continue; }
    lv_obj_clear_flag(mu_row[r], LV_OBJ_FLAG_HIDDEN);
    char b[140], nm[100]; mu_name(i, nm, sizeof nm, true);
    snprintf(b, sizeof b, "%s%s", i == mus.cur ? LV_SYMBOL_AUDIO "  " : "", nm);
    ui_set_text(mu_row_lbl[r], b);
    lv_obj_set_style_bg_color(mu_row[r], lv_color_hex(i == mus.cur ? C_SURF : C_BG), 0);
    lv_obj_set_style_text_color(mu_row_lbl[r], lv_color_hex(i == mus.cur ? C_HOT : C_TEXT), 0);
  }
  char pb[24]; snprintf(pb, sizeof pb, "%d / %d", mu_lpage + 1, pages); ui_set_text(mu_pg_lbl, pb);
}
static void mu_row_cb(lv_event_t *e) {
  if (!mu_debounce()) return;
  int i = mu_lpage * MU_ROWS + (int)(intptr_t)lv_event_get_user_data(e);
  if (i < 0 || i >= mus.count) return;
  if (!(mus.playing && i == mus.cur)) music_play(i, i == mus.cur ? -1 : 0);
  mu_close_panel();
}
static void mu_page_cb(lv_event_t *e) { mu_lpage += (int)(intptr_t)lv_event_get_user_data(e); mu_list_fill(); }
static void mu_list_gesture_cb(lv_event_t *e) {
  lv_dir_t d = lv_indev_get_gesture_dir(lv_indev_get_act());
  if (d == LV_DIR_RIGHT) { mu_close_panel(); lv_event_stop_bubbling(e); }   // not also "back" on the Music screen
  else if (d == LV_DIR_TOP) { mu_lpage++; mu_list_fill(); }
  else if (d == LV_DIR_BOTTOM) { mu_lpage--; mu_list_fill(); }
}
static lv_obj_t *mu_panel_open(lv_event_cb_t gesture_cb) {
  mu_ov = lv_obj_create(sub); lv_obj_remove_style_all(mu_ov);
  lv_obj_set_size(mu_ov, 360, 296); lv_obj_set_pos(mu_ov, 0, 64);
  lv_obj_set_style_bg_opa(mu_ov, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(mu_ov, lv_color_hex(C_BG), 0);
  lv_obj_clear_flag(mu_ov, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(mu_ov, gesture_cb, LV_EVENT_GESTURE, NULL);
  return mu_ov;
}
static lv_obj_t *mu_small_btn(lv_obj_t *p, int w, int h, const char *txt, lv_align_t al, int x, int y, lv_event_cb_t cb, void *ud) {
  lv_obj_t *b = ui_btn(p, w, h, txt, NULL);
  lv_obj_align(b, al, x, y); lv_obj_set_ext_click_area(b, 4);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
  return b;
}
static void mu_list_open() {
  if (mu_ov) return;
  mu_panel_open(mu_list_gesture_cb); mu_ov_kind = 1;
  for (int r = 0; r < MU_ROWS; r++) {   // 200x44 rows, one pale divider each (like the Settings list)
    mu_row[r] = lv_obj_create(mu_ov); lv_obj_remove_style_all(mu_row[r]);
    lv_obj_set_size(mu_row[r], 200, 44); lv_obj_align(mu_row[r], LV_ALIGN_TOP_MID, 0, 8 + r * 44);
    lv_obj_add_flag(mu_row[r], LV_OBJ_FLAG_CLICKABLE); lv_obj_clear_flag(mu_row[r], LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(mu_row[r], LV_OPA_COVER, 0); lv_obj_set_style_bg_color(mu_row[r], lv_color_hex(C_BG), 0);
    lv_obj_set_style_bg_color(mu_row[r], lv_color_hex(C_PRESS), LV_STATE_PRESSED);
    lv_obj_set_style_border_side(mu_row[r], LV_BORDER_SIDE_BOTTOM, 0); lv_obj_set_style_border_width(mu_row[r], 1, 0); lv_obj_set_style_border_color(mu_row[r], lv_color_hex(C_DIV), 0);
    mu_row_lbl[r] = ui_label(mu_row[r], &lv_font_montserrat_14, C_TEXT, 184, "");
    lv_label_set_long_mode(mu_row_lbl[r], LV_LABEL_LONG_DOT); lv_obj_set_height(mu_row_lbl[r], 18);
    lv_obj_set_style_text_align(mu_row_lbl[r], LV_TEXT_ALIGN_LEFT, 0); lv_obj_align(mu_row_lbl[r], LV_ALIGN_LEFT_MID, 8, 0);
    lv_obj_add_event_cb(mu_row[r], mu_row_cb, LV_EVENT_CLICKED, (void *)(intptr_t)r);
  }
  mu_small_btn(mu_ov, 50, 40, LV_SYMBOL_UP, LV_ALIGN_TOP_MID, -56, 194, mu_page_cb, (void *)(intptr_t)-1);
  mu_small_btn(mu_ov, 50, 40, LV_SYMBOL_LEFT, LV_ALIGN_TOP_MID, 0, 194, mu_back_cb, NULL);
  mu_small_btn(mu_ov, 50, 40, LV_SYMBOL_DOWN, LV_ALIGN_TOP_MID, 56, 194, mu_page_cb, (void *)(intptr_t)1);
  mu_pg_lbl = ui_label(mu_ov, &lv_font_montserrat_12, C_GREY, 0, ""); lv_obj_align(mu_pg_lbl, LV_ALIGN_TOP_MID, 0, 242);
  mu_lpage = mus.cur >= 0 ? mus.cur / MU_ROWS : 0;
  mu_list_fill();
}
static void mu_vol_cb(lv_event_t *e) {
  lv_obj_t *s = lv_event_get_target(e); int v = lv_slider_get_value(s);
  char b[8]; snprintf(b, sizeof b, "%d", v); lv_label_set_text(mu_vol_lbl, b);
  music_set_volume(v, lv_event_get_code(e) == LV_EVENT_RELEASED);
}
static void mu_vol_gesture_cb(lv_event_t *e) {
  lv_obj_t *act = lv_indev_get_obj_act();
  if (act && lv_obj_check_type(act, &lv_slider_class)) { lv_event_stop_bubbling(e); return; }
  if (lv_indev_get_gesture_dir(lv_indev_get_act()) == LV_DIR_RIGHT) { mu_close_panel(); lv_event_stop_bubbling(e); }
}
static void mu_vol_open() {
  if (mu_ov) return;
  mu_panel_open(mu_vol_gesture_cb); mu_ov_kind = 2;
  char b[8]; snprintf(b, sizeof b, "%d", (int)mus.vol);
  lv_obj_t *h = ui_label(mu_ov, &lv_font_montserrat_14, C_GREY, 0, "Music volume"); lv_obj_align(h, LV_ALIGN_TOP_MID, 0, 18);
  mu_vol_lbl = ui_label(mu_ov, &lv_font_montserrat_48, C_TEXT, 0, b); lv_obj_align(mu_vol_lbl, LV_ALIGN_TOP_MID, 0, 56);
  lv_obj_t *s = mk_slider(mu_ov, 128, 0, 100, mus.vol);   // same slider as Sound / Display, 44 px hit height
  lv_obj_add_event_cb(s, mu_vol_cb, LV_EVENT_VALUE_CHANGED, NULL); lv_obj_add_event_cb(s, mu_vol_cb, LV_EVENT_RELEASED, NULL);
  mu_small_btn(mu_ov, 100, 40, LV_SYMBOL_LEFT, LV_ALIGN_TOP_MID, 0, 194, mu_back_cb, NULL);
}

// ---------- main screen ----------
static void mu_play_cb(lv_event_t *e) { if (mu_debounce()) music_toggle(); }
static void mu_prev_cb(lv_event_t *e) { if (mu_debounce()) music_prev(); }
static void mu_next_cb(lv_event_t *e) { if (mu_debounce()) music_next(); }
static void mu_shuf_cb(lv_event_t *e) { if (mu_debounce()) music_toggle_shuffle(); mu_seen_seq = 0xFFFFFFFF; }
static void mu_rep_cb(lv_event_t *e) { if (mu_debounce()) music_cycle_repeat(); mu_seen_seq = 0xFFFFFFFF; }
static void mu_vol_btn_cb(lv_event_t *e) { if (mu_debounce()) mu_vol_open(); }
static void mu_list_btn_cb(lv_event_t *e) { if (mu_debounce() && mus.lib == MLIB_OK) mu_list_open(); }
static void mu_seek_cb(lv_event_t *e) {
  if (mus.lib != MLIB_OK || !mus.dur_ms) return;
  lv_point_t p; lv_indev_get_point(lv_indev_get_act(), &p);
  lv_area_t a; lv_obj_get_coords(mu_bar, &a);
  int w = a.x2 - a.x1; if (w <= 0) return;
  music_seek_permille((p.x - a.x1) * 1000 / w);
}
static void sub_close();
static void sub_open(int kind);
static void mu_upload_cb(lv_event_t *e) { sub_close(); sub_open(SET_UPLOAD); }   // the empty-library shortcut: straight to Add songs
// round icon button in her style: cream card, pink outline; `hot` = filled hot pink (play)
static lv_obj_t *mu_icon(int w, int h, const char *sym, const lv_font_t *f, bool hot, lv_event_cb_t cb, lv_obj_t **lbl = NULL) {
  lv_obj_t *l; lv_obj_t *b = ui_btn(sub, w, h, sym, &l);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_radius(b, h >= 46 ? LV_RADIUS_CIRCLE : T_RADIUS, 0);
  if (hot) { lv_obj_set_style_bg_color(b, lv_color_hex(C_HOT), 0); lv_obj_set_style_border_color(b, lv_color_hex(C_HOT), 0); lv_obj_set_style_text_color(l, lv_color_hex(C_CARD), 0); }
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL); lv_obj_set_ext_click_area(b, 4);
  if (lbl) *lbl = l;
  return b;
}
static void mu_build() {
  mu_ov = NULL; mu_ov_kind = 0;
  mu_title = ui_label(sub, &lv_font_montserrat_16, C_TEXT, 220, "Music");
  lv_label_set_long_mode(mu_title, LV_LABEL_LONG_DOT); lv_obj_set_height(mu_title, 22); lv_obj_align(mu_title, LV_ALIGN_TOP_MID, 0, 72);
  mu_artist = ui_label(sub, &lv_font_montserrat_12, C_GREY, 230, "");
  lv_label_set_long_mode(mu_artist, LV_LABEL_LONG_DOT); lv_obj_set_height(mu_artist, 44); lv_obj_align(mu_artist, LV_ALIGN_TOP_MID, 0, 96);
  mu_bar = lv_bar_create(sub); lv_obj_set_size(mu_bar, 220, 6); lv_obj_align(mu_bar, LV_ALIGN_TOP_MID, 0, 134);
  lv_bar_set_range(mu_bar, 0, 1000); theme_bar(mu_bar, 6);
  mu_tap = lv_obj_create(sub); lv_obj_remove_style_all(mu_tap);   // invisible, taller touch target over the bar: tap = seek
  lv_obj_set_size(mu_tap, 240, 44); lv_obj_align(mu_tap, LV_ALIGN_TOP_MID, 0, 115); lv_obj_clear_flag(mu_tap, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(mu_tap, mu_seek_cb, LV_EVENT_CLICKED, NULL);
  mu_t_pos = ui_label(sub, &lv_font_montserrat_12, C_GREY, 60, "0:00"); lv_obj_set_style_text_align(mu_t_pos, LV_TEXT_ALIGN_LEFT, 0); lv_obj_align(mu_t_pos, LV_ALIGN_TOP_MID, -80, 143);
  mu_t_dur = ui_label(sub, &lv_font_montserrat_12, C_GREY, 60, "--:--"); lv_obj_set_style_text_align(mu_t_dur, LV_TEXT_ALIGN_RIGHT, 0); lv_obj_align(mu_t_dur, LV_ALIGN_TOP_MID, 80, 143);
  mu_prev = mu_icon(50, 50, LV_SYMBOL_PREV, &lv_font_montserrat_20, false, mu_prev_cb); lv_obj_align(mu_prev, LV_ALIGN_TOP_MID, -80, 171);
  mu_play = mu_icon(64, 64, LV_SYMBOL_PLAY, &lv_font_montserrat_28, true, mu_play_cb, &mu_play_lbl); lv_obj_align(mu_play, LV_ALIGN_TOP_MID, 0, 164);
  mu_next = mu_icon(50, 50, LV_SYMBOL_NEXT, &lv_font_montserrat_20, false, mu_next_cb); lv_obj_align(mu_next, LV_ALIGN_TOP_MID, 80, 171);
  mu_shuf = mu_icon(46, 38, LV_SYMBOL_SHUFFLE, &lv_font_montserrat_16, false, mu_shuf_cb); lv_obj_align(mu_shuf, LV_ALIGN_TOP_MID, -75, 240);
  mu_rep = mu_icon(46, 38, LV_SYMBOL_LOOP, &lv_font_montserrat_16, false, mu_rep_cb, &mu_rep_lbl); lv_obj_align(mu_rep, LV_ALIGN_TOP_MID, -25, 240);
  mu_vol_b = mu_icon(46, 38, LV_SYMBOL_VOLUME_MID, &lv_font_montserrat_16, false, mu_vol_btn_cb); lv_obj_align(mu_vol_b, LV_ALIGN_TOP_MID, 25, 240);
  mu_list_b = mu_icon(46, 38, LV_SYMBOL_LIST, &lv_font_montserrat_16, false, mu_list_btn_cb); lv_obj_align(mu_list_b, LV_ALIGN_TOP_MID, 75, 240);
  mu_up_btn = ui_btn(sub, 170, 40, LV_SYMBOL_UPLOAD "  Add songs", NULL); lv_obj_align(mu_up_btn, LV_ALIGN_TOP_MID, 0, 176); lv_obj_set_ext_click_area(mu_up_btn, 4);
  lv_obj_add_event_cb(mu_up_btn, mu_upload_cb, LV_EVENT_CLICKED, NULL);
  mu_seen_seq = 0xFFFFFFFF; mu_scan_t = 0; mu_built = true;
}
static void mu_close() { mu_built = false; mu_ov = NULL; mu_ov_kind = 0; }   // the screen (and its panels) are being deleted
static void mu_toggle_style(lv_obj_t *b, bool on) {   // shuffle / repeat: filled pink when on
  lv_obj_set_style_bg_color(b, lv_color_hex(on ? C_HOT : C_CARD), 0);
  lv_obj_set_style_border_color(b, lv_color_hex(on ? C_HOT : C_ACCENT), 0);
  lv_obj_set_style_text_color(b, lv_color_hex(on ? C_CARD : C_GREY), 0);
}
static void mu_refresh() {
  char b[96];
  bool ok = mus.lib == MLIB_OK;
  if (ok) {
    mu_name(mus.cur, b, sizeof b, false); ui_set_text(mu_title, b);
    const MusicTrack *t = music_track(mus.cur);
    if (mus.msg[0]) { ui_set_text(mu_artist, mus.msg); lv_obj_set_style_text_color(mu_artist, lv_color_hex(C_RED), 0); }
    else { ui_set_text(mu_artist, t && t->artist[0] ? t->artist : ""); lv_obj_set_style_text_color(mu_artist, lv_color_hex(C_GREY), 0); }
  } else {
    const char *l1 = mus.lib == MLIB_NOCARD ? "No SD card" : mus.lib == MLIB_EMPTY ? "No songs yet" : "Loading...";
    const char *l2 = mus.lib == MLIB_NOCARD ? "Put a card in the puck, then Settings > Storage > Remount SD" : mus.lib == MLIB_EMPTY ? "Add MP3 or WAV files from a phone, or copy them to the SD card" : "";
    ui_set_text(mu_title, l1); ui_set_text(mu_artist, l2); lv_obj_set_style_text_color(mu_artist, lv_color_hex(C_GREY), 0);
  }
  // library not ready: only the message (+ Add songs when the card is empty); the controls come back with the songs
  lv_obj_t *ctl[] = {mu_bar, mu_tap, mu_t_pos, mu_t_dur, mu_prev, mu_play, mu_next, mu_shuf, mu_rep, mu_vol_b, mu_list_b};
  for (lv_obj_t *o : ctl) { if (ok) lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); }
  if (mus.lib == MLIB_EMPTY) lv_obj_clear_flag(mu_up_btn, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(mu_up_btn, LV_OBJ_FLAG_HIDDEN);
  if (!ok) { mu_seen_seq = mus.seq; return; }
  uint32_t pos = mus.pos_ms, dur = mus.dur_ms;
  int pm = dur ? (int)((uint64_t)pos * 1000 / dur) : 0; if (pm > 1000) pm = 1000;
  if (lv_bar_get_value(mu_bar) != pm) lv_bar_set_value(mu_bar, pm, LV_ANIM_OFF);
  char s[16]; fmt_mmss(s, sizeof s, pos / 1000); if (s[0] == '0' && s[1] != ':' && s[2] == ':') memmove(s, s + 1, strlen(s)); ui_set_text(mu_t_pos, s);
  if (dur) { fmt_mmss(s, sizeof s, dur / 1000); if (s[0] == '0' && s[1] != ':' && s[2] == ':') memmove(s, s + 1, strlen(s)); ui_set_text(mu_t_dur, s); } else ui_set_text(mu_t_dur, "--:--");
  ui_set_text(mu_play_lbl, mus.playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
  mu_toggle_style(mu_shuf, mus.shuffle);
  mu_toggle_style(mu_rep, mus.repeat != 0);
  ui_set_text(mu_rep_lbl, mus.repeat == 2 ? LV_SYMBOL_LOOP "1" : LV_SYMBOL_LOOP);
  mu_seen_seq = mus.seq;
}
// ~4 Hz while the Music screen is open
static void mu_tick(uint32_t now) {
  if (!mu_built) return;
  static uint32_t last = 0;
  if (now - last < 250) return;
  last = now;
  if (mus.lib == MLIB_NONE) { music_scan_async(); mu_scan_t = now; }
  if (!mus.playing && mus.lib != MLIB_SCANNING && mu_scan_t && now - mu_scan_t > 120000 && !mu_ov) { music_scan_async(); mu_scan_t = now; }   // pick up changed SD contents
  if (mu_ov_kind == 1 && mu_ov) { static int seen_meta = -1; if (seen_meta != mus.meta_done || mu_seen_seq != mus.seq) { seen_meta = mus.meta_done; mu_seen_seq = mus.seq; mu_list_fill(); } }
  if (!mu_ov) mu_refresh();
}
// every loop, any screen: songs added / removed over the browser page -> read /music again (not while a song plays)
static void mu_bg_tick(uint32_t now) {
  static uint32_t last = 0;
  if (now - last < 500) return;
  last = now;
  if (fs_music_changed && !mus.playing && mus.lib != MLIB_SCANNING) { fs_music_changed = false; music_scan_async(); mu_scan_t = now; }
}
// Settings list summary line
static void mu_summary(char *o, size_t n) {
  if (mus.playing && mus.cur >= 0) { char t[60]; mu_name(mus.cur, t, sizeof t, false); snprintf(o, n, "%s", t); }
  else if (mus.lib == MLIB_OK) snprintf(o, n, "%d song%s", (int)mus.count, mus.count == 1 ? "" : "s");
  else if (mus.lib == MLIB_EMPTY) snprintf(o, n, "No songs yet");
  else if (mus.lib == MLIB_NOCARD) snprintf(o, n, "No SD card");
  else snprintf(o, n, "SD card songs");
}

// ================= Add songs =================
static lv_obj_t *up_hint, *up_btn_l, *up_url, *up_code, *up_stat, *up_bar;
static uint32_t up_note_t = 0;
static void up_btn_cb(lv_event_t *e) {
  if (fs_on || fs_req == 1) { fs_req = 2; return; }
  if (WiFi.status() != WL_CONNECTED) { ui_set_text(up_stat, "Connect to Wi-Fi first"); up_note_t = millis(); return; }
  if (rec.state != REC_IDLE) { ui_set_text(up_stat, "Stop recording first"); up_note_t = millis(); return; }
  fs_req = 1;
}
static void up_build() {
  up_hint = ui_label(sub, &lv_font_montserrat_14, C_GREY, 236, ""); lv_obj_align(up_hint, LV_ALIGN_TOP_MID, 0, 76);
  up_url = ui_label(sub, &lv_font_montserrat_16, C_TEXT, 250, ""); lv_obj_align(up_url, LV_ALIGN_TOP_MID, 0, 118);
  up_code = ui_label(sub, &lv_font_montserrat_28, C_HOT, 0, ""); lv_obj_align(up_code, LV_ALIGN_TOP_MID, 0, 146);
  up_stat = ui_label(sub, &lv_font_montserrat_12, C_GREY, 220, ""); lv_label_set_long_mode(up_stat, LV_LABEL_LONG_DOT); lv_obj_set_height(up_stat, 30); lv_obj_align(up_stat, LV_ALIGN_TOP_MID, 0, 192);
  up_bar = lv_bar_create(sub); lv_obj_set_size(up_bar, 200, 6); lv_obj_align(up_bar, LV_ALIGN_TOP_MID, 0, 226); lv_bar_set_range(up_bar, 0, 100); theme_bar(up_bar, 6);
  lv_obj_t *b = ui_btn(sub, 170, 40, "", &up_btn_l); lv_obj_align(b, LV_ALIGN_TOP_MID, 0, 244); lv_obj_set_ext_click_area(b, 4);
  lv_obj_add_event_cb(b, up_btn_cb, LV_EVENT_CLICKED, NULL);
}
static void up_refresh() {   // ~4 Hz
  char b[120];
  bool on = fs_on;
  ui_set_text(up_btn_l, on ? "Stop" : fs_req == 1 ? "Starting..." : "Start");
  if (on) {
    ui_set_text(up_hint, "On your phone or computer (same Wi-Fi) open");
    snprintf(b, sizeof b, "http://%s", WiFi.localIP().toString().c_str()); ui_set_text(up_url, b);
    snprintf(b, sizeof b, "%s", fs_code); ui_set_text(up_code, b);
    lv_obj_clear_flag(up_bar, LV_OBJ_FLAG_HIDDEN);
  } else {
    ui_set_text(up_hint, "Put MP3 or WAV songs on the SD card from a phone or computer on the same Wi-Fi. Press Start, then open the address it shows.");
    ui_set_text(up_url, ""); ui_set_text(up_code, ""); lv_obj_add_flag(up_bar, LV_OBJ_FLAG_HIDDEN);
  }
  lv_obj_align(up_hint, LV_ALIGN_TOP_MID, 0, on ? 74 : 84);
  if (up_note_t && millis() - up_note_t < 3000) return;
  int pct = 0;
  if (on && fs_cur[0]) {
    if (fs_rx_total && strncmp(fs_cur, "Sending ", 8)) { pct = (int)((uint64_t)fs_rx * 100 / fs_rx_total); snprintf(b, sizeof b, "Receiving %s %d%%", fs_cur, pct); }
    else snprintf(b, sizeof b, "%s", fs_cur);
  }
  else if (on && fs_msg[0]) snprintf(b, sizeof b, "%s", fs_msg);
  else if (on) snprintf(b, sizeof b, "Closes by itself after 3 minutes idle");
  else b[0] = 0;
  ui_set_text(up_stat, b);
  if (on) lv_bar_set_value(up_bar, pct, LV_ANIM_OFF);
}
