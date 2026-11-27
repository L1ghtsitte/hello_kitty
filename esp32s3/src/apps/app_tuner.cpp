#include "app_tuner.h"
#include "ui_desktop.h"
#include "guitar_dsp.h"
#include "audio_engine.h"
#include "config.h"
#include "storage_manager.h"
#include <lvgl.h>

using namespace ui;

static lv_obj_t* scr_ = nullptr;
static lv_obj_t* lblPitch_ = nullptr;
static lv_obj_t* lblNote_ = nullptr;
static lv_obj_t* needle_ = nullptr;
static lv_obj_t* lblMetro_ = nullptr;
static lv_obj_t* btnStart_ = nullptr;
static lv_obj_t* spinBpm_ = nullptr;
static lv_timer_t* tick_ = nullptr;
static int tuning_ = 0;

static void tuning_cb(lv_event_t* e) {
    tuning_ = lv_dropdown_get_selected(lv_event_get_target(e));
}

static void start_cb(lv_event_t* e) {
    if (audio.metroRunning()) {
        audio.metroStop();
        lv_label_set_text(lv_obj_get_child(btnStart_, 0), "Start Metro");
    } else {
        int bpm = lv_spinbox_get_value(spinBpm_);
        audio.metroStart((float)bpm, 4);
        lv_label_set_text(lv_obj_get_child(btnStart_, 0), "Stop Metro");
    }
}

static void tick_cb(lv_timer_t*) {
    GuitarSnapshot s = dsp.snapshot();
    lv_label_set_text(lblPitch_, s.pitchHz > 0 ? "" : "—");
    if (s.pitchHz > 0) lv_label_set_text_fmt(lblPitch_, "%.1f Hz", s.pitchHz);

    int nearest = s.midiNote;
    if (nearest >= 0) {
        static const char* names[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        char buf[16]; snprintf(buf, sizeof(buf), "%s%d", names[nearest % 12], (nearest / 12) - 1);
        lv_label_set_text(lblNote_, buf);
        lv_obj_set_x(needle_, (int)(s.cents * 1.8f));
    } else {
        lv_label_set_text(lblNote_, "—"); lv_obj_set_x(needle_, 0);
    }

    lv_label_set_text_fmt(lblMetro_, "Metro: %s  %d BPM",
        audio.metroRunning() ? "ON" : "OFF", (int)audio.metroBpm());
}

void app_tuner_open() {
    scr_ = ui::newScreenWithBar("Tuner & Metronome");

    lv_obj_t* dd = lv_dropdown_create(scr_);
    lv_dropdown_set_options(dd, "Drop A 27\"\nDrop G#\nStandard baritone");
    lv_obj_set_width(dd, 188); lv_obj_align(dd, LV_ALIGN_TOP_MID, 0, 32);
    lv_obj_add_event_cb(dd, tuning_cb, LV_EVENT_VALUE_CHANGED, nullptr);

    lblPitch_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblPitch_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblPitch_, COL_CYAN, 0);
    lv_label_set_text(lblPitch_, "—"); lv_obj_align(lblPitch_, LV_ALIGN_TOP_MID, 0, 72);

    lblNote_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblNote_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblNote_, COL_PINK, 0);
    lv_label_set_text(lblNote_, "—"); lv_obj_align(lblNote_, LV_ALIGN_TOP_MID, 0, 108);

    lv_obj_t* ruler = lv_obj_create(scr_);
    lv_obj_set_size(ruler, 180, 5); lv_obj_align(ruler, LV_ALIGN_TOP_MID, 0, 146);
    lv_obj_set_style_bg_color(ruler, lv_color_hex(0x45455b), 0);
    lv_obj_set_style_border_width(ruler, 0, 0);
    needle_ = lv_obj_create(ruler); lv_obj_set_size(needle_, 4, 18);
    lv_obj_set_style_bg_color(needle_, COL_PINK, 0); lv_obj_set_style_border_width(needle_, 0, 0);
    lv_obj_align(needle_, LV_ALIGN_CENTER, 0, 0);

    lv_obj_t* row = lv_obj_create(scr_);
    lv_obj_remove_style_all(row); lv_obj_set_size(row, 210, 52);
    lv_obj_align(row, LV_ALIGN_TOP_MID, 0, 174);

    spinBpm_ = lv_spinbox_create(row); lv_spinbox_set_range(spinBpm_, 40, 240);
    lv_spinbox_set_value(spinBpm_, 140); lv_spinbox_set_digit_format(spinBpm_, 3, 0);
    lv_obj_set_size(spinBpm_, 78, 36); lv_obj_align(spinBpm_, LV_ALIGN_LEFT_MID, 0, 0);

    btnStart_ = lv_btn_create(row); lv_obj_set_size(btnStart_, 116, 36);
    lv_obj_align(btnStart_, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_t* bl = lv_label_create(btnStart_); lv_label_set_text(bl, "Start Metro"); lv_obj_center(bl);
    lv_obj_add_event_cb(btnStart_, start_cb, LV_EVENT_CLICKED, nullptr);

    lblMetro_ = lv_label_create(scr_);
    lv_obj_align(lblMetro_, LV_ALIGN_TOP_MID, 0, 230);
    lv_label_set_text(lblMetro_, "Metro: OFF");

    tick_ = lv_timer_create(tick_cb, 120, nullptr);
    lv_scr_load(scr_);
}

void app_tuner_close() {
    if (tick_) lv_timer_del(tick_); tick_ = nullptr;
    if (scr_) lv_obj_del(scr_); scr_ = nullptr;
    lblPitch_ = lblNote_ = needle_ = lblMetro_ = btnStart_ = spinBpm_ = nullptr;
}
