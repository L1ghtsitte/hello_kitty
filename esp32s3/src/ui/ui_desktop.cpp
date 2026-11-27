#include "ui_desktop.h"
#include "storage_manager.h"
#include "guitar_dsp.h"
#include "battery_monitor.h"
#include "controls.h"
#include "wireless_manager.h"
#include "led_fx.h"
#include "app_avatar_game.h"
#include "app_player.h"
#include "app_killswitch.h"
#include "app_ledstudio.h"
#include "app_tuner.h"
#include "app_settings.h"
#include "app_arcade.h"
#include "i18n.h"
#include "plugin_manager.h"
#include <esp_timer.h>
#include <Wire.h>

namespace ui {

const lv_color_t COL_BG   = lv_color_hex(0xf2f4f7);
const lv_color_t COL_CARD = lv_color_hex(0xffffff);
const lv_color_t COL_TXT  = lv_color_hex(0x202329);
const lv_color_t COL_DIM  = lv_color_hex(0x777f8d);
const lv_color_t COL_PINK = lv_color_hex(0x2463b7);
const lv_color_t COL_CYAN = lv_color_hex(0x62a7ff);
const lv_color_t COL_WARN = lv_color_hex(0xe55353);

TFT_eSPI tft;

/* status bar widget refs for the active screen */
static lv_obj_t* sbTitle_ = nullptr;
static lv_obj_t* sbWifi_ = nullptr;
static lv_obj_t* sbBt_ = nullptr;
static lv_obj_t* sbBat_ = nullptr;
static lv_obj_t* sbGuitar_ = nullptr;

static lv_obj_t* desktopScr_ = nullptr;
static lv_group_t* desktopGroup_ = nullptr;
static lv_group_t* curGroup_ = nullptr;
static lv_indev_t* encIndev_ = nullptr;
static lv_indev_t* ptrIndev_ = nullptr;
static lv_disp_drv_t dispDrv_;
static lv_disp_t* disp_ = nullptr;
static AppId curApp_ = APP_NONE;
static lv_obj_t* toastObj_ = nullptr;
static lv_timer_t* toastTimer_ = nullptr;
static lv_timer_t* barTimer_ = nullptr;
static bool lowWarned_ = false;
static uint8_t touchAddr_ = 0;
static lv_obj_t* shadePanel_ = nullptr;
static bool shadeOpen_ = false;

struct AppDef {
    const char* title;
    const char* sym;
    void (*open)();
    void (*close)();
};

/* ------------------------------------------------------------------ */
/* Display flush: partial buffer -> ILI9341 window (plain RGB565)      */
/* ------------------------------------------------------------------ */
static void disp_flush_cb(lv_disp_drv_t* drv, const lv_area_t* area, lv_color_t* color_p) {
    uint32_t w = area->x2 - area->x1 + 1;
    uint32_t h = area->y2 - area->y1 + 1;
    tft.setAddrWindow(area->x1, area->y1, w, h);
    tft.pushColors((uint16_t*)&color_p->full, w * h, false);
    lv_disp_flush_ready(drv);
}

/* ------------------------------------------------------------------ */
/* Touch (FT6236 at 0x38 / CST816 at 0x15 share the 0x02..0x07 layout) */
/* ------------------------------------------------------------------ */
static bool i2cProbe(uint8_t addr) {
    Wire.beginTransmission(addr);
    return Wire.endTransmission() == 0;
}

bool touchReadRaw(int16_t& x, int16_t& y, bool& pressed) {
    pressed = false;
    x = 0;
    y = 0;
    if (!touchAddr_) return true;
    uint8_t b[6];
    Wire.beginTransmission(touchAddr_);
    Wire.write(0x02);
    if (Wire.endTransmission(false) != 0) return true;
    if (Wire.requestFrom((int)touchAddr_, 6) != 6) return true;
    for (int i = 0; i < 6; i++) b[i] = Wire.read();
    int pts = b[0] & 0x0F;
    int tx = ((b[1] & 0x0F) << 8) | b[2];
    int ty = ((b[3] & 0x0F) << 8) | b[4];
    if (pts > 0 && pts < 5 && tx < 1024 && ty < 1024) {
        x = tx;
        y = ty;
        pressed = true;
    }
    return true;
}

/* panel coords -> logical LVGL coords for the configured rotation */
static void touchMap(int16_t& x, int16_t& y) {
    SysConfig c = storage.getConfig();
    int16_t nx = x, ny = y;
    switch (c.rotation) {
        case 1: nx = TFT_VER_RES - 1 - y; ny = x; break;
        case 2: nx = TFT_HOR_RES - 1 - x; ny = TFT_VER_RES - 1 - y; break;
        case 3: nx = y; ny = TFT_HOR_RES - 1 - x; break;
        default: break;
    }
    if (c.touchInvX) nx = (c.rotation == 1 || c.rotation == 3 ? TFT_VER_RES : TFT_HOR_RES) - 1 - nx;
    if (c.touchInvY) ny = (c.rotation == 1 || c.rotation == 3 ? TFT_HOR_RES : TFT_VER_RES) - 1 - ny;
    x = nx;
    y = ny;
}

static void touch_read_cb(lv_indev_drv_t* drv, lv_indev_data_t* data) {
    int16_t x, y;
    bool p;
    touchReadRaw(x, y, p);
    if (p) {
        touchMap(x, y);
        data->point.x = x;
        data->point.y = y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

static void enc_read_cb(lv_indev_drv_t* drv, lv_indev_data_t* data) {
    int32_t steps = controls.takeEncoderSteps();
    data->enc_diff = steps > 8 ? 8 : (steps < -8 ? -8 : steps);
    data->state = controls.encoderPressed() ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

/* ------------------------------------------------------------------ */
/* LVGL tick via esp_timer                                             */
/* ------------------------------------------------------------------ */
static void lv_tick_cb(void* arg) {
    lv_tick_inc(1);
}

/* ------------------------------------------------------------------ */
/* Status bar                                                          */
/* ------------------------------------------------------------------ */
static void home_cb(lv_event_t* e) {
    closeApp();
    showDesktop();
}

static void lowbat_msg_cb(lv_event_t* e) {
    lv_obj_t* m = lv_event_get_current_target(e);
    lv_msgbox_close(m);
}

static lv_obj_t* buildBar(lv_obj_t* scr, const char* title) {
    lv_obj_t* bar = lv_obj_create(scr);
    lv_obj_remove_style_all(bar);
    lv_obj_set_size(bar, TFT_HOR_RES, 26);
    lv_obj_set_style_bg_color(bar, COL_CARD, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_align(bar, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_add_event_cb(bar, shadeStatus_cb, LV_EVENT_CLICKED, nullptr);
    buildShade();

    lv_obj_t* home = lv_btn_create(bar);
    lv_obj_set_size(home, 30, 20);
    lv_obj_align(home, LV_ALIGN_LEFT_MID, 2, 0);
    lv_obj_set_style_bg_color(home, COL_PINK, 0);
    lv_obj_add_event_cb(home, home_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t* hs = lv_label_create(home);
    lv_label_set_text(hs, LV_SYMBOL_HOME);
    lv_obj_set_style_text_color(hs, lv_color_hex(0x141018), 0);
    lv_obj_center(hs);

    lv_obj_t* tl = lv_label_create(bar);
    lv_obj_set_style_text_font(tl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(tl, COL_PINK, 0);
    lv_label_set_text(tl, i18n.tr(title).c_str());
    lv_obj_align_to(tl, home, LV_ALIGN_OUT_RIGHT_MID, 6, 0);
    sbTitle_ = tl;

    sbGuitar_ = lv_bar_create(bar);
    lv_obj_set_size(sbGuitar_, 44, 8);
    lv_bar_set_range(sbGuitar_, 0, 100);
    lv_obj_align(sbGuitar_, LV_ALIGN_RIGHT_MID, -108, 0);
    lv_obj_set_style_bg_color(sbGuitar_, lv_color_hex(0x101020), 0);
    lv_obj_set_style_bg_color(sbGuitar_, COL_CYAN, LV_PART_INDICATOR);
    lv_bar_set_value(sbGuitar_, 0, LV_ANIM_OFF);

    sbBt_ = lv_label_create(bar);
    lv_obj_set_style_text_color(sbBt_, COL_DIM, 0);
    lv_label_set_text(sbBt_, LV_SYMBOL_BLUETOOTH);
    lv_obj_align(sbBt_, LV_ALIGN_RIGHT_MID, -84, 0);

    sbWifi_ = lv_label_create(bar);
    lv_obj_set_style_text_color(sbWifi_, COL_DIM, 0);
    lv_label_set_text(sbWifi_, LV_SYMBOL_WIFI);
    lv_obj_align(sbWifi_, LV_ALIGN_RIGHT_MID, -62, 0);

    sbBat_ = lv_label_create(bar);
    lv_obj_set_style_text_color(sbBat_, COL_TXT, 0);
    lv_label_set_text(sbBat_, "100%");
    lv_obj_align(sbBat_, LV_ALIGN_RIGHT_MID, -6, 0);

    return bar;
}

lv_obj_t* newScreenWithBar(const char* title) {
    lv_obj_t* scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr, COL_BG, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(scr, 0, 0);
    buildBar(scr, title);
    return scr;
}

void refreshBar() {
    if (sbBat_ && lv_obj_is_valid(sbBat_)) {
        battery.update();
        int pct = battery.percent();
        lv_label_set_text_fmt(sbBat_, "%d%%", pct);
        lv_obj_set_style_text_color(sbBat_, battery.low() ? COL_WARN : COL_TXT, 0);

        SysConfig c = storage.getConfig();
        uint8_t wmode = wireless.wifiMode();
        if (wmode == 2) {
            lv_label_set_text(sbWifi_, LV_SYMBOL_CLOSE);
            lv_obj_set_style_text_color(sbWifi_, COL_DIM, 0);
        } else if (wireless.wifiConnected()) {
            lv_obj_set_style_text_color(sbWifi_, COL_CYAN, 0);
        } else {
            lv_obj_set_style_text_color(sbWifi_, COL_DIM, 0);
        }
        bool btOn = c.btEnabled;
        lv_obj_set_style_text_color(sbBt_, btOn ? COL_PINK : COL_DIM, 0);

        GuitarSnapshot s = dsp.snapshot();
        lv_bar_set_value(sbGuitar_, (int)(s.env * 100), LV_ANIM_OFF);

        /* critical battery: single warning popup */
        if (battery.critical() && !lowWarned_) {
            lowWarned_ = true;
            static const char* btns[] = {"OK", ""};
            lv_obj_t* mb = lv_msgbox_create(NULL, "Battery low",
                                            "Battery critical!\nConnect the charger.",
                                            btns, false);
            lv_obj_center(mb);
            lv_obj_set_style_bg_color(mb, COL_CARD, 0);
            lv_obj_add_event_cb(mb, lowbat_msg_cb, LV_EVENT_VALUE_CHANGED, NULL);
        }
        if (!battery.critical()) lowWarned_ = false;
    }
}

static void bar_timer_cb(lv_timer_t* t) {
    refreshBar();
    /* long encoder hold returns home from any app */
    if (curApp_ != APP_NONE && controls.encoderHoldMs() > 900) {
        closeApp();
        showDesktop();
    }
}

/* ------------------------------------------------------------------ */
/* Toast                                                               */
/* ------------------------------------------------------------------ */
void toast(const char* msg, uint32_t ms) {
    if (!toastObj_) {
        toastObj_ = lv_obj_create(lv_layer_top());
        lv_obj_remove_style_all(toastObj_);
        lv_obj_set_style_bg_color(toastObj_, COL_PINK, 0);
        lv_obj_set_style_bg_opa(toastObj_, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(toastObj_, 14, 0);
        lv_obj_set_style_pad_hor(toastObj_, 12, 0);
        lv_obj_set_style_pad_ver(toastObj_, 6, 0);
        lv_obj_t* l = lv_label_create(toastObj_);
        lv_obj_set_style_text_color(l, lv_color_hex(0x141018), 0);
        lv_label_set_text(l, "");
    }
    lv_obj_t* l = (lv_obj_t*)lv_obj_get_child(toastObj_, 0);
    lv_label_set_text(l, msg);
    lv_obj_clear_flag(toastObj_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_update_layout(toastObj_);
    lv_obj_align(toastObj_, LV_ALIGN_BOTTOM_MID, 0, -30);
    lv_timer_set_period(toastTimer_, ms);
    lv_timer_reset(toastTimer_);
    lv_timer_resume(toastTimer_);
}

static void toast_timer_cb(lv_timer_t* t) {
    if (toastObj_) lv_obj_add_flag(toastObj_, LV_OBJ_FLAG_HIDDEN);
}

/* ------------------------------------------------------------------ */
/* Desktop grid                                                        */
/* ------------------------------------------------------------------ */
static void app_tile_cb(lv_event_t* e) {
    AppId id = (AppId)(uintptr_t)lv_event_get_user_data(e);
    openApp(id);
}

static void buildDesktop() {
    static const AppDef apps[APP_COUNT - 1] = {
        { "app.avatar", LV_SYMBOL_EYE_OPEN, app_avatar_open, app_avatar_close },
        { "app.player", LV_SYMBOL_AUDIO, app_player_open, app_player_close },
        { "app.killswitch", LV_SYMBOL_CHARGE, app_killswitch_open, app_killswitch_close },
        { "app.led", LV_SYMBOL_TINT, app_ledstudio_open, app_ledstudio_close },
        { "app.tuner", LV_SYMBOL_BELL, app_tuner_open, app_tuner_close },
        { "app.arcade", LV_SYMBOL_PLAY, app_arcade_open, app_arcade_close },
        { "app.settings", LV_SYMBOL_SETTINGS, app_settings_open, app_settings_close },
    };

    desktopScr_ = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(desktopScr_, themeBackground(), 0);
    lv_obj_set_style_bg_opa(desktopScr_, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_grad_color(desktopScr_, lv_color_hex(0xe8ecf2), 0);
    lv_obj_set_style_bg_grad_dir(desktopScr_, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_pad_all(desktopScr_, 0, 0);
    buildBar(desktopScr_, "Gutaria");

    lv_obj_t* hero = lv_obj_create(desktopScr_);
    lv_obj_remove_style_all(hero);
    lv_obj_set_pos(hero, 12, 34);
    lv_obj_set_size(hero, 216, 76);
    lv_obj_set_style_bg_color(hero, themeCard(), 0);
    lv_obj_set_style_bg_opa(hero, LV_OPA_90, 0);
    lv_obj_set_style_radius(hero, 16, 0);
    lv_obj_set_style_border_width(hero, 1, 0);
    lv_obj_set_style_border_color(hero, lv_color_hex(0xe1e5ec), 0);

    lv_obj_t* clock = lv_label_create(hero);
    lv_obj_set_style_text_font(clock, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(clock, COL_TXT, 0);
    lv_label_set_text(clock, "GUTARIA");
    lv_obj_set_pos(clock, 10, 9);

    lv_obj_t* uptime = lv_label_create(hero);
    lv_obj_set_style_text_color(uptime, COL_DIM, 0);
    lv_label_set_text(uptime, "LIVE SESSION");
    lv_obj_set_pos(uptime, 10, 29);

    lv_obj_t* levelLabel = lv_label_create(hero);
    lv_obj_set_style_text_color(levelLabel, COL_CYAN, 0);
    lv_label_set_text(levelLabel, "GUITAR 46%");
    lv_obj_set_pos(levelLabel, 112, 11);

    lv_obj_t* level = lv_bar_create(hero);
    lv_obj_set_pos(level, 112, 34);
    lv_obj_set_size(level, 92, 7);
    lv_bar_set_range(level, 0, 100);
    lv_bar_set_value(level, 46, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(level, lv_color_hex(0x252938), 0);
    lv_obj_set_style_bg_color(level, lv_color_hex(0x53d9ff), LV_PART_INDICATOR);

    lv_obj_t* widgetRow = lv_obj_create(desktopScr_);
    lv_obj_remove_style_all(widgetRow);
    lv_obj_set_pos(widgetRow, 12, 116);
    lv_obj_set_size(widgetRow, 216, 46);

    lv_obj_t* batteryWidget = lv_obj_create(widgetRow);
    lv_obj_remove_style_all(batteryWidget);
    lv_obj_set_pos(batteryWidget, 0, 0);
    lv_obj_set_size(batteryWidget, 104, 46);
    lv_obj_set_style_bg_color(batteryWidget, themeCard(), 0);
    lv_obj_set_style_bg_opa(batteryWidget, LV_OPA_90);
    lv_obj_set_style_radius(batteryWidget, 12, 0);
    lv_obj_set_style_border_width(batteryWidget, 1, 0);
    lv_obj_set_style_border_color(batteryWidget, lv_color_hex(0x252938), 0);
    lv_obj_t* battText = lv_label_create(batteryWidget);
    lv_obj_set_style_text_color(battText, COL_TXT, 0);
    lv_label_set_text(battText, "BATTERY\n87%");
    lv_obj_set_pos(battText, 8, 7);

    lv_obj_t* tempoWidget = lv_obj_create(widgetRow);
    lv_obj_remove_style_all(tempoWidget);
    lv_obj_set_pos(tempoWidget, 112, 0);
    lv_obj_set_size(tempoWidget, 104, 46);
    lv_obj_set_style_bg_color(tempoWidget, themeCard(), 0);
    lv_obj_set_style_bg_opa(tempoWidget, LV_OPA_90, 0);
    lv_obj_set_style_radius(tempoWidget, 12, 0);
    lv_obj_set_style_border_width(tempoWidget, 1, 0);
    lv_obj_set_style_border_color(tempoWidget, lv_color_hex(0x252938), 0);
    lv_obj_t* tempoText = lv_label_create(tempoWidget);
    lv_obj_set_style_text_color(tempoText, COL_PINK, 0);
    lv_label_set_text(tempoText, "TEMPO\n128 BPM");
    lv_obj_set_pos(tempoText, 8, 7);

    lv_obj_t* grid = lv_obj_create(desktopScr_);
    lv_obj_remove_style_all(grid);
    lv_obj_set_pos(grid, 12, 168);
    lv_obj_set_size(grid, 216, 104);

    desktopGroup_ = lv_group_create();
    for (int i = 0; i < APP_COUNT - 1; i++) {
        lv_obj_t* tile = lv_btn_create(grid);
        lv_obj_set_size(tile, 48, 48);
        lv_obj_set_style_bg_color(tile, themeCard(), 0);
        lv_obj_set_style_radius(tile, 13, 0);
        lv_obj_set_style_border_width(tile, 1, 0);
        lv_obj_set_style_border_color(tile, lv_color_hex(0x252938), 0);
        lv_obj_set_style_shadow_color(tile, themeAccent(), LV_STATE_FOCUSED);
        lv_obj_set_style_shadow_width(tile, 8, LV_STATE_FOCUSED);
        lv_obj_add_event_cb(tile, app_tile_cb, LV_EVENT_CLICKED, (void*)(uintptr_t)(i + 1));

        lv_obj_t* ic = lv_label_create(tile);
        lv_label_set_text(ic, apps[i].sym);
        lv_obj_set_style_text_color(ic, i % 2 ? themeAccent() : themeAccent2(), 0);
        lv_obj_set_pos(ic, 14, 7);

        lv_obj_t* name = lv_label_create(tile);
        lv_obj_set_width(name, 48);
        lv_label_set_text(name, i18n.tr(apps[i].title).c_str());
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(name, LV_FONT_DEFAULT, 0);
        lv_obj_set_style_text_color(name, COL_DIM, 0);
        lv_obj_set_pos(name, 0, 31);

        lv_obj_set_pos(tile, (i % 4) * 56, (i / 4) * 56);
        lv_group_add_obj(desktopGroup_, tile);
    }

    lv_obj_t* dock = lv_obj_create(desktopScr_);
    lv_obj_remove_style_all(dock);
    lv_obj_set_pos(dock, 88, 282);
    lv_obj_set_size(dock, 64, 18);
    lv_obj_set_style_bg_color(dock, lv_color_hex(0x11131b), 0);
    lv_obj_set_style_bg_opa(dock, LV_OPA_80, 0);
    lv_obj_set_style_radius(dock, 9, 0);
    lv_obj_set_style_border_width(dock, 1, 0);
    lv_obj_set_style_border_color(dock, lv_color_hex(0x252938), 0);

    for (int i = 0; i < 3; i++) {
        lv_obj_t* dot = lv_obj_create(dock);
        lv_obj_remove_style_all(dot);
        lv_obj_set_size(dot, 5, 5);
        lv_obj_set_pos(dot, 14 + i * 16, 6);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, i == 0 ? themeAccent2() : lv_color_hex(0x505468), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    }

    lv_group_focus_obj(lv_obj_get_child(grid, 0));
}

/* ------------------------------------------------------------------ */
/* App lifecycle                                                       */
/* ------------------------------------------------------------------ */
static AppDef lookupApp(AppId id) {
    static const AppDef apps[APP_COUNT - 1] = {
        { "Live Avatar & Riff Game", LV_SYMBOL_EYE_OPEN, app_avatar_open, app_avatar_close },
        { "Music & Samples",         LV_SYMBOL_AUDIO,    app_player_open, app_player_close },
        { "Killswitch & Strobe",     LV_SYMBOL_CHARGE,   app_killswitch_open, app_killswitch_close },
        { "LED Studio",              LV_SYMBOL_TINT,     app_ledstudio_open, app_ledstudio_close },
        { "Tuner & Metronome",       LV_SYMBOL_BELL,     app_tuner_open, app_tuner_close },
        { "Arcade",                  LV_SYMBOL_PLAY,     app_arcade_open, app_arcade_close },
        { "System Settings",         LV_SYMBOL_SETTINGS, app_settings_open, app_settings_close },
    };
    return apps[id - 1];
}

void openApp(AppId id) {
    if (id <= APP_NONE || id >= APP_COUNT) return;
    if curApp_ != APP_NONE) closeApp();
    AppDef a = lookupApp(id);
    a.open();
    curApp_ = id;
    refreshBar();
}

void closeApp() {
    if (curApp_ == APP_NONE) return;
    AppDef a = lookupApp(curApp_);
    a.close();
    curApp_ = APP_NONE;
    sbTitle_ = sbWifi_ = sbBt_ = sbBat_ = sbGuitar_ = nullptr;
}

void showDesktop() {
    lv_scr_load(desktopScr_);
    setGroup(desktopGroup_);
    refreshBar();
}

AppId currentApp() { return curApp_; }

void setGroup(lv_group_t* g) {
    curGroup_ = g;
    lv_indev_set_group(encIndev_, g);
}

void setBrightness(uint8_t v) {
    ledcWrite(TFT_BL_PWM_CH, v);
}

void applyRotation() {
    SysConfig c = storage.getConfig();
    dispDrv_.rotated = c.rotation;
    lv_disp_drv_update(disp_, &dispDrv_);
    tft.setRotation(0);
}

/* ------------------------------------------------------------------ */
/* Init                                                                */
/* ------------------------------------------------------------------ */
bool begin() {
    /* backlight PWM */
    ledcSetup(TFT_BL_PWM_CH, 5000, 8);
    ledcAttachPin(PIN_TFT_BL, TFT_BL_PWM_CH);
    SysConfig c = storage.getConfig();
    ledcWrite(TFT_BL_PWM_CH, c.brightness);

    tft.init();
    tft.setRotation(0);
    tft.fillScreen(0x0000);

    /* touch controller */
    Wire.begin(PIN_TOUCH_SDA, PIN_TOUCH_SCL, 400000);
    pinMode(PIN_TOUCH_RST, OUTPUT);
    digitalWrite(PIN_TOUCH_RST, LOW);
    delay(10);
    digitalWrite(PIN_TOUCH_RST, HIGH);
    delay(60);
    pinMode(PIN_TOUCH_INT, INPUT);
    if (i2cProbe(0x38)) touchAddr_ = 0x38;        /* FT6236 */
    else if (i2cProbe(0x15)) touchAddr_ = 0x15;   /* CST816 */

    lv_init();

    static lv_disp_draw_buf_t drawBuf;
    static lv_color_t* buf1 = (lv_color_t*)heap_caps_malloc(
        TFT_HOR_RES * LVGL_BUF_LINES * sizeof(lv_color_t), MALLOC_CAP_8BIT);
    static lv_color_t* buf2 = (lv_color_t*)heap_caps_malloc(
        TFT_HOR_RES * LVGL_BUF_LINES * sizeof(lv_color_t), MALLOC_CAP_8BIT);
    lv_disp_draw_buf_init(&drawBuf, buf1, buf2, TFT_HOR_RES * LVGL_BUF_LINES);

    lv_disp_drv_init(&dispDrv_);
    dispDrv_.hor_res = TFT_HOR_RES;
    dispDrv_.ver_res = TFT_VER_RES;
    dispDrv_.flush_cb = disp_flush_cb;
    dispDrv_.draw_buf = &drawBuf;
    dispDrv_.rotated = c.rotation;
    disp_ = lv_disp_drv_register(&dispDrv_);

    lv_theme_t* th = lv_theme_default_init(disp_, COL_PINK, COL_CYAN, true,
                                           LV_FONT_DEFAULT);
    lv_disp_set_theme(disp_, th);

    static lv_indev_drv_t ptrDrv;
    lv_indev_drv_init(&ptrDrv);
    ptrDrv.type = LV_INDEV_TYPE_POINTER;
    ptrDrv.read_cb = touch_read_cb;
    ptrIndev_ = lv_indev_drv_register(&ptrDrv);

    static lv_indev_drv_t encDrv;
    lv_indev_drv_init(&encDrv);
    encDrv.type = LV_INDEV_TYPE_ENCODER;
    encDrv.read_cb = enc_read_cb;
    encIndev_ = lv_indev_drv_register(&encDrv);

    /* LVGL tick from a 1 ms esp_timer */
    esp_timer_create_args_t tickArgs = {};
    tickArgs.callback = &lv_tick_cb;
    tickArgs.name = "lvtick";
    esp_timer_handle_t tickH;
    esp_timer_create(&tickArgs, &tickH);
    esp_timer_start_periodic(tickH, 1000);

    buildDesktop();

    toastTimer_ = lv_timer_create(toast_timer_cb, 2200, NULL);
    lv_timer_pause(toastTimer_);
    barTimer_ = lv_timer_create(bar_timer_cb, 500, NULL);

    showDesktop();
    if (!storage.isSD()) {
        toast("SD card missing: LittleFS fallback", 3500);
        storage.log("SD missing, running from LittleFS");
    }
    return true;
}

lv_color_t themeBackground() { return plugins.theme().bg; }
lv_color_t themeCard() { return plugins.theme().card; }
lv_color_t themeText() { return plugins.theme().text; }
lv_color_t themeDim() { return plugins.theme().dim; }
lv_color_t themeAccent() { return plugins.theme().accent; }
lv_color_t themeAccent2() { return plugins.theme().accent2; }
lv_color_t themeWarning() { return plugins.theme().warning; }

}  // namespace ui

void taskUI(void* arg) {
    for (;;) {
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(UI_TICK_MS));
    }
}

namespace ui {

static void quickToggle_cb(lv_event_t* e) {
    lv_obj_t* b = lv_event_get_target(e);
    lv_obj_has_state(b, LV_STATE_CHECKED) ? lv_obj_clear_state(b, LV_STATE_CHECKED)
                                          : lv_obj_add_state(b, LV_STATE_CHECKED);
}

static void toggleShade() {
    if (!shadePanel_) return;
    shadeOpen_ = !shadeOpen_;
    lv_obj_set_y(shadePanel_, shadeOpen_ ? 28 : -190);
}

static void shadeStatus_cb(lv_event_t* e) { toggleShade(); }

static void buildShade() {
    if (shadePanel_) return;
    shadePanel_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(shadePanel_);
    lv_obj_set_size(shadePanel_, TFT_HOR_RES, 190);
    lv_obj_set_pos(shadePanel_, 0, -190);
    lv_obj_set_style_radius(shadePanel_, 0, 0);
    lv_obj_set_style_bg_color(shadePanel_, COL_CARD, 0);
    lv_obj_set_style_bg_opa(shadePanel_, LV_OPA_95, 0);
    lv_obj_set_style_shadow_width(shadePanel_, 20, 0);
    lv_obj_set_style_shadow_color(shadePanel_, lv_color_hex(0x000000), 0);

    lv_obj_t* handle = lv_obj_create(shadePanel_);
    lv_obj_remove_style_all(handle);
    lv_obj_set_size(handle, 52, 5);
    lv_obj_set_pos(handle, 94, 8);
    lv_obj_set_style_radius(handle, 4, 0);
    lv_obj_set_style_bg_color(handle, COL_DIM, 0);

    lv_obj_t* title = lv_label_create(shadePanel_);
    lv_label_set_text(title, "Gutaria");
    lv_obj_set_style_text_color(title, COL_TXT, 0);
    lv_obj_set_pos(title, 12, 22);

    static const char* names[] = {LV_SYMBOL_AUDIO, LV_SYMBOL_WIFI, LV_SYMBOL_BLUETOOTH, LV_SYMBOL_BELL};
    for (int i = 0; i < 4; i++) {
        lv_obj_t* b = lv_btn_create(shadePanel_);
        lv_obj_set_size(b, 46, 44);
        lv_obj_set_pos(b, 12 + i * 54, 48);
        lv_obj_set_style_radius(b, 15, 0);
        lv_obj_set_style_bg_color(b, i == 0 ? COL_CYAN : COL_CARD, 0);
        lv_obj_add_event_cb(b, quickToggle_cb, LV_EVENT_CLICKED, nullptr);
        lv_obj_t* l = lv_label_create(b);
        lv_label_set_text(l, names[i]);
        lv_obj_set_style_text_color(l, i == 0 ? lv_color_hex(0x07111e) : COL_TXT, 0);
        lv_obj_center(l);
    }

    lv_obj_t* player = lv_obj_create(shadePanel_);
    lv_obj_remove_style_all(player);
    lv_obj_set_pos(player, 12, 104);
    lv_obj_set_size(player, 216, 74);
    lv_obj_set_style_radius(player, 16, 0);
    lv_obj_set_style_bg_color(player, COL_CARD, 0);

    lv_obj_t* track = lv_label_create(player);
    lv_label_set_text(track, "Guitar Mix.wav");
    lv_obj_set_style_text_color(track, COL_TXT, 0);
    lv_obj_set_pos(track, 10, 8);

    lv_obj_t* progress = lv_bar_create(player);
    lv_obj_set_pos(progress, 10, 34);
    lv_obj_set_size(progress, 196, 5);
    lv_bar_set_range(progress, 0, 1000);
    lv_bar_set_value(progress, 380, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(progress, lv_color_hex(0xdde3ea), 0);
    lv_obj_set_style_bg_color(progress, COL_CYAN, LV_PART_INDICATOR);

    lv_obj_t* prev = lv_btn_create(player); lv_obj_set_size(prev, 34, 28); lv_obj_set_pos(prev, 52, 40); lv_obj_set_style_radius(prev, 14, 0); lv_obj_set_style_bg_color(prev, lv_color_hex(0xe8edf4), 0);
    lv_obj_t* play = lv_btn_create(player); lv_obj_set_size(play, 44, 28); lv_obj_set_pos(play, 86, 40); lv_obj_set_style_radius(play, 14, 0); lv_obj_set_style_bg_color(play, COL_CYAN, 0);
    lv_obj_t* next = lv_btn_create(player); lv_obj_set_size(next, 34, 28); lv_obj_set_pos(next, 130, 40); lv_obj_set_style_radius(next, 14, 0); lv_obj_set_style_bg_color(next, lv_color_hex(0xe8edf4), 0);

    lv_obj_t* pl = lv_label_create(prev); lv_label_set_text(pl, LV_SYMBOL_PREV); lv_obj_center(pl);
    lv_obj_t* ps = lv_label_create(play); lv_label_set_text(ps, LV_SYMBOL_PLAY); lv_obj_set_style_text_color(ps, lv_color_hex(0x07111e), 0); lv_obj_center(ps);
    lv_obj_t* nl = lv_label_create(next); lv_label_set_text(nl, LV_SYMBOL_NEXT); lv_obj_center(nl);
}
