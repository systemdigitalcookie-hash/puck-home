// Puck Home: Home (Kawaii), Time, Can I listen?, Notes, Mood, Recorder, Music, Settings. OTA from GitHub releases.
// AI/beginners: read AGENTS.md before editing. Keep the OTA code (ota_once / ota_run / check_update / net_task) intact.
#include "Display_ST77916.h"
#include "LVGL_Driver.h"
#include "I2C_Driver.h"
#include <WiFi.h>
#include <WiFiManager.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <time.h>
#include <sys/time.h>
#include "esp_sntp.h"
#include "wifi_net.h"
#include "recorder.h"
#include "music_player.h"   // v13: SD music player engine (Music face)
#include "ui_style.h"
#include "version.h"
#include "certs.h"
#include "mem_psram.h"

SET_LOOP_TASK_STACK_SIZE(16 * 1024);   // v4: was 8 KB; LVGL event chains run on loopTask

#define _S(x) #x
#define S(x) _S(x)
#define FW_STR S(FW_VERSION)
#define OTA_REPO "systemdigitalcookie-hash/puck-home"
#define OTA_BASE "https://github.com/" OTA_REPO "/releases/latest/download"
#define AP_NAME  "Puck-Home-Setup"
#define TZ_MYT   "MYT-8"

static char status_txt[96] = "Starting...";
static volatile bool want_check = false;

// ================= OTA + Wi-Fi (KEEP INTACT) =================
static void btn_cb(lv_event_t *e) { want_check = true; }

static void ensure_tz() {
  const char *tz = getenv("TZ");
  if (!tz || strcmp(tz, TZ_MYT)) { setenv("TZ", TZ_MYT, 1); tzset(); }   // configTime(0,0) resets TZ; re-apply
}

// v13 (ported from Thomas's puck v23-v29): Check update / OTA download robustness.
// Root cause of "update failed" after a good version.txt check: the version check and the download shared ONE WiFiClientSecure.
// version.txt is served via a redirect to release-assets.githubusercontent.com (Azure Blob, "Connection: keep-alive"). HTTPClient::end() leaves a
// keep-alive connection open and HTTPClient::connect() reuses ANY still-connected client, so the firmware request ("Host: github.com", another
// server) was written onto the old socket -> wrong HTTP code -> "update failed". Fix: every request gets its own fresh client and is closed (stop())
// afterwards; no keep-alive reuse. Also: Wi-Fi power save off while updating, real error text, progress %, 3 automatic tries, the Wi-Fi setup hotspot is
// closed first, a playing song is paused (frees ~45 KB of internal RAM before TLS), and screen / battery auto-sleep is blocked while an update runs.
static volatile bool ota_active = false;
static volatile int ota_pct = -1;
static int ota_target = 0;
static char ota_err[72];
static void ota_heap(char *o, size_t n) {
  snprintf(o, n, "RAM %uK (max %uK)", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024), (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024));
}
static void ota_progress_cb(int cur, int total) {
  if (total <= 0) return;
  int p = (int)((int64_t)cur * 100 / total);
  if (p != ota_pct) { ota_pct = p; snprintf(status_txt, sizeof status_txt, "Downloading v%d  %d%%", ota_target, p); }
}
// 0 = installed (restarts), 1 = up to date, 2 = failed (ota_err says why)
static int ota_once() {
  int remote = -1, code = 0, tl = 0; char eb[48] = "";
  {  // 1) version.txt with its own client; closed completely before the download starts
    WiFiClientSecure c; c.setCACert(GH_ROOT_CAS); c.setTimeout(15);   // TLS validated against pinned roots (certs.h)
    HTTPClient h; h.setReuse(false); h.setConnectTimeout(10000); h.setTimeout(15000); h.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    if (!h.begin(c, String(OTA_BASE) + "/version.txt")) { snprintf(ota_err, sizeof ota_err, "Check failed: bad URL"); return 2; }
    code = h.GET();
    if (code == 200) remote = h.getString().toInt(); else if (code < 0) tl = c.lastError(eb, sizeof eb);
    h.end(); c.stop();
  }
  if (code != 200) { snprintf(ota_err, sizeof ota_err, "Check failed: %s (%d%s)", code < 0 ? HTTPClient::errorToString(code).c_str() : "HTTP", code, tl ? ", tls" : ""); if (tl) Serial.printf("[ota] tls error %d: %s\n", tl, eb); return 2; }
  if (remote <= FW_VERSION) return 1;
  ota_target = remote; ota_pct = -1;
  snprintf(status_txt, sizeof status_txt, "Downloading v%d...", remote);
  char hp[40]; ota_heap(hp, sizeof hp); Serial.printf("[ota] v%d -> v%d, %s, min free %uK\n", FW_VERSION, remote, hp, (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024));
  WiFiClientSecure c; c.setCACert(GH_ROOT_CAS); c.setTimeout(30);   // 2) fresh client for the firmware (HTTPUpdate uses HTTP/1.0 + close)
  HTTPUpdate hu(30000);
  hu.rebootOnUpdate(false); hu.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS); hu.onProgress(ota_progress_cb);
  t_httpUpdate_return r = hu.update(c, String(OTA_BASE) + "/firmware.bin");
  if (r == HTTP_UPDATE_OK) {
    snprintf(status_txt, sizeof status_txt, "Installed v%d - restarting", remote); Serial.println("[ota] done, restarting");
    vTaskDelay(pdMS_TO_TICKS(1200)); ESP.restart(); return 0;
  }
  tl = c.lastError(eb, sizeof eb);
  snprintf(ota_err, sizeof ota_err, "%s (%d%s)", hu.getLastErrorString().c_str(), hu.getLastError(), tl ? ", tls" : "");
  if (hu.getLastError() == HTTP_UE_TOO_LESS_SPACE) snprintf(ota_err, sizeof ota_err, "Too big for the 3 MB app slot - USB flash merged.bin");
  Serial.printf("[ota] update failed: %s tls=%d %s\n", ota_err, tl, eb);
  return 2;
}
static void ota_run() {
  ota_active = true;
  mem_ps_init_tls();   // v10: mbedTLS 16 KB buffers from PSRAM (prebuilt core uses internal RAM)
  if (wn_wm) wn_portal_end("update");   // the setup portal (WebServer + DNS) is not needed once an update runs
  if (music_active()) { Serial.println("[ota] pausing music"); music_pause(); }
  { char hp[40]; ota_heap(hp, sizeof hp); Serial.printf("[ota] before TLS: %s\n", hp); }
  wifi_ps_type_t ps = WiFi.getSleep(); WiFi.setSleep(false);   // power save makes long downloads stall
  int res = 2;
  for (int a = 1; a <= 3 && res == 2; a++) {
    if (WiFi.status() != WL_CONNECTED) { snprintf(ota_err, sizeof ota_err, "No Wi-Fi"); }
    else { snprintf(status_txt, sizeof status_txt, a == 1 ? "Checking..." : "Checking... (try %d/3)", a); res = ota_once(); }
    if (res == 2 && a < 3) { snprintf(status_txt, sizeof status_txt, "%s - retry %d/3", ota_err, a + 1); vTaskDelay(pdMS_TO_TICKS(2500 * a)); }
  }
  WiFi.setSleep(ps);
  if (res == 1) snprintf(status_txt, sizeof status_txt, "Up to date (v%d)", FW_VERSION);
  else if (res == 2) { char hp[40]; ota_heap(hp, sizeof hp); snprintf(status_txt, sizeof status_txt, "%s, %d dBm, %s", ota_err, (int)WiFi.RSSI(), hp); }
  ota_active = false;
}
static void check_update() {
  if (rec.state != REC_IDLE) { snprintf(status_txt, sizeof status_txt, "Stop recording first"); return; }
  if (WiFi.status() != WL_CONNECTED) { snprintf(status_txt, sizeof status_txt, "No Wi-Fi - Settings > Wi-Fi"); return; }   // v7: was "Check failed (-1)"
  ota_run();
}

static volatile int fs_req = 0;       // v13 song upload page (files_share.h): UI -> net task, 1 start, 2 stop
static volatile bool fs_on = false;   // the upload page is up
static void fs_service();             // files_share.h
static bool fs_active();
static bool fs_hot();
static volatile bool pw_down = false, pw_net_parked = false;   // v19 (Thomas v64): power.h pw_sleep_now() asks net_task to park before Wi-Fi goes down
static void net_task(void *) {
  // saved networks first (strongest in range), WiFiManager portal "Puck-Home-Setup" only as the fallback (non-blocking since v13; not at all on a blank NVS)
  bool online = wn_boot(AP_NAME, status_txt, sizeof status_txt);
  if (online) { wn_time_once(); snprintf(status_txt, sizeof status_txt, "Online"); check_update(); }   // check on boot
  for (;;) {
    if (pw_down) { pw_net_parked = true; for (;;) vTaskDelay(pdMS_TO_TICKS(1000)); }   // v19: deep sleep coming, never touch Wi-Fi again
    if (wn_service()) { snprintf(status_txt, sizeof status_txt, "Online"); }            // Wi-Fi picker requests
    if (want_check) { want_check = false; check_update(); }                              // button
    fs_service();   // v13: song upload page
    vTaskDelay(pdMS_TO_TICKS(fs_hot() ? 2 : fs_active() ? 25 : wn_wm_on() ? 10 : 200));   // fast while a transfer or the setup portal is up
  }
}
// ================= end OTA =================

// ================= RTC (PCF85063 @0x51) keeps time without Wi-Fi =================
#define RTC_ADDR 0x51
#define EPOCH_2026 1767225600UL
static uint8_t bcd(int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
static int unbcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }
static bool rtc_read_epoch(time_t *out) {
  Wire.beginTransmission(RTC_ADDR); Wire.write(0x04);
  if (Wire.endTransmission(true)) return false;
  if (Wire.requestFrom((uint8_t)RTC_ADDR, (uint8_t)7) != 7) return false;
  uint8_t r[7]; for (int i = 0; i < 7; i++) r[i] = Wire.read();
  if (r[0] & 0x80) return false;                    // oscillator-stop flag: time not trustworthy
  struct tm t = {};
  t.tm_sec = unbcd(r[0] & 0x7F); t.tm_min = unbcd(r[1] & 0x7F); t.tm_hour = unbcd(r[2] & 0x3F);
  t.tm_mday = unbcd(r[3] & 0x3F); t.tm_mon = unbcd(r[5] & 0x1F) - 1; t.tm_year = 100 + unbcd(r[6]);
  ensure_tz(); t.tm_isdst = 0;
  time_t e = mktime(&t);
  if (e < (time_t)EPOCH_2026) return false;
  *out = e; return true;
}
static void rtc_write_epoch(time_t e) {
  ensure_tz();
  struct tm t; localtime_r(&e, &t);
  Wire.beginTransmission(RTC_ADDR); Wire.write(0x04);
  Wire.write(bcd(t.tm_sec)); Wire.write(bcd(t.tm_min)); Wire.write(bcd(t.tm_hour)); Wire.write(bcd(t.tm_mday));
  Wire.write(t.tm_wday & 7); Wire.write(bcd(t.tm_mon + 1)); Wire.write(bcd(t.tm_year % 100));
  Wire.endTransmission(true);
}

// v14 (Thomas v20): set date + time by hand (Settings > Date & time): local Kuala Lumpur time -> system clock and clock chip
static bool clock_set_local(int y, int mo, int d, int h, int mi) {
  ensure_tz();
  struct tm t = {}; t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d; t.tm_hour = h; t.tm_min = mi; t.tm_sec = 0; t.tm_isdst = 0;
  time_t e = mktime(&t);
  if (e < (time_t)EPOCH_2026) return false;
  struct timeval tvv = { e, 0 }; settimeofday(&tvv, NULL);
  rtc_write_epoch(e);
  return true;
}

static void fmt_dur(char *out, size_t n, uint32_t s) {
  if (s >= 3600) snprintf(out, n, "%luh%02lum", (unsigned long)(s / 3600), (unsigned long)((s % 3600) / 60));
  else snprintf(out, n, "%lum%02lus", (unsigned long)(s / 60), (unsigned long)(s % 60));
}

#include "power.h"   // v12: real battery level (BQ27220 gauge, 500 mAh profile), deep sleep, auto sleep
#include "files_share.h"   // v13: browser page to upload songs to the SD card (Settings > Files)

// ================= UI (edit / extend this part to build your own app) =================
// Pages, swipe-left order (v15): 0 Home Kawaii, 1 Time (12:15), 2 Can I listen?, 3 Notes, 4 Mood, 5 Recorder, 6 Music, 7 Settings.
// On Home, swipe up/down cycles Kawaii, Wisp, Berry, Night; tap changes the expression. Check update is only in Settings > About (v14).
// v15 has no separate Clock page (Lili's page list); the RTC sync still runs in clock_tick() and the battery level is in Settings > Battery.
static lv_obj_t *tv, *dots[8];
#define NPAGES 8
#define PG_HOME 0
#define PG_TIME 1
#define PG_LISTEN 2
#define PG_NOTES 3
#define PG_MOOD 4
#define PG_REC 5
#define PG_MUSIC 6
#define PG_SETTINGS 7
static bool ui_settled = true;   // v4: tileview at rest (not mid-swipe); slow SD/I2C work waits for this
static bool lock_rec = false;   // no page swipes while recording / saving
static void nav_apply() { if (lock_rec) lv_obj_clear_flag(tv, LV_OBJ_FLAG_SCROLLABLE); else lv_obj_add_flag(tv, LV_OBJ_FLAG_SCROLLABLE); }
#include "recorder_ui.h"
static volatile bool plab_on = false;   // v16 (Thomas v58): power lab running (power_lab.h)
static void plab_build(lv_obj_t *parent); static void plab_refresh(); static void plab_closed(); static void el_line(char *o, size_t n); static void el_sleep(); static void el_tick(uint32_t now);
static void ps_hour_text(char *o, size_t n); static const char *ps_block_reason(); static void ps_cycle_poff(); static const char *ps_poff_text();   // power_save.h (v16)
#include "psx_ui.h"     // v16 (Thomas v60): Power saver details page
static int ps_psx_get(); static bool ps_master_on(); static bool ps_storm_on(); static void ps_toggle_psx(int bit);   // power_save.h (v16)
#include "settings_ui.h"
#include "music_ui.h"   // v14: Music face (soft pink)
#include "yofu_ui.h"
#include "notes_ui.h"
#include "mood_ui.h"
#include "screen_btn.h"
#include "power_lab.h"    // v16 (Thomas v58): power lab + energy log since unplug
#include "power_save.h"   // v13: screen dim/off timeout, Power saver (CPU 160/80 MHz, Wi-Fi modem sleep), codec power-down

// v6 screen button (BOOT): short press = screen off/on, long press = close whatever is open and go to the face page
static void btn_before_off() {}
// v12 deep sleep hooks (power.h): a recording is stopped and saved by pw_sleep_now(); nothing else needs closing
static void pw_before_sleep() {
  ps_touch_on();   // v16 (Thomas v61): power.h sends the touch chip its deep-sleep command; an auto-sleeping chip would not hear it
  el_sleep();      // v16 (Thomas v58): energy log: deep sleep starts now (mAh is measured at the next wake)
}
// v13: busy = an update is running, a phone is on the Wi-Fi setup hotspot, or the upload page is open: no CPU drop, no Wi-Fi modem sleep (the owners manage it), no auto sleep
static bool pw_deep_extras() { extern bool ps_saver_on(); return ps_saver_on(); }   // v16 (Thomas v59): Saver off = the old deep sleep (no pin parking, VDD_SPI on)
static bool pw_busy() { return plab_on || ota_active || wn_portal_client() || fs_active() || sb_raw || sb_level || sb_pend; }
const char *rec_power_note() {   // v13: for the SD diagnostics (a card write can fail when the supply sags)
  static char b[40];
  if (!g_bat.ok || !g_bat.present) snprintf(b, sizeof b, "power: USB, no battery"); else snprintf(b, sizeof b, "power: %.2fV %+dmA %s", g_bat.mv / 1000.f, g_bat.ma, g_bat.charging ? "chg" : g_bat.usb ? "usb" : "batt");
  return b;
}
static void btn_home() {
  if (rd) rd_close();                                // recording detail (stops playback)
  sub_close();                                       // Settings sub-screen, Wi-Fi picker/keyboard, mic test
  mu_close_overlay();                                // Music track list / volume panel
  if (ru == RU_ERROR) ru_set(RU_READY);
  if (!lock_rec) {
    yofu_home();
    lv_obj_set_tile_id(tv, PG_HOME, 0, LV_ANIM_OFF);   // a running recording keeps its page
  }
}

// v13: small message on the top layer, gone after ~1.8 s (not clickable, so it never blocks a tap). Soft pink pill like the rest of the UI.
static lv_obj_t *toast_o = NULL;
static void ui_toast(const char *t, uint32_t col) {
  if (toast_o) { lv_obj_del(toast_o); toast_o = NULL; }
  toast_o = lv_label_create(lv_layer_top());
  lv_obj_set_style_text_font(toast_o, &lv_font_montserrat_16, 0); lv_obj_set_style_text_color(toast_o, lv_color_hex(C_CARD), 0);
  lv_obj_set_style_bg_color(toast_o, lv_color_hex(col), 0); lv_obj_set_style_bg_opa(toast_o, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(toast_o, T_RADIUS, 0); lv_obj_set_style_pad_hor(toast_o, 16, 0); lv_obj_set_style_pad_ver(toast_o, 8, 0);
  lv_obj_set_style_max_width(toast_o, 240, 0); lv_label_set_long_mode(toast_o, LV_LABEL_LONG_WRAP); lv_obj_set_style_text_align(toast_o, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(toast_o, t); lv_obj_clear_flag(toast_o, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_align(toast_o, LV_ALIGN_CENTER, 0, 96);   // inside the round panel's safe circle
  lv_timer_t *tm = lv_timer_create([](lv_timer_t *t) { if (toast_o) { lv_obj_del(toast_o); toast_o = NULL; } lv_timer_del(t); }, 1800, NULL);
  (void)tm;
}
// v13 (Thomas v48): BOOT double press = what the Can I listen? page's "Yes" / "No" do (start listening / stop), from any screen. Screen off: the screen comes
// on for ~2.5 s to show the result (screen_btn.h turns it off again); the recording keeps running with the screen off.
static void btn_double() {
  bool was_off = sb_off;
  if (was_off) sb_screen(true);
  char m[96];
  if (rec.state == REC_RECORDING || rec.state == REC_PAUSED) {
    ru_saved_secs = rec.secs; yf_stop_listen();
    ui_toast(LV_SYMBOL_STOP "  Recording stopped", C_TEXT);
  } else if (rec.state == REC_FINALIZING || ru == RU_SAVING) {
    ui_toast("Still saving the last recording", C_TEXT);
  } else {
    mu_close_overlay();                            // v14: Music panel (it sits above the pages)
    if (rd || sub) btn_home();                     // close a recording detail / Settings screen first (same as a long press)
    if (ru != RU_READY) ru_set(RU_READY);          // from Saved / error: like the Retry button
    lv_obj_set_tile_id(tv, PG_LISTEN, 0, LV_ANIM_OFF);   // v15: the Can I listen? page
    yf_start_listen();
    if (rec.state == REC_RECORDING) ui_toast(LV_SYMBOL_AUDIO "  Recording started", C_HOT);
    else { yf_show_listen(YF_CONSENT); snprintf(m, sizeof m, "Can't record: %s", rec.msg[0] ? rec.msg : "unknown error"); ui_toast(m, C_TEXT); }   // the Recorder page shows the details
  }
  lv_refr_now(NULL);
  if (was_off) sb_reoff_at = millis() + 2500;
}

static void build_ui() {
  ui_styles_init();
  lv_obj_t *scr = lv_scr_act();
  lv_obj_set_style_bg_color(scr, lv_color_hex(C_BG), 0); lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_set_style_text_color(scr, lv_color_hex(C_TEXT), 0);
  lv_obj_set_style_text_font(scr, &lv_font_montserrat_14, 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  tv = lv_tileview_create(scr);
  lv_obj_set_size(tv, 360, 360); lv_obj_set_pos(tv, 0, 0);
  lv_obj_set_style_bg_color(tv, lv_color_hex(C_BG), 0); lv_obj_set_style_bg_opa(tv, LV_OPA_COVER, 0);
  lv_obj_set_scrollbar_mode(tv, LV_SCROLLBAR_MODE_OFF);
  lv_obj_t *t0 = lv_tileview_add_tile(tv, 0, 0, LV_DIR_RIGHT);
  lv_obj_t *t1 = lv_tileview_add_tile(tv, 1, 0, LV_DIR_LEFT | LV_DIR_RIGHT);
  lv_obj_t *t2 = lv_tileview_add_tile(tv, 2, 0, LV_DIR_LEFT | LV_DIR_RIGHT);
  lv_obj_t *t3 = lv_tileview_add_tile(tv, 3, 0, LV_DIR_LEFT | LV_DIR_RIGHT);
  lv_obj_t *t4 = lv_tileview_add_tile(tv, 4, 0, LV_DIR_LEFT | LV_DIR_RIGHT);
  lv_obj_t *t5 = lv_tileview_add_tile(tv, 5, 0, LV_DIR_LEFT | LV_DIR_RIGHT);
  lv_obj_t *t6 = lv_tileview_add_tile(tv, PG_MUSIC, 0, LV_DIR_LEFT | LV_DIR_RIGHT);
  lv_obj_t *t7 = lv_tileview_add_tile(tv, PG_SETTINGS, 0, LV_DIR_LEFT);

  for (int i = 0; i < NPAGES; i++) {   // page dots (created first: sub-screens hide them)
    dots[i] = lv_obj_create(lv_layer_top()); lv_obj_remove_style_all(dots[i]);
    lv_obj_set_size(dots[i], 6, 6); lv_obj_set_style_radius(dots[i], LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dots[i], LV_OPA_COVER, 0);
    lv_obj_clear_flag(dots[i], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(dots[i], LV_ALIGN_TOP_MID, -49 + i * 14   /* 8 dots centred */, 332);
    lv_obj_add_flag(dots[i], LV_OBJ_FLAG_HIDDEN);   // art pages hide chrome
  }
  theme_ring();         // dotted pink border ring (theme.h)
  theme_set_ring(false);
  yofu_build_home(t0);     // Kawaii start; swipe up/down: Wisp, Berry, Night
  yofu_build_time(t1);     // 12:15 demo clock
  yofu_build_listen(t2);   // Can I listen? / listening / mic off
  notes_build(t3);         // scripted Wisp quick-note demo
  mood_build(t4);          // mood tracker: rate, feeling, saved + 7-day dots
  ru_build(t5);            // recorder + recent recordings (recorder_ui.h)
  mu_build(t6);            // Music page (music_ui.h)
  settings_build(t7);      // Sound, Microphone, Display, Date & time, Storage, Files, Wi-Fi, Battery, About (settings_ui.h)
  lv_obj_set_tile_id(tv, PG_HOME, 0, LV_ANIM_OFF);
}

static void clock_tick() {   // 1 Hz: keep the RTC in sync when SNTP has a fix
  ensure_tz();
  time_t t = time(nullptr);
  if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED && t > (time_t)EPOCH_2026) rtc_write_epoch(t);
}

void setup() {
  pw_boot();   // v12: release the pins the last deep sleep held (backlight etc.)
  rr_boot();   // v63: reset reason + uptime before it (RTC memory), toast + Settings > About "Last restart"
  Serial.begin(115200);
  mem_ps_init_tls();   // before any TLS (boot check runs after build_ui)
  I2C_Init(); Backlight_Init(); LCD_Init(); Lvgl_Init();
  music_init();      // v13 (Thomas v55): the audio worker task is created now, while internal RAM is still in one piece
  pinMode(9, OUTPUT); digitalWrite(9, LOW);   // speaker amp off
  ensure_tz();
  time_t e; if (rtc_read_epoch(&e)) { struct timeval tvv = { e, 0 }; settimeofday(&tvv, NULL); }
  build_ui();
  settings_load();   // volume, mic gain, brightness from NVS (before rec_init so the gain applies)
  rec_init();
  sb_init();
  pw_load();
  ps_load();         // v13: screen timeout + Power saver
  bat_gauge_init(); bat_poll(); delay(30); bat_poll();   // v12: set the gauge to 500 mAh once if needed, first readings
  el_boot();   // v16 (Thomas v58): energy log (adds the deep sleep that just ended)
  { bool bo = esp_reset_reason() == ESP_RST_BROWNOUT;   // v16 (Thomas v61): flat battery at boot -> straight back to deep sleep (no Wi-Fi start, no brownout loop)
    if (lowbat_boot(g_bat.ok, g_bat.present, g_bat.charging, g_bat.usb, g_bat.mv_oc, PW_LOW_MV, bo)) pw_sleep_now(bo ? "brownout, battery low" : "battery low at boot", true, "Battery low - charge me"); }
  if (g_rst_show) ui_toast(g_rst_toast, g_rst_is_bad ? C_HOT : C_TEXT);   // v63
  xTaskCreate(net_task, "net", 16384, NULL, 1, NULL);   // v13: 16 KB (was 12 KB; also PR #5)
}

void loop() {
  static char shown_ota[96];
  static int last_page = -1;
  static uint32_t last_fast = 0, last_ui = 0, last_slow = 0;
  if (plab_on && digitalRead(0) == LOW) { plab_abort(); sb_armed = false; }   // v16: BOOT stops the power lab (the press is swallowed)
  plab_tick();
  rr_tick();   // v63
  sb_poll();   // v6 screen button
  uint32_t now = millis();
  int sx = lv_obj_get_scroll_x(tv);
  bool settled = sx % 360 == 0;
  mu_bg_tick(now);   // v13: songs added over the Files page -> rescan
  mu_tick(settled && !sb_off && sx / 360 == PG_MUSIC, !sb_off && sx > (PG_MUSIC - 1) * 360 && sx < (PG_MUSIC + 1) * 360, now);   // v14: Music face (4 Hz; scans only while it is the page on screen)
  ps_tick();   // v13: dim / auto-off, CPU frequency, Wi-Fi modem sleep, codec power-down
  ps_lv_periods();   // v16 (Thomas v60): calm LVGL periods, restored on the first touch
  pw_tick(sb_off, sb_off_t, settled, sub_kind == SET_BATTERY);   // v12: battery poll, sleep request, auto sleep, low battery
  ui_settled = settled;
  static bool want_slow = false;
  if (now - last_fast >= 33) {
    last_fast = now; ru_tick(now); sub_tick();
    int yp = (sx + 180) / 360; if (yp < 0) yp = 0; if (yp > NPAGES - 1) yp = NPAGES - 1;
    yofu_tick(now, yp);
    notes_tick(now, yp);
    mood_tick(now, yp);
  }   // ~30 Hz
  if (now - last_ui >= 100) {
    last_ui = now;
    int page = (sx + 180) / 360; if (page < 0) page = 0; if (page > NPAGES - 1) page = NPAGES - 1;
    static int dots_page = -1;   // v4: restyle dots only when the page changes
    if (page != dots_page) {
      dots_page = page;
      bool art = (page == PG_HOME || page == PG_TIME || page == PG_LISTEN || page == PG_NOTES || page == PG_MOOD);
      theme_set_ring(!art);
      for (int i = 0; i < NPAGES; i++) {
        if (art) lv_obj_add_flag(dots[i], LV_OBJ_FLAG_HIDDEN);
        else {
          lv_obj_clear_flag(dots[i], LV_OBJ_FLAG_HIDDEN);
          lv_obj_set_style_bg_color(dots[i], lv_color_hex(i == page ? C_HOT : C_LINE), 0);
        }
      }
    }
    if (page != last_page) {
      last_page = page; want_slow = true;   // v4: page work runs once the swipe settles, not mid-swipe
      if (page == PG_REC && millis() - list_t > 300000) list_dirty = true;   // only re-read the SD folder if the list is stale
      if (page != PG_REC && rd) rd_close();
    }
    if (!ota_lbl) shown_ota[0] = 0;
    else if (ota_crash_pending) { ota_crash_pending = false; snprintf(shown_ota, sizeof shown_ota, "%s", status_txt); lv_label_set_text(ota_lbl, g_cd_full); }   // v19: last crash details until the status changes
    else if (strcmp(shown_ota, status_txt)) { snprintf(shown_ota, sizeof shown_ota, "%s", status_txt); lv_label_set_text(ota_lbl, shown_ota); }
  }
  if (now - last_slow >= 1000 || (want_slow && settled)) {
    last_slow = now;
    clock_tick();
    if (settled) { want_slow = false; if (last_page == PG_SETTINGS) settings_summaries(); }
    sub_refresh();
  }
  if (!sb_off) Lvgl_Loop();   // v6: screen off -> no LVGL redraw and no touch reads
  if (!ps_light_sleep())   // v16 (Thomas v59-v61): light sleep when the screen is off and everything is idle
  vTaskDelay(pdMS_TO_TICKS(sb_off ? 20 : (ps_quiet_now ? (psx(PSX_CALM) && !lv_anim_count_running() ? 20 : 10) : 5)));   // v16: 20 ms on a calm static face   // v13 (Thomas v55): screen off 20 ms (BOOT debounce is 30), untouched + idle 10 ms
}
