#include "app_player.h"
#include "ui_desktop.h"
#include "storage_manager.h"
#include "audio_engine.h"
#include "controls.h"

using namespace ui;

static lv_obj_t* scr_ = nullptr;
static lv_obj_t* list_ = nullptr;
static lv_obj_t* lblPath_ = nullptr;
static lv_obj_t* lblTitle_ = nullptr;
static lv_obj_t* lblTime_ = nullptr;
static lv_obj_t* slider_ = nullptr;
static lv_obj_t* btnPlay_ = nullptr;
static lv_obj_t* pads_[8] = {};
static lv_obj_t* bandObjs_[8] = {};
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

static void list_up_cb(lv_event_t* e) {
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
    lv_obj_clean(list_);
    ui::setGroup(nullptr);

    lv_obj_t* up = lv_list_add_btn(list_, LV_SYMBOL_LEFT, "..");
    lv_obj_add_event_cb(up, list_up_cb, LV_EVENT_CLICKED, NULL);

    int idx = 0;
    for (auto& e : entries_) {
        const char* icon = e.isDir ? LV_SYMBOL_DIRECTORY
                          : (isMedia(e.name) ? LV_SYMBOL_AUDIO : LV_SYMBOL_FILE);
        lv_obj_t* btn = lv_list_add_btn(list_, icon, e.name.c_str());
        lv_obj_set_style_text_color(btn, e.isDir ? COL_CYAN : COL_TXT, 0);
        lv_obj_set_style_bg_color(btn, COL_CARD, 0);
        lv_obj_add_event_cb(btn, list_item_cb, LV_EVENT_CLICKED, (void*)(uintptr_t)idx);
        idx++;
    }
    lv_label_set_text(lblPath_, curDir_.c_str());
}

static void btnPlay_cb(lv_event_t* e) {
    if (audio.musicPlaying()) {
        audio.stopMusic();
    } else if (!playlist_.empty()) {
        playIndex(0);
    }
}

static void btnPrev_cb(lv_event_t* e) { audio.prevTrack(); }
static void btnNext_cb(lv_event_t* e) { audio.nextTrack(); }

static void slider_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSING) {
        seekDragging_ = true;
    } else if (code == LV_EVENT_RELEASED) {
        seekDragging_ = false;
        lv_obj_t* s = lv_event_get_target(e);
        audio.seekPercent((float)lv_slider_get_value(s) / 1000.0f);
    }
}

static void pad_cb(lv_event_t* e) {
    int idx = (int)(uintptr_t)lv_event_get_user_data(e);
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
    for (int i = 0; i < 8; i++) {
        lv_obj_t* l = (lv_obj_t*)lv_obj_get_child(pads_[i], 0);
        if (i < (int)padFiles_.size()) {
            String n = padFiles_[i];
            n = n.substring(n.lastIndexOf('/') + 1);
            lv_label_set_text(l, n.c_str());
        } else {
            lv_label_set_text(l, "-");
        }
    }
}

static void tick_cb(lv_timer_t* t) {
    if (audio.musicPlaying()) {
        lv_obj_set_style_text_color(lblTitle_, COL_PINK, 0);
        lv_label_set_text((lv_obj_t*)lv_obj_get_child(btnPlay_, 0), LV_SYMBOL_PAUSE);
    } else {
        lv_obj_set_style_text_color(lblTitle_, COL_DIM, 0);
        lv_label_set_text((lv_obj_t*)lv_obj_get_child(btnPlay_, 0), LV_SYMBOL_PLAY);
    }
    lv_label_set_text(lblTitle_, audio.musicTitle().length() ? audio.musicTitle().c_str() : "no track");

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
        int h = 3 + (int)(bands[i] * 37);
        if (h > 40) h = 40;
        lv_obj_set_height(bandObjs_[i], h);
    }

    if (controls.encoderClick() && ui::currentApp() == APP_PLAYER) {
        if (audio.musicPlaying()) audio.stopMusic();
        else if (!playlist_.empty()) playIndex(0);
    }
}

void app_player_open() {
    curDir_ = storage.path(DIR_MUSIC);
    storage.listDir(curDir_, entries_);
    rebuildPlaylist();

    scr_ = ui::newScreenWithBar("Music & Samples");

    lblPath_ = lv_label_create(scr_);
    lv_obj_set_style_text_color(lblPath_, COL_CYAN, 0);
    lv_label_set_text(lblPath_, curDir_.c_str());
    lv_obj_align(lblPath_, LV_ALIGN_TOP_LEFT, 2, 28);

    for (int i = 0; i < BAND_COUNT; i++) {
        lv_obj_t* b = lv_obj_create(scr_);
        lv_obj_remove_style_all(b);
        lv_obj_set_size(b, 22, 3);
        lv_obj_set_style_bg_color(b, COL_PINK, 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(b, 3, 0);
        lv_obj_align(b, LV_ALIGN_TOP_LEFT, 4 + i * 29, 46);
        bandObjs_[i] = b;
    }

    list_ = lv_list_create(scr_);
    lv_obj_set_size(list_, 236, 112);
    lv_obj_align(list_, LV_ALIGN_TOP_MID, 0, 90);
    lv_obj_set_style_bg_color(list_, COL_BG, 0);
    app_player_refresh_list();

    lblTitle_ = lv_label_create(scr_);
    lv_obj_set_width(lblTitle_, 232);
    lv_label_set_long_mode(lblTitle_, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_color(lblTitle_, COL_DIM, 0);
    lv_label_set_text(lblTitle_, "no track");
    lv_obj_align(lblTitle_, LV_ALIGN_TOP_LEFT, 4, 204);

    slider_ = lv_slider_create(scr_);
    lv_obj_set_size(slider_, 232, 12);
    lv_slider_set_range(slider_, 0, 1000);
    lv_obj_align(slider_, LV_ALIGN_TOP_LEFT, 4, 222);
    lv_obj_add_event_cb(slider_, slider_cb, LV_EVENT_ALL, NULL);
    lv_obj_set_style_bg_color(slider_, lv_color_hex(0x23233a), 0);
    lv_obj_set_style_bg_color(slider_, COL_CYAN, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider_, COL_PINK, LV_PART_KNOB);

    lblTime_ = lv_label_create(scr_);
    lv_obj_set_style_text_color(lblTime_, COL_DIM, 0);
    lv_label_set_text(lblTime_, "0:00 / 0:00");
    lv_obj_align(lblTime_, LV_ALIGN_TOP_LEFT, 4, 240);

    btnPlay_ = lv_btn_create(scr_);
    lv_obj_set_size(btnPlay_, 56, 28);
    lv_obj_align(btnPlay_, LV_ALIGN_TOP_LEFT, 4, 258);
    lv_obj_set_style_bg_color(btnPlay_, COL_PINK, 0);
    lv_obj_t* pl = lv_label_create(btnPlay_);
    lv_label_set_text(pl, LV_SYMBOL_PLAY);
    lv_obj_set_style_text_color(pl, lv_color_hex(0x141018), 0);
    lv_obj_center(pl);
    lv_obj_add_event_cb(btnPlay_, btnPlay_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t* bp = lv_btn_create(scr_);
    lv_obj_set_size(bp, 44, 28);
    lv_obj_align(bp, LV_ALIGN_TOP_LEFT, 66, 258);
    lv_obj_set_style_bg_color(bp, COL_CARD, 0);
    lv_obj_t* plp = lv_label_create(bp);
    lv_label_set_text(plp, LV_SYMBOL_PREV);
    lv_obj_set_style_text_color(plp, COL_TXT, 0);
    lv_obj_center(plp);
    lv_obj_add_event_cb(bp, btnPrev_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t* bn = lv_btn_create(scr_);
    lv_obj_set_size(bn, 44, 28);
    lv_obj_align(bn, LV_ALIGN_TOP_LEFT, 114, 258);
    lv_obj_set_style_bg_color(bn, COL_CARD, 0);
    lv_obj_t* pln = lv_label_create(bn);
    lv_label_set_text(pln, LV_SYMBOL_NEXT);
    lv_obj_set_style_text_color(pln, COL_TXT, 0);
    lv_obj_center(pln);
    lv_obj_add_event_cb(bn, btnNext_cb, LV_EVENT_CLICKED, NULL);

    /* sample pads: one row of 8 */
    for (int i = 0; i < 8; i++) {
        lv_obj_t* b = lv_btn_create(scr_);
        lv_obj_set_size(b, 27, 30);
        lv_obj_align(b, LV_ALIGN_TOP_LEFT, 2 + i * 29, 288);
        lv_obj_set_style_bg_color(b, COL_CARD, 0);
        lv_obj_set_style_border_color(b, COL_CYAN, 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_t* l = lv_label_create(b);
        lv_label_set_text(l, "-");
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_set_width(l, 24);
        lv_obj_set_style_text_color(l, COL_TXT, 0);
        lv_obj_center(l);
        lv_obj_add_event_cb(b, pad_cb, LV_EVENT_CLICKED, (void*)(uintptr_t)i);
        pads_[i] = b;
    }

    padsRefresh();
    lv_scr_load(scr_);
    tick_ = lv_timer_create(tick_cb, 100, NULL);
}

void app_player_close() {
    if (tick_) { lv_timer_del(tick_); tick_ = nullptr; }
    ui::setGroup(nullptr);
    if (scr_) { lv_obj_del(scr_); scr_ = nullptr; }
}
