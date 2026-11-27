#include "app_arcade.h"
#include "arcade_common.h"
#include "ui_desktop.h"
#include "ui_theme.h"
#include "storage_manager.h"
#include "records.h"
#include "controls.h"
#include <lvgl.h>
#include <esp_heap_caps.h>

namespace arcade {

/* ================================================================== */
/* Shared helpers                                                      */
/* ================================================================== */
static uint8_t diff_ = DIFF_NORMAL;

void setDifficulty(uint8_t d) {
    if (d > DIFF_BRUTAL) d = DIFF_BRUTAL;
    diff_ = d;
    records.put("difficulty", d);
}

uint8_t difficulty() { return diff_; }

const char* diffName(uint8_t d) {
    static const char* N[] = {"EASY", "NORMAL", "BRUTAL"};
    return N[d % 3];
}

float diffSpeed(uint8_t d) {
    static const float S[] = {0.85f, 1.0f, 1.25f};
    return S[d % 3];
}

lv_obj_t* makeCanvas(lv_obj_t* scr, uint16_t** buf, lv_img_dsc_t* dsc) {
    *buf = (uint16_t*)heap_caps_malloc(CV_W * CV_H * 2, MALLOC_CAP_SPIRAM);
    if (!*buf) *buf = (uint16_t*)malloc(CV_W * CV_H * 2);
    dsc->header.always_zero = 0;
    dsc->header.reserved = 0;
    dsc->header.w = CV_W;
    dsc->header.h = CV_H;
    dsc->header.cf = LV_IMG_CF_TRUE_COLOR;
    dsc->data_size = CV_W * CV_H * 2;
    dsc->data = (const uint8_t*)*buf;
    if (*buf) {
        for (int i = 0; i < CV_W * CV_H; i++) (*buf)[i] = lv_color_hex(0x000000).full;
    }
    lv_obj_t* canvas = lv_canvas_create(scr);
    lv_canvas_set_buffer(canvas, *buf, CV_W, CV_H, LV_IMG_CF_TRUE_COLOR);
    lv_obj_align(canvas, LV_ALIGN_TOP_MID, 0, 24);
    return canvas;
}

void freeCanvas(uint16_t** buf) {
    if (*buf) {
        heap_caps_free(*buf);
        *buf = nullptr;
    }
}

int best(const char* key) { return records.get(key, 0); }

void saveBest(const char* key, int score) {
    if (score > records.get(key, 0)) records.put(key, score);
}

/* ================================================================== */
/* Hub menu                                                            */
/* ================================================================== */
static lv_obj_t* scr_ = nullptr;
static lv_obj_t* ddDiff_ = nullptr;
static lv_obj_t* bestLbl_[MODE_COUNT] = {};

static const char* MODE_TITLES[MODE_COUNT] = {
    "Live Metal Avatar",
    "Riff Runner",
    "Rhythm Challenge",
};
static const char* MODE_SUBS[MODE_COUNT] = {
    "2.5D chrome pet - plays to your riffs",
    "Endless dodge - guitar is the controller",
    "Hit the pulse with your pick",
};
static const chrome::IconId MODE_ICONS[MODE_COUNT] = {
    chrome::ICON_AVATAR, chrome::ICON_RUNNER, chrome::ICON_RHYTHM,
};

static const char* bestKey(uint8_t m) {
    return m == MODE_RUNNER ? "runner_best"
         : (m == MODE_RHYTHM ? "rhythm_best" : "avatar_best");
}

static void openMode(uint8_t m) {
    if (scr_) { lv_obj_del(scr_); scr_ = nullptr; }
    switch (m) {
        case MODE_AVATAR: avatar_open(); break;
        case MODE_RUNNER: runner_open(); break;
        case MODE_RHYTHM: rhythm_open(); break;
    }
}

void refreshBests() {
    for (int i = 0; i < MODE_COUNT; i++) {
        lv_label_set_text_fmt(bestLbl_[i], "BEST %d - %s", best(bestKey(i)), diffName(diff_));
    }
}

static void diff_cb_real(lv_event_t*) {
    setDifficulty((uint8_t)lv_dropdown_get_selected(ddDiff_));
    refreshBests();
}

static void mode_cb(lv_event_t* e) {
    openMode((uint8_t)(uintptr_t)lv_event_get_user_data(e));
}

void openHub() {
    diff_ = (uint8_t)records.get("difficulty", DIFF_NORMAL);
    scr_ = ui::newScreenWithBar();
    chrome::appHeader(scr_, "ARCADE");

    lv_obj_t* lblDiff = lv_label_create(scr_);
    lv_label_set_text(lblDiff, "DIFFICULTY");
    lv_obj_set_style_text_font(lblDiff, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lblDiff, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(lblDiff, 2, 0);
    lv_obj_align(lblDiff, LV_ALIGN_TOP_LEFT, 12, 58);

    ddDiff_ = lv_dropdown_create(scr_);
    lv_dropdown_set_options(ddDiff_, "EASY\nNORMAL\nBRUTAL");
    lv_dropdown_set_selected(ddDiff_, diff_);
    lv_obj_set_width(ddDiff_, 110);
    lv_obj_align(ddDiff_, LV_ALIGN_TOP_RIGHT, -12, 54);
    lv_obj_set_style_bg_color(ddDiff_, chrome::CARD(), 0);
    lv_obj_set_style_border_color(ddDiff_, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_text_color(ddDiff_, chrome::WHITE(), 0);
    lv_obj_add_event_cb(ddDiff_, diff_cb_real, LV_EVENT_VALUE_CHANGED, nullptr);

    for (int m = 0; m < MODE_COUNT; m++) {
        lv_obj_t* card = chrome::card(scr_, 216, 62);
        lv_obj_align(card, LV_ALIGN_TOP_MID, 0, 82 + m * 68);
        lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t* ic = lv_img_create(card);
        lv_img_set_src(ic, chrome::icon(MODE_ICONS[m]));
        lv_obj_align(ic, LV_ALIGN_LEFT_MID, 6, 0);

        lv_obj_t* title = lv_label_create(card);
        lv_label_set_text(title, MODE_TITLES[m]);
        lv_obj_set_style_text_color(title, chrome::WHITE(), 0);
        lv_obj_align(title, LV_ALIGN_TOP_LEFT, 56, 8);

        lv_obj_t* sub = lv_label_create(card);
        lv_label_set_text(sub, MODE_SUBS[m]);
        lv_obj_set_style_text_font(sub, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(sub, chrome::SILVER_DIM(), 0);
        lv_obj_align(sub, LV_ALIGN_TOP_LEFT, 56, 26);

        bestLbl_[m] = lv_label_create(card);
        lv_obj_set_style_text_font(bestLbl_[m], &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(bestLbl_[m], chrome::SILVER(), 0);
        lv_obj_align(bestLbl_[m], LV_ALIGN_TOP_LEFT, 56, 42);

        lv_obj_add_event_cb(card, mode_cb, LV_EVENT_CLICKED, (void*)(uintptr_t)m);
    }

    refreshBests();
    ui::loadScreen(scr_);
}

void closeHub() {
    if (scr_) { lv_obj_del(scr_); scr_ = nullptr; }
    ddDiff_ = nullptr;
    for (int i = 0; i < MODE_COUNT; i++) bestLbl_[i] = nullptr;
}

}  // namespace arcade

/* ================================================================== */
/* App entry points                                                    */
/* ================================================================== */
void app_arcade_open() {
    controls.setExtGameMode(true);   /* footswitch = game action */
    arcade::openHub();
}

void app_arcade_close() {
    /* close any active mode defensively, then the hub screen */
    arcade::avatar_close();
    arcade::runner_close();
    arcade::rhythm_close();
    arcade::closeHub();
    controls.setExtGameMode(false);  /* footswitch is the killswitch again */
}
