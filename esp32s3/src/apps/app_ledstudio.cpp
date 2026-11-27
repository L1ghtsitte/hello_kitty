/**
 * App: Chrome LED - WS2812B light studio. Monochrome-leaning presets,
 * brightness / pixel count sliders and a live grayscale preview.
 */
#include "app_ledstudio.h"
#include "ui_desktop.h"
#include "ui_theme.h"
#include "storage_manager.h"
#include "led_fx.h"
#include "guitar_dsp.h"
#include <lvgl.h>
#include <math.h>

static lv_obj_t* scr_ = nullptr;
static lv_obj_t* ddMode_ = nullptr;
static lv_obj_t* slBright_ = nullptr;
static lv_obj_t* slCount_ = nullptr;
static lv_obj_t* lblInfo_ = nullptr;
static lv_obj_t* preview_[8] = {};
static lv_timer_t* tick_ = nullptr;

static const char* MODES =
    "0 Off\n1 Reactive\n2 Spectrum\n3 Fire\n4 Neon\n5 Strobe\n6 Calm";

static void saveConfig() {
    SysConfig c = storage.getConfig();
    if (slBright_ && lv_obj_is_valid(slBright_))
        c.ledBrightness = (uint8_t)lv_slider_get_value(slBright_);
    if (slCount_ && lv_obj_is_valid(slCount_))
        c.ledCount = (uint16_t)lv_slider_get_value(slCount_);
    if (ddMode_ && lv_obj_is_valid(ddMode_))
        c.ledMode = (uint8_t)lv_dropdown_get_selected(ddMode_);
    storage.updateConfig(c);
    led.applyConfig();
}

static void mode_cb(lv_event_t*) {
    if (ddMode_) led.setMode(lv_dropdown_get_selected(ddMode_));
    saveConfig();
}

static void bright_cb(lv_event_t* e) {
    lv_obj_t* s = lv_event_get_target(e);
    lv_obj_t* l = (lv_obj_t*)lv_obj_get_child(s, 0);
    if (l) lv_label_set_text_fmt(l, "%d", lv_slider_get_value(s));
    saveConfig();
}

static void count_cb(lv_event_t* e) {
    lv_obj_t* s = lv_event_get_target(e);
    lv_obj_t* l = (lv_obj_t*)lv_obj_get_child(s, 0);
    if (l) lv_label_set_text_fmt(l, "%d", lv_slider_get_value(s));
    saveConfig();
}

static uint8_t controlsStrobePreview();

/* grayscale preview of the current mode */
static uint8_t previewLevel(int i, const float bands[BAND_COUNT], float rms, uint32_t now) {
    uint8_t mode = led.mode();
    switch (mode) {
        case LED_MODE_OFF: return 0;
        case LED_MODE_SPECTRUM: {
            int b = i * BAND_COUNT / 8;
            return (uint8_t)(bands[b] * 255);
        }
        case LED_MODE_FIRE: {
            float h = (float)(8 - i) / 8.0f * (0.3f + rms * 2.0f);
            if (h > 1) h = 1;
            return (uint8_t)(h * 255);
        }
        case LED_MODE_NEON: {
            float p = 0.5f + 0.5f * sinf(now * 0.006f + i * 0.6f);
            return (uint8_t)((0.35f + p * 0.5f + rms * 0.3f) * 255);
        }
        case LED_MODE_STROBE:
            return controlsStrobePreview();
        case LED_MODE_CALM: {
            float p = 0.5f + 0.5f * sinf(now * 0.0015f + i * 0.4f);
            return (uint8_t)((0.25f + p * 0.35f) * 255);
        }
        default: {  /* reactive */
            float v = rms + bands[i % BAND_COUNT] * 0.3f;
            if (v > 1) v = 1;
            return (uint8_t)(40 + v * 215);
        }
    }
}

static uint8_t controlsStrobePreview() {
    /* strobe mode mirrors the shell flash: alternate with time */
    return ((millis() / 120) & 1) ? 255 : 10;
}

static void tick_cb(lv_timer_t*) {
    GuitarSnapshot s = dsp.snapshot();
    uint32_t now = millis();
    for (int i = 0; i < 8; i++) {
        uint8_t lvl = previewLevel(i, s.bands, s.env, now);
        lv_obj_t* p = preview_[i];
        lv_obj_set_style_bg_color(p, lv_color_hex(lvl * 0x010101U), 0);
        lv_obj_set_style_border_color(p, lvl > 200 ? chrome::HIGHLIGHT() : lv_color_hex(0x333333), 0);
    }
    lv_label_set_text_fmt(lblInfo_, "%d px | %s", (int)storage.getConfig().ledCount,
                          storage.isSD() ? "SD ok" : "LittleFS");
}

void app_ledstudio_open() {
    SysConfig c = storage.getConfig();
    scr_ = ui::newScreenWithBar();
    chrome::appHeader(scr_, "CHROME LED");

    lv_obj_t* lm = lv_label_create(scr_);
    lv_label_set_text(lm, "MODE");
    lv_obj_set_style_text_font(lm, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lm, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(lm, 2, 0);
    lv_obj_align(lm, LV_ALIGN_TOP_LEFT, 12, 58);

    ddMode_ = lv_dropdown_create(scr_);
    lv_dropdown_set_options(ddMode_, MODES);
    lv_dropdown_set_selected(ddMode_, c.ledMode % 7);
    lv_obj_set_width(ddMode_, 216);
    lv_obj_align(ddMode_, LV_ALIGN_TOP_LEFT, 12, 74);
    lv_obj_set_style_bg_color(ddMode_, chrome::CARD(), 0);
    lv_obj_set_style_text_color(ddMode_, chrome::WHITE(), 0);
    lv_obj_set_style_border_color(ddMode_, chrome::SILVER_DIM(), 0);
    lv_obj_add_event_cb(ddMode_, mode_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t* lb = lv_label_create(scr_);
    lv_label_set_text(lb, "BRIGHTNESS");
    lv_obj_set_style_text_font(lb, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lb, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(lb, 2, 0);
    lv_obj_align(lb, LV_ALIGN_TOP_LEFT, 12, 112);

    slBright_ = chrome::slider(scr_, 176, 12, 5, 255, c.ledBrightness, bright_cb);
    lv_obj_align(slBright_, LV_ALIGN_TOP_LEFT, 12, 128);
    lv_obj_t* vb = lv_label_create(slBright_);
    lv_label_set_text_fmt(vb, "%d", c.ledBrightness);
    lv_obj_set_style_text_font(vb, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(vb, chrome::WHITE(), 0);
    lv_obj_align(vb, LV_ALIGN_RIGHT_MID, 16, 0);

    lv_obj_t* lc = lv_label_create(scr_);
    lv_label_set_text(lc, "PIXELS");
    lv_obj_set_style_text_font(lc, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lc, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(lc, 2, 0);
    lv_obj_align(lc, LV_ALIGN_TOP_LEFT, 12, 152);

    slCount_ = chrome::slider(scr_, 176, 12, 1, LED_MAX_COUNT, c.ledCount, count_cb);
    lv_obj_align(slCount_, LV_ALIGN_TOP_LEFT, 12, 168);
    lv_obj_t* vc = lv_label_create(slCount_);
    lv_label_set_text_fmt(vc, "%d", c.ledCount);
    lv_obj_set_style_text_font(vc, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(vc, chrome::WHITE(), 0);
    lv_obj_align(vc, LV_ALIGN_RIGHT_MID, 16, 0);

    /* live strip preview */
    lv_obj_t* lp = lv_label_create(scr_);
    lv_label_set_text(lp, "PREVIEW");
    lv_obj_set_style_text_font(lp, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lp, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(lp, 2, 0);
    lv_obj_align(lp, LV_ALIGN_TOP_LEFT, 12, 196);

    for (int i = 0; i < 8; i++) {
        lv_obj_t* p = lv_obj_create(scr_);
        lv_obj_remove_style_all(p);
        lv_obj_set_size(p, 24, 40);
        lv_obj_align(p, LV_ALIGN_TOP_LEFT, 12 + i * 27, 214);
        lv_obj_set_style_bg_color(p, lv_color_hex(0x101010), 0);
        lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(p, 6, 0);
        lv_obj_set_style_border_width(p, 1, 0);
        lv_obj_set_style_border_color(p, lv_color_hex(0x333333), 0);
        preview_[i] = p;
    }

    lblInfo_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblInfo_, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lblInfo_, chrome::MID(), 0);
    lv_label_set_text(lblInfo_, "");
    lv_obj_align(lblInfo_, LV_ALIGN_BOTTOM_MID, 0, -8);

    ui::loadScreen(scr_);
    tick_ = lv_timer_create(tick_cb, 66, NULL);
}

void app_ledstudio_close() {
    if (tick_) { lv_timer_del(tick_); tick_ = nullptr; }
    if (scr_) { lv_obj_del(scr_); scr_ = nullptr; }
    ddMode_ = slBright_ = slCount_ = lblInfo_ = nullptr;
    for (int i = 0; i < 8; i++) preview_[i] = nullptr;
}
