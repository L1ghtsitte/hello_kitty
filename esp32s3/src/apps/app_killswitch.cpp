#include "app_killswitch.h"
#include "ui_desktop.h"
#include "storage_manager.h"
#include "controls.h"
#include "led_fx.h"
#include <math.h>

using namespace ui;

static lv_obj_t* scr_ = nullptr;
static lv_obj_t* lblLatch_ = nullptr;
static lv_obj_t* swLatch_ = nullptr;
static lv_obj_t* spinBpm_ = nullptr;
static lv_obj_t* ddPattern_ = nullptr;
static lv_obj_t* btnRun_ = nullptr;
static lv_obj_t* lblHint_ = nullptr;
static lv_obj_t* flash_ = nullptr;
static lv_timer_t* tick_ = nullptr;

static bool running_ = false;
static uint32_t t0_ = 0;
static int lastStep_ = -1;
static uint32_t pulseUntil_ = 0;

static const char* PATTERNS = "1/4\n1/8\n1/8 pick\n1/16\nSyncop";

static void saveSettings() {
    SysConfig c = storage.getConfig();
    c.strobeBpm = (uint16_t)lv_spinbox_get_value(spinBpm_);
    c.strobePattern = (uint8_t)lv_dropdown_get_selected(ddPattern_);
    storage.updateConfig(c);
}

static void btnRun_cb(lv_event_t* e) {
    running_ = !running_;
    lv_label_set_text((lv_obj_t*)lv_obj_get_child(btnRun_, 0), running_ ? "STOP" : "START");
    if (running_) {
        t0_ = millis();
        lastStep_ = -1;
        led.setMode(LED_MODE_STROBE);
        ui::toast("Strobe running", 1200);
    } else {
        controls.setLatch(controls.killLatched());
        led.strobeTick(false);
        lv_obj_add_flag(flash_, LV_OBJ_FLAG_HIDDEN);
        ui::toast("Strobe stopped", 1200);
    }
}

static void swLatch_cb(lv_event_t* e) {
    lv_obj_t* sw = lv_event_get_target(e);
    bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);
    controls.setLatch(on);
}

static void spin_cb(lv_event_t* e) { saveSettings(); }
static void dd_cb(lv_event_t* e) { saveSettings(); }

static void tick_cb(lv_timer_t* t) {
    /* latch state display */
    bool latched = controls.killLatched();
    if (latched) {
        lv_obj_add_state(swLatch_, LV_STATE_CHECKED);
        lv_obj_set_style_text_color(lblLatch_, COL_WARN, 0);
        lv_label_set_text(lblLatch_, "MUTED (latch)");
    } else {
        lv_obj_clear_state(swLatch_, LV_STATE_CHECKED);
        lv_obj_set_style_text_color(lblLatch_, COL_TXT, 0);
        lv_label_set_text(lblLatch_, "PASS (guitar live)");
    }

    if (!running_) {
        led.strobeTick(false);
        return;
    }

    SysConfig c = storage.getConfig();
    float bpm = c.strobeBpm;
    uint32_t now = millis();

    /* sixteenth slots: bar = 4 beats -> slot = 60000/bpm/4 ms */
    float slotMs = 60000.0f / bpm / 4.0f;
    if (slotMs < 30) slotMs = 30;
    int step = (int)(((now - t0_) / slotMs));
    if (step != lastStep_) {
        lastStep_ = step;
        uint8_t slot = step % 8;
        bool on = STROBE_PATTERNS[c.strobePattern % STROBE_PATTERN_COUNT][slot];
        if (on) {
            uint32_t pulse = (uint32_t)(slotMs * 0.6f);
            controls.pulseKill(pulse);          /* chops the guitar signal */
            led.strobeTick(true);
            pulseUntil_ = now + pulse;
            lv_obj_clear_flag(flash_, LV_OBJ_FLAG_HIDDEN);
        } else {
            led.strobeTick(false);
            lv_obj_add_flag(flash_, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (now >= pulseUntil_) {
        lv_obj_add_flag(flash_, LV_OBJ_FLAG_HIDDEN);
    }
}

void app_killswitch_open() {
    SysConfig c = storage.getConfig();
    scr_ = ui::newScreenWithBar("Killswitch & Strobe");

    lblLatch_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblLatch_, &lv_font_montserrat_14, 0);
    lv_label_set_text(lblLatch_, "PASS (guitar live)");
    lv_obj_align(lblLatch_, LV_ALIGN_TOP_LEFT, 8, 34);

    swLatch_ = lv_switch_create(scr_);
    lv_obj_set_size(swLatch_, 60, 30);
    lv_obj_align(swLatch_, LV_ALIGN_TOP_RIGHT, -10, 30);
    if (controls.killLatched()) lv_obj_add_state(swLatch_, LV_STATE_CHECKED);
    lv_obj_add_event_cb(swLatch_, swLatch_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t* l1 = lv_label_create(scr_);
    lv_obj_set_style_text_color(l1, COL_DIM, 0);
    lv_label_set_text(l1, "Tempo BPM");
    lv_obj_align(l1, LV_ALIGN_TOP_LEFT, 8, 76);

    spinBpm_ = lv_spinbox_create(scr_);
    lv_spinbox_set_range(spinBpm_, 40, 240);
    lv_spinbox_set_digit_format(spinBpm_, 3, 0);
    lv_spinbox_set_value(spinBpm_, c.strobeBpm);
    lv_obj_set_width(spinBpm_, 90);
    lv_obj_align(spinBpm_, LV_ALIGN_TOP_LEFT, 8, 96);
    lv_obj_add_event_cb(spinBpm_, spin_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t* l2 = lv_label_create(scr_);
    lv_obj_set_style_text_color(l2, COL_DIM, 0);
    lv_label_set_text(l2, "Pattern");
    lv_obj_align(l2, LV_ALIGN_TOP_LEFT, 120, 76);

    ddPattern_ = lv_dropdown_create(scr_);
    lv_dropdown_set_options(ddPattern_, PATTERNS);
    lv_dropdown_set_selected(ddPattern_, c.strobePattern % STROBE_PATTERN_COUNT);
    lv_obj_set_width(ddPattern_, 110);
    lv_obj_align(ddPattern_, LV_ALIGN_TOP_LEFT, 120, 96);
    lv_obj_add_event_cb(ddPattern_, dd_cb, LV_EVENT_VALUE_CHANGED, NULL);

    btnRun_ = lv_btn_create(scr_);
    lv_obj_set_size(btnRun_, 220, 46);
    lv_obj_align(btnRun_, LV_ALIGN_TOP_MID, 0, 150);
    lv_obj_set_style_bg_color(btnRun_, COL_WARN, 0);
    lv_obj_t* rl = lv_label_create(btnRun_);
    lv_label_set_text(rl, "START");
    lv_obj_set_style_text_color(rl, lv_color_hex(0x141018), 0);
    lv_obj_set_style_text_font(rl, LV_FONT_DEFAULT, 0);
    lv_obj_center(rl);
    lv_obj_add_event_cb(btnRun_, btnRun_cb, LV_EVENT_CLICKED, NULL);

    lblHint_ = lv_label_create(scr_);
    lv_obj_set_width(lblHint_, 224);
    lv_label_set_long_mode(lblHint_, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(lblHint_, COL_DIM, 0);
    lv_label_set_text(lblHint_,
        "GPIO42 -> PC817 shunts the guitar pickup to ground in rhythm. "
        "Screen flashes and the WS2812B strip are synced. Footswitch (GPIO2) "
        "toggles a hard mute latch at any time.");
    lv_obj_align(lblHint_, LV_ALIGN_TOP_LEFT, 8, 210);

    /* screen flash overlay (top layer) */
    flash_ = lv_obj_create(scr_);
    lv_obj_remove_style_all(flash_);
    lv_obj_set_size(flash_, 240, 294);
    lv_obj_align(flash_, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(flash_, lv_color_hex(0xf4f4ff), 0);
    lv_obj_set_style_bg_opa(flash_, LV_OPA_40, 0);
    lv_obj_clear_flag(flash_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(flash_, LV_OBJ_FLAG_HIDDEN);

    lv_scr_load(scr_);
    tick_ = lv_timer_create(tick_cb, 20, NULL);
}

void app_killswitch_close() {
    if (tick_) { lv_timer_del(tick_); tick_ = nullptr; }
    running_ = false;
    led.strobeTick(false);
    controls.setLatch(controls.killLatched());
    if (scr_) { lv_obj_del(scr_); scr_ = nullptr; }
}
