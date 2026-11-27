#include "ui_shade.h"
#include "ui_theme.h"
#include "ui_desktop.h"
#include "storage_manager.h"
#include "audio_engine.h"
#include "controls.h"
#include "wireless_manager.h"
#include "led_fx.h"

namespace shade {

using namespace chrome;

static const int PANEL_H = 280;

/* z-order between flash overlay and status bar: scene catcher */
static lv_obj_t* sceneCatch_ = nullptr;
static int16_t sceneX0_ = 0, sceneY0_ = 0;

/* above the pill: dim + panel */
static lv_obj_t* dimCatch_ = nullptr;
static lv_obj_t* shade_ = nullptr;
static lv_obj_t* shadeToggles_[4] = {nullptr, nullptr, nullptr, nullptr};
static lv_obj_t* shadeBright_ = nullptr;
static lv_obj_t* shadeVol_ = nullptr;
static lv_obj_t* shadeTrackLbl_ = nullptr;
static lv_obj_t* shadeProg_ = nullptr;
static lv_obj_t* shadePlayBtn_ = nullptr;
static bool shadeOpen_ = false;

/* ================================================================== */
/* Scene catcher: absorbs stray taps while Scene mode is active.       */
/* A deliberate swipe (>= 40 px in any direction) unlocks.             */
/* ================================================================== */
static void scene_press_cb(lv_event_t* e) {
    lv_indev_t* indev = lv_indev_get_act();
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    sceneX0_ = (int16_t)p.x;
    sceneY0_ = (int16_t)p.y;
}

static void scene_release_cb(lv_event_t* e) {
    lv_indev_t* indev = lv_indev_get_act();
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    int dx = (int)p.x - sceneX0_;
    int dy = (int)p.y - sceneY0_;
    if (dx > 40 || dx < -40 || dy > 40 || dy < -40) {
        ui::setDnd(false);
        ui::toast("SCENE OFF", 1000);
    }
    /* plain taps are swallowed: no app input while Scene is on */
}

void buildBelowChrome() {
    sceneCatch_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(sceneCatch_);
    lv_obj_set_size(sceneCatch_, TFT_HOR_RES, TFT_VER_RES);
    lv_obj_add_flag(sceneCatch_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(sceneCatch_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(sceneCatch_, scene_press_cb, LV_EVENT_PRESSED, nullptr);
    lv_obj_add_event_cb(sceneCatch_, scene_release_cb, LV_EVENT_RELEASED, nullptr);
}

/* ================================================================== */
/* Quick toggles                                                       */
/* ================================================================== */
static void toggleSync(int idx, bool on) {
    lv_obj_t* t = shadeToggles_[idx];
    if (!t || !lv_obj_is_valid(t)) return;
    lv_obj_set_style_bg_color(t, on ? WHITE() : CARD(), 0);
    lv_obj_set_style_border_color(t, on ? WHITE() : lv_color_hex(0x3A3A3A), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(t, 0), on ? lv_color_hex(0x0A0A0A) : SILVER(), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(t, 1), on ? lv_color_hex(0x0A0A0A) : MID(), 0);
}

static uint8_t lastLedMode_ = 1;

static void toggle_cb(lv_event_t* e) {
    int idx = (int)(uintptr_t)lv_event_get_user_data(e);
    switch (idx) {
        case 0: {
            uint8_t m = wireless.wifiMode();
            wireless.setWiFiMode(m == 2 ? 0 : 2);
            SysConfig c = storage.getConfig();
            c.wifiMode = m == 2 ? 0 : 2;
            storage.updateConfig(c);
            ui::toast(m == 2 ? "Wi-Fi AP" : "Wi-Fi OFF", 1000);
            break;
        }
        case 1: {
            bool on = !wireless.bleEnabled();
            wireless.setBLE(on);
            SysConfig c = storage.getConfig();
            c.btEnabled = on;
            storage.updateConfig(c);
            ui::toast(on ? "BLE MIDI ON" : "BLE OFF", 1000);
            break;
        }
        case 2: {
            if (led.mode() != LED_MODE_OFF) {
                lastLedMode_ = led.mode();
                led.setMode(LED_MODE_OFF);
            } else {
                led.setMode(lastLedMode_ ? lastLedMode_ : LED_MODE_REACTIVE);
            }
            SysConfig c = storage.getConfig();
            c.ledMode = led.mode();
            storage.updateConfig(c);
            break;
        }
        case 3:
            ui::setDnd(!ui::dnd());
            break;
    }
    refresh();
}

/* ================================================================== */
/* Sliders                                                             */
/* ================================================================== */
static void bright_cb(lv_event_t* e) {
    int v = lv_slider_get_value(lv_event_get_target(e));
    ui::setBrightness((uint8_t)v);
    ui::notifyInput();
}
static void bright_commit_cb(lv_event_t*) {
    SysConfig c = storage.getConfig();
    if (shadeBright_ && lv_obj_is_valid(shadeBright_))
        c.brightness = lv_slider_get_value(shadeBright_);
    storage.updateConfig(c);
}
static void vol_cb(lv_event_t* e) {
    float m = lv_slider_get_value(lv_event_get_target(e)) / 100.0f;
    SysConfig c = storage.getConfig();
    c.masterVol = m;
    audio.setVolumes(m, c.musicVol, c.sfxVol, c.synthVol);
}
static void vol_commit_cb(lv_event_t*) {
    SysConfig c = storage.getConfig();
    if (shadeVol_ && lv_obj_is_valid(shadeVol_))
        c.masterVol = lv_slider_get_value(shadeVol_) / 100.0f;
    storage.updateConfig(c);
}

/* ================================================================== */
/* Mini player                                                         */
/* ================================================================== */
static void shade_play_cb(lv_event_t*) { audio.playPause(); }
static void shade_prev_cb(lv_event_t*) { audio.prevTrack(); }
static void shade_next_cb(lv_event_t*) { audio.nextTrack(); }

/* ================================================================== */
/* Build                                                               */
/* ================================================================== */
void buildAboveChrome() {
    /* dim catcher: blacks the app behind the shade, tap closes it */
    dimCatch_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(dimCatch_);
    lv_obj_set_size(dimCatch_, TFT_HOR_RES, TFT_VER_RES);
    lv_obj_set_style_bg_color(dimCatch_, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(dimCatch_, 191, 0);           /* ~75 % */
    lv_obj_add_flag(dimCatch_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(dimCatch_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(dimCatch_, [](lv_event_t*) { toggle(); }, LV_EVENT_CLICKED, nullptr);

    shade_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(shade_);
    lv_obj_set_size(shade_, TFT_HOR_RES, PANEL_H);
    lv_obj_set_pos(shade_, 0, -PANEL_H);
    lv_obj_set_style_bg_color(shade_, lv_color_hex(0x0A0A0A), 0);
    lv_obj_set_style_bg_opa(shade_, LV_OPA_90, 0);
    lv_obj_set_style_border_width(shade_, 1, 0);
    lv_obj_set_style_border_side(shade_, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(shade_, SILVER_DIM(), 0);

    /* handle */
    lv_obj_t* handle = lv_obj_create(shade_);
    lv_obj_remove_style_all(handle);
    lv_obj_set_size(handle, 44, 4);
    lv_obj_set_style_bg_color(handle, SILVER_DIM(), 0);
    lv_obj_set_style_bg_opa(handle, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(handle, 2, 0);
    lv_obj_align(handle, LV_ALIGN_TOP_MID, 0, 8);

    lv_obj_t* ttl = lv_label_create(shade_);
    lv_label_set_text(ttl, "CONTROL CENTER");
    lv_obj_set_style_text_font(ttl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ttl, SILVER(), 0);
    lv_obj_set_style_text_letter_space(ttl, 2, 0);
    lv_obj_align(ttl, LV_ALIGN_TOP_LEFT, 12, 20);

    /* 2x2 quick toggles */
    static const char* sym[4] = {LV_SYMBOL_WIFI, LV_SYMBOL_BLUETOOTH,
                                 LV_SYMBOL_TINT, LV_SYMBOL_EYE_OPEN};
    static const char* cap[4] = {"Wi-Fi", "BLE", "LED", "Scene"};
    for (int i = 0; i < 4; i++) {
        shadeToggles_[i] = toggleTile(shade_, sym[i], cap[i]);
        lv_obj_align(shadeToggles_[i], LV_ALIGN_TOP_LEFT,
                     12 + (i % 2) * 108, 44 + (i / 2) * 48);
        lv_obj_add_event_cb(shadeToggles_[i], toggle_cb, LV_EVENT_CLICKED, (void*)(uintptr_t)i);
    }

    /* metallic sliders */
    lv_obj_t* lb = lv_label_create(shade_);
    lv_label_set_text(lb, LV_SYMBOL_EYE_OPEN);
    lv_obj_set_style_text_color(lb, SILVER(), 0);
    lv_obj_align(lb, LV_ALIGN_TOP_LEFT, 12, 148);
    SysConfig c = storage.getConfig();
    shadeBright_ = slider(shade_, 168, 10, 10, 255, c.brightness, bright_cb);
    lv_obj_align(shadeBright_, LV_ALIGN_TOP_LEFT, 34, 148);
    lv_obj_add_event_cb(shadeBright_, bright_commit_cb, LV_EVENT_RELEASED, nullptr);

    lv_obj_t* lvv = lv_label_create(shade_);
    lv_label_set_text(lvv, LV_SYMBOL_AUDIO);
    lv_obj_set_style_text_color(lvv, SILVER(), 0);
    lv_obj_align(lvv, LV_ALIGN_TOP_LEFT, 12, 178);
    shadeVol_ = slider(shade_, 168, 10, 0, 100, (int)(c.masterVol * 100), vol_cb);
    lv_obj_align(shadeVol_, LV_ALIGN_TOP_LEFT, 34, 178);
    lv_obj_add_event_cb(shadeVol_, vol_commit_cb, LV_EVENT_RELEASED, nullptr);

    /* mini player card */
    lv_obj_t* pl = card(shade_, 216, 70);
    lv_obj_align(pl, LV_ALIGN_TOP_MID, 0, 200);
    shadeTrackLbl_ = lv_label_create(pl);
    lv_obj_set_style_text_color(shadeTrackLbl_, WHITE(), 0);
    lv_obj_set_width(shadeTrackLbl_, 140);
    lv_label_set_long_mode(shadeTrackLbl_, LV_LABEL_LONG_DOT);
    lv_label_set_text(shadeTrackLbl_, "No track");
    lv_obj_align(shadeTrackLbl_, LV_ALIGN_TOP_LEFT, 10, 6);

    shadeProg_ = lv_bar_create(pl);
    lv_obj_set_size(shadeProg_, 196, 4);
    lv_bar_set_range(shadeProg_, 0, 100);
    lv_obj_align(shadeProg_, LV_ALIGN_TOP_LEFT, 10, 28);
    lv_obj_set_style_bg_color(shadeProg_, CARD_HI(), 0);
    lv_obj_set_style_bg_opa(shadeProg_, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(shadeProg_, 2, 0);
    lv_obj_set_style_bg_color(shadeProg_, WHITE(), LV_PART_INDICATOR);
    lv_obj_set_style_radius(shadeProg_, 2, LV_PART_INDICATOR);

    shadePlayBtn_ = roundBtn(pl, 30, LV_SYMBOL_PLAY, true, shade_play_cb, nullptr);
    lv_obj_align(shadePlayBtn_, LV_ALIGN_BOTTOM_MID, 0, -5);
    lv_obj_t* prev = roundBtn(pl, 26, LV_SYMBOL_PREV, false, shade_prev_cb, nullptr);
    lv_obj_align_to(prev, shadePlayBtn_, LV_ALIGN_OUT_LEFT_MID, -12, 0);
    lv_obj_t* next = roundBtn(pl, 26, LV_SYMBOL_NEXT, false, shade_next_cb, nullptr);
    lv_obj_align_to(next, shadePlayBtn_, LV_ALIGN_OUT_RIGHT_MID, 12, 0);

    lv_obj_add_flag(shade_, LV_OBJ_FLAG_HIDDEN);
}

void setVisible(bool v) {
    if (!shade_ || !lv_obj_is_valid(shade_)) return;
    if (v) lv_obj_clear_flag(shade_, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(shade_, LV_OBJ_FLAG_HIDDEN);
}

void toggle() {
    if (!shade_ || !lv_obj_is_valid(shade_)) return;
    shadeOpen_ = !shadeOpen_;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, shade_);
    lv_anim_set_values(&a, lv_obj_get_y(shade_), shadeOpen_ ? 0 : -PANEL_H);
    lv_anim_set_time(&a, 260);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);
    lv_anim_start(&a);
    if (shadeOpen_) {
        lv_obj_clear_flag(dimCatch_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dimCatch_, LV_OBJ_FLAG_HIDDEN);
    }
}

bool isOpen() { return shadeOpen_; }

void refresh() {
    if (!shadeOpen_ || !shade_ || !lv_obj_is_valid(shade_)) return;
    toggleSync(0, wireless.wifiMode() != 2);
    toggleSync(1, wireless.bleEnabled());
    toggleSync(2, led.mode() != LED_MODE_OFF);
    toggleSync(3, ui::dnd());

    String t = audio.musicTitle();
    lv_label_set_text(shadeTrackLbl_, audio.musicPlaying() && t.length() ? t.c_str() : "No track");
    uint32_t len = audio.musicLenMs();
    lv_bar_set_value(shadeProg_, len ? (int)((uint64_t)audio.musicPosMs() * 100 / len) : 0, LV_ANIM_OFF);
    lv_label_set_text((lv_obj_t*)lv_obj_get_child(shadePlayBtn_, 0),
                      audio.musicPlaying() ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
}

void applyDnd(bool on) {
    if (sceneCatch_ && lv_obj_is_valid(sceneCatch_)) {
        if (on) lv_obj_clear_flag(sceneCatch_, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(sceneCatch_, LV_OBJ_FLAG_HIDDEN);
    }
    toggleSync(3, on);
}

}  // namespace shade

namespace ui {
/* declared in ui_desktop.h; lives with the shade module */
void toggleShade() {
    shade::toggle();
}
}  // namespace ui
