/**
 * App: Killswitch Pro. Rhythmic opto killswitch cutter with screen
 * flash + LED sync, tempo/pattern control and the footswitch mute latch.
 * The strobe engine itself lives in the shell so the Control Center
 * toggle can drive it from anywhere.
 */
#include "app_killswitch.h"
#include "ui_desktop.h"
#include "ui_theme.h"
#include "storage_manager.h"
#include "controls.h"
#include "led_fx.h"
#include <lvgl.h>

static lv_obj_t* scr_ = nullptr;
static lv_obj_t* cardState_ = nullptr;
static lv_obj_t* lblState_ = nullptr;
static lv_obj_t* swLatch_ = nullptr;
static lv_obj_t* spinBpm_ = nullptr;
static lv_obj_t* ddPattern_ = nullptr;
static lv_obj_t* btnRun_ = nullptr;
static lv_obj_t* btnTap_ = nullptr;
static lv_timer_t* tick_ = nullptr;
static uint32_t tapTimes_[4] = {0, 0, 0, 0};
static int tapCount_ = 0;

static const char* PATTERNS = "1/4\n1/8\n1/8 pick\n1/16\nSyncop";

/* tap tempo: average of the last intervals -> BPM */
static void tapTempo() {
    uint32_t now = millis();
    if (tapCount_ > 0 && now - tapTimes_[(tapCount_ - 1) % 4] > 2000) {
        tapCount_ = 0;   /* stale phrase: start over */
    }
    tapTimes_[tapCount_ % 4] = now;
    tapCount_++;
    if (tapCount_ < 2) {
        ui::toast("KEEP TAPPING...", 900);
        return;
    }
    int n = tapCount_ > 4 ? 4 : tapCount_;
    uint32_t t[4];
    int c = n;
    for (int i = 0; i < c; i++) t[i] = tapTimes_[(tapCount_ - c + i) % 4];
    float intervals = 0;
    for (int i = 1; i < c; i++) intervals += (float)(t[i] - t[i - 1]);
    float avg = intervals / (c - 1);
    if (avg < 1) avg = 1;
    int bpm = (int)(60000.0f / avg + 0.5f);
    if (bpm < 40) bpm = 40;
    if (bpm > 240) bpm = 240;
    if (spinBpm_ && lv_obj_is_valid(spinBpm_)) lv_spinbox_set_value(spinBpm_, bpm);
    SysConfig cfg = storage.getConfig();
    cfg.strobeBpm = (uint16_t)bpm;
    storage.updateConfig(cfg);
    char buf[24];
    snprintf(buf, sizeof(buf), "TAP TEMPO %d BPM", bpm);
    ui::toast(buf, 1200);
}

static void saveSettings() {
    SysConfig c = storage.getConfig();
    if (spinBpm_ && lv_obj_is_valid(spinBpm_))
        c.strobeBpm = (uint16_t)lv_spinbox_get_value(spinBpm_);
    if (ddPattern_ && lv_obj_is_valid(ddPattern_))
        c.strobePattern = (uint8_t)lv_dropdown_get_selected(ddPattern_);
    storage.updateConfig(c);
}

static void spin_cb(lv_event_t*) { saveSettings(); }
static void dd_cb(lv_event_t*) { saveSettings(); }

static void tapTempoFwd(lv_event_t*) { tapTempo(); }

static void btnRun_cb(lv_event_t*) {
    ui::setStrobe(!ui::strobeRunning());
    lv_label_set_text((lv_obj_t*)lv_obj_get_child(btnRun_, 0),
                      ui::strobeRunning() ? "STOP" : "START");
}

static void swLatch_cb(lv_event_t* e) {
    lv_obj_t* sw = lv_event_get_target(e);
    controls.setLatch(lv_obj_has_state(sw, LV_STATE_CHECKED));
}

static void tick_cb(lv_timer_t*) {
    bool latched = controls.killLatched();
    lv_obj_set_style_text_color(lblState_, latched ? chrome::WHITE() : chrome::SILVER_DIM(), 0);
    lv_label_set_text(lblState_, latched ? "SIGNAL MUTED" : "SIGNAL PASS");
    if (latched) lv_obj_add_state(swLatch_, LV_STATE_CHECKED);
    else lv_obj_clear_state(swLatch_, LV_STATE_CHECKED);
    lv_label_set_text((lv_obj_t*)lv_obj_get_child(btnRun_, 0),
                      ui::strobeRunning() ? "STOP" : "START");
}

void app_killswitch_open() {
    SysConfig c = storage.getConfig();
    scr_ = ui::newScreenWithBar();
    chrome::appHeader(scr_, "KILLSWITCH PRO");

    /* big state card: tap toggles the latch */
    cardState_ = chrome::card(scr_, 216, 64);
    lv_obj_align(cardState_, LV_ALIGN_TOP_MID, 0, 58);
    lv_obj_add_flag(cardState_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(cardState_, LV_OBJ_FLAG_SCROLLABLE);

    lblState_ = lv_label_create(cardState_);
    lv_obj_set_style_text_font(lblState_, &lv_font_montserrat_20, 0);
    lv_label_set_text(lblState_, "SIGNAL PASS");
    lv_obj_align(lblState_, LV_ALIGN_TOP_MID, 0, 8);

    lv_obj_t* sub = lv_label_create(cardState_);
    lv_obj_set_style_text_font(sub, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(sub, chrome::MID(), 0);
    lv_label_set_text(sub, "tap card or footswitch (GPIO2) to mute");
    lv_obj_align(sub, LV_ALIGN_BOTTOM_MID, 0, -8);

    lv_obj_t* cardTap = lv_label_create(cardState_);   /* touch feedback area */
    (void)cardTap;
    lv_obj_add_event_cb(cardState_, [](lv_event_t*) {
        controls.toggleLatch();
    }, LV_EVENT_CLICKED, nullptr);

    /* latch switch row */
    lv_obj_t* lrow = lv_label_create(scr_);
    lv_label_set_text(lrow, "HARD LATCH");
    lv_obj_set_style_text_font(lrow, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lrow, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(lrow, 2, 0);
    lv_obj_align(lrow, LV_ALIGN_TOP_LEFT, 12, 134);

    swLatch_ = lv_switch_create(scr_);
    lv_obj_align(swLatch_, LV_ALIGN_TOP_RIGHT, -12, 130);
    lv_obj_set_style_bg_color(swLatch_, chrome::CARD_HI(), 0);
    lv_obj_set_style_bg_color(swLatch_, chrome::WHITE(), LV_PART_INDICATOR | LV_STATE_CHECKED);
    if (controls.killLatched()) lv_obj_add_state(swLatch_, LV_STATE_CHECKED);
    lv_obj_add_event_cb(swLatch_, swLatch_cb, LV_EVENT_VALUE_CHANGED, NULL);

    /* tempo + pattern */
    lv_obj_t* l1 = lv_label_create(scr_);
    lv_label_set_text(l1, "TEMPO");
    lv_obj_set_style_text_font(l1, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(l1, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(l1, 2, 0);
    lv_obj_align(l1, LV_ALIGN_TOP_LEFT, 12, 166);

    spinBpm_ = lv_spinbox_create(scr_);
    lv_spinbox_set_range(spinBpm_, 40, 240);
    lv_spinbox_set_digit_format(spinBpm_, 3, 0);
    lv_spinbox_set_value(spinBpm_, c.strobeBpm);
    lv_obj_set_size(spinBpm_, 90, 34);
    lv_obj_align(spinBpm_, LV_ALIGN_TOP_LEFT, 12, 182);
    lv_obj_set_style_bg_color(spinBpm_, chrome::CARD(), 0);
    lv_obj_set_style_text_color(spinBpm_, chrome::WHITE(), 0);
    lv_obj_set_style_border_color(spinBpm_, chrome::SILVER_DIM(), 0);
    lv_obj_add_event_cb(spinBpm_, spin_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t* l2 = lv_label_create(scr_);
    lv_label_set_text(l2, "PATTERN");
    lv_obj_set_style_text_font(l2, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(l2, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(l2, 2, 0);
    lv_obj_align(l2, LV_ALIGN_TOP_LEFT, 118, 166);

    ddPattern_ = lv_dropdown_create(scr_);
    lv_dropdown_set_options(ddPattern_, PATTERNS);
    lv_dropdown_set_selected(ddPattern_, c.strobePattern % STROBE_PATTERN_COUNT);
    lv_obj_set_width(ddPattern_, 100);
    lv_obj_align(ddPattern_, LV_ALIGN_TOP_LEFT, 118, 182);
    lv_obj_set_style_bg_color(ddPattern_, chrome::CARD(), 0);
    lv_obj_set_style_text_color(ddPattern_, chrome::WHITE(), 0);
    lv_obj_set_style_border_color(ddPattern_, chrome::SILVER_DIM(), 0);
    lv_obj_add_event_cb(ddPattern_, dd_cb, LV_EVENT_VALUE_CHANGED, NULL);

    /* start/stop strobe */
    btnRun_ = lv_btn_create(scr_);
    lv_obj_remove_style_all(btnRun_);
    lv_obj_set_size(btnRun_, 100, 40);
    lv_obj_align(btnRun_, LV_ALIGN_TOP_RIGHT, -12, 228);
    lv_obj_set_style_radius(btnRun_, 20, 0);
    lv_obj_set_style_bg_color(btnRun_, chrome::WHITE(), 0);
    lv_obj_set_style_bg_opa(btnRun_, LV_OPA_COVER, 0);
    lv_obj_t* rl = lv_label_create(btnRun_);
    lv_label_set_text(rl, ui::strobeRunning() ? "STOP" : "START");
    lv_obj_set_style_text_color(rl, lv_color_hex(0x0A0A0A), 0);
    lv_obj_set_style_text_letter_space(rl, 3, 0);
    lv_obj_center(rl);
    lv_obj_add_event_cb(btnRun_, btnRun_cb, LV_EVENT_CLICKED, NULL);

    /* tap tempo button beside START */
    btnTap_ = lv_btn_create(scr_);
    lv_obj_remove_style_all(btnTap_);
    lv_obj_set_size(btnTap_, 100, 40);
    lv_obj_align(btnTap_, LV_ALIGN_TOP_LEFT, 12, 228);
    lv_obj_set_style_radius(btnTap_, 20, 0);
    lv_obj_set_style_bg_color(btnTap_, chrome::CARD(), 0);
    lv_obj_set_style_bg_opa(btnTap_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(btnTap_, 1, 0);
    lv_obj_set_style_border_color(btnTap_, chrome::SILVER(), 0);
    lv_obj_t* tl = lv_label_create(btnTap_);
    lv_label_set_text(tl, "TAP TEMPO");
    lv_obj_set_style_text_color(tl, chrome::WHITE(), 0);
    lv_obj_center(tl);
    lv_obj_add_event_cb(btnTap_, tapTempoFwd, LV_EVENT_CLICKED, nullptr);

    /* encoder knob single click = tap tempo as well */
    ui::setClickHandler([]() { tapTempo(); });

    lv_obj_t* hint = lv_label_create(scr_);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(hint, chrome::MID(), 0);
    lv_label_set_text(hint,
        "GPIO42 -> PC817 shunts the pickup in rhythm.\n"
        "Screen flash + WS2812B run in sync.");
    lv_obj_set_width(hint, 216);
    lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
    lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -6);

    ui::loadScreen(scr_);
    tick_ = lv_timer_create(tick_cb, 100, NULL);
}

void app_killswitch_close() {
    if (tick_) { lv_timer_del(tick_); tick_ = nullptr; }
    tapCount_ = 0;
    /* keep a strobe started from the shade running; only sync widget state */
    if (scr_) { lv_obj_del(scr_); scr_ = nullptr; }
    cardState_ = lblState_ = swLatch_ = spinBpm_ = ddPattern_ = btnRun_ = btnTap_ = nullptr;
}
