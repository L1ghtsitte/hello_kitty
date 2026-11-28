/**
 * App: Settings - smartphone-style grouped settings.
 * Groups: Network (Wi-Fi AP/STA + QR), Bluetooth (BLE MIDI),
 * Display & Gestures, Sound & Guitar Input, Battery (voltage graph +
 * calibration), System (memory, OTA, reboot).
 */
#include "app_settings.h"
#include "ui_desktop.h"
#include "ui_theme.h"
#include "gfx.h"
#include "storage_manager.h"
#include "wireless_manager.h"
#include "led_fx.h"
#include "battery_monitor.h"
#include "audio_engine.h"
#include "guitar_dsp.h"
#include "espnow_audio.h"
#include "ble_controller.h"
#include "config.h"
#include <lvgl.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <math.h>
#include <string.h>

#include "qrcodegen.h"

using gfx::Gfx;

static lv_obj_t* scr_ = nullptr;
static lv_timer_t* tick_ = nullptr;
static lv_group_t* group_ = nullptr;

/* forward */
static void openRoot();
static void closeScreens();

/* ================================================================== */
/* Subpage scaffolding                                                 */
/* ================================================================== */
static lv_obj_t* beginSubpage(const char* title) {
    ui::deleteScreenSoon(scr_);
    if (tick_) { lv_timer_del(tick_); tick_ = nullptr; }
    lv_obj_t* scr = ui::newScreenWithBar();
    scr_ = scr;
    chrome::backBtn(scr, [](lv_event_t*) { openRoot(); });
    lv_obj_t* t = lv_label_create(scr);
    lv_label_set_text(t, title);
    lv_obj_set_style_text_font(t, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(t, chrome::WHITE(), 0);
    lv_obj_set_style_text_letter_space(t, 2, 0);
    lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 30);
    return scr;
}

static lv_obj_t* sectionLabel(lv_obj_t* parent, const char* text, int x, int y) {
    lv_obj_t* l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(l, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(l, 2, 0);
    lv_obj_align(l, LV_ALIGN_TOP_LEFT, x, y);
    return l;
}

static lv_obj_t* chromeDropdown(lv_obj_t* parent, const char* opts, int w, int x, int y,
                                int selected, lv_event_cb_t cb) {
    lv_obj_t* dd = lv_dropdown_create(parent);
    lv_dropdown_set_options(dd, opts);
    lv_dropdown_set_selected(dd, selected);
    lv_obj_set_width(dd, w);
    lv_obj_align(dd, LV_ALIGN_TOP_LEFT, x, y);
    lv_obj_set_style_bg_color(dd, chrome::CARD(), 0);
    lv_obj_set_style_text_color(dd, chrome::WHITE(), 0);
    lv_obj_set_style_border_color(dd, chrome::SILVER_DIM(), 0);
    if (cb) lv_obj_add_event_cb(dd, cb, LV_EVENT_VALUE_CHANGED, nullptr);
    return dd;
}

static lv_obj_t* chromeSwitch(lv_obj_t* parent, bool on, int x, int y, lv_event_cb_t cb) {
    lv_obj_t* sw = lv_switch_create(parent);
    lv_obj_align(sw, LV_ALIGN_TOP_LEFT, x, y);
    lv_obj_set_style_bg_color(sw, chrome::CARD_HI(), 0);
    lv_obj_set_style_bg_color(sw, chrome::WHITE(), LV_PART_INDICATOR | LV_STATE_CHECKED);
    if (on) lv_obj_add_state(sw, LV_STATE_CHECKED);
    if (cb) lv_obj_add_event_cb(sw, cb, LV_EVENT_VALUE_CHANGED, nullptr);
    return sw;
}

static lv_obj_t* chromeSpin(lv_obj_t* parent, int32_t v, int32_t min, int32_t max,
                            int w, int x, int y, lv_event_cb_t cb) {
    lv_obj_t* sp = lv_spinbox_create(parent);
    lv_spinbox_set_range(sp, min, max);
    lv_spinbox_set_value(sp, v);
    lv_obj_set_size(sp, w, 34);
    lv_obj_align(sp, LV_ALIGN_TOP_LEFT, x, y);
    lv_obj_set_style_bg_color(sp, chrome::CARD(), 0);
    lv_obj_set_style_text_color(sp, chrome::WHITE(), 0);
    lv_obj_set_style_border_color(sp, chrome::SILVER_DIM(), 0);
    if (cb) lv_obj_add_event_cb(sp, cb, LV_EVENT_VALUE_CHANGED, nullptr);
    return sp;
}

static void saveConfig(const SysConfig& c) { storage.updateConfig(c); }

/* ================================================================== */
/* Network                                                             */
/* ================================================================== */
static lv_obj_t* qrCanvas_ = nullptr;
static uint16_t* qrBuf_ = nullptr;
static lv_img_dsc_t qrDsc_;
static lv_obj_t* lblIp_ = nullptr;
static lv_timer_t* netTick_ = nullptr;

static void wifi_cb(lv_event_t* e) {
    char buf[16];
    lv_dropdown_get_selected_str(lv_event_get_target(e), buf, sizeof(buf));
    uint8_t mode = strstr(buf, "STA") ? 1 : (strstr(buf, "OFF") ? 2 : 0);
    wireless.setWiFiMode(mode);
    SysConfig c = storage.getConfig();
    c.wifiMode = mode;
    saveConfig(c);
    ui::toast(mode == 2 ? "Wi-Fi OFF" : (mode == 1 ? "STA connecting" : "AP started"));
}

static void renderQR() {
    SysConfig c = storage.getConfig();
    String payload = String("WIFI:T:WPA;S:") + (c.apSsid[0] ? c.apSsid : "Gutaria") +
                     ";P:" + (c.apPass[0] ? c.apPass : "kittymetal") + ";;";

    const int CV = 128;
    if (!qrBuf_) {
        qrBuf_ = (uint16_t*)heap_caps_malloc(CV * CV * 2, MALLOC_CAP_SPIRAM);
        if (!qrBuf_) qrBuf_ = (uint16_t*)malloc(CV * CV * 2);
        qrDsc_.header.always_zero = 0;
        qrDsc_.header.reserved = 0;
        qrDsc_.header.w = CV;
        qrDsc_.header.h = CV;
        qrDsc_.header.cf = LV_IMG_CF_TRUE_COLOR;
        qrDsc_.data_size = CV * CV * 2;
    }
    if (!qrBuf_) return;
    qrDsc_.data = (const uint8_t*)qrBuf_;

    uint8_t qrcode[qrcodegen_BUFFER_LEN_MAX];
    uint8_t temp[qrcodegen_BUFFER_LEN_MAX];
    bool ok = qrcodegen_encodeText(payload.c_str(), temp, qrcode,
                                   qrcodegen_Ecc_LOW,
                                   qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX,
                                   qrcodegen_Mask_AUTO, true);
    Gfx g;
    g.buf = qrBuf_;
    g.w = CV;
    g.h = CV;
    g.clear(gfx::lv565(0xFFFFFF));
    if (ok) {
        int size = qrcodegen_getSize(qrcode);
        int scale = CV / (size + 2);
        int off = (CV - size * scale) / 2;
        for (int y = 0; y < size; y++) {
            for (int x = 0; x < size; x++) {
                uint16_t col = qrcodegen_getModule(qrcode, x, y)
                               ? gfx::lv565(0x000000) : gfx::lv565(0xFFFFFF);
                g.fillRect(off + x * scale, off + y * scale,
                           off + x * scale + scale - 1, off + y * scale + scale - 1, col);
            }
        }
    }
    lv_canvas_set_buffer(qrCanvas_, qrBuf_, CV, CV, LV_IMG_CF_TRUE_COLOR);
    lv_obj_invalidate(qrCanvas_);
}

static void netTick_cb(lv_timer_t*) {
    if (lblIp_ && lv_obj_is_valid(lblIp_)) {
        lv_label_set_text_fmt(lblIp_, "IP: %s   Mode: %s", wireless.ipString().c_str(),
                              wireless.wifiMode() == 2 ? "OFF" : (wireless.wifiMode() == 1 ? "STA" : "AP"));
    }
}

static void openNetwork() {
    lv_obj_t* scr = beginSubpage("NETWORK");
    SysConfig c = storage.getConfig();
    sectionLabel(scr, "WI-FI MODE", 12, 56);
    chromeDropdown(scr, "AP\nSTA\nOFF", 216, 12, 72, c.wifiMode > 2 ? 0 : c.wifiMode, wifi_cb);

    lblIp_ = lv_label_create(scr);
    lv_obj_set_style_text_font(lblIp_, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblIp_, chrome::SILVER(), 0);
    lv_label_set_text_fmt(lblIp_, "IP: %s", wireless.ipString().c_str());
    lv_obj_align(lblIp_, LV_ALIGN_TOP_LEFT, 12, 116);

    sectionLabel(scr, "AP QR CODE", 12, 140);
    qrCanvas_ = lv_canvas_create(scr);
    lv_obj_align(qrCanvas_, LV_ALIGN_TOP_MID, 0, 158);
    renderQR();

    /* ---- wireless monitor (ESP-NOW audio TX) ---- */
    sectionLabel(scr, "WIRELESS MONITOR (ESP-NOW)", 12, 148);
    lv_obj_t* swEsp = chromeSwitch(scr, espnow.enabled(), 190, 144, [](lv_event_t* e) {
        bool on = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
        if (!espnow.toggle(on)) {
            ui::toast("NO RECEIVER PAIRED - PAIR FIRST", 2400);
            lv_obj_clear_state(lv_event_get_target(e), LV_STATE_CHECKED);
            return;
        }
        SysConfig c = storage.getConfig();
        c.espnowEnabled = on;
        saveConfig(c);
    });

    lv_obj_t* lblCh = lv_label_create(scr);
    lv_obj_set_style_text_font(lblCh, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lblCh, chrome::SILVER_DIM(), 0);
    lv_label_set_text(lblCh, "CH");
    lv_obj_align(lblCh, LV_ALIGN_TOP_LEFT, 12, 178);
    lv_obj_t* ddCh = chromeDropdown(scr, "1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n13",
                                    60, 34, 174, espnow.channel() - 1, [](lv_event_t* e) {
        espnow.setChannel(lv_dropdown_get_selected(lv_event_get_target(e)) + 1);
        SysConfig c = storage.getConfig();
        c.espnowChan = espnow.channel();
        saveConfig(c);
    });
    (void)ddCh;

    lv_obj_t* pair = lv_btn_create(scr);
    lv_obj_remove_style_all(pair);
    lv_obj_set_size(pair, 108, 30);
    lv_obj_align(pair, LV_ALIGN_TOP_LEFT, 104, 174);
    lv_obj_set_style_bg_color(pair, chrome::WHITE(), 0);
    lv_obj_set_style_radius(pair, 15, 0);
    lv_obj_t* pl = lv_label_create(pair);
    lv_label_set_text(pl, "PAIR RECEIVER");
    lv_obj_set_style_text_font(pl, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(pl, lv_color_hex(0x0A0A0A), 0);
    lv_obj_center(pl);
    lv_obj_add_event_cb(pair, [](lv_event_t*) {
        espnow.startPairing();
        ui::toast("PAIRING: POWER ON THE RECEIVER", 2600);
    }, LV_EVENT_CLICKED, nullptr);

    lv_obj_t* espStat = lv_label_create(scr);
    lv_obj_set_style_text_font(espStat, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(espStat, chrome::MID(), 0);
    lv_label_set_text_fmt(espStat, "Peer: %s", espnow.paired() ? storage.getConfig().espnowPeer : "not paired");
    lv_obj_align(espStat, LV_ALIGN_TOP_LEFT, 12, 210);

    lv_obj_t* note = lv_label_create(scr);
    lv_obj_set_style_text_font(note, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(note, chrome::MID(), 0);
    lv_label_set_text(note, "STA credentials are edited\nvia the web console (AP mode).");
    lv_obj_set_width(note, 216);
    lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
    lv_obj_align(note, LV_ALIGN_BOTTOM_MID, 0, -6);

    netTick_ = lv_timer_create(netTick_cb, 1000, nullptr);
    ui::loadScreen(scr);
}

/* ================================================================== */
/* Bluetooth                                                           */
/* ================================================================== */
static void bt_cb(lv_event_t* e) {
    lv_obj_t* sw = lv_event_get_target(e);
    bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);
    wireless.setBLE(on);
    SysConfig c = storage.getConfig();
    c.btEnabled = on;
    saveConfig(c);
}

static void btTest_cb(lv_event_t*) {
    audio.synthNoteOn(60, 200);
    wireless.sendBleMidi(0x90, 60, 127);
    ui::toast("MIDI C4 sent", 1200);
}

static void bleRole_cb(lv_event_t* e) {
    uint8_t r = (uint8_t)lv_dropdown_get_selected(lv_event_get_target(e));
    bleCtrl.setRole(r);
    SysConfig c = storage.getConfig();
    c.bleRole = r;
    saveConfig(c);
    if (wireless.bleEnabled()) {
        wireless.setBLE(false);
        delay(80);
        wireless.setBLE(true);   /* re-init the stack with the new role */
    }
    ui::toast(r ? "BLE HID: TAB READER" : "BLE MIDI: DAW CONTROL", 1800);
}

static void openBluetooth() {
    lv_obj_t* scr = beginSubpage("BLUETOOTH");
    SysConfig c = storage.getConfig();
    sectionLabel(scr, "BLE MIDI / APP SYNC", 12, 56);
    chromeSwitch(scr, wireless.bleEnabled(), 190, 52, bt_cb);

    sectionLabel(scr, "BLE ROLE", 12, 96);
    lv_obj_t* ddRole = chromeDropdown(scr, "MIDI (DAW control)\nHID (tab reader)", 160, 12, 112,
                                      c.bleRole > 1 ? 1 : c.bleRole, bleRole_cb);
    (void)ddRole;
    lv_obj_t* name = lv_label_create(scr);
    lv_obj_set_style_text_font(name, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(name, chrome::WHITE(), 0);
    lv_label_set_text_fmt(name, "Name: %s", c.btName[0] ? c.btName : "GuitarOS MIDI");
    lv_obj_align(name, LV_ALIGN_TOP_LEFT, 12, 152);

    lv_obj_t* btn = lv_btn_create(scr);
    lv_obj_remove_style_all(btn);
    lv_obj_set_size(btn, 216, 40);
    lv_obj_align(btn, LV_ALIGN_TOP_MID, 0, 186);
    lv_obj_set_style_bg_color(btn, chrome::WHITE(), 0);
    lv_obj_set_style_radius(btn, 20, 0);
    lv_obj_t* bl = lv_label_create(btn);
    lv_label_set_text(bl, "SEND TEST MIDI NOTE");
    lv_obj_set_style_text_color(bl, lv_color_hex(0x0A0A0A), 0);
    lv_obj_center(bl);
    lv_obj_add_event_cb(btn, btTest_cb, LV_EVENT_CLICKED, nullptr);

    lv_obj_t* note = lv_label_create(scr);
    lv_obj_set_style_text_font(note, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(note, chrome::MID(), 0);
    lv_label_set_text(note, "Encoder / footswitch / killswitch stream\n"
                            "as CC20-24, songs as Program Change.");
    lv_obj_set_width(note, 216);
    lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
    lv_obj_align(note, LV_ALIGN_BOTTOM_MID, 0, -10);
    ui::loadScreen(scr);
}

/* ================================================================== */
/* Display & gestures                                                  */
/* ================================================================== */
static void dispBright_cb(lv_event_t* e) {
    ui::setBrightness((uint8_t)lv_slider_get_value(lv_event_get_target(e)));
    ui::notifyInput();
}
static void dispBright_commit_cb(lv_event_t* e) {
    SysConfig c = storage.getConfig();
    c.brightness = lv_slider_get_value(lv_event_get_target(e));
    saveConfig(c);
}
static void sleep_cb(lv_event_t* e) {
    static const uint8_t vals[] = {0, 15, 30, 60, 120};
    int sel = lv_dropdown_get_selected(lv_event_get_target(e));
    SysConfig c = storage.getConfig();
    c.sleepTimeoutSec = vals[sel % 5];
    saveConfig(c);
}
static void rotation_cb(lv_event_t* e) {
    uint8_t o = (uint8_t)lv_dropdown_get_selected(lv_event_get_target(e));
    SysConfig c = storage.getConfig();
    c.displayOrientation = o;
    c.rotation = o ? 1 : 0;
    saveConfig(c);
    ui::applyRotation();
}
static void invX_cb(lv_event_t* e) {
    SysConfig c = storage.getConfig();
    c.touchInvX = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
    saveConfig(c);
}
static void invY_cb(lv_event_t* e) {
    SysConfig c = storage.getConfig();
    c.touchInvY = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
    saveConfig(c);
}

static void openDisplay() {
    lv_obj_t* scr = beginSubpage("DISPLAY & GESTURES");
    SysConfig c = storage.getConfig();
    sectionLabel(scr, "BRIGHTNESS", 12, 56);
    lv_obj_t* sl = chrome::slider(scr, 216, 12, 10, 255, c.brightness, dispBright_cb);
    lv_obj_align(sl, LV_ALIGN_TOP_LEFT, 12, 72);
    lv_obj_add_event_cb(sl, dispBright_commit_cb, LV_EVENT_RELEASED, nullptr);

    sectionLabel(scr, "SLEEP TIMEOUT", 12, 104);
    static const uint8_t vals[] = {0, 15, 30, 60, 120};
    int sel = 0;
    for (int i = 0; i < 5; i++) if (vals[i] == c.sleepTimeoutSec) sel = i;
    chromeDropdown(scr, "Never\n15 s\n30 s\n60 s\n120 s", 96, 12, 120, sel, sleep_cb);

    sectionLabel(scr, "ROTATION", 140, 104);
    chromeDropdown(scr, "Portrait\nLandscape", 96, 132, 120, c.displayOrientation, rotation_cb);

    sectionLabel(scr, "TOUCH INVERT X", 12, 172);
    chromeSwitch(scr, c.touchInvX, 190, 168, invX_cb);
    sectionLabel(scr, "TOUCH INVERT Y", 12, 212);
    chromeSwitch(scr, c.touchInvY, 190, 208, invY_cb);

    ui::loadScreen(scr);
}

/* ================================================================== */
/* Sound & guitar                                                      */
/* ================================================================== */
static void gGain_cb(lv_event_t* e) {
    float g = lv_slider_get_value(lv_event_get_target(e)) / 100.0f;
    dsp.setGain(g);
}
static void gGain_commit_cb(lv_event_t* e) {
    SysConfig c = storage.getConfig();
    c.guitarGain = lv_slider_get_value(lv_event_get_target(e)) / 100.0f;
    saveConfig(c);
}
static void gGate_cb(lv_event_t* e) {
    dsp.setGate(lv_slider_get_value(lv_event_get_target(e)) / 1000.0f);
}
static void gGate_commit_cb(lv_event_t* e) {
    SysConfig c = storage.getConfig();
    c.gate = lv_slider_get_value(lv_event_get_target(e)) / 1000.0f;
    dsp.setGate(c.gate);
    saveConfig(c);
}
static lv_obj_t* agcSw_ = nullptr;
static lv_obj_t* calLbl_ = nullptr;

static void agc_cb(lv_event_t* e) {
    bool on = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
    dsp.setAgc(on);
    SysConfig c = storage.getConfig();
    c.agcEnabled = on;
    saveConfig(c);
}

static void calibrate_cb(lv_event_t*) {
    dsp.startNoiseCalibrate();
    ui::toast("CALIBRATING: PLAY NOTHING...", 2000);
}

static void calibTick() {
    if (!calLbl_ || !lv_obj_is_valid(calLbl_)) return;
    float r = dsp.noiseCalibResult();
    if (r >= 0) {
        SysConfig c = storage.getConfig();
        c.gate = r;
        saveConfig(c);
        char buf[40];
        snprintf(buf, sizeof(buf), "NOISE GATE %.0f mV-equivalent", r * 1000);
        ui::toast(buf, 2400);
        lv_label_set_text_fmt(calLbl_, "Gate set to %.3f", r);
        dsp.noiseCalibResultReset();
    } else if (dsp.noiseCalibRunning()) {
        lv_label_set_text(calLbl_, "Calibrating... keep silent");
    }
}
static void mMaster_cb(lv_event_t* e) {
    SysConfig c = storage.getConfig();
    c.masterVol = lv_slider_get_value(lv_event_get_target(e)) / 100.0f;
    audio.setVolumes(c.masterVol, c.musicVol, c.sfxVol, c.synthVol);
}
static void mMaster_commit_cb(lv_event_t* e) {
    SysConfig c = storage.getConfig();
    c.masterVol = lv_slider_get_value(lv_event_get_target(e)) / 100.0f;
    saveConfig(c);
}
static void mMusic_cb(lv_event_t* e) {
    SysConfig c = storage.getConfig();
    c.musicVol = lv_slider_get_value(lv_event_get_target(e)) / 100.0f;
    audio.setVolumes(c.masterVol, c.musicVol, c.sfxVol, c.synthVol);
}
static void mMusic_commit_cb(lv_event_t* e) {
    SysConfig c = storage.getConfig();
    c.musicVol = lv_slider_get_value(lv_event_get_target(e)) / 100.0f;
    saveConfig(c);
}

static void openSound() {
    lv_obj_t* scr = beginSubpage("SOUND & GUITAR");
    SysConfig c = storage.getConfig();

    sectionLabel(scr, "GUITAR GAIN", 12, 56);
    lv_obj_t* s1 = chrome::slider(scr, 216, 12, 20, 400, (int)(c.guitarGain * 100), gGain_cb);
    lv_obj_align(s1, LV_ALIGN_TOP_LEFT, 12, 72);
    lv_obj_add_event_cb(s1, gGain_commit_cb, LV_EVENT_RELEASED, nullptr);

    sectionLabel(scr, "MASTER VOLUME", 12, 100);
    lv_obj_t* s2 = chrome::slider(scr, 216, 12, 0, 100, (int)(c.masterVol * 100), mMaster_cb);
    lv_obj_align(s2, LV_ALIGN_TOP_LEFT, 12, 116);
    lv_obj_add_event_cb(s2, mMaster_commit_cb, LV_EVENT_RELEASED, nullptr);

    sectionLabel(scr, "MUSIC VOLUME", 12, 144);
    lv_obj_t* s3 = chrome::slider(scr, 216, 12, 0, 100, (int)(c.musicVol * 100), mMusic_cb);
    lv_obj_align(s3, LV_ALIGN_TOP_LEFT, 12, 160);
    lv_obj_add_event_cb(s3, mMusic_commit_cb, LV_EVENT_RELEASED, nullptr);

    sectionLabel(scr, "NOISE GATE", 12, 188);
    lv_obj_t* s4 = chrome::slider(scr, 216, 12, 0, 150, (int)(c.gate * 1000), gGate_cb);
    lv_obj_align(s4, LV_ALIGN_TOP_LEFT, 12, 204);
    lv_obj_add_event_cb(s4, gGate_commit_cb, LV_EVENT_RELEASED, nullptr);

    sectionLabel(scr, "AUTO GAIN (AGC)", 12, 230);
    agcSw_ = chromeSwitch(scr, dsp.agcEnabled(), 190, 226, agc_cb);

    calLbl_ = lv_label_create(scr);
    lv_obj_set_style_text_font(calLbl_, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(calLbl_, chrome::SILVER(), 0);
    lv_label_set_text(calLbl_, "");
    lv_obj_align(calLbl_, LV_ALIGN_TOP_LEFT, 12, 266);

    lv_obj_t* cal = lv_btn_create(scr);
    lv_obj_remove_style_all(cal);
    lv_obj_set_size(cal, 92, 26);
    lv_obj_align(cal, LV_ALIGN_TOP_RIGHT, -12, 260);
    lv_obj_set_style_bg_color(cal, chrome::WHITE(), 0);
    lv_obj_set_style_radius(cal, 13, 0);
    lv_obj_t* cl = lv_label_create(cal);
    lv_label_set_text(cl, "CAL NOISE");
    lv_obj_set_style_text_font(cl, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(cl, lv_color_hex(0x0A0A0A), 0);
    lv_obj_center(cl);
    lv_obj_add_event_cb(cal, calibrate_cb, LV_EVENT_CLICKED, nullptr);

    ui::loadScreen(scr);

    tick_ = lv_timer_create([](lv_timer_t*) { calibTick(); }, 250, nullptr);
}

/* ================================================================== */
/* Battery                                                             */
/* ================================================================== */
static uint16_t batHist_[96];
static int batHistN_ = 0;
static uint16_t* graphBuf_ = nullptr;
static lv_obj_t* graphCanvas_ = nullptr;
static lv_img_dsc_t graphDsc_;
static lv_obj_t* lblVolt_ = nullptr;
static lv_obj_t* spinEmpty_ = nullptr;
static lv_obj_t* spinFull_ = nullptr;

static void batCal_cb(lv_event_t*) {
    SysConfig c = storage.getConfig();
    if (spinEmpty_ && lv_obj_is_valid(spinEmpty_))
        c.batCalEmpty = (float)lv_spinbox_get_value(spinEmpty_);
    if (spinFull_ && lv_obj_is_valid(spinFull_))
        c.batCalFull = (float)lv_spinbox_get_value(spinFull_);
    saveConfig(c);
    ui::toast("Calibration saved", 1400);
}

static void openBattery() {
    lv_obj_t* scr = beginSubpage("BATTERY 18650");
    SysConfig c = storage.getConfig();

    lblVolt_ = lv_label_create(scr);
    lv_obj_set_style_text_font(lblVolt_, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lblVolt_, chrome::WHITE(), 0);
    lv_label_set_text_fmt(lblVolt_, "%.2f V  %d%%", battery.volts(), battery.percent());
    lv_obj_align(lblVolt_, LV_ALIGN_TOP_LEFT, 12, 56);

    /* voltage graph */
    const int GW = 216, GH = 90;
    graphBuf_ = (uint16_t*)heap_caps_malloc(GW * GH * 2, MALLOC_CAP_SPIRAM);
    if (!graphBuf_) graphBuf_ = (uint16_t*)malloc(GW * GH * 2);
    graphDsc_.header.always_zero = 0;
    graphDsc_.header.reserved = 0;
    graphDsc_.header.w = GW;
    graphDsc_.header.h = GH;
    graphDsc_.header.cf = LV_IMG_CF_TRUE_COLOR;
    graphDsc_.data_size = GW * GH * 2;
    graphDsc_.data = (const uint8_t*)graphBuf_;
    graphCanvas_ = lv_canvas_create(scr);
    lv_obj_align(graphCanvas_, LV_ALIGN_TOP_MID, 0, 96);
    if (graphBuf_) {
        Gfx g;
        g.buf = graphBuf_;
        g.w = GW;
        g.h = GH;
        g.clear(gfx::lv565(0x0A0A0A));
        lv_canvas_set_buffer(graphCanvas_, graphBuf_, GW, GH, LV_IMG_CF_TRUE_COLOR);
    }

    sectionLabel(scr, "CALIBRATION (mV)", 12, 196);
    spinEmpty_ = chromeSpin(scr, (int32_t)c.batCalEmpty, 2800, 3700, 90, 12, 214, nullptr);
    spinFull_ = chromeSpin(scr, (int32_t)c.batCalFull, 3600, 4400, 90, 114, 214, nullptr);
    lv_obj_t* save = lv_btn_create(scr);
    lv_obj_remove_style_all(save);
    lv_obj_set_size(save, 84, 34);
    lv_obj_align(save, LV_ALIGN_TOP_LEFT, 12, 254);
    lv_obj_set_style_bg_color(save, chrome::WHITE(), 0);
    lv_obj_set_style_radius(save, 17, 0);
    lv_obj_t* sl = lv_label_create(save);
    lv_label_set_text(sl, "SAVE");
    lv_obj_set_style_text_color(sl, lv_color_hex(0x0A0A0A), 0);
    lv_obj_center(sl);
    lv_obj_add_event_cb(save, batCal_cb, LV_EVENT_CLICKED, nullptr);

    ui::loadScreen(scr);

    tick_ = lv_timer_create([](lv_timer_t*) {
        if (!graphBuf_ || !graphCanvas_ || !lv_obj_is_valid(graphCanvas_)) return;
        battery.update();
        batHist_[batHistN_ % 96] = (uint16_t)(battery.volts() * 100);
        batHistN_++;

        if (lblVolt_ && lv_obj_is_valid(lblVolt_))
            lv_label_set_text_fmt(lblVolt_, "%.2f V  %d%%", battery.volts(), battery.percent());

        Gfx g;
        g.buf = graphBuf_;
        g.w = 216;
        g.h = 90;
        g.clear(gfx::lv565(0x0A0A0A));
        for (int yv = 3200; yv <= 4300; yv += 200) {
            int y = 90 - (yv - 3100) * 90 / 1300;
            g.fillRect(0, y, 215, y, gfx::lv565(0x1C1C1C));
        }
        int n = batHistN_ > 96 ? 96 : batHistN_;
        int prevY = -1;
        for (int i = 0; i < n; i++) {
            int x = i * 215 / 96;
            int y = 90 - (batHist_[i] - 3100) * 90 / 1300;
            if (y < 0) y = 0;
            if (y > 89) y = 89;
            if (prevY >= 0 && x > 0) g.thickLine(x - 215 / 96, prevY, x, y, 2, gfx::lv565(0xE0E0E0));
            else g.fillCircle(x, y, 1, gfx::lv565(0xFFFFFF));
            prevY = y;
        }
        lv_obj_invalidate(graphCanvas_);
    }, 1000, nullptr);
}

/* ================================================================== */
/* System                                                              */
/* ================================================================== */
static uint32_t rebootArm_ = 0;
static lv_obj_t* lblSys_ = nullptr;

static void reboot_cb(lv_event_t*) {
    uint32_t now = millis();
    if (rebootArm_ && now - rebootArm_ < 3000) {
        storage.log("reboot requested from settings");
        delay(120);
        ESP.restart();
        return;
    }
    rebootArm_ = now;
    ui::toast("TAP AGAIN TO CONFIRM REBOOT", 2600);
}

static void ota_cb(lv_event_t*) {
    ui::toast("OTA: ArduinoOTA, host gutaria, pass gutaria", 3600);
}

static void sysTick_cb(lv_timer_t*) {
    if (!lblSys_ || !lv_obj_is_valid(lblSys_)) return;
    uint64_t tot = 0, used = 0;
    bool sd = false;
    storage.info(&tot, &used, &sd);
    uint32_t up = millis() / 1000;
    lv_label_set_text_fmt(lblSys_,
        "PSRAM %u / %u KB\nHeap free %u KB\n%s %llu / %llu MB\nUptime %02lu:%02lu\nVersion v%s",
        (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024),
        (unsigned)(heap_caps_get_total_size(MALLOC_CAP_SPIRAM) / 1024),
        (unsigned)(ESP.getFreeHeap() / 1024),
        sd ? "SD" : "LittleFS",
        (unsigned long long)(used / (1024 * 1024)),
        (unsigned long long)(tot / (1024 * 1024)),
        (unsigned long)((up / 3600) % 100), (unsigned long)((up / 60) % 60),
        GUITAROS_VERSION);
}

static void openSystem() {
    lv_obj_t* scr = beginSubpage("SYSTEM");
    lblSys_ = lv_label_create(scr);
    lv_obj_set_style_text_font(lblSys_, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblSys_, chrome::SILVER(), 0);
    lv_label_set_text(lblSys_, "...");
    lv_obj_align(lblSys_, LV_ALIGN_TOP_LEFT, 12, 56);

    lv_obj_t* bOta = lv_btn_create(scr);
    lv_obj_remove_style_all(bOta);
    lv_obj_set_size(bOta, 216, 36);
    lv_obj_align(bOta, LV_ALIGN_TOP_MID, 0, 196);
    lv_obj_set_style_bg_color(bOta, chrome::CARD(), 0);
    lv_obj_set_style_border_width(bOta, 1, 0);
    lv_obj_set_style_border_color(bOta, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_radius(bOta, 18, 0);
    lv_obj_t* ol = lv_label_create(bOta);
    lv_label_set_text(ol, "OTA UPDATE INFO");
    lv_obj_set_style_text_color(ol, chrome::WHITE(), 0);
    lv_obj_center(ol);
    lv_obj_add_event_cb(bOta, ota_cb, LV_EVENT_CLICKED, nullptr);

    lv_obj_t* bReboot = lv_btn_create(scr);
    lv_obj_remove_style_all(bReboot);
    lv_obj_set_size(bReboot, 216, 36);
    lv_obj_align(bReboot, LV_ALIGN_TOP_MID, 0, 240);
    lv_obj_set_style_bg_color(bReboot, lv_color_hex(0x3A3A3A), 0);
    lv_obj_set_style_radius(bReboot, 18, 0);
    lv_obj_t* rl = lv_label_create(bReboot);
    lv_label_set_text(rl, "REBOOT");
    lv_obj_set_style_text_color(rl, chrome::WHITE(), 0);
    lv_obj_center(rl);
    lv_obj_add_event_cb(bReboot, reboot_cb, LV_EVENT_CLICKED, nullptr);

    tick_ = lv_timer_create(sysTick_cb, 1000, nullptr);
    ui::loadScreen(scr);
}

/* ================================================================== */
/* Root: group cards                                                   */
/* ================================================================== */
struct GroupDef {
    const char* title;
    const char* sub;
    void (*open)();
};
static const GroupDef GROUPS[] = {
    { "Network",   "Wi-Fi AP/STA + QR",     openNetwork },
    { "Bluetooth", "BLE MIDI / App Sync",   openBluetooth },
    { "Display",   "Gestures & sleep",      openDisplay },
    { "Sound",     "Guitar input & DAC",    openSound },
    { "Battery",   "Graph & calibration",   openBattery },
    { "System",    "Memory, OTA, reboot",   openSystem },
};

static void group_cb(lv_event_t* e) {
    int idx = (int)(uintptr_t)lv_event_get_user_data(e);
    if (idx >= 0 && idx < 6) GROUPS[idx].open();
}

static void openRoot() {
    closeScreens();
    scr_ = ui::newScreenWithBar();
    chrome::appHeader(scr_, "SETTINGS");

    for (int i = 0; i < 6; i++) {
        int col = i % 2;
        int row = i / 2;
        lv_obj_t* card = chrome::card(scr_, 104, 62);
        lv_obj_align(card, LV_ALIGN_TOP_LEFT, 12 + col * 112, 58 + row * 70);
        lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t* t = lv_label_create(card);
        lv_label_set_text(t, GROUPS[i].title);
        lv_obj_set_style_text_color(t, chrome::WHITE(), 0);
        lv_obj_align(t, LV_ALIGN_TOP_LEFT, 8, 8);

        lv_obj_t* s = lv_label_create(card);
        lv_obj_set_style_text_font(s, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(s, chrome::MID(), 0);
        lv_label_set_text(s, GROUPS[i].sub);
        lv_obj_set_width(s, 92);
        lv_label_set_long_mode(s, LV_LABEL_LONG_DOT);
        lv_obj_align(s, LV_ALIGN_BOTTOM_LEFT, 8, -8);

        lv_obj_add_event_cb(card, group_cb, LV_EVENT_CLICKED, (void*)(uintptr_t)i);
    }
    ui::loadScreen(scr_);
}

static void closeScreens() {
    if (tick_) { lv_timer_del(tick_); tick_ = nullptr; }
    if (netTick_) { lv_timer_del(netTick_); netTick_ = nullptr; }
    if (graphBuf_) { heap_caps_free(graphBuf_); graphBuf_ = nullptr; }
    if (qrBuf_) { heap_caps_free(qrBuf_); qrBuf_ = nullptr; }
    graphCanvas_ = qrCanvas_ = lblSys_ = lblVolt_ = nullptr;
    spinEmpty_ = spinFull_ = nullptr;
    agcSw_ = calLbl_ = nullptr;
    ui::deleteScreenSoon(scr_);
}

/* ================================================================== */
/* Entry points                                                        */
/* ================================================================== */
void app_settings_open() {
    openRoot();
}

void app_settings_close() {
    closeScreens();
}
