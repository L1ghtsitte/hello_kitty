/**
 * App: Strobe Tuner 27" + Metronome.
 * Pitch comes from the YIN detector on Core 1 (parabolic interpolation,
 * 20 Hz floor - tracks Drop F#/F#0 on 13-72 strings where plain FFT
 * drops an octave). Visuals: a Peterson-style strobe band - stripes
 * crawl left/right proportional to the cents error and freeze with a
 * white flash (#FFFFFF + #E0E0E0 highlight) when the note is within
 * +/-1 cent. Tuning presets (B Standard / Drop A / Drop G / Drop F# /
 * Chromatic) are tapped directly or cycled with the encoder knob.
 */
#include "app_tuner.h"
#include "ui_desktop.h"
#include "ui_theme.h"
#include "gfx.h"
#include "guitar_dsp.h"
#include "audio_engine.h"
#include "config.h"
#include "storage_manager.h"
#include "controls.h"
#include <lvgl.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <string.h>

namespace {

using gfx::Gfx;

static void refreshStringChips();

static lv_obj_t* scr_ = nullptr;
static lv_timer_t* tick_ = nullptr;
static Gfx g;
static uint16_t* strobeBuf_ = nullptr;
static lv_obj_t* strobeCanvas_ = nullptr;
static lv_img_dsc_t strobeDsc_;

static lv_obj_t* presetBtns_[5] = {};
static lv_obj_t* stringBtns_[6] = {};
static lv_obj_t* lblNote_ = nullptr;
static lv_obj_t* lblCents_ = nullptr;
static lv_obj_t* needle_ = nullptr;
static lv_obj_t* lblMetro_ = nullptr;
static lv_obj_t* btnMetro_ = nullptr;
static lv_obj_t* spinBpm_ = nullptr;

static int preset_ = 1;      /* Drop A default for the 27" */
static int string_ = 0;      /* target string within the preset */
static float strobeOff_ = 0; /* strobe stripe phase */
static bool locked_ = false;

static const int SBW = 216, SBH = 56;

static void selectPreset(int idx) {
    preset_ = idx % (int)TUNING_COUNT;
    string_ = 0;
    for (int i = 0; i < (int)TUNING_COUNT; i++) {
        if (presetBtns_[i] && lv_obj_is_valid(presetBtns_[i])) {
            bool on = i == preset_;
            lv_obj_set_style_bg_color(presetBtns_[i], on ? chrome::WHITE() : chrome::CARD(), 0);
            lv_obj_set_style_text_color((lv_obj_t*)lv_obj_get_child(presetBtns_[i], 0),
                                        on ? lv_color_hex(0x0A0A0A) : chrome::SILVER(), 0);
        }
    }
    refreshStringChips();
}

static void refreshStringChips() {
    const TuningDef& t = TUNINGS[preset_];
    bool chromatic = t.freqs[0] == 0;
    for (int i = 0; i < 6; i++) {
        if (!stringBtns_[i] || !lv_obj_is_valid(stringBtns_[i])) continue;
        if (chromatic) lv_obj_add_flag(stringBtns_[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_clear_flag(stringBtns_[i], LV_OBJ_FLAG_HIDDEN);
        bool on = !chromatic && i == string_;
        lv_obj_set_style_bg_color(stringBtns_[i], on ? chrome::WHITE() : chrome::CARD(), 0);
        lv_obj_set_style_text_color((lv_obj_t*)lv_obj_get_child(stringBtns_[i], 0),
                                    on ? lv_color_hex(0x0A0A0A) : chrome::SILVER(), 0);
    }
}

static void preset_cb(lv_event_t* e) {
    selectPreset((int)(uintptr_t)lv_event_get_user_data(e));
}

static void string_cb(lv_event_t* e) {
    string_ = (int)(uintptr_t)lv_event_get_user_data(e);
    refreshStringChips();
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

/* ------------------------------------------------------------------ */
/* Strobe band                                                         */
/* ------------------------------------------------------------------ */
static void drawStrobe(uint32_t now) {
    if (!strobeBuf_) return;
    g.buf = strobeBuf_;
    g.w = SBW;
    g.h = SBH;
    g.clear(gfx::lv565(0x0D0D0D));

    GuitarSnapshot s = dsp.snapshot();
    float cents = 0;
    bool havePitch = s.pitchHz > 0;
    const TuningDef& t = TUNINGS[preset_];
    if (havePitch && t.freqs[0] > 0) {
        float target = t.freqs[string_];
        cents = 1200.0f * log2f(s.pitchHz / target);
    } else if (havePitch && s.midiNote >= 0) {
        float target = 440.0f * powf(2.0f, (s.midiNote - 69) / 12.0f);
        cents = 1200.0f * log2f(s.pitchHz / target);
    } else {
        havePitch = false;
    }

    locked_ = havePitch && fabsf(cents) <= 1.5f && s.env > 0.03f;

    /* stripe phase crawls with the cents error, freezes when locked */
    if (!locked_) strobeOff_ += cents * 0.06f;
    if (strobeOff_ > 1e6f) strobeOff_ -= 1e6f;
    if (strobeOff_ < 0) strobeOff_ += 1e6f;

    uint16_t cA, cB;
    if (locked_) {
        cA = gfx::lv565(0xFFFFFF);          /* exact: bright white flash */
        cB = gfx::lv565(0xE0E0E0);          /* polished highlight */
    } else {
        cA = gfx::lv565(0x9A9A9A);
        cB = gfx::lv565(0x181818);
    }
    int off = (int)strobeOff_ % 18;
    for (int x = 0; x < SBW; x++) {
        bool stripe = (((x + off * (strobeOff_ >= 0 ? 1 : -1)) / 9) & 1) == 0;
        uint16_t c = stripe ? cA : cB;
        g.fillRect(x, 4, x, SBH - 5, c);
    }
    /* dark rounded mask + border */
    g.fillRect(0, 0, SBW - 1, 3, gfx::lv565(0x0D0D0D));
    g.fillRect(0, SBH - 4, SBW - 1, SBH - 1, gfx::lv565(0x0D0D0D));
    g.roundedBorder(0, 0, SBW - 1, SBH - 1, 8, 1, gfx::lv565(0x8C8C8C));
    /* center reference line */
    g.fillRect(SBW / 2, 4, SBW / 2, 8, gfx::lv565(locked_ ? 0xFFFFFF : 0x606060));
    if (locked_ && ((now / 250) & 1)) {
        g.fillRect(1, 1, SBW - 2, 1, gfx::lv565(0xFFFFFF));
        g.fillRect(1, SBH - 2, SBW - 2, SBH - 2, gfx::lv565(0xFFFFFF));
    }

    /* note + cents readout */
    if (havePitch && s.env > 0.03f) {
        static const char* N[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        if (lblNote_ && lv_obj_is_valid(lblNote_)) {
            lv_obj_set_style_text_color(lblNote_, locked_ ? chrome::WHITE() : chrome::SILVER(), 0);
            lv_label_set_text_fmt(lblNote_, "%s%d", N[s.midiNote % 12], s.midiNote / 12 - 1);
        }
        if (lblCents_ && lv_obj_is_valid(lblCents_)) {
            lv_label_set_text_fmt(lblCents_, "%+.0f cents", (double)cents);
            lv_obj_set_style_text_color(lblCents_, locked_ ? chrome::HIGHLIGHT() : chrome::SILVER_DIM(), 0);
        }
        if (needle_ && lv_obj_is_valid(needle_)) {
            int x = (int)(cents * 1.8f);
            if (x > 80) x = 80;
            if (x < -80) x = -80;
            lv_obj_set_x(needle_, x);
        }
    } else {
        if (lblNote_ && lv_obj_is_valid(lblNote_)) {
            lv_obj_set_style_text_color(lblNote_, chrome::MID(), 0);
            lv_label_set_text(lblNote_, "--");
        }
        if (lblCents_ && lv_obj_is_valid(lblCents_)) lv_label_set_text(lblCents_, "listening...");
        if (needle_ && lv_obj_is_valid(needle_)) lv_obj_set_x(needle_, 0);
    }

    lv_obj_invalidate(strobeCanvas_);
}

static void tick_cb(lv_timer_t*) {
    drawStrobe(millis());

    lv_label_set_text_fmt(lblMetro_, "%s - string %d", TUNINGS[preset_].name,
                          TUNINGS[preset_].freqs[0] > 0 ? string_ + 1 : 0);
    lv_label_set_text((lv_obj_t*)lv_obj_get_child(btnMetro_, 0),
                      audio.metroRunning() ? "STOP" : "START");

    /* encoder: click cycles presets, rotate selects the string */
    int32_t enc = controls.takeEncoderSteps();
    if (enc != 0 && TUNINGS[preset_].freqs[0] > 0) {
        string_ = (string_ + (enc > 0 ? 1 : 5)) % 6;
        refreshStringChips();
    }
}

static void hubStub() {}

}  // namespace

void app_tuner_open() {
    scr_ = ui::newScreenWithBar();
    chrome::appHeader(scr_, "STROBE TUNER 27\"");

    /* preset chips: symmetric row 12..228 */
    for (int i = 0; i < (int)TUNING_COUNT && i < 5; i++) {
        lv_obj_t* b = lv_btn_create(scr_);
        lv_obj_remove_style_all(b);
        lv_obj_set_size(b, 41, 24);
        lv_obj_align(b, LV_ALIGN_TOP_LEFT, 12 + i * 45, 54);
        lv_obj_set_style_radius(b, 8, 0);
        lv_obj_set_style_bg_color(b, chrome::CARD(), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_t* l = lv_label_create(b);
        lv_label_set_text(l, TUNINGS[i].name);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(l, chrome::SILVER(), 0);
        lv_obj_center(l);
        lv_obj_add_event_cb(b, preset_cb, LV_EVENT_CLICKED, (void*)(uintptr_t)i);
        presetBtns_[i] = b;
    }

    /* string chips */
    for (int i = 0; i < 6; i++) {
        lv_obj_t* b = lv_btn_create(scr_);
        lv_obj_remove_style_all(b);
        lv_obj_set_size(b, 33, 24);
        lv_obj_align(b, LV_ALIGN_TOP_LEFT, 12 + i * 37, 84);
        lv_obj_set_style_radius(b, 8, 0);
        lv_obj_set_style_bg_color(b, chrome::CARD(), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_t* l = lv_label_create(b);
        lv_label_set_text_fmt(l, "%d", i + 1);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(l, chrome::SILVER(), 0);
        lv_obj_center(l);
        lv_obj_add_event_cb(b, string_cb, LV_EVENT_CLICKED, (void*)(uintptr_t)i);
        stringBtns_[i] = b;
    }

    /* strobe band canvas */
    strobeBuf_ = (uint16_t*)heap_caps_malloc(SBW * SBH * 2, MALLOC_CAP_SPIRAM);
    if (strobeBuf_) {
        strobeDsc_.header.always_zero = 0;
        strobeDsc_.header.reserved = 0;
        strobeDsc_.header.w = SBW;
        strobeDsc_.header.h = SBH;
        strobeDsc_.header.cf = LV_IMG_CF_TRUE_COLOR;
        strobeDsc_.data_size = SBW * SBH * 2;
        strobeDsc_.data = (const uint8_t*)strobeBuf_;
        strobeCanvas_ = lv_canvas_create(scr_);
        lv_canvas_set_buffer(strobeCanvas_, strobeBuf_, SBW, SBH, LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(strobeCanvas_, LV_ALIGN_TOP_MID, 0, 114);
    }
    g.buf = strobeBuf_;
    g.w = SBW;
    g.h = SBH;
    if (strobeBuf_) memset(strobeBuf_, 0, SBW * SBH * 2);

    /* big note + cents */
    lblNote_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblNote_, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(lblNote_, chrome::WHITE(), 0);
    lv_label_set_text(lblNote_, "--");
    lv_obj_align(lblNote_, LV_ALIGN_TOP_MID, -30, 180);

    lblCents_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblCents_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblCents_, chrome::SILVER_DIM(), 0);
    lv_label_set_text(lblCents_, "listening...");
    lv_obj_align(lblCents_, LV_ALIGN_TOP_MID, 45, 192);

    /* cents ruler */
    lv_obj_t* ruler = lv_obj_create(scr_);
    lv_obj_remove_style_all(ruler);
    lv_obj_set_size(ruler, 180, 6);
    lv_obj_align(ruler, LV_ALIGN_TOP_MID, 0, 226);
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

    /* metronome */
    lv_obj_t* l3 = lv_label_create(scr_);
    lv_label_set_text(l3, "METRONOME");
    lv_obj_set_style_text_font(l3, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(l3, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(l3, 2, 0);
    lv_obj_align(l3, LV_ALIGN_TOP_LEFT, 12, 244);

    spinBpm_ = lv_spinbox_create(scr_);
    lv_spinbox_set_range(spinBpm_, 40, 240);
    lv_spinbox_set_value(spinBpm_, 140);
    lv_spinbox_set_digit_format(spinBpm_, 3, 0);
    lv_obj_set_size(spinBpm_, 102, 34);
    lv_obj_align(spinBpm_, LV_ALIGN_TOP_LEFT, 12, 260);
    lv_obj_set_style_bg_color(spinBpm_, chrome::CARD(), 0);
    lv_obj_set_style_text_color(spinBpm_, chrome::WHITE(), 0);
    lv_obj_set_style_border_color(spinBpm_, chrome::SILVER_DIM(), 0);

    btnMetro_ = lv_btn_create(scr_);
    lv_obj_remove_style_all(btnMetro_);
    lv_obj_set_size(btnMetro_, 102, 34);
    lv_obj_align(btnMetro_, LV_ALIGN_TOP_LEFT, 126, 260);
    lv_obj_set_style_radius(btnMetro_, 17, 0);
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
    lv_label_set_text(lblMetro_, "DROP A - string 1");
    lv_obj_align(lblMetro_, LV_ALIGN_TOP_MID, 0, 238);

    selectPreset(preset_);
    ui::loadScreen(scr_);
    tick_ = lv_timer_create(tick_cb, 30, nullptr);
    ui::setClickHandler([]() {
        selectPreset(preset_ + 1);   /* knob click cycles presets */
    });
    (void)hubStub;
}

void app_tuner_close() {
    audio.metroStop();
    if (tick_) lv_timer_del(tick_);
    tick_ = nullptr;
    if (strobeBuf_) { heap_caps_free(strobeBuf_); strobeBuf_ = nullptr; }
    g.buf = nullptr;
    ui::deleteScreenSoon(scr_);
    strobeCanvas_ = nullptr;
    for (auto& b : presetBtns_) b = nullptr;
    for (auto& b : stringBtns_) b = nullptr;
    lblNote_ = lblCents_ = lblMetro_ = btnMetro_ = spinBpm_ = needle_ = nullptr;
    ui::setClickHandler(nullptr);
}
