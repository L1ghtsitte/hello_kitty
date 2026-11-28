#include "ui_lockscreen.h"
#include "ui_theme.h"
#include "gfx.h"
#include "ui_desktop.h"
#include "guitar_dsp.h"
#include "audio_engine.h"
#include "battery_monitor.h"
#include "controls.h"
#include "storage_manager.h"
#include <esp_heap_caps.h>
#include <math.h>

namespace lockscreen {

using gfx::Gfx;
using namespace chrome;

static lv_obj_t* scr_ = nullptr;
static lv_timer_t* tick_ = nullptr;
static Gfx g;
static uint16_t* orbitBuf_ = nullptr;
static lv_img_dsc_t orbitDsc_;
static lv_obj_t* orbitCanvas_ = nullptr;
static lv_obj_t* lblClock_ = nullptr;
static lv_obj_t* lblTuning_ = nullptr;
static lv_obj_t* lblBatt_ = nullptr;
static lv_obj_t* lblTrack_ = nullptr;
static lv_obj_t* lblHint_ = nullptr;
static float ringAngle_ = 0;
static uint32_t lastFrameMs_ = 0;
static bool active_ = false;
static int16_t swipeY0_ = -1;

/* center of the orbit canvas */
static const int CX = 120, CY = 92;
static const int OW = 240, OH = 184;

static void unlock() {
    ui::showDesktop();
}

/* ------------------------------------------------------------------ */
/* Orbit ring on the canvas                                            */
/* ------------------------------------------------------------------ */
static void drawOrbit(uint32_t now) {
    float dt = (lastFrameMs_ && now > lastFrameMs_) ? (now - lastFrameMs_) : 33;
    lastFrameMs_ = now;

    GuitarSnapshot s = dsp.snapshot();
    /* ring speed reacts to string attacks even on the lock screen */
    float speed = 25.0f + 220.0f * s.env;
    ringAngle_ += speed * dt / 1000.0f;

    g.clear(gfx::lv565(0x000000));

    float a1 = ringAngle_ * 0.01745329f;
    g.cometRing(CX, CY, 78, 30, a1, 2, gfx::lv565(0xFFFFFF), 0.6f);
    g.cometRing(CX, CY, 78, 30, a1 + (float)M_PI, 1, gfx::lv565(0x909090), 0.45f);
    if (s.env > 0.3f) {
        g.cometRing(CX, CY, 88, 36, -a1 * 0.6f, 2, gfx::lv565(0xC0C0C0), 0.5f);
    }
    /* center chrome dot: the logo mark */
    g.ellipseGradient(CX, CY, 14, 11, gfx::lv565(0xFAFAFA), gfx::lv565(0x7E7E7E));
    g.fillCircle(CX - 3, CY - 3, 2, gfx::lv565(0xFFFFFF));
    /* attack flash: whole ring white for 60 ms */
    if (now - s.lastOnsetMs < 60 && s.lastOnsetMs) {
        g.arc(CX, CY, 78, 0, 360, 3, gfx::lv565(0xFFFFFF));
    }
    lv_obj_invalidate(orbitCanvas_);
}

/* ------------------------------------------------------------------ */
/* Build                                                               */
/* ------------------------------------------------------------------ */
static void swipe_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t* indev = lv_indev_get_act();
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    if (code == LV_EVENT_PRESSED) {
        swipeY0_ = (int16_t)p.y;
    } else if (code == LV_EVENT_RELEASED) {
        if (swipeY0_ >= 0 && swipeY0_ - p.y > 50) unlock();   /* swipe up */
        else if (abs((int)p.y - swipeY0_) < 10) {
            unlock();   /* single tap anywhere */
        }
        swipeY0_ = -1;
    }
}

void show() {
    if (active_) return;
    active_ = true;

    scr_ = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_, BG(), 0);
    lv_obj_set_style_bg_opa(scr_, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(scr_, 0, 0);
    lv_obj_set_scrollbar_mode(scr_, LV_SCROLLBAR_MODE_OFF);

    /* orbit ring canvas */
    orbitBuf_ = (uint16_t*)heap_caps_malloc(OW * OH * 2, MALLOC_CAP_SPIRAM);
    if (orbitBuf_) {
        memset(orbitBuf_, 0, OW * OH * 2);
        orbitDsc_.header.always_zero = 0;
        orbitDsc_.header.reserved = 0;
        orbitDsc_.header.w = OW;
        orbitDsc_.header.h = OH;
        orbitDsc_.header.cf = LV_IMG_CF_TRUE_COLOR;
        orbitDsc_.data_size = OW * OH * 2;
        orbitDsc_.data = (const uint8_t*)orbitBuf_;
        orbitCanvas_ = lv_canvas_create(scr_);
        lv_canvas_set_buffer(orbitCanvas_, orbitBuf_, OW, OH, LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(orbitCanvas_, LV_ALIGN_TOP_MID, 0, 0);
        g.buf = orbitBuf_;
        g.w = OW;
        g.h = OH;
    }

    /* session clock (uptime) */
    lblClock_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblClock_, &lv_font_montserrat_36, 0);
    lv_obj_set_style_text_color(lblClock_, WHITE(), 0);
    lv_label_set_text(lblClock_, "00:00");
    lv_obj_align(lblClock_, LV_ALIGN_TOP_MID, 0, 148);

    /* tuning + battery row */
    lblTuning_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblTuning_, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblTuning_, SILVER(), 0);
    lv_label_set_text(lblTuning_, TUNINGS[0].name);
    lv_obj_align(lblTuning_, LV_ALIGN_TOP_LEFT, 14, 196);

    lblBatt_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblBatt_, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblBatt_, SILVER(), 0);
    lv_label_set_text_fmt(lblBatt_, "%.2f V  %d%%", battery.volts(), battery.percent());
    lv_obj_align(lblBatt_, LV_ALIGN_TOP_RIGHT, -14, 196);

    /* mini player */
    lblTrack_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblTrack_, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblTrack_, SILVER_DIM(), 0);
    lv_obj_set_width(lblTrack_, 200);
    lv_label_set_long_mode(lblTrack_, LV_LABEL_LONG_DOT);
    String t = audio.musicTitle();
    lv_label_set_text(lblTrack_, audio.musicPlaying() && t.length() ? t.c_str() : "No track");
    lv_obj_align(lblTrack_, LV_ALIGN_TOP_MID, 0, 222);

    /* unlock hint */
    lblHint_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblHint_, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lblHint_, MID(), 0);
    lv_label_set_text(lblHint_, "swipe up - unlock");
    lv_obj_align(lblHint_, LV_ALIGN_BOTTOM_MID, 0, -30);

    /* full-screen swipe catcher */
    lv_obj_t* catch_ = lv_obj_create(scr_);
    lv_obj_remove_style_all(catch_);
    lv_obj_set_size(catch_, TFT_HOR_RES, TFT_VER_RES);
    lv_obj_add_flag(catch_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(catch_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(catch_, swipe_cb, LV_EVENT_ALL, nullptr);

    lv_scr_load(scr_);
    lastFrameMs_ = 0;
}

void hide() {
    active_ = false;
    ui::showDesktop();
    if (scr_ && lv_obj_is_valid(scr_)) lv_obj_del(scr_);
    scr_ = nullptr;
    if (orbitBuf_) { heap_caps_free(orbitBuf_); orbitBuf_ = nullptr; }
    orbitCanvas_ = nullptr;
    g.buf = nullptr;
}

bool active() { return active_; }

}  // namespace lockscreen

/* ------------------------------------------------------------------ */
/* Tick: called by the shell fast timer                                */
/* ------------------------------------------------------------------ */
namespace lockscreen {
void tickInternal() {
    if (!active_ || !scr_ || !lv_obj_is_valid(scr_)) return;
    uint32_t now = millis();
    drawOrbit(now);
    /* session clock */
    if (lblClock_ && lv_obj_is_valid(lblClock_)) {
        uint32_t up = now / 1000;
        lv_label_set_text_fmt(lblClock_, "%02lu:%02lu",
                              (unsigned long)((up / 3600) % 100),
                              (unsigned long)((up / 60) % 60));
    }
    if (lblBatt_ && lv_obj_is_valid(lblBatt_))
        lv_label_set_text_fmt(lblBatt_, "%.2f V  %d%%", battery.volts(), battery.percent());
    if (lblTrack_ && lv_obj_is_valid(lblTrack_)) {
        String t = audio.musicTitle();
        lv_label_set_text(lblTrack_, audio.musicPlaying() && t.length() ? t.c_str() : "No track");
    }
}

}  // namespace lockscreen

/* shell hook: called from ui_desktop fast timer via the friend below */
namespace lockscreen {
void tick() { tickInternal(); }
}  // namespace lockscreen
