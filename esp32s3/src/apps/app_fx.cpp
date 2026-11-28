/**
 * App: Amp & FX. Control panel for the embedded guitar processor:
 * Gain / Tone / Delay / Master chrome sliders, delay Time + Feedback,
 * Dry Bypass <-> Headphone Amp segmented switch, four quick presets
 * (Clean Chrome / Crunch / Baritone Chug / Lead Solo) that also rotate
 * with the EC11 encoder. Knob click toggles bypass.
 */
#include "app_fx.h"
#include "ui_desktop.h"
#include "ui_theme.h"
#include "guitar_fx.h"
#include "storage_manager.h"
#include "controls.h"
#include <lvgl.h>

namespace {

static lv_obj_t* scr_ = nullptr;
static lv_timer_t* tick_ = nullptr;
static lv_obj_t* btnBypass_ = nullptr;
static lv_obj_t* btnHp_ = nullptr;
static lv_obj_t* presetBtns_[4] = {};
static lv_obj_t* slGain_ = nullptr;
static lv_obj_t* slTone_ = nullptr;
static lv_obj_t* slDelay_ = nullptr;
static lv_obj_t* slMaster_ = nullptr;
static lv_obj_t* slTime_ = nullptr;
static lv_obj_t* slFb_ = nullptr;
static lv_obj_t* lblState_ = nullptr;

static void paintMode() {
    bool bypass = fx.bypassed();
    if (btnBypass_ && lv_obj_is_valid(btnBypass_)) {
        lv_obj_set_style_bg_color(btnBypass_, bypass ? chrome::WHITE() : chrome::CARD(), 0);
        lv_obj_set_style_text_color((lv_obj_t*)lv_obj_get_child(btnBypass_, 0),
                                    bypass ? lv_color_hex(0x0A0A0A) : chrome::SILVER(), 0);
    }
    if (btnHp_ && lv_obj_is_valid(btnHp_)) {
        lv_obj_set_style_bg_color(btnHp_, !bypass ? chrome::WHITE() : chrome::CARD(), 0);
        lv_obj_set_style_text_color((lv_obj_t*)lv_obj_get_child(btnHp_, 0),
                                    !bypass ? lv_color_hex(0x0A0A0A) : chrome::SILVER(), 0);
    }
    if (lblState_ && lv_obj_is_valid(lblState_)) {
        lv_label_set_text(lblState_, bypass ? "DRY BYPASS - ANALOG AMP"
                                            : "HEADPHONE AMP - DSP CHAIN");
        lv_obj_set_style_text_color(lblState_, bypass ? chrome::MID() : chrome::WHITE(), 0);
    }
    for (int i = 0; i < 4; i++) {
        if (presetBtns_[i] && lv_obj_is_valid(presetBtns_[i])) {
            lv_obj_set_style_border_color(presetBtns_[i],
                                          !bypass && i == (uint8_t)storage.getConfig().fxPreset
                                          ? chrome::WHITE() : chrome::INK(), 0);
        }
    }
}

static void selectPreset(int idx) {
    fx.applyPreset((uint8_t)idx);
    if (slGain_ && lv_obj_is_valid(slGain_)) lv_slider_set_value(slGain_, (int32_t)(fx.gain() * 100), LV_ANIM_OFF);
    if (slTone_ && lv_obj_is_valid(slTone_)) lv_slider_set_value(slTone_, (int32_t)(fx.tone() * 100), LV_ANIM_OFF);
    if (slDelay_ && lv_obj_is_valid(slDelay_)) lv_slider_set_value(slDelay_, (int32_t)(fx.delayMix() * 100), LV_ANIM_OFF);
    if (slTime_ && lv_obj_is_valid(slTime_)) lv_slider_set_value(slTime_, (int32_t)fx.delayTimeMs(), LV_ANIM_OFF);
    if (slFb_ && lv_obj_is_valid(slFb_)) lv_slider_set_value(slFb_, (int32_t)(fx.delayFeedback() * 100), LV_ANIM_OFF);
    paintMode();
}

static void preset_cb(lv_event_t* e) {
    selectPreset((int)(uintptr_t)lv_event_get_user_data(e));
}

static void bypass_cb(lv_event_t*) {
    fx.setBypass(!fx.bypassed());
    paintMode();
}

static void hp_cb(lv_event_t*) {
    fx.setBypass(false);
    paintMode();
    ui::toast("DSP CHAIN ACTIVE", 1200);
}

static void gain_cb(lv_event_t* e) {
    fx.setGain(lv_slider_get_value(lv_event_get_target(e)) / 100.0f);
}
static void tone_cb(lv_event_t* e) {
    fx.setTone(lv_slider_get_value(lv_event_get_target(e)) / 100.0f);
}
static void delay_cb(lv_event_t* e) {
    fx.setDelayMix(lv_slider_get_value(lv_event_get_target(e)) / 100.0f);
}
static void master_cb(lv_event_t* e) {
    fx.setMaster(lv_slider_get_value(lv_event_get_target(e)) / 100.0f);
}
static void time_cb(lv_event_t* e) {
    fx.setDelayTimeMs((float)lv_slider_get_value(lv_event_get_target(e)));
}
static void fb_cb(lv_event_t* e) {
    fx.setDelayFeedback(lv_slider_get_value(lv_event_get_target(e)) / 100.0f);
}

static lv_obj_t* rowSlider(lv_obj_t* parent, const char* label, int y,
                           int min, int max, int val, lv_event_cb_t cb) {
    lv_obj_t* l = lv_label_create(parent);
    lv_label_set_text(l, label);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(l, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(l, 2, 0);
    lv_obj_align(l, LV_ALIGN_TOP_LEFT, 12, y);
    lv_obj_t* s = chrome::slider(parent, 216, 12, min, max, val, cb);
    lv_obj_align(s, LV_ALIGN_TOP_LEFT, 12, y + 14);
    return s;
}

}  // namespace

void app_fx_open() {
    SysConfig c = storage.getConfig();
    scr_ = ui::newScreenWithBar();
    chrome::appHeader(scr_, "AMP & FX");

    /* mode switch: BYPASS | HEADPHONE */
    btnBypass_ = lv_btn_create(scr_);
    lv_obj_remove_style_all(btnBypass_);
    lv_obj_set_size(btnBypass_, 104, 34);
    lv_obj_align(btnBypass_, LV_ALIGN_TOP_LEFT, 12, 56);
    lv_obj_set_style_radius(btnBypass_, 17, 0);
    lv_obj_set_style_bg_color(btnBypass_, chrome::CARD(), 0);
    lv_obj_t* bl = lv_label_create(btnBypass_);
    lv_label_set_text(bl, "BYPASS");
    lv_obj_set_style_text_font(bl, &lv_font_montserrat_12, 0);
    lv_obj_center(bl);
    lv_obj_add_event_cb(btnBypass_, bypass_cb, LV_EVENT_CLICKED, nullptr);

    btnHp_ = lv_btn_create(scr_);
    lv_obj_remove_style_all(btnHp_);
    lv_obj_set_size(btnHp_, 104, 34);
    lv_obj_align(btnHp_, LV_ALIGN_TOP_LEFT, 124, 56);
    lv_obj_set_style_radius(btnHp_, 17, 0);
    lv_obj_set_style_bg_color(btnHp_, chrome::WHITE(), 0);
    lv_obj_t* hl = lv_label_create(btnHp_);
    lv_label_set_text(hl, "HEADPHONE");
    lv_obj_set_style_text_font(hl, &lv_font_montserrat_12, 0);
    lv_obj_center(hl);
    lv_obj_add_event_cb(btnHp_, hp_cb, LV_EVENT_CLICKED, nullptr);

    lblState_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblState_, &lv_font_montserrat_10, 0);
    lv_label_set_text(lblState_, "");
    lv_obj_align(lblState_, LV_ALIGN_TOP_MID, 0, 94);

    /* presets */
    for (int i = 0; i < 4; i++) {
        lv_obj_t* b = lv_btn_create(scr_);
        lv_obj_remove_style_all(b);
        lv_obj_set_size(b, 51, 30);
        lv_obj_align(b, LV_ALIGN_TOP_LEFT, 12 + i * 55, 112);
        lv_obj_set_style_radius(b, 10, 0);
        lv_obj_set_style_bg_color(b, chrome::CARD(), 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, chrome::INK(), 0);
        lv_obj_t* l = lv_label_create(b);
        lv_label_set_text(l, GuitarFx::presetName((uint8_t)i));
        lv_obj_set_style_text_font(l, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(l, chrome::WHITE(), 0);
        lv_obj_center(l);
        lv_obj_add_event_cb(b, preset_cb, LV_EVENT_CLICKED, (void*)(uintptr_t)i);
        presetBtns_[i] = b;
    }

    /* main sliders */
    slGain_ = rowSlider(scr_, "GAIN", 150, 0, 100, (int)(c.fxGain * 100), gain_cb);
    slTone_ = rowSlider(scr_, "TONE", 184, 0, 100, (int)(c.fxTone * 100), tone_cb);
    slDelay_ = rowSlider(scr_, "DELAY", 218, 0, 100, (int)(c.fxMix * 100), delay_cb);
    slMaster_ = rowSlider(scr_, "MASTER", 252, 0, 100, (int)(c.fxMaster * 100), master_cb);

    /* delay time + feedback compact row */
    lv_obj_t* lt = lv_label_create(scr_);
    lv_label_set_text(lt, "TIME");
    lv_obj_set_style_text_font(lt, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lt, chrome::MID(), 0);
    lv_obj_align(lt, LV_ALIGN_TOP_LEFT, 12, 286);
    slTime_ = chrome::slider(scr_, 96, 10, 0, 800, (int)c.fxTime, time_cb);
    lv_obj_align(slTime_, LV_ALIGN_TOP_LEFT, 42, 286);

    lv_obj_t* lf = lv_label_create(scr_);
    lv_label_set_text(lf, "FB");
    lv_obj_set_style_text_font(lf, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lf, chrome::MID(), 0);
    lv_obj_align(lf, LV_ALIGN_TOP_LEFT, 150, 286);
    slFb_ = chrome::slider(scr_, 66, 10, 0, 85, (int)(c.fxFb * 100), fb_cb);
    lv_obj_align(slFb_, LV_ALIGN_TOP_LEFT, 168, 286);

    paintMode();
    ui::loadScreen(scr_);
    tick_ = lv_timer_create([](lv_timer_t*) {
        paintMode();
        int32_t enc = controls.takeEncoderSteps();
        if (enc) {
            int cur = storage.getConfig().fxPreset;
            selectPreset((cur + (enc > 0 ? 1 : 3)) % 4);
        }
    }, 120, nullptr);

    /* encoder: rotate cycles presets, click toggles bypass */
    ui::setClickHandler([]() {
        fx.setBypass(!fx.bypassed());
        paintMode();
        ui::toast(fx.bypassed() ? "DRY BYPASS" : "DSP CHAIN", 1000);
    });
}

void app_fx_close() {
    if (tick_) { lv_timer_del(tick_); tick_ = nullptr; }
    ui::deleteScreenSoon(scr_);
    btnBypass_ = btnHp_ = lblState_ = nullptr;
    for (auto& b : presetBtns_) b = nullptr;
    slGain_ = slTone_ = slDelay_ = slMaster_ = slTime_ = slFb_ = nullptr;
    ui::setClickHandler(nullptr);
}
