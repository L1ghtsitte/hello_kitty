/**
 * App: Music Player. SD/LittleFS folder navigation, MP3/WAV playback
 * with PSRAM buffering, tappable seek bar, live silver FFT spectrum
 * and eight instant sample pads.
 */
#include "app_player.h"
#include "ui_desktop.h"
#include "ui_theme.h"
#include "storage_manager.h"
#include "audio_engine.h"
#include "controls.h"
#include <lvgl.h>
#include <string.h>

static lv_obj_t* scr_ = nullptr;
static lv_obj_t* list_ = nullptr;
static lv_obj_t* lblPath_ = nullptr;
static lv_obj_t* lblTitle_ = nullptr;
static lv_obj_t* lblTime_ = nullptr;
static lv_obj_t* slider_ = nullptr;
static lv_obj_t* btnPlay_ = nullptr;
static lv_obj_t* bandObjs_[8] = {};
static lv_obj_t* pads_[6] = {};
static bool synthPads_ = false;   /* no /samples files: built-in synth voices */
static lv_timer_t* tick_ = nullptr;

static String curDir_;
static std::vector<DirEntry> entries_;
static std::vector<String> playlist_;
static std::vector<String> padFiles_;
static bool seekDragging_ = false;

static bool isMedia(const String& n) {
    String lo = n; lo.toLowerCase();
    return lo.endsWith(".mp3") || lo.endsWith(".wav");
}

static void rebuildPlaylist() {
    playlist_.clear();
    for (auto& e : entries_) {
        if (!e.isDir && isMedia(e.name)) playlist_.push_back(curDir_ + "/" + e.name);
    }
}

static void playIndex(int idx) {
    if (playlist_.empty()) return;
    if (idx < 0) idx = 0;
    if (idx >= (int)playlist_.size()) idx = (int)playlist_.size() - 1;
    audio.setPlaylist(playlist_, idx);
    audio.playFile(playlist_[idx], playlist_.size() > 1);
}

static void list_item_cb(lv_event_t* e) {
    int idx = (int)(uintptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= (int)entries_.size()) return;
    DirEntry& en = entries_[idx];
    if (en.isDir) {
        curDir_ = curDir_ + "/" + en.name;
        storage.listDir(curDir_, entries_);
        rebuildPlaylist();
        app_player_refresh_list();
        return;
    }
    if (!isMedia(en.name)) return;
    String full = curDir_ + "/" + en.name;
    int pi = -1;
    for (int i = 0; i < (int)playlist_.size(); i++) {
        if (playlist_[i] == full) { pi = i; break; }
    }
    playIndex(pi);
}

static void list_up_cb(lv_event_t*) {
    int i = curDir_.lastIndexOf('/');
    String parent = (i <= 0) ? String("/") : curDir_.substring(0, i);
    if (parent.length() < (int)strlen(storage.base())) parent = String(storage.base());
    if (curDir_ == parent) return;
    curDir_ = parent;
    storage.listDir(curDir_, entries_);
    rebuildPlaylist();
    app_player_refresh_list();
}

void app_player_refresh_list() {
    if (!list_ || !lv_obj_is_valid(list_)) return;
    lv_obj_clean(list_);

    lv_obj_t* up = lv_list_add_btn(list_, LV_SYMBOL_LEFT, "..");
    lv_obj_set_width(up, 204);
    lv_obj_set_style_bg_color(up, chrome::CARD_HI(), 0);
    lv_obj_set_style_text_color(up, chrome::WHITE(), 0);
    lv_obj_add_event_cb(up, list_up_cb, LV_EVENT_CLICKED, NULL);

    int idx = 0;
    for (auto& e : entries_) {
        const char* icon = e.isDir ? LV_SYMBOL_DIRECTORY
                          : (isMedia(e.name) ? LV_SYMBOL_AUDIO : LV_SYMBOL_FILE);
        lv_obj_t* btn = lv_list_add_btn(list_, icon, e.name.c_str());
        lv_obj_set_width(btn, 204);
        lv_obj_set_style_bg_color(btn, chrome::CARD(), 0);
        lv_obj_set_style_text_color(btn, e.isDir ? chrome::SILVER() : chrome::WHITE(), 0);
        lv_obj_set_style_border_width(btn, 0, 0);
        lv_obj_add_event_cb(btn, list_item_cb, LV_EVENT_CLICKED, (void*)(uintptr_t)idx);
        idx++;
    }
    if (lblPath_ && lv_obj_is_valid(lblPath_))
        lv_label_set_text(lblPath_, curDir_.c_str());
}

static void btnPlay_cb(lv_event_t*) {
    if (audio.musicPlaying()) {
        audio.stopMusic();
    } else if (!playlist_.empty()) {
        playIndex(0);
    }
}

static void btnPrev_cb(lv_event_t*) { audio.prevTrack(); }
static void btnNext_cb(lv_event_t*) { audio.nextTrack(); }

static void slider_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSING) {
        seekDragging_ = true;
    } else if (code == LV_EVENT_RELEASED) {
        seekDragging_ = false;
        audio.seekPercent((float)lv_slider_get_value(lv_event_get_target(e)) / 1000.0f);
    }
}

static void pad_cb(lv_event_t* e) {
    int idx = (int)(uintptr_t)lv_event_get_user_data(e);
    if (synthPads_) {
        /* built-in studio starter kit: works right after flashing */
        static const uint8_t MAP[6] = {0, 1, 2, 4, 5, 6};   /* kick..zap */
        if (idx < 6) audio.playSynthPad(MAP[idx]);
        return;
    }
    if (idx < (int)padFiles_.size()) {
        audio.triggerSample(padFiles_[idx]);
    }
}

static void padsRefresh() {
    padFiles_.clear();
    std::vector<DirEntry> es;
    storage.listDir(storage.path(DIR_SAMPLES), es);
    for (auto& e : es) {
        if (!e.isDir && isMedia(e.name))
            padFiles_.push_back(storage.path(DIR_SAMPLES) + "/" + e.name);
    }
    synthPads_ = padFiles_.empty();
    for (int i = 0; i < 6; i++) {
        if (!pads_[i] || !lv_obj_is_valid(pads_[i])) continue;
        lv_obj_t* l = (lv_obj_t*)lv_obj_get_child(pads_[i], 0);
        if (synthPads_) {
            lv_label_set_text(l, audio.synthPadName((uint8_t)i));
            continue;
        }
        if (i < (int)padFiles_.size()) {
            String n = padFiles_[i];
            n = n.substring(n.lastIndexOf('/') + 1);
            lv_label_set_text(l, n.c_str());
        } else {
            lv_label_set_text(l, "-");
        }
    }
}

static void tick_cb(lv_timer_t*) {
    lv_label_set_text((lv_obj_t*)lv_obj_get_child(btnPlay_, 0),
                      audio.musicPlaying() ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    String title = audio.musicTitle();
    lv_label_set_text(lblTitle_, title.length() ? title.c_str() : "no track");
    lv_obj_set_style_text_color(lblTitle_, audio.musicPlaying() ? chrome::WHITE() : chrome::MID(), 0);

    uint32_t len = audio.musicLenMs();
    uint32_t pos = audio.musicPosMs();
    if (len > 0) {
        lv_label_set_text_fmt(lblTime_, "%lu:%02lu / %lu:%02lu",
                              (unsigned long)(pos / 60000), (unsigned long)((pos / 1000) % 60),
                              (unsigned long)(len / 60000), (unsigned long)((len / 1000) % 60));
        if (!seekDragging_) lv_slider_set_value(slider_, (int)((uint64_t)pos * 1000 / len), LV_ANIM_OFF);
    } else {
        lv_label_set_text(lblTime_, "0:00 / 0:00");
    }

    float bands[BAND_COUNT];
    audio.getSpectrum(bands);
    for (int i = 0; i < BAND_COUNT; i++) {
        int h = 4 + (int)(bands[i] * 38);
        if (h > 42) h = 42;
        lv_obj_set_height(bandObjs_[i], h);
    }
}

static void btnPlay_sync_cb(lv_event_t*) { btnPlay_cb(nullptr); }

void app_player_open() {
    curDir_ = storage.path(DIR_MUSIC);
    storage.listDir(curDir_, entries_);
    rebuildPlaylist();

    scr_ = ui::newScreenWithBar();
    chrome::appHeader(scr_, "MUSIC PLAYER");

    /* spectrum row */
    for (int i = 0; i < BAND_COUNT; i++) {
        lv_obj_t* b = lv_obj_create(scr_);
        lv_obj_remove_style_all(b);
        lv_obj_set_size(b, 20, 4);
        lv_obj_set_style_bg_color(b, chrome::SILVER(), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(b, 2, 0);
        lv_obj_set_style_bg_grad_color(b, chrome::WHITE(), 0);
        lv_obj_set_style_bg_grad_dir(b, LV_GRAD_DIR_VER, 0);
        lv_obj_align(b, LV_ALIGN_TOP_LEFT, 12 + i * 27, 58);
        bandObjs_[i] = b;
    }

    /* file browser */
    list_ = lv_obj_create(scr_);
    lv_obj_remove_style_all(list_);
    lv_obj_set_size(list_, 216, 58);
    lv_obj_align(list_, LV_ALIGN_TOP_MID, 0, 106);
    lv_obj_set_style_bg_color(list_, chrome::CARD(), 0);
    lv_obj_set_style_bg_opa(list_, LV_OPA_40, 0);
    lv_obj_set_style_radius(list_, 12, 0);
    lv_obj_set_style_border_width(list_, 1, 0);
    lv_obj_set_style_border_color(list_, lv_color_hex(0x333333), 0);
    lv_obj_set_style_pad_all(list_, 4, 0);
    lv_obj_set_scroll_dir(list_, LV_DIR_VER);
    lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(list_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    app_player_refresh_list();

    /* sample pads: 3 x 2 grid */
    for (int i = 0; i < 6; i++) {
        lv_obj_t* b = lv_btn_create(scr_);
        lv_obj_remove_style_all(b);
        lv_obj_set_size(b, 68, 28);
        lv_obj_align(b, LV_ALIGN_TOP_LEFT, 12 + (i % 3) * 74, 168 + (i / 3) * 32);
        lv_obj_set_style_bg_color(b, chrome::CARD(), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(b, 8, 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, chrome::SILVER_DIM(), 0);
        lv_obj_t* l = lv_label_create(b);
        lv_label_set_text(l, "-");
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_set_width(l, 22);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(l, chrome::WHITE(), 0);
        lv_obj_center(l);
        lv_obj_add_event_cb(b, pad_cb, LV_EVENT_CLICKED, (void*)(uintptr_t)i);
        pads_[i] = b;
    }
    padsRefresh();

    lblPath_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblPath_, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lblPath_, chrome::MID(), 0);
    lv_label_set_text(lblPath_, curDir_.c_str());
    lv_obj_align(lblPath_, LV_ALIGN_TOP_MID, 0, 232);

    /* now playing */
    lblTitle_ = lv_label_create(scr_);
    lv_obj_set_width(lblTitle_, 216);
    lv_label_set_long_mode(lblTitle_, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_color(lblTitle_, chrome::WHITE(), 0);
    lv_label_set_text(lblTitle_, "no track");
    lv_obj_align(lblTitle_, LV_ALIGN_TOP_MID, 0, 244);

    slider_ = chrome::slider(scr_, 216, 10, 0, 1000, 0, slider_cb);
    lv_obj_align(slider_, LV_ALIGN_TOP_MID, 0, 256);

    lblTime_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblTime_, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lblTime_, chrome::SILVER_DIM(), 0);
    lv_label_set_text(lblTime_, "0:00 / 0:00");
    lv_obj_align(lblTime_, LV_ALIGN_TOP_LEFT, 12, 272);

    /* transport trio, mirrored around the screen axis */
    lv_obj_t* prev = chrome::roundBtn(scr_, 26, LV_SYMBOL_PREV, false, btnPrev_cb, nullptr);
    lv_obj_align(prev, LV_ALIGN_TOP_MID, -44, 268);
    btnPlay_ = chrome::roundBtn(scr_, 30, LV_SYMBOL_PLAY, true, btnPlay_sync_cb, nullptr);
    lv_obj_align(btnPlay_, LV_ALIGN_TOP_MID, 0, 266);
    lv_obj_t* next = chrome::roundBtn(scr_, 26, LV_SYMBOL_NEXT, false, btnNext_cb, nullptr);
    lv_obj_align(next, LV_ALIGN_TOP_MID, 44, 268);

    ui::loadScreen(scr_);
    tick_ = lv_timer_create(tick_cb, 100, NULL);

    ui::setClickHandler([]() { btnPlay_cb(nullptr); });
}

void app_player_close() {
    if (tick_) { lv_timer_del(tick_); tick_ = nullptr; }
    ui::deleteScreenSoon(scr_);
    list_ = nullptr;
    btnPlay_ = nullptr;
    seekDragging_ = false;
    ui::setClickHandler(nullptr);
}
