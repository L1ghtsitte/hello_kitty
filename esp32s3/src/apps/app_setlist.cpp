/**
 * App: Setlist Mode.
 * Reads /system/setlist.json (editable from the phone web studio):
 *   {"songs":[{"name","tuning","bpm","ledMode","ledBright","track"}]}
 * Switching songs with one tap (or the encoder) applies the whole song
 * context: strobe BPM, LED mode/brightness, the backing track from
 * /music, and sends a MIDI Program Change to the DAW (Neural DSP,
 * AmpliTube...) so the amp preset switches together with the stage look.
 */
#include "app_setlist.h"
#include "config.h"
#include "led_fx.h"
#include "ui_desktop.h"
#include "ui_theme.h"
#include "gfx.h"
#include "storage_manager.h"
#include "audio_engine.h"
#include "controls.h"
#include "ble_controller.h"
#include "config.h"
#include <ArduinoJson.h>
#include <lvgl.h>
#include <vector>

namespace {

struct Song {
    String name;
    int tuning = 1;
    int bpm = 120;
    int ledMode = 1;
    int ledBright = 80;
    String track;
};

static lv_obj_t* scr_ = nullptr;
static lv_timer_t* tick_ = nullptr;
static lv_obj_t* lblName_ = nullptr;
static lv_obj_t* lblMeta_ = nullptr;
static lv_obj_t* lblIdx_ = nullptr;
static lv_obj_t* lblTrack_ = nullptr;
static lv_obj_t* lblLed_ = nullptr;
static std::vector<Song> songs_;
static int idx_ = 0;

static bool loadSetlist() {
    songs_.clear();
    String data;
    if (!storage.readFileToString(storage.path("/system/setlist.json"), data)) return false;
    JsonDocument doc;
    if (deserializeJson(doc, data)) return false;
    JsonArray arr = doc["songs"].as<JsonArray>();
    for (JsonObject o : arr) {
        Song s;
        s.name = o["name"] | "untitled";
        s.tuning = o["tuning"] | 1;
        s.bpm = o["bpm"] | 120;
        s.ledMode = o["ledMode"] | 1;
        s.ledBright = o["ledBright"] | 80;
        s.track = o["track"] | "";
        songs_.push_back(s);
    }
    return !songs_.empty();
}

/* one-tap song context switch */
static void applySong(int i) {
    if (songs_.empty()) return;
    if (i < 0) i = 0;
    if (i >= (int)songs_.size()) i = (int)songs_.size() - 1;
    idx_ = i;
    const Song& s = songs_[idx_];

    /* BPM for the strobe + metronome */
    SysConfig c = storage.getConfig();
    c.strobeBpm = (uint16_t)(s.bpm < 40 ? 40 : (s.bpm > 240 ? 240 : s.bpm));
    /* LED stage look */
    c.ledMode = (uint8_t)(s.ledMode % 7);
    c.ledBrightness = (uint8_t)s.ledBright;
    storage.updateConfig(c);
    led.setMode(c.ledMode);
    led.applyConfig();

    /* backing track */
    audio.stopMusic();
    if (s.track.length() && storage.exists(s.track)) {
        audio.setPlaylist(std::vector<String>{s.track}, 0);
        audio.playFile(s.track, false);
    }

    /* DAW preset follows the song: Program Change = song index */
    bleCtrl.sendPC((uint8_t)idx_);

    /* repaint */
    if (lblName_ && lv_obj_is_valid(lblName_)) {
        lv_label_set_text(lblName_, s.name.c_str());
    }
    if (lblMeta_ && lv_obj_is_valid(lblMeta_)) {
        const TuningDef& t = TUNINGS[s.tuning % TUNING_COUNT];
        lv_label_set_text_fmt(lblMeta_, "%s - %d BPM", t.name, c.strobeBpm);
    }
    if (lblIdx_ && lv_obj_is_valid(lblIdx_)) {
        lv_label_set_text_fmt(lblIdx_, "SONG %d / %d", idx_ + 1, (int)songs_.size());
    }
    if (lblTrack_ && lv_obj_is_valid(lblTrack_)) {
        String tn = s.track.length() ? s.track.substring(s.track.lastIndexOf('/') + 1) : "no backing track";
        lv_label_set_text(lblTrack_, tn.c_str());
    }
    if (lblLed_ && lv_obj_is_valid(lblLed_)) {
        lv_label_set_text_fmt(lblLed_, "LED MODE %d - %d%%", c.ledMode, c.ledBrightness);
    }
    ui::toast(s.name.c_str(), 1600);
}

static void next_cb(lv_event_t*) { applySong(idx_ + 1); }
static void prev_cb(lv_event_t*) { applySong(idx_ - 1); }
static void replay_cb(lv_event_t*) { applySong(idx_); }

static void tick_cb(lv_timer_t*) {
    int32_t enc = controls.takeEncoderSteps();
    if (enc) applySong(idx_ + (enc > 0 ? 1 : -1));
    if (controls.encoderClick()) applySong(idx_);   /* re-apply / restart */

    uint32_t len = audio.musicLenMs();
    if (lblLed_ && lv_obj_is_valid(lblLed_) && len) {
        uint32_t pos = audio.musicPosMs();
        lv_label_set_text_fmt(lblLed_, "PLAYING %lu:%02lu / %lu:%02lu",
                              (unsigned long)(pos / 60000), (unsigned long)((pos / 1000) % 60),
                              (unsigned long)(len / 60000), (unsigned long)((len / 1000) % 60));
    }
}

static lv_obj_t* bigBtn(lv_obj_t* parent, const char* txt, int x, lv_event_cb_t cb) {
    lv_obj_t* b = lv_btn_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, 104, 44);
    lv_obj_align(b, LV_ALIGN_TOP_LEFT, x, 0);
    lv_obj_set_style_radius(b, 22, 0);
    lv_obj_set_style_bg_color(b, chrome::CARD(), 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, chrome::SILVER(), 0);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_color(l, chrome::WHITE(), 0);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
    return b;
}

}  // namespace

void setlist_reload() { loadSetlist(); }

void app_setlist_open() {
    loadSetlist();
    if (songs_.empty()) {
        /* empty setlist: seed a starter card so the app is never blank */
        Song s;
        s.name = "SETLIST EMPTY";
        s.tuning = 1;
        s.bpm = 120;
        s.ledMode = 1;
        songs_.push_back(s);
    }

    scr_ = ui::newScreenWithBar();
    chrome::appHeader(scr_, "SETLIST MODE");

    /* song card */
    lv_obj_t* card = chrome::card(scr_, 216, 118);
    lv_obj_align(card, LV_ALIGN_TOP_MID, 0, 56);

    lblIdx_ = lv_label_create(card);
    lv_obj_set_style_text_font(lblIdx_, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lblIdx_, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(lblIdx_, 2, 0);
    lv_label_set_text(lblIdx_, "SONG 1");
    lv_obj_align(lblIdx_, LV_ALIGN_TOP_LEFT, 10, 6);

    lblName_ = lv_label_create(card);
    lv_obj_set_style_text_font(lblName_, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lblName_, chrome::WHITE(), 0);
    lv_obj_set_width(lblName_, 196);
    lv_label_set_long_mode(lblName_, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_align(lblName_, LV_ALIGN_TOP_LEFT, 10, 22);

    lblMeta_ = lv_label_create(card);
    lv_obj_set_style_text_font(lblMeta_, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblMeta_, chrome::SILVER(), 0);
    lv_obj_align(lblMeta_, LV_ALIGN_TOP_LEFT, 10, 48);

    lblTrack_ = lv_label_create(card);
    lv_obj_set_style_text_font(lblTrack_, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lblTrack_, chrome::MID(), 0);
    lv_obj_set_width(lblTrack_, 196);
    lv_label_set_long_mode(lblTrack_, LV_LABEL_LONG_DOT);
    lv_obj_align(lblTrack_, LV_ALIGN_BOTTOM_LEFT, 10, -6);

    /* prev / next */
    lv_obj_t* prev = bigBtn(scr_, "PREV", 12, prev_cb);
    (void)prev;
    lv_obj_t* next = bigBtn(scr_, "NEXT", 124, next_cb);
    (void)next;

    lblLed_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblLed_, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lblLed_, chrome::SILVER(), 0);
    lv_label_set_text(lblLed_, "");
    lv_obj_align(lblLed_, LV_ALIGN_TOP_LEFT, 12, 216);

    /* restart / stop track */
    lv_obj_t* replay = bigBtn(scr_, "RESTART", 12, replay_cb);
    (void)replay;
    lv_obj_t* stop = bigBtn(scr_, "STOP", 124, [](lv_event_t*) { audio.stopMusic(); });

    lv_obj_t* hint = lv_label_create(scr_);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(hint, chrome::MID(), 0);
    lv_label_set_text(hint, "Edit the list in the phone web studio\n"
                            "(SETLIST tab). Song switch sends\n"
                            "MIDI PC to the DAW.");
    lv_obj_set_width(hint, 216);
    lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
    lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -6);

    applySong(0);
    ui::loadScreen(scr_);
    tick_ = lv_timer_create(tick_cb, 120, nullptr);
    ui::setClickHandler([]() { applySong(idx_); });
}

void app_setlist_close() {
    if (tick_) { lv_timer_del(tick_); tick_ = nullptr; }
    ui::deleteScreenSoon(scr_);
    lblName_ = lblMeta_ = lblIdx_ = lblTrack_ = lblLed_ = nullptr;
    ui::setClickHandler(nullptr);
}
