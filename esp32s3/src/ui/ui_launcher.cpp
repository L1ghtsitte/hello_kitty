#include "ui_launcher.h"
#include "ui_theme.h"
#include "gfx.h"
#include "ui_desktop.h"
#include "storage_manager.h"
#include "guitar_dsp.h"
#include "audio_engine.h"
#include "battery_monitor.h"
#include "wireless_manager.h"
#include "controls.h"
#include "tap_tempo.h"
#include <esp_heap_caps.h>
#include <math.h>

/* App windows (arcade hub includes the Live Metal Avatar mode) */
void app_arcade_open();
void app_arcade_close();
void app_player_open();
void app_player_close();
void app_killswitch_open();
void app_killswitch_close();
void app_ledstudio_open();
void app_ledstudio_close();
void app_tuner_open();
void app_tuner_close();
void app_settings_open();
void app_settings_close();

namespace launcher {

using namespace chrome;

static const AppDef APPS[APP_COUNT - 1] = {
    { "Arcade & Avatar", chrome::ICON_ARCADE,     app_arcade_open,    app_arcade_close,    nullptr },
    { "Audio & Pads",    chrome::ICON_MUSIC,      app_player_open,    app_player_close,    nullptr },
    { "Killswitch FX",   chrome::ICON_KILLSWITCH, app_killswitch_open, app_killswitch_close, nullptr },
    { "Chrome LED",      chrome::ICON_LED,        app_ledstudio_open, app_ledstudio_close, nullptr },
    { "Tuner 27\"",      chrome::ICON_TUNER,      app_tuner_open,     app_tuner_close,     nullptr },
    { "Settings",        chrome::ICON_SETTINGS,   app_settings_open,  app_settings_close,  nullptr },
};

const AppDef& app(int idx) { return APPS[idx]; }

static lv_obj_t* desktopScr_ = nullptr;
static lv_obj_t* pager_ = nullptr;
static lv_obj_t* dots_[2] = {nullptr, nullptr};
static lv_group_t* desktopGroup_ = nullptr;
static lv_obj_t* sysInfoLbl_ = nullptr;
static lv_timer_t* scopeTimer_ = nullptr;
static int currentPage_ = 0;

/* Guitar Telemetry widget */
static lv_obj_t* telemetryCanvas_ = nullptr;
static uint16_t* scopeBuf_ = nullptr;
static lv_img_dsc_t scopeDsc_;
static lv_obj_t* battLbl_ = nullptr;
static lv_obj_t* battCanvas_ = nullptr;
static lv_obj_t* noteLbl_ = nullptr;
static lv_obj_t* upLbl_ = nullptr;
static uint32_t lastBattPaintMs_ = 0;

static const int SCOPE_W = 216;
static const int SCOPE_H = 34;

/* silver decay trail: N previous waveform snapshots behind the live one */
static const int SCOPE_TRAIL = 6;
static float trailW_[SCOPE_TRAIL][WAVE_POINTS];
static bool trailInit_ = false;

/* animated 18650 battery icon state */
static const int BATW = 46;
static const int BATH = 14;
static float battShown_ = 100;      /* eased fill level, 0..100 */
static uint16_t* battBuf_ = nullptr;
static lv_img_dsc_t battDsc_;

/* quick killswitch / BPM tap widget */
static lv_obj_t* btnMute_ = nullptr;
static lv_obj_t* btnTap_ = nullptr;
static lv_obj_t* bpmLbl_ = nullptr;
static TapTempo tap_;

/* ================================================================== */
/* Scope painting: live waveform with a silver decay trail             */
/* ================================================================== */
static void scopeLine(gfx::Gfx& g, const float* w, uint16_t col) {
    int prevY = SCOPE_H / 2;
    for (int x = 0; x < SCOPE_W; x++) {
        int idx = (int)((float)x * WAVE_POINTS / SCOPE_W);
        float v = w[idx];
        int y = SCOPE_H / 2 - (int)(v * (SCOPE_H / 2 - 2) * 1.6f);
        if (y < 1) y = 1;
        if (y > SCOPE_H - 2) y = SCOPE_H - 2;
        g.fillRect(x, y, x, prevY >= y ? y : prevY, col);
        if (y > prevY) g.fillRect(x, prevY, x, y, col);
        prevY = y;
    }
}

static void drawScope(const GuitarSnapshot& s) {
    if (!scopeBuf_) return;
    /* push the current wave into the history ring */
    if (!trailInit_) {
        for (int k = 0; k < SCOPE_TRAIL; k++)
            for (int i = 0; i < WAVE_POINTS; i++) trailW_[k][i] = s.wave[i];
        trailInit_ = true;
    }
    for (int k = 0; k < SCOPE_TRAIL - 1; k++)
        memcpy(trailW_[k], trailW_[k + 1], sizeof(float) * WAVE_POINTS);
    memcpy(trailW_[SCOPE_TRAIL - 1], s.wave, sizeof(float) * WAVE_POINTS);

    gfx::Gfx g;
    g.buf = scopeBuf_;
    g.w = SCOPE_W;
    g.h = SCOPE_H;
    g.clear(gfx::lv565(0x0D0D0D));
    /* grid */
    g.fillRect(0, SCOPE_H / 2, SCOPE_W - 1, SCOPE_H / 2, gfx::lv565(0x242424));
    for (int x = 0; x < SCOPE_W; x += 24) g.fillRect(x, 0, x, SCOPE_H - 1, gfx::lv565(0x161616));
    /* decay trail: oldest snapshot is the dimmest */
    for (int k = 0; k < SCOPE_TRAIL - 1; k++) {
        float f = (float)(k + 1) / SCOPE_TRAIL;
        uint16_t col = gfx::mix(gfx::lv565(0x2E2E2E), gfx::lv565(0x9A9A9A), f);
        scopeLine(g, trailW_[k], col);
    }
    /* live trace on top, full white */
    scopeLine(g, trailW_[SCOPE_TRAIL - 1], gfx::lv565(0xFFFFFF));
    lv_obj_invalidate(telemetryCanvas_);
}

/* ================================================================== */
/* Animated 18650 battery icon: eased fill, low-battery pulse          */
/* ================================================================== */
static void drawBattery() {
    if (!battBuf_) return;
    int pct = battery.percent();
    /* ease the shown level toward the real one */
    battShown_ += ((float)pct - battShown_) * 0.18f;
    if (fabsf(battShown_ - pct) < 0.3f) battShown_ = pct;

    gfx::Gfx g;
    g.buf = battBuf_;
    g.w = BATW;
    g.h = BATH;
    g.clear(gfx::lv565(0x000000));

    bool lowBlink = battery.low() && ((millis() / 400) & 1);
    /* body */
    g.roundedBorder(0, 0, BATW - 5, BATH - 1, 3, 1,
                    lowBlink ? gfx::lv565(0xFFFFFF) : gfx::lv565(0xC0C0C0));
    g.fillRounded(2, 2, BATW - 7, BATH - 3, 2, gfx::lv565(0x141414));
    /* fill with a chrome gradient, width follows the eased level */
    int fill = (int)((BATW - 11) * battShown_ / 100.0f);
    if (fill > 0 && !lowBlink) {
        for (int x = 0; x < fill; x++) {
            float t = (float)x / (BATW - 11);
            uint16_t c = gfx::mix(gfx::lv565(0x8A8A8A), gfx::lv565(0xFFFFFF), t);
            g.fillRect(3 + x, 3, 3 + x, BATH - 5, c);
        }
    }
    /* cap */
    g.fillRounded(BATW - 4, 4, BATW - 2, BATH - 6, 1, gfx::lv565(0xC0C0C0));
    /* charging shimmer: tiny glint sweeps the fill while full rate of
       change is high (level still catching up) */
    if (fill > 2 && fabsf(battShown_ - pct) > 0.5f) {
        int gx = 3 + (int)((millis() / 3) % (uint32_t)fill);
        g.fillRect(gx, 3, gx, BATH - 5, gfx::lv565(0xFFFFFF));
    }
    lv_obj_invalidate(battCanvas_);
}

/* ================================================================== */
/* Page 1: telemetry + app grid                                        */
/* ================================================================== */
static void app_tile_cb(lv_event_t* e) {
    AppId id = (AppId)(uintptr_t)lv_event_get_user_data(e);
    ui::openApp(id);
}

static void buildTelemetry(lv_obj_t* page) {
    lv_obj_t* tel = card(page, 216, 88);
    lv_obj_align(tel, LV_ALIGN_TOP_MID, 0, 6);

    lv_obj_t* t1 = lv_label_create(tel);
    lv_label_set_text(t1, "GUITAR TELEMETRY");
    lv_obj_set_style_text_font(t1, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(t1, SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(t1, 2, 0);
    lv_obj_align(t1, LV_ALIGN_TOP_LEFT, 10, 5);

    scopeBuf_ = (uint16_t*)heap_caps_malloc(SCOPE_W * SCOPE_H * 2, MALLOC_CAP_SPIRAM);
    if (!scopeBuf_) scopeBuf_ = (uint16_t*)malloc(SCOPE_W * SCOPE_H * 2);
    if (scopeBuf_) {
        memset(scopeBuf_, 0, SCOPE_W * SCOPE_H * 2);
        scopeDsc_.header.always_zero = 0;
        scopeDsc_.header.reserved = 0;
        scopeDsc_.header.w = SCOPE_W;
        scopeDsc_.header.h = SCOPE_H;
        scopeDsc_.header.cf = LV_IMG_CF_TRUE_COLOR;
        scopeDsc_.data_size = SCOPE_W * SCOPE_H * 2;
        scopeDsc_.data = (const uint8_t*)scopeBuf_;
        telemetryCanvas_ = lv_canvas_create(tel);
        lv_canvas_set_buffer(telemetryCanvas_, scopeBuf_, SCOPE_W, SCOPE_H, LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(telemetryCanvas_, LV_ALIGN_TOP_MID, 0, 18);
    }

    battBuf_ = (uint16_t*)heap_caps_malloc(BATW * BATH * 2, MALLOC_CAP_SPIRAM);
    if (!battBuf_) battBuf_ = (uint16_t*)malloc(BATW * BATH * 2);
    if (battBuf_) {
        battDsc_.header.always_zero = 0;
        battDsc_.header.reserved = 0;
        battDsc_.header.w = BATW;
        battDsc_.header.h = BATH;
        battDsc_.header.cf = LV_IMG_CF_TRUE_COLOR;
        battDsc_.data_size = BATW * BATH * 2;
        battDsc_.data = (const uint8_t*)battBuf_;
        battCanvas_ = lv_canvas_create(tel);
        lv_canvas_set_buffer(battCanvas_, battBuf_, BATW, BATH, LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(battCanvas_, LV_ALIGN_BOTTOM_LEFT, 10, -4);
    }

    battLbl_ = lv_label_create(tel);
    lv_obj_set_style_text_font(battLbl_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(battLbl_, WHITE(), 0);
    lv_label_set_text(battLbl_, "0.00 V");
    lv_obj_align(battLbl_, LV_ALIGN_BOTTOM_LEFT, 62, -3);

    noteLbl_ = lv_label_create(tel);
    lv_obj_set_style_text_font(noteLbl_, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(noteLbl_, SILVER(), 0);
    lv_label_set_text(noteLbl_, "--");
    lv_obj_align(noteLbl_, LV_ALIGN_TOP_RIGHT, -10, 44);

    upLbl_ = lv_label_create(tel);
    lv_obj_set_style_text_font(upLbl_, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(upLbl_, SILVER_DIM(), 0);
    lv_label_set_text(upLbl_, "UP 00:00");
    lv_obj_align(upLbl_, LV_ALIGN_BOTTOM_RIGHT, -10, -5);
}

static void buildAppGrid(lv_obj_t* page) {
    for (int i = 0; i < APP_COUNT - 1; i++) {
        int col = i % 3;
        int row = i / 3;
        int x = 12 + col * 74;
        int y = 100 + row * 86;

        lv_obj_t* tile = lv_btn_create(page);
        lv_obj_remove_style_all(tile);
        lv_obj_set_size(tile, 68, 82);
        lv_obj_set_pos(tile, x, y);
        lv_obj_add_flag(tile, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(tile, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t* ic = lv_img_create(tile);
        lv_img_set_src(ic, icon(APPS[i].icon));
        lv_obj_align(ic, LV_ALIGN_TOP_MID, 0, 2);

        lv_obj_t* name = lv_label_create(tile);
        lv_label_set_text(name, APPS[i].label);
        lv_obj_set_style_text_font(name, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(name, SILVER(), 0);
        lv_obj_set_width(name, 68);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(name, LV_ALIGN_BOTTOM_MID, 0, 0);

        lv_obj_add_event_cb(tile, app_tile_cb, LV_EVENT_CLICKED, (void*)(uintptr_t)(i + 1));
        lv_group_add_obj(desktopGroup_, tile);
    }
}

/* ================================================================== */
/* Page 2: system info                                                 */
/* ================================================================== */
static void buildSystemPage(lv_obj_t* page) {
    lv_obj_t* sys = card(page, 216, 118);
    lv_obj_align(sys, LV_ALIGN_TOP_MID, 0, 6);

    lv_obj_t* t = lv_label_create(sys);
    lv_label_set_text(t, "SYSTEM");
    lv_obj_set_style_text_font(t, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(t, SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(t, 2, 0);
    lv_obj_align(t, LV_ALIGN_TOP_LEFT, 10, 6);

    sysInfoLbl_ = lv_label_create(sys);
    lv_obj_set_style_text_font(sysInfoLbl_, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(sysInfoLbl_, SILVER(), 0);
    lv_label_set_text(sysInfoLbl_, "...");
    lv_obj_align(sysInfoLbl_, LV_ALIGN_TOP_LEFT, 10, 24);

    lv_obj_t* hint = lv_label_create(sys);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(hint, MID(), 0);
    lv_label_set_text(hint, "drag top edge: shade - pill: home");
    lv_obj_align(hint, LV_ALIGN_BOTTOM_LEFT, 10, -5);
}

/* Quick Killswitch / BPM Tap widget on the second desktop page */
static void quickMute_cb(lv_event_t*) {
    controls.setLatch(!controls.killLatched());
    ui::toast(controls.killLatched() ? "SIGNAL MUTED" : "SIGNAL PASS", 1000);
}

static void quickTap_cb(lv_event_t*) {
    SysConfig c = storage.getConfig();
    int bpm = tap_.tap(millis(), 40, 240);
    if (bpm <= 0) {
        ui::toast("KEEP TAPPING...", 900);
        return;
    }
    c.strobeBpm = (uint16_t)bpm;
    storage.updateConfig(c);
    char buf[24];
    snprintf(buf, sizeof(buf), "TAP TEMPO %d BPM", bpm);
    ui::toast(buf, 1200);
}

static void buildQuickPanel(lv_obj_t* page) {
    lv_obj_t* cardQ = card(page, 216, 118);
    lv_obj_align(cardQ, LV_ALIGN_TOP_MID, 0, 130);

    lv_obj_t* t = lv_label_create(cardQ);
    lv_label_set_text(t, "QUICK KILLSWITCH / BPM");
    lv_obj_set_style_text_font(t, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(t, SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(t, 2, 0);
    lv_obj_align(t, LV_ALIGN_TOP_LEFT, 10, 6);

    btnMute_ = lv_btn_create(cardQ);
    lv_obj_remove_style_all(btnMute_);
    lv_obj_set_size(btnMute_, 94, 40);
    lv_obj_align(btnMute_, LV_ALIGN_TOP_LEFT, 10, 26);
    lv_obj_set_style_radius(btnMute_, 20, 0);
    lv_obj_set_style_bg_color(btnMute_, CARD(), 0);
    lv_obj_set_style_bg_opa(btnMute_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(btnMute_, 1, 0);
    lv_obj_set_style_border_color(btnMute_, SILVER(), 0);
    lv_obj_t* ml = lv_label_create(btnMute_);
    lv_label_set_text(ml, "MUTE");
    lv_obj_set_style_text_color(ml, WHITE(), 0);
    lv_obj_center(ml);
    lv_obj_add_event_cb(btnMute_, quickMute_cb, LV_EVENT_CLICKED, nullptr);

    bpmLbl_ = lv_label_create(cardQ);
    lv_obj_set_style_text_font(bpmLbl_, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(bpmLbl_, WHITE(), 0);
    lv_label_set_text_fmt(bpmLbl_, "%d BPM", (int)storage.getConfig().strobeBpm);
    lv_obj_align(bpmLbl_, LV_ALIGN_TOP_RIGHT, -10, 24);

    btnTap_ = lv_btn_create(cardQ);
    lv_obj_remove_style_all(btnTap_);
    lv_obj_set_size(btnTap_, 94, 40);
    lv_obj_align(btnTap_, LV_ALIGN_TOP_RIGHT, -10, 66);
    lv_obj_set_style_radius(btnTap_, 20, 0);
    lv_obj_set_style_bg_color(btnTap_, WHITE(), 0);
    lv_obj_set_style_bg_opa(btnTap_, LV_OPA_COVER, 0);
    lv_obj_t* tl = lv_label_create(btnTap_);
    lv_label_set_text(tl, "TAP");
    lv_obj_set_style_text_color(tl, lv_color_hex(0x0A0A0A), 0);
    lv_obj_center(tl);
    lv_obj_add_event_cb(btnTap_, quickTap_cb, LV_EVENT_CLICKED, nullptr);
}

static void pager_scroll_cb(lv_event_t* e) {
    lv_obj_t* p = lv_event_get_target(e);
    lv_coord_t x = lv_obj_get_scroll_x(p);
    int idx = (x > 120) ? 1 : 0;
    if (idx != currentPage_) {
        currentPage_ = idx;
        for (int i = 0; i < 2; i++) {
            lv_obj_set_style_bg_color(dots_[i], i == idx ? WHITE() : INK(), 0);
        }
    }
}

/* ================================================================== */
/* Build / show                                                        */
/* ================================================================== */
void build() {
    desktopScr_ = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(desktopScr_, BG(), 0);
    lv_obj_set_style_bg_opa(desktopScr_, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(desktopScr_, 0, 0);

    desktopGroup_ = lv_group_create();

    pager_ = lv_obj_create(desktopScr_);
    lv_obj_remove_style_all(pager_);
    lv_obj_set_size(pager_, TFT_HOR_RES, 270);
    lv_obj_align(pager_, LV_ALIGN_TOP_MID, 0, 24);
    lv_obj_set_style_bg_color(pager_, BG(), 0);
    lv_obj_set_style_bg_opa(pager_, LV_OPA_COVER, 0);
    lv_obj_set_scroll_dir(pager_, LV_DIR_HOR);
    lv_obj_set_scroll_snap_x(pager_, LV_SCROLL_SNAP_CENTER);
    lv_obj_set_scrollbar_mode(pager_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_event_cb(pager_, pager_scroll_cb, LV_EVENT_SCROLL, nullptr);

    lv_obj_t* page1 = lv_obj_create(pager_);
    lv_obj_remove_style_all(page1);
    lv_obj_set_size(page1, TFT_HOR_RES, 270);
    lv_obj_set_pos(page1, 0, 0);
    lv_obj_clear_flag(page1, LV_OBJ_FLAG_SCROLLABLE);
    buildTelemetry(page1);
    buildAppGrid(page1);

    lv_obj_t* page2 = lv_obj_create(pager_);
    lv_obj_remove_style_all(page2);
    lv_obj_set_size(page2, TFT_HOR_RES, 270);
    lv_obj_set_pos(page2, TFT_HOR_RES, 0);   /* page 2 sits right of page 1 */
    lv_obj_clear_flag(page2, LV_OBJ_FLAG_SCROLLABLE);
    buildSystemPage(page2);
    buildQuickPanel(page2);

    for (int i = 0; i < 2; i++) {
        dots_[i] = lv_obj_create(desktopScr_);
        lv_obj_remove_style_all(dots_[i]);
        lv_obj_set_size(dots_[i], 6, 6);
        lv_obj_set_style_radius(dots_[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dots_[i], i == 0 ? WHITE() : INK(), 0);
        lv_obj_set_style_bg_opa(dots_[i], LV_OPA_COVER, 0);
        lv_obj_align(dots_[i], LV_ALIGN_BOTTOM_MID, i == 0 ? -8 : 8, -22);
    }

    lv_obj_t* brand = lv_label_create(desktopScr_);
    lv_label_set_text(brand, "GUITAROS CHROME");
    lv_obj_set_style_text_font(brand, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(brand, MID(), 0);
    lv_obj_set_style_text_letter_space(brand, 3, 0);
    lv_obj_align(brand, LV_ALIGN_TOP_MID, 0, 6);

    /* high-rate scope tick: the shell slow timer handles the rest */
    scopeTimer_ = lv_timer_create([](lv_timer_t*) { refreshLive(); }, 80, nullptr);
}

void show() {
    lv_scr_load(desktopScr_);
}

bool isActive() {
    return desktopScr_ && lv_obj_is_valid(desktopScr_) && lv_scr_act() == desktopScr_;
}

lv_group_t* group() { return desktopGroup_; }

void refreshLive() {
    if (!isActive()) return;
    GuitarSnapshot s = dsp.snapshot();
    drawScope(s);

    if (s.pitchHz > 0 && s.midiNote >= 0) {
        static const char* N[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        lv_label_set_text_fmt(noteLbl_, "%s%d  %d Hz  %d BPM", N[s.midiNote % 12],
                              s.midiNote / 12 - 1, (int)s.pitchHz, (int)s.bpm);
    } else if (s.env > 0.03f) {
        lv_label_set_text_fmt(noteLbl_, "PLAYING  %d BPM", (int)s.bpm);
    } else {
        lv_label_set_text(noteLbl_, "SILENT");
    }

    drawBattery();

    /* quick killswitch / BPM widget mirrors live state */
    if (btnMute_ && lv_obj_is_valid(btnMute_)) {
        bool muted = controls.killLatched();
        lv_obj_set_style_bg_color(btnMute_, muted ? WHITE() : CARD(), 0);
        lv_obj_set_style_text_color((lv_obj_t*)lv_obj_get_child(btnMute_, 0),
                                    muted ? lv_color_hex(0x0A0A0A) : WHITE(), 0);
        lv_label_set_text((lv_obj_t*)lv_obj_get_child(btnMute_, 0), muted ? "MUTED" : "MUTE");
    }
    if (bpmLbl_ && lv_obj_is_valid(bpmLbl_)) {
        lv_label_set_text_fmt(bpmLbl_, "%d BPM", (int)storage.getConfig().strobeBpm);
    }

    uint32_t now = millis();
    if (now - lastBattPaintMs_ >= 1000) {
        lastBattPaintMs_ = now;
        lv_label_set_text_fmt(battLbl_, "%.2f V", battery.volts());
        uint32_t up = now / 1000;
        lv_label_set_text_fmt(upLbl_, "UP %02lu:%02lu",
                              (unsigned long)((up / 3600) % 100), (unsigned long)((up / 60) % 60));

        uint64_t tot = 0, used = 0;
        bool sd = false;
        storage.info(&tot, &used, &sd);
        lv_label_set_text_fmt(sysInfoLbl_,
                              "PSRAM %u/%u KB\nHeap %u KB\n%s %llu/%llu MB\nIP %s\nv%s",
                              (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024),
                              (unsigned)(heap_caps_get_total_size(MALLOC_CAP_SPIRAM) / 1024),
                              (unsigned)(ESP.getFreeHeap() / 1024),
                              sd ? "SD" : "LittleFS",
                              (unsigned long long)(used / (1024 * 1024)),
                              (unsigned long long)(tot / (1024 * 1024)),
                              wireless.ipString().c_str(),
                              GUITAROS_VERSION);
    }
}

}  // namespace launcher
