# Puck Home

A tiny starter firmware for the **Waveshare ESP32-S3-Touch-LCD-1.85B** (a round 1.85" touch screen with a speaker, microphone and Wi-Fi).

Swipe left/right between eight pages (start page first):
- **Home**: Kawaii, the original plush face. Swipe up or down to cycle Kawaii, Wisp, Berry and Night Mode; tap to change the expression.
- **Time**: a demo clock fixed at 12:15.
- **Can I listen?**: Yes / No. Yes starts a real recording and stays on the Listening screen; No or a 1.5 s hold shows Mic off for 5 s, then returns to consent. The BOOT double press does the same from any screen.
- **Notes**: a scripted Wisp quick-note demo (tap to talk, ~3 s listening, Saved!; no real recording).
- **Mood**: rate your mood (Terrible/Meh/Fine/Good/Great), pick feelings, Save, and see a 7-day dot summary (stored on the puck).
- **Recorder**: tap to record, Pause/Resume, Stop. It saves WAV files to the microSD card, or internal flash if there's no card. Recent recordings are listed below. Tap one to play, pause or delete it.
- **Music**: plays MP3 and WAV songs from the SD card (song name, seek bar, previous / play / next, shuffle, repeat, volume, track list). With no songs yet it shows an **Add songs** button that opens Settings > Files.
- **Settings** (same list as Thomas's puck, without Notion): Sound (volume, test speaker), Microphone (gain, level meter, 3 s mic test), Display (brightness, screen timeout), Date & time (set by hand), Storage (recordings, SD card, memory, Remount SD), Files (share songs over Wi-Fi), Wi-Fi (pick a network, saved networks), Battery (level, Power lab, auto sleep, Saver + Saver details on long-press, idle power-off) and About (version, Check update).

It **updates itself over Wi-Fi** from this repo's GitHub releases. No passwords are stored in the code.

It's a clean base. You can ask an AI coding tool to build apps on top of it, and each new version reaches the puck over Wi-Fi with no USB cable.

## 1. First time only: flash over USB
1. Download **`merged.bin`** from the [latest release](../../releases/latest).
2. Plug the puck into your computer with a USB-C data cable.
3. Open <https://espressif.github.io/esptool-js/> in **Chrome or Edge**.
4. Click **Connect** and pick the puck's serial port. If it doesn't show up, hold **BOOT** while plugging it in.
5. Set the flash address to **`0x0`**, choose `merged.bin`, and click **Program**.
6. When it finishes, press **RESET** or replug the puck.

## 2. Connect Wi-Fi
**On the puck:** go to Settings > Wi-Fi and tap your network. Type the password on the keyboard (the eye button shows or hides it) and tap Connect. The puck remembers up to 5 networks and joins the strongest one it can see when it starts. To remove one, tap **Forget** under Saved networks. If a new network fails, the puck goes back to the previous one.

**Fallback (first setup, or no saved network in range):** the puck shows "WiFi: join AP Puck-Home-Setup".
1. On your phone, join the Wi-Fi network **Puck-Home-Setup**. A setup page opens. If it doesn't, go to `192.168.4.1`.
2. Choose your home Wi-Fi, enter the password and save. That network is also added to the saved list.

## 3. Updates
The puck checks for a newer version when it starts, and whenever you tap **Check update**. If the newest release has a higher number than the puck's version, it downloads `firmware.bin`, installs it and restarts. The button is under Settings > About.

## 4. Build your own app with AI
The pages are built in `build_ui()` in `puck_home/puck_home.ino` and refreshed in `loop()`. The Recorder is in `recorder_ui.h` and Settings in `settings_ui.h`. `AGENTS.md` lists every file.

1. Install an AI coding tool such as Cursor, Claude Code or Codex.
2. Open this repo's folder in it. It reads `AGENTS.md`, which has the rules.
3. Ask for what you want, for example: *"Add a page with a timer I can start and stop by touch."*
4. Raise the number in `puck_home/version.h` and merge that change to `main`. GitHub Actions builds it and publishes the release. You do not need `gh auth login` for this. The puck updates on its next check, or when you tap Check update.

### Releases from GitHub (no local login)
`.github/workflows/release.yml` runs on every push to `main`, and when you start it by hand from the Actions tab. It installs arduino-cli, the ESP32 core `esp32:esp32@3.2.0`, WiFiManager and the same Waveshare libraries as `release.sh`, then compiles with the same board settings and the `-O2` flag. If `firmware.bin` is 3 MB or bigger, the build fails. A failed build never creates a release.

When the build works and the number in `puck_home/version.h` is higher than the latest release, the Action publishes `vN` with `firmware.bin`, `merged.bin` and `version.txt`. It uses the token GitHub gives the Action (`GITHUB_TOKEN`). You do not create a token or add a secret. On a pull request the same workflow only builds, so you can see that it compiles before merging. The Action does not change the version number. Bump `puck_home/version.h` in the change you merge.

### Computer setup (Mac or Linux)
Only needed if you want to compile or publish from your own computer. Publishing from GitHub does not need this.
```
# 1. Tools. `gh auth login` is only for ./release.sh, not for the GitHub Action.
brew install gh git arduino-cli      # Mac. On Linux, use your package manager
gh auth login
# 2. ESP32 core (exactly this version) and WiFiManager
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32@3.2.0
arduino-cli lib install WiFiManager
# 3. Your own copy of this repo (fork it, or create a new repo and push this folder)
gh repo fork systemdigitalcookie-hash/puck-home --clone && cd puck-home
```
Then **change `OTA_REPO` in `puck_home/puck_home.ino`** to your repo, `yourname/puck-home`, and flash once over USB. Otherwise your puck will keep updating from the original.

`./release.sh` is the local way to publish. It needs `gh auth login`. It runs these steps:
1. Raises the number in `puck_home/version.h` by 1. `./release.sh 7` sets it to 7.
2. Compiles with the right board settings (16 MB flash, PSRAM, partition `app3M_fat9M_16MB`).
3. Makes `dist/firmware.bin` (used for updates), `dist/merged.bin` (full image for USB) and `dist/version.txt`.
4. Commits, pushes, and creates a GitHub release with all three files.

To check that it compiles without publishing, run the `arduino-cli compile ...` line inside `release.sh`, or open a pull request and let the Action build it.

## Board reference
| Part | Chip | Details |
|---|---|---|
| Display | ST77916, 360x360 round, QSPI | CS 21, SCK 40, D0 46, D1 45, D2 42, D3 41, TE 18, RST 3. See `Display_ST77916.h`. |
| Touch | CST816S | I2C address `0x15` |
| Microphone ADC | ES7210 | I2C `0x40` |
| Speaker codec | ES8311 | I2C `0x18`, power amp enable on **GPIO9** (HIGH = on) |
| I2S audio | | MCLK **2**, BCLK **48**, LRCK **38**, DIN **39** (mic), DOUT **47** (speaker) |
| I2C bus | | SDA **11**, SCL **10** |
| IMU (motion) | QMI8658 | I2C `0x6B` |
| RTC clock | PCF85063 | I2C `0x51` |
| Battery gauge | BQ27220 | I2C `0x55` |
| SD card | | SDMMC: CLK 15, CMD 14, D0 16, D1 17, D2 12, D3 13 (FAT32) |

Waveshare's wiki and example code: <https://github.com/waveshareteam/ESP32-S3-Touch-LCD-1.85B>. The ES7210/ES8311 audio drivers are already included in `puck_home/`.

## Limits
- App size must stay under **3 MB**. `release.sh` stops if it's bigger.
- Don't put passwords or keys in the code. This repo is public.
- If updates stop working years from now, the HTTPS root certificates in `certs.h` may have expired. Ask an AI to refresh them.

## Changes
- **v16**: Longer battery life (ported from Thomas's puck v57-v61): the touch chip sleeps while the screen is off, light sleep when the screen is off and nothing runs, Wi-Fi radio off shortly after the screen goes off, deep sleep after 1 h untouched (Settings > Battery), a flat battery no longer boot-loops ("Battery low - charge me"), clock re-synced from the clock chip. Settings > Battery: Power lab (measures mA per state), long-press Saver for Saver details. Same pages, design and partition layout.
- **v15**: Our Home / Time / Can I listen? / Notes / Mood pages ported on top of v14. Swipe order: Home (Kawaii; swipe up/down for Wisp, Berry, Night Mode) → Time → Can I listen? → Notes → Mood → Recorder → Music → Settings. The old Clock page is gone (battery level is in Settings > Battery, the time can be set in Settings > Date & time). New Mood page (rate, feelings, 7-day dots, saved per day in NVS). Notes (Wisp quick-note demo). Yes on Can I listen? stays on its page (the Recorder no longer jumps to its own tile for a recording it did not start); Mic off stays 5 s. CST816 touch: the hardware swipe gesture is latched and a couple of empty reads mid-swipe no longer end the press, so vertical swipes and taps work; the v13 wake-tap block and the v14 edge stretch are kept. Wi-Fi, Check update, battery, sleep, music and Settings are v14's, unchanged. OTA URLs and certs unchanged.
- **v14**: Music is its own swipe page (between Clock and Settings; v15: between Recorder and Settings) instead of a Settings row. The Clock page no longer has a Check update button (it lives under Settings > About). Settings now has the same list as Thomas's puck: Sound, Microphone, Display, Date & time, Storage, Files, Wi-Fi, Battery, About (the Add songs page became Files). Every Settings button has a 44 px tap area and sits inside the round panel's safe circle. Same partition layout.
- **v13**: Music player (Settings > Music: MP3/WAV from the SD card, shuffle, repeat, volume, track list) and Settings > Add songs (upload songs from a phone browser over Wi-Fi). Better battery life (power saver, perceptual brightness, BOOT double press = start/stop listening), a sturdier SD card mount with a Remount SD button, a more reliable Wi-Fi connect (non-blocking setup hotspot, scan diagnostics, fix from PR #5) and a more reliable Check update. Same partition layout, still under 3 MB. The music decoder is minimp3 (public domain, CC0).
- **v10**: OTA/TLS uses PSRAM for mbedTLS and LVGL widget memory, so Check update works on the device (v8/v9 ran out of internal RAM: tls -32512, ~30K). URLs, certs and the update flow are unchanged. A puck already on v8 cannot self-update and needs a one-time USB flash of this merged.bin.
- **v9**: Character faces on the Yofu tile (Kawaii — the original v5–v7 plush face — plus Wisp, Berry and Night Mode; 4 expressions each). Swipe up/down cycles Consent/Listening, the 12:15 demo clock, then the characters; tap changes the expression. When recording stops, Mic off shows for about 1.5 s and then returns to "Can I listen?". OTA and Wi-Fi are unchanged.
- **v8**: Yofu face flow as the start page (consent, listening with real recorder capture, mic off, fixed 12:15 PM demo time). Swipe left for the Recorder list, right for Clock and Settings. OTA and Wi-Fi are unchanged.
- **v5**: New start page: a full-screen plush bunny face (cream background, big round eyes, pink nose, soft blush) drawn by `tools/gen_art.py`. Pages are now Recorder, Face, Clock, Settings (swipe right from the face for the Clock and Check update). The dotted ring and page dots are hidden on the face page.
- **v2**: Recorder page (record/pause/stop, recent list, detail screen with play/pause/progress/delete). It saves with exact error messages and repairs the header when only the size check disagrees. Louder mics and speaker: both mics are summed with a soft limiter, mic gain is 0-60 dB (default 42), volume reaches +12 dB, and playback has auto-gain. Settings with the on-device Wi-Fi picker and Storage. The clock now keeps time offline with the RTC.
- **v1**: Wi-Fi portal, clock, OTA.

## Changing the look (v3 pink theme)
Everything about colours and shapes is in `puck_home/theme.h`:
- Colours: `C_BG` (page), `C_CARD` (buttons), `C_TEXT`, `C_ACCENT` (rose pink), `C_HOT` (hot pink for record, bow knots and the active page dot).
- Roundness: `T_RADIUS`, `T_RADIUS_PILL`. Dotted ring around the screen: `T_RING_DOTS`, `T_RING_R`.
- Fonts: `T_FONT_S/M/L/XL/XXL` (Montserrat, built in).
Change a value, build, and every page follows. The little hearts, bows, flowers and bunny ears are original drawings made by `python3 tools/gen_art.py` into `puck_home/art.h`. They are tinted by the theme colours, so recolouring needs no new art.
