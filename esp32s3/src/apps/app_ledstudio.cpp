#include "app_ledstudio.h"
#include "ui_desktop.h"
#include "storage_manager.h"
#include "led_fx.h"
#include "guitar_dsp.h"
#include <math.h>

using namespace ui;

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
    c.ledBrightness = (uint8_t)lv_slider_get_value(slBright_);
    c.ledCount = (uint16_t)lv_slider_get_value(slCount_);
    c.ledMode = (uint8_t)lv_dropdown_get_selected(ddMode_);
    storage.updateConfig(c);
    led.applyConfig();
}

static void mode_cb(lv_event_t* e) {
    led.setMode(lv_dropdown_get_selected(ddMode_));
    saveConfig();
}

static void bright_cb(lv_event_t* e) {
    lv_obj_t* s = lv_event_get_target(e);
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", lv_slider_get_value(s));
    lv_obj_t* l = (lv_obj_t*)lv_obj_get_child(s, 1);
    lv_label_set_text(l, buf);
    saveConfig();
}

static void count_cb(lv_event_t* e) {
    lv_obj_t* s = lv_event_get_target(e);
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", lv_slider_get_value(s));
    lv_obj_t* l = (lv_obj_t*)lv_obj_get_child(s, 1);
    lv_label_set_text(l, buf);
    saveConfig();
}

static uint16_t previewColor(int i, const float bands[BAND_COUNT], float rms, uint32_t now) {
    uint8_t mode = led.mode();
    switch (mode) {
        case LED_MODE_OFF:
            return lv_color_hex(0x202028).full;
        case LED_MODE_SPECTRUM: {
            int b = i * BAND_COUNT / 8;
            return bands[b] > (i % 3) * 0.2f
                   ? lv_color_hex(0x37e6ff).full : lv_color_hex(0x101018).full;
        }
        case LED_MODE_FIRE: {
            float h = (float)(8 - i) / 8.0f * (0.3f + rms * 2.0f);
            if (h > 1) h = 1;
            return lv_color_hex(((int)(h * 255) << 16) |
                                ((int)(h * h * 140) << 8) | 0x10).full;
        }
        case LED_MODE_NEON: {
            bool cyan = ((i / 2) & 1) == 0;
            float p = 0.5f + 0.5f * sinf(now * 0.006f + i * 0.6f);
            return cyan ? lv_color_hex((int)(0x37 * (0.4f + p)) << 16 | 0xe6 * (int)(0.4f + p) | 0xff).full
                        : lv_color_hex(0xff000000 | ((int)(0xff * (0.4f + p)) << 16) | (0x5f * (int)(0.4f + p)) << 8 | 0xa2).full;
        }
        case LED_MODE_STROBE:
            return ((now / 120) & 1) ? lv_color_hex(0xfffaff).full : lv_color_hex(0x0a0a10).full;
        case LED_MODE_CALM: {
            float p = 0.5f + 0.5f * sinf(now * 0.0015f + i * 0.4f);
            return lv_color_hex(0xff5fa2).full;
            (void)p;
        }
        default: {  /* reactive */
            float v = rms + bands[i % BAND_COUNT] * 0.3f;
            if (v > 1) v = 1;
            uint8_t val = (uint8_t)(40 + v * 215);
            return lv_color_hex((val << 16) | ((val / 2) << 8) | (val * 2 > 255 ? 255 : val * 2)).full;
        }
    }
}

static void tick_cb(lv_timer_t* t) {
    GuitarSnapshot s = dsp.snapshot();
    uint32_t now = millis();
    for (int i = 0; i < 8; i++) {
        lv_obj_set_style_bg_color(preview_[i], lv_color_hex(previewColor(i, s.bands, s.env, now)), 0);
    }
    uint64_t tot = 0, used = 0;
    bool sd = false;
    storage.info(&tot, &used, &sd);
    lv_label_set_text_fmt(lblInfo_, "%d px | %s",
                          (int)storage.getConfig().ledCount, sd ? "SD ok" : "LittleFS");
}

void app_ledstudio_open() {
    SysConfig c = storage.getConfig();
    scr_ = ui::newScreenWithBar("LED Studio");

    lv_obj_t* lm = lv_label_create(scr_);
    lv_obj_set_style_text_color(lm, COL_DIM, 0);
    lv_label_set_text(lm, "Mode");
    lv_obj_align(lm, LV_ALIGN_TOP_LEFT, 8, 32);

    ddMode_ = lv_dropdown_create(scr_);
    lv_dropdown_set_options(ddMode_, MODES);
    lv_dropdown_set_selected(ddMode_, c.ledMode);
    lv_obj_set_width(ddMode_, 224);
    lv_obj_align(ddMode_, LV_ALIGN_TOP_LEFT, 8, 50);
    lv_obj_add_event_cb(ddMode_, mode_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t* lb = lv_label_create(scr_);
    lv_obj_set_style_text_color(lb, COL_DIM, 0);
    lv_label_set_text(lb, "Brightness");
    lv_obj_align(lb, LV_ALIGN_TOP_LEFT, 8, 92);

    slBright_ = lv_slider_create(scr_);
    lv_obj_set_width(slBright_, 180);
    lv_slider_set_range(slBright_, 5, 255);
    lv_slider_set_value(slBright_, c.ledBrightness, LV_ANIM_OFF);
    lv_obj_align(slBright_, LV_ALIGN_TOP_LEFT, 8, 112);
    lv_obj_add_event_cb(slBright_, bright_cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_t* vb = lv_label_create(scr_);
    lv_label_set_text_fmt(vb, "%d", c.ledBrightness);
    lv_obj_set_style_text_color(vb, COL_TXT, 0);
    lv_obj_align_to(vb, slBright_, LV_ALIGN_OUT_RIGHT_MID, 6, 0);

    lv_obj_t* lc = lv_label_create(scr_);
    lv_obj_set_style_text_color(lc, COL_DIM, 0);
    lv_label_set_text(lc, "Pixels");
    lv_obj_align(lc, LV_ALIGN_TOP_LEFT, 8, 142);

    slCount_ = lv_slider_create(scr_);
    lv_obj_set_width(slCount_, 180);
    lv_slider_set_range(slCount_, 1, LED_MAX_COUNT);
    lv_slider_set_value(slCount_, c.ledCount, LV_ANIM_OFF);
    lv_obj_align(slCount_, LV_ALIGN_TOP_LEFT, 8, 162);
    lv_obj_add_event_cb(slCount_, count_cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_t* vc = lv_label_create(scr_);
    lv_label_set_text_fmt(vc, "%d", c.ledCount);
    lv_obj_set_style_text_color(vc, COL_TXT, 0);
    lv_obj_align_to(vc, slCount_, LV_ALIGN_OUT_RIGHT_MID, 6, 0);

    /* live preview strip */
    for (int i = 0; i < 8; i++) {
        lv_obj_t* p = lv_obj_create(scr_);
        lv_obj_remove_style_all(p);
        lv_obj_set_size(p, 24, 60);
        lv_obj_align(p, LV_ALIGN_TOP_LEFT, 10 + i * 29, 200);
        lv_obj_set_style_bg_color(p, lv_color_hex(0x202028), 0);
        lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(p, 6, 0);
        preview_[i] = p;
    }

    lblInfo_ = lv_label_create(scr_);
    lv_obj_set_style_text_color(lblInfo_, COL_DIM, 0);
    lv_label_set_text(lblInfo_, "");
    lv_obj_align(lblInfo_, LV_ALIGN_TOP_LEFT, 8, 274);

    lv_scr_load(scr_);
    tick_ = lv_timer_create(tick_cb, 66, NULL);
}

void app_ledstudio_close() {
    if (tick_) { lv_timer_del(tick_); tick_ = nullptr; }
    if (scr_) { lv_obj_del(scr_); scr_ = nullptr; }
}
