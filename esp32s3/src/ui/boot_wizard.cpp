#include "boot_wizard.h"
#include "ui_theme.h"
#include "gfx.h"
#include "ui_desktop.h"
#include "storage_manager.h"
#include "guitar_dsp.h"
#include "controls.h"
#include "led_fx.h"
#include "battery_monitor.h"
#include <lvgl.h>
#include <functional>

namespace wizard {

using namespace chrome;

enum Step : uint8_t {
    ST_WELCOME = 0,   /* tap to start */
    ST_TOUCH,         /* tap the target 3 times */
    ST_ENCODER,       /* rotate 12 steps, then click */
    ST_NOISE,         /* silence calibration */
    ST_KILLSWITCH,    /* opto pulse + LED flash */
    ST_BATTERY,       /* multimeter voltage */
    ST_DONE
};

static lv_obj_t* scr_ = nullptr;
static lv_timer_t* tick_ = nullptr;
static lv_obj_t* stepBox_ = nullptr;
static lv_obj_t* dots_[6] = {};
static lv_obj_t* lblTitle_ = nullptr;
static lv_obj_t* lblBody_ = nullptr;
static lv_obj_t* actionBtn_ = nullptr;
static lv_obj_t* target_ = nullptr;
static lv_obj_t* encBar_ = nullptr;
static lv_obj_t* calLbl_ = nullptr;
static lv_obj_t* batSpin_ = nullptr;
static lv_obj_t* batLbl_ = nullptr;

static Step step_ = ST_WELCOME;
static int taps_ = 0;
static uint32_t encSeen_ = 0;
static uint32_t ledFlashUntil_ = 0;
static bool noiseStarted_ = false;
static std::function<void()> lastAction_;
static void actionTrampoline(lv_event_t*) {
    if (lastAction_) lastAction_();
}

static void setDots(uint8_t cur) {
    for (int i = 0; i < 6; i++) {
        if (dots_[i] && lv_obj_is_valid(dots_[i]))
            lv_obj_set_style_bg_color(dots_[i], i <= cur ? WHITE() : INK(), 0);
    }
}



static void finish() {
    SysConfig c = storage.getConfig();
    c.calibrated = true;
    storage.updateConfig(c);
    storage.log("first-boot calibration complete");
    ui::showDesktop();
    ui::deleteScreenSoon(scr_);
    scr_ = nullptr;
    if (tick_) { lv_timer_del(tick_); tick_ = nullptr; }
}

static void gotoStep(Step st) {
    step_ = st;
    setDots((uint8_t)st);
    lv_obj_clean(stepBox_);
    lblTitle_ = lblBody_ = actionBtn_ = target_ = encBar_ = calLbl_ = batSpin_ = batLbl_ = nullptr;

    auto mkTitle = [&](const char* t) {
        lv_obj_t* l = lv_label_create(stepBox_);
        lv_label_set_text(l, t);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(l, WHITE(), 0);
        lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 14);
        lblTitle_ = l;
    };
    auto mkBody = [&](const char* t) {
        lv_obj_t* l = lv_label_create(stepBox_);
        lv_label_set_text(l, t);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(l, SILVER(), 0);
        lv_obj_set_width(l, 210);
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 48);
        lblBody_ = l;
    };
    auto mkAction = [&](const char* t, std::function<void()> fn) {
        lastAction_ = fn;
        lv_obj_t* b = lv_btn_create(stepBox_);
        lv_obj_remove_style_all(b);
        lv_obj_set_size(b, 180, 44);
        lv_obj_align(b, LV_ALIGN_BOTTOM_MID, 0, -18);
        lv_obj_set_style_radius(b, 22, 0);
        lv_obj_set_style_bg_color(b, WHITE(), 0);
        lv_obj_t* l = lv_label_create(b);
        lv_label_set_text(l, t);
        lv_obj_set_style_text_color(l, lv_color_hex(0x0A0A0A), 0);
        lv_obj_center(l);
        lv_obj_add_event_cb(b, actionTrampoline, LV_EVENT_CLICKED, nullptr);
        actionBtn_ = b;
    };

    switch (st) {
        case ST_WELCOME:
            mkTitle("WELCOME");
            mkBody("First run: let's calibrate touch, knob, guitar input, killswitch and battery.");
            mkAction("START", [] { gotoStep(ST_TOUCH); });
            break;
        case ST_TOUCH:
            mkTitle("TOUCH CHECK");
            mkBody("Tap the silver circle 3 times.");
            target_ = lv_obj_create(stepBox_);
            lv_obj_remove_style_all(target_);
            lv_obj_set_size(target_, 64, 64);
            lv_obj_align(target_, LV_ALIGN_TOP_MID, 0, 110);
            lv_obj_set_style_radius(target_, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(target_, SILVER(), 0);
            lv_obj_set_style_bg_opa(target_, LV_OPA_COVER, 0);
            lv_obj_add_flag(target_, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(target_, [](lv_event_t*) {
                taps_++;
                if (target_ && lv_obj_is_valid(target_)) {
                    lv_obj_set_style_bg_color(target_, taps_ >= 3 ? WHITE() : SILVER(), 0);
                }
                if (taps_ >= 3) gotoStep(ST_ENCODER);
            }, LV_EVENT_CLICKED, nullptr);
            break;
        case ST_ENCODER:
            mkTitle("ENCODER CHECK");
            mkBody("Rotate the knob clockwise to fill the bar, then push it in.");
            encBar_ = lv_bar_create(stepBox_);
            lv_obj_set_size(encBar_, 200, 14);
            lv_obj_align(encBar_, LV_ALIGN_TOP_MID, 0, 130);
            lv_bar_set_range(encBar_, 0, 24);
            lv_bar_set_value(encBar_, 0, LV_ANIM_OFF);
            lv_obj_set_style_bg_color(encBar_, CARD_HI(), 0);
            lv_obj_set_style_bg_opa(encBar_, LV_OPA_COVER, 0);
            lv_obj_set_style_bg_color(encBar_, WHITE(), LV_PART_INDICATOR);
            break;
        case ST_NOISE:
            mkTitle("GUITAR INPUT");
            mkBody("Plug in the guitar, turn the volume down and stay silent. The noise floor sets the gate.");
            mkAction("MEASURE (5 s)", [&] {
                dsp.startNoiseCalibrate();
                noiseStarted_ = true;
                if (calLbl_) lv_label_set_text(calLbl_, "measuring...");
            });
            calLbl_ = lv_label_create(stepBox_);
            lv_obj_set_style_text_font(calLbl_, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(calLbl_, HIGHLIGHT(), 0);
            lv_label_set_text(calLbl_, "");
            lv_obj_align(calLbl_, LV_ALIGN_TOP_MID, 0, 150);
            break;
        case ST_KILLSWITCH:
            mkTitle("KILLSWITCH + LED");
            mkBody("Push TEST: the guitar signal mutes for a second and the WS2812B strip flashes. No hardware damage - it is just a pulse.");
            mkAction("TEST", [&] {
                controls.pulseKill(700);
                led.setMode(LED_MODE_STROBE);
                led.strobeTick(true);
                ledFlashUntil_ = millis() + 700;
                if (lblBody_) lv_label_set_text(lblBody_, "Did it mute and flash? Push DONE to continue.");
                lv_obj_del(actionBtn_);
                actionBtn_ = nullptr;
                mkAction("DONE", [&] {
                    led.strobeTick(false);
                    led.setMode(storage.getConfig().ledMode);
                    gotoStep(ST_BATTERY);
                });
            });
            break;
        case ST_BATTERY:
            mkTitle("BATTERY CAL");
            mkBody("Measure the pack with a multimeter and type the voltage (e.g. 3.87 V).");
            batSpin_ = lv_spinbox_create(stepBox_);
            lv_spinbox_set_range(batSpin_, 250, 500);
            lv_spinbox_set_digit_format(batSpin_, 3, 2);
            lv_spinbox_set_value(batSpin_, (int32_t)(battery.volts() * 100));
            lv_obj_set_size(batSpin_, 120, 40);
            lv_obj_align(batSpin_, LV_ALIGN_TOP_MID, 0, 130);
            lv_obj_set_style_bg_color(batSpin_, CARD(), 0);
            lv_obj_set_style_text_color(batSpin_, WHITE(), 0);
            lv_obj_set_style_border_color(batSpin_, SILVER_DIM(), 0);
            batLbl_ = lv_label_create(stepBox_);
            lv_obj_set_style_text_font(batLbl_, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(batLbl_, SILVER_DIM(), 0);
            lv_label_set_text_fmt(batLbl_, "device reads %.2f V", (double)battery.volts());
            lv_obj_align(batLbl_, LV_ALIGN_TOP_MID, 0, 176);
            mkAction("APPLY", [&] {
                float measured = lv_spinbox_get_value(batSpin_) / 100.0f;
                float shown = battery.volts();
                if (shown > 0.5f && measured > 2.5f) {
                    float scale = measured / shown;
                    if (scale < 0.5f) scale = 0.5f;
                    if (scale > 2.0f) scale = 2.0f;
                    SysConfig c = storage.getConfig();
                    c.batScale = scale;
                    storage.updateConfig(c);
                }
                gotoStep(ST_DONE);
            });
            break;
        case ST_DONE:
            mkTitle("ALL SET");
            mkBody("Calibration saved. Rock on!");
            mkAction("FINISH", [] { finish(); });
            break;
        default:
            break;
    }
}

static void tick_cb(lv_timer_t*) {
    if (step_ == ST_ENCODER && encBar_ && lv_obj_is_valid(encBar_)) {
        int32_t steps = controls.takeEncoderSteps();
        static int32_t acc = 0;
        acc += steps > 0 ? steps : 0;
        if (acc > 24) acc = 24;
        lv_bar_set_value(encBar_, acc, LV_ANIM_OFF);
        if (acc >= 24 && controls.encoderClick()) {
            acc = 0;
            gotoStep(ST_NOISE);
        }
    }
    if (step_ == ST_NOISE && noiseStarted_ && calLbl_ && lv_obj_is_valid(calLbl_)) {
        float r = dsp.noiseCalibResult();
        if (r >= 0) {
            SysConfig c = storage.getConfig();
            c.gate = r;
            dsp.setGate(r);
            storage.updateConfig(c);
            lv_label_set_text_fmt(calLbl_, "noise gate set to %.3f", (double)r);
            noiseStarted_ = false;
        }
    }
    if (ledFlashUntil_ && millis() >= ledFlashUntil_) {
        ledFlashUntil_ = 0;
        led.strobeTick(false);
        led.setMode(storage.getConfig().ledMode);
    }
    /* any encoder click on the welcome screen starts the wizard */
    if (step_ == ST_WELCOME && controls.encoderClick()) gotoStep(ST_TOUCH);
}

bool needed() {
    return !storage.getConfig().calibrated;
}

void start() {
    scr_ = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_, BG(), 0);
    lv_obj_set_style_bg_opa(scr_, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(scr_, 0, 0);
    lv_obj_set_scrollbar_mode(scr_, LV_SCROLLBAR_MODE_OFF);

    lv_obj_t* brand = lv_label_create(scr_);
    lv_label_set_text(brand, "GUITAROS CHROME - SETUP");
    lv_obj_set_style_text_font(brand, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(brand, MID(), 0);
    lv_obj_set_style_text_letter_space(brand, 2, 0);
    lv_obj_align(brand, LV_ALIGN_TOP_MID, 0, 6);

    stepBox_ = lv_obj_create(scr_);
    lv_obj_remove_style_all(stepBox_);
    lv_obj_set_size(stepBox_, 240, 250);
    lv_obj_align(stepBox_, LV_ALIGN_TOP_MID, 0, 24);

    for (int i = 0; i < 6; i++) {
        dots_[i] = lv_obj_create(scr_);
        lv_obj_remove_style_all(dots_[i]);
        lv_obj_set_size(dots_[i], 8, 8);
        lv_obj_set_style_radius(dots_[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dots_[i], INK(), 0);
        lv_obj_set_style_bg_opa(dots_[i], LV_OPA_COVER, 0);
        lv_obj_align(dots_[i], LV_ALIGN_BOTTOM_MID, (i - 3) * 14, -8);
    }

    lv_scr_load(scr_);
    step_ = ST_WELCOME;
    gotoStep(ST_WELCOME);
    setDots(0);
    tick_ = lv_timer_create(tick_cb, 100, nullptr);
}

bool active() {
    return scr_ && lv_obj_is_valid(scr_);
}

/* showStep alias used internally */


}  // namespace wizard
