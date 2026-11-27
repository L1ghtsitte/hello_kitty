/**
 * App: Tuner & Metro. Chromatic DSP tuner for the 27" baritone with a
 * chrome cents needle, tuning presets and a procedural metronome.
 */
#include "app_tuner.h"
#include "ui_desktop.h"
#include "ui_theme.h"
#include "guitar_dsp.h"
#include "audio_engine.h"
#include "config.h"
#include "storage_manager.h"
#include <lvgl.h>
#include <math.h>

static lv_obj_t* scr_ = nullptr;
static lv_obj_t* ddTuning_ = nullptr;
static lv_obj_t* lblPitch_ = nullptr;
static lv_obj_t* lblNote_ = nullptr;
static lv_obj_t* needle_ = nullptr;
static lv_obj_t* lblMetro_ = nullptr;
static lv_obj_t* btnMetro_ = nullptr;
static lv_obj_t* spinBpm_ = nullptr;
static lv_timer_t* tick_ = nullptr;
static int tuning_ = 0;

static void tuning_cb(lv_event_t* e) {
    tuning_ = lv_dropdown_get_selected(lv_event_get_target(e));
}

static void metro_cb(lv_event_t*) {
    if (audio.metroRunning()) {
        audio.metroStop();
    } else {
        int bpm = lv_spinbox_get_value(spinBpm_);
        audio.metroStart((float)bpm, 4);
    }
    lv_label_set_text((lv_obj_t*)lv_obj_get_child(btnMetro_, 0),
                      audio.metroRunning() ? "STOP" : "START");
}

static void tick_cb(lv_timer_t*) {
    GuitarSnapshot s = dsp.snapshot();
    if (s.pitchHz > 0) {
        lv_label_set_text_fmt(lblPitch_, "%d Hz", (int)s.pitchHz);
    } else {
        lv_label_set_text(lblPitch_, "--");
    }

    if (s.midiNote >= 0) {
        static const char* names[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        lv_label_set_text_fmt(lblNote_, "%s%d", names[s.midiNote % 12], s.midiNote / 12 - 1);
        int x = (int)(s.cents * 2.2f);
        if (x > 80) x = 80;
        if (x < -80) x = -80;
        lv_obj_set_x(needle_, x);
        bool inTune = fabsf(s.cents) < 5.0f;
        lv_obj_set_style_text_color(lblNote_, inTune ? chrome::WHITE() : chrome::SILVER(), 0);
    } else {
        lv_label_set_text(lblNote_, "--");
        lv_obj_set_x(needle_, 0);
    }

    /* reference note of the selected tuning */
    lv_label_set_text_fmt(lblMetro_, "%s", TUNINGS[tuning_ % TUNING_COUNT].name);

    lv_label_set_text((lv_obj_t*)lv_obj_get_child(btnMetro_, 0),
                      audio.metroRunning() ? "STOP" : "START");
}

void app_tuner_open() {
    scr_ = ui::newScreenWithBar();
    chrome::appHeader(scr_, "TUNER & METRO");

    ddTuning_ = lv_dropdown_create(scr_);
    lv_dropdown_set_options(ddTuning_,
                            "Drop A (27\")\nDrop G#\nStandard Baritone");
    lv_obj_set_width(ddTuning_, 216);
    lv_obj_align(ddTuning_, LV_ALIGN_TOP_MID, 0, 58);
    lv_obj_set_style_bg_color(ddTuning_, chrome::CARD(), 0);
    lv_obj_set_style_text_color(ddTuning_, chrome::WHITE(), 0);
    lv_obj_set_style_border_color(ddTuning_, chrome::SILVER_DIM(), 0);
    lv_obj_add_event_cb(ddTuning_, tuning_cb, LV_EVENT_VALUE_CHANGED, nullptr);

    /* big note */
    lblNote_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblNote_, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(lblNote_, chrome::WHITE(), 0);
    lv_label_set_text(lblNote_, "--");
    lv_obj_align(lblNote_, LV_ALIGN_TOP_MID, 0, 96);

    lblPitch_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblPitch_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblPitch_, chrome::SILVER(), 0);
    lv_label_set_text(lblPitch_, "--");
    lv_obj_align(lblPitch_, LV_ALIGN_TOP_MID, 0, 156);

    /* cents ruler */
    lv_obj_t* ruler = lv_obj_create(scr_);
    lv_obj_remove_style_all(ruler);
    lv_obj_set_size(ruler, 180, 6);
    lv_obj_align(ruler, LV_ALIGN_TOP_MID, 0, 186);
    lv_obj_set_style_bg_color(ruler, chrome::CARD_HI(), 0);
    lv_obj_set_style_bg_opa(ruler, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(ruler, 3, 0);
    lv_obj_t* center = lv_obj_create(ruler);
    lv_obj_remove_style_all(center);
    lv_obj_set_size(center, 2, 6);
    lv_obj_set_style_bg_color(center, chrome::WHITE(), 0);
    lv_obj_set_style_bg_opa(center, LV_OPA_COVER, 0);
    lv_obj_align(center, LV_ALIGN_CENTER, 0, 0);
    needle_ = lv_obj_create(ruler);
    lv_obj_remove_style_all(needle_);
    lv_obj_set_size(needle_, 4, 14);
    lv_obj_set_style_bg_color(needle_, chrome::HIGHLIGHT(), 0);
    lv_obj_set_style_bg_opa(needle_, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(needle_, 2, 0);
    lv_obj_align(needle_, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_shadow_color(needle_, chrome::WHITE(), 0);
    lv_obj_set_style_shadow_width(needle_, 8, 0);

    /* metronome block */
    lv_obj_t* l3 = lv_label_create(scr_);
    lv_label_set_text(l3, "METRONOME");
    lv_obj_set_style_text_font(l3, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(l3, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(l3, 2, 0);
    lv_obj_align(l3, LV_ALIGN_TOP_LEFT, 12, 214);

    spinBpm_ = lv_spinbox_create(scr_);
    lv_spinbox_set_range(spinBpm_, 40, 240);
    lv_spinbox_set_value(spinBpm_, 140);
    lv_spinbox_set_digit_format(spinBpm_, 3, 0);
    lv_obj_set_size(spinBpm_, 84, 36);
    lv_obj_align(spinBpm_, LV_ALIGN_TOP_LEFT, 12, 232);
    lv_obj_set_style_bg_color(spinBpm_, chrome::CARD(), 0);
    lv_obj_set_style_text_color(spinBpm_, chrome::WHITE(), 0);
    lv_obj_set_style_border_color(spinBpm_, chrome::SILVER_DIM(), 0);

    btnMetro_ = lv_btn_create(scr_);
    lv_obj_remove_style_all(btnMetro_);
    lv_obj_set_size(btnMetro_, 116, 36);
    lv_obj_align(btnMetro_, LV_ALIGN_TOP_LEFT, 106, 232);
    lv_obj_set_style_radius(btnMetro_, 18, 0);
    lv_obj_set_style_bg_color(btnMetro_, chrome::WHITE(), 0);
    lv_obj_set_style_bg_opa(btnMetro_, LV_OPA_COVER, 0);
    lv_obj_t* bl = lv_label_create(btnMetro_);
    lv_label_set_text(bl, "START");
    lv_obj_set_style_text_color(bl, lv_color_hex(0x0A0A0A), 0);
    lv_obj_center(bl);
    lv_obj_add_event_cb(btnMetro_, metro_cb, LV_EVENT_CLICKED, nullptr);

    lblMetro_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblMetro_, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lblMetro_, chrome::MID(), 0);
    lv_label_set_text(lblMetro_, TUNINGS[0].name);
    lv_obj_align(lblMetro_, LV_ALIGN_BOTTOM_MID, 0, -8);

    ui::loadScreen(scr_);
    tick_ = lv_timer_create(tick_cb, 100, nullptr);
}

void app_tuner_close() {
    audio.metroStop();
    if (tick_) lv_timer_del(tick_); tick_ = nullptr;
    if (scr_) lv_obj_del(scr_); scr_ = nullptr;
    lblPitch_ = lblNote_ = needle_ = lblMetro_ = btnMetro_ = spinBpm_ = ddTuning_ = nullptr;
}
