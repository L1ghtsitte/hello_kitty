#include "ui_statusbar.h"
#include "ui_theme.h"
#include "ui_desktop.h"
#include "storage_manager.h"
#include "guitar_dsp.h"
#include "audio_engine.h"
#include "battery_monitor.h"
#include "controls.h"
#include "wireless_manager.h"

namespace statusbar {

using namespace chrome;

static lv_obj_t* bar_ = nullptr;
static lv_obj_t* barGuitar_ = nullptr;
static lv_obj_t* barKs_ = nullptr;
static lv_obj_t* barDnd_ = nullptr;
static lv_obj_t* barCenter_ = nullptr;
static lv_obj_t* barWifi_ = nullptr;
static lv_obj_t* barBt_ = nullptr;
static lv_obj_t* barSd_ = nullptr;
static lv_obj_t* batBody_ = nullptr;
static lv_obj_t* batFill_ = nullptr;
static lv_obj_t* batPct_ = nullptr;
static int16_t pressY0_ = 0;

/* tap or vertical swipe on the bar opens/closes the control center */
static void bar_gesture_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        lv_indev_t* indev = lv_indev_get_act();
        lv_point_t p;
        lv_indev_get_point(indev, &p);
        pressY0_ = (int16_t)p.y;
        return;
    }
    if (code != LV_EVENT_RELEASED) return;
    lv_indev_t* indev = lv_indev_get_act();
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    int dy = (int)p.y - pressY0_;
    /* swipe down opens, swipe up closes, tap toggles */
    if (dy > 18 && ui::shadeOpen()) return;
    ui::toggleShade();
}

lv_obj_t* build() {
    bar_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(bar_);
    lv_obj_set_size(bar_, TFT_HOR_RES, 24);
    lv_obj_set_style_bg_color(bar_, BG(), 0);
    lv_obj_set_style_bg_opa(bar_, LV_OPA_COVER, 0);
    lv_obj_align(bar_, LV_ALIGN_TOP_MID, 0, 0);
    /* hairline */
    lv_obj_t* hl = lv_obj_create(bar_);
    lv_obj_remove_style_all(hl);
    lv_obj_set_size(hl, TFT_HOR_RES, 1);
    lv_obj_set_style_bg_color(hl, CARD_HI(), 0);
    lv_obj_set_style_bg_opa(hl, LV_OPA_COVER, 0);
    lv_obj_align(hl, LV_ALIGN_BOTTOM_MID, 0, 0);

    /* left: guitar level + killswitch state + scene chip */
    barGuitar_ = lv_bar_create(bar_);
    lv_obj_set_size(barGuitar_, 36, 5);
    lv_bar_set_range(barGuitar_, 0, 100);
    lv_obj_align(barGuitar_, LV_ALIGN_LEFT_MID, 4, 0);
    lv_obj_set_style_bg_color(barGuitar_, CARD(), 0);
    lv_obj_set_style_bg_opa(barGuitar_, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(barGuitar_, 2, 0);
    lv_obj_set_style_bg_color(barGuitar_, WHITE(), LV_PART_INDICATOR);
    lv_obj_set_style_radius(barGuitar_, 2, LV_PART_INDICATOR);

    barKs_ = lv_label_create(bar_);
    lv_obj_set_style_text_font(barKs_, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(barKs_, MID(), 0);
    lv_label_set_text(barKs_, "LIVE");
    lv_obj_align(barKs_, LV_ALIGN_LEFT_MID, 46, 0);

    barDnd_ = lv_label_create(bar_);
    lv_obj_set_style_text_font(barDnd_, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(barDnd_, SILVER(), 0);
    lv_label_set_text(barDnd_, "SCN");
    lv_obj_align(barDnd_, LV_ALIGN_LEFT_MID, 80, 0);
    lv_obj_add_flag(barDnd_, LV_OBJ_FLAG_HIDDEN);

    /* center: clock / track */
    barCenter_ = lv_label_create(bar_);
    lv_obj_set_style_text_font(barCenter_, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(barCenter_, WHITE(), 0);
    lv_label_set_text(barCenter_, "00:00");
    lv_obj_align(barCenter_, LV_ALIGN_CENTER, 0, 0);

    /* right: wifi / bt / sd / battery */
    barWifi_ = lv_label_create(bar_);
    lv_obj_set_style_text_font(barWifi_, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(barWifi_, MID(), 0);
    lv_label_set_text(barWifi_, LV_SYMBOL_WIFI);
    lv_obj_align(barWifi_, LV_ALIGN_RIGHT_MID, -76, 0);

    barBt_ = lv_label_create(bar_);
    lv_obj_set_style_text_font(barBt_, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(barBt_, MID(), 0);
    lv_label_set_text(barBt_, LV_SYMBOL_BLUETOOTH);
    lv_obj_align(barBt_, LV_ALIGN_RIGHT_MID, -58, 0);

    barSd_ = lv_label_create(bar_);
    lv_obj_set_style_text_font(barSd_, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(barSd_, MID(), 0);
    lv_label_set_text(barSd_, "SD");
    lv_obj_align(barSd_, LV_ALIGN_RIGHT_MID, -40, 0);

    /* battery icon: body + fill + cap */
    batBody_ = lv_obj_create(bar_);
    lv_obj_remove_style_all(batBody_);
    lv_obj_set_size(batBody_, 17, 9);
    lv_obj_set_style_border_width(batBody_, 1, 0);
    lv_obj_set_style_border_color(batBody_, SILVER(), 0);
    lv_obj_set_style_radius(batBody_, 2, 0);
    lv_obj_set_style_bg_opa(batBody_, LV_OPA_TRANSP, 0);
    lv_obj_align(batBody_, LV_ALIGN_RIGHT_MID, -24, 0);

    batFill_ = lv_obj_create(batBody_);
    lv_obj_remove_style_all(batFill_);
    lv_obj_set_size(batFill_, 13, 7);
    lv_obj_set_style_bg_color(batFill_, WHITE(), 0);
    lv_obj_set_style_bg_opa(batFill_, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(batFill_, 1, 0);
    lv_obj_align(batFill_, LV_ALIGN_LEFT_MID, 1, 0);

    lv_obj_t* cap = lv_obj_create(bar_);
    lv_obj_remove_style_all(cap);
    lv_obj_set_size(cap, 2, 4);
    lv_obj_set_style_bg_color(cap, SILVER(), 0);
    lv_obj_set_style_bg_opa(cap, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(cap, 1, 0);
    lv_obj_align(cap, LV_ALIGN_RIGHT_MID, -25, 0);

    batPct_ = lv_label_create(bar_);
    lv_obj_set_style_text_font(batPct_, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(batPct_, WHITE(), 0);
    lv_label_set_text(batPct_, "100%");
    lv_obj_align(batPct_, LV_ALIGN_RIGHT_MID, -2, 0);

    lv_obj_add_event_cb(bar_, bar_gesture_cb, LV_EVENT_ALL, nullptr);
    lv_obj_add_flag(bar_, LV_OBJ_FLAG_HIDDEN);
    return bar_;
}

void setVisible(bool v) {
    if (!bar_ || !lv_obj_is_valid(bar_)) return;
    if (v) lv_obj_clear_flag(bar_, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(bar_, LV_OBJ_FLAG_HIDDEN);
}

void setDndChip(bool on) {
    if (barDnd_ && lv_obj_is_valid(barDnd_)) {
        if (on) lv_obj_clear_flag(barDnd_, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(barDnd_, LV_OBJ_FLAG_HIDDEN);
    }
}

void refresh() {
    if (!bar_ || !lv_obj_is_valid(bar_)) return;
    battery.update();
    int pct = battery.percent();
    lv_label_set_text_fmt(batPct_, "%d%%", pct);
    int fill = 1 + pct * 13 / 100;
    lv_obj_set_size(batFill_, fill, 7);
    lv_obj_set_style_bg_color(batFill_, battery.low() ? MID() : WHITE(), 0);
    lv_obj_set_style_text_color(batPct_, battery.low() ? SILVER_DIM() : WHITE(), 0);

    uint8_t wmode = wireless.wifiMode();
    if (wmode == 2) {
        lv_obj_set_style_text_color(barWifi_, MID(), 0);
    } else if (wireless.wifiConnected() || wmode == 0) {
        lv_obj_set_style_text_color(barWifi_, WHITE(), 0);
    } else {
        lv_obj_set_style_text_color(barWifi_, SILVER_DIM(), 0);
    }
    lv_obj_set_style_text_color(barBt_, wireless.bleEnabled() ? WHITE() : MID(), 0);
    lv_obj_set_style_text_color(barSd_, storage.isSD() ? WHITE() : MID(), 0);

    /* killswitch: LIVE / MUTE / STROBE */
    const char* ks = "LIVE";
    uint32_t ksCol = 0x606060;
    if (ui::strobeRunning()) {
        ks = ui::strobeFlashing() ? "STROBE" : "ARMED";
        ksCol = 0xFFFFFF;
    } else if (controls.killLatched()) {
        ks = "MUTE";
        ksCol = 0xFFFFFF;
    }
    lv_label_set_text(barKs_, ks);
    lv_obj_set_style_text_color(barKs_, lv_color_hex(ksCol), 0);

    GuitarSnapshot s = dsp.snapshot();
    lv_bar_set_value(barGuitar_, (int)(s.env * 100), LV_ANIM_OFF);

    /* center: track title while playing, else session clock */
    String title = audio.musicTitle();
    if (audio.musicPlaying() && title.length()) {
        lv_label_set_long_mode(barCenter_, LV_LABEL_LONG_SCROLL_CIRCULAR);
        lv_obj_set_width(barCenter_, 66);
        lv_label_set_text(barCenter_, title.c_str());
    } else {
        lv_label_set_long_mode(barCenter_, LV_LABEL_LONG_CLIP);
        lv_obj_set_width(barCenter_, LV_SIZE_CONTENT);
        uint32_t up = millis() / 1000;
        lv_label_set_text_fmt(barCenter_, "%02lu:%02lu",
                              (unsigned long)((up / 3600) % 100),
                              (unsigned long)((up / 60) % 60));
    }
}

}  // namespace statusbar
