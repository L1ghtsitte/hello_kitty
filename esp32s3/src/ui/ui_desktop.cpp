#include "ui_desktop.h"
#include "ui_theme.h"
#include "ui_statusbar.h"
#include "ui_shade.h"
#include "ui_launcher.h"
#include "boot_splash.h"
#include "boot_wizard.h"
#include "ota_updater.h"
#include "icon_manager.h"
#include "ui_lockscreen.h"
#include "gfx.h"
#include "storage_manager.h"
#include "guitar_dsp.h"
#include "audio_engine.h"
#include "battery_monitor.h"
#include "controls.h"
#include "wireless_manager.h"
#include "led_fx.h"
#include "records.h"
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include <Wire.h>
#include <math.h>

namespace ui {

using namespace chrome;

TFT_eSPI tft;

/* ================================================================== */
/* Shell state                                                         */
/* ================================================================== */
static lv_disp_drv_t dispDrv_;
static lv_disp_t* disp_ = nullptr;
static lv_indev_t* ptrIndev_ = nullptr;
static lv_indev_t* encIndev_ = nullptr;

static AppId curApp_ = APP_NONE;

/* gesture pill */
static lv_obj_t* pill_ = nullptr;
static lv_obj_t* pillBar_ = nullptr;

/* strobe flash overlay */
static lv_obj_t* flash_ = nullptr;
static bool strobeOn_ = false;
static uint32_t strobeT0_ = 0;
static int strobeLastStep_ = -1;
static uint32_t strobePulseUntil_ = 0;

/* misc */
static lv_obj_t* otaOv_ = nullptr;
static lv_obj_t* otaBar_ = nullptr;
static lv_obj_t* otaLbl_ = nullptr;
static lv_obj_t* toastObj_ = nullptr;
static lv_timer_t* toastTimer_ = nullptr;
static lv_timer_t* fastTimer_ = nullptr;
static lv_timer_t* slowTimer_ = nullptr;
static bool lowWarned_ = false;
static bool booted_ = false;
static bool dnd_ = false;
static bool sleeping_ = false;
static bool lockOn_ = false;
static bool ecoApplied_ = false;
static uint32_t lastInputMs_ = 0;
static uint32_t lastEncClickMs_ = 0;
static bool encClickPending_ = false;
static void (*appClickHandler_)() = nullptr;
static std::atomic<int> pendStrobe_{-1};
static std::atomic<int> pendBright_{-1};

/* ================================================================== */
/* Display flush                                                       */
/* ================================================================== */
static void disp_flush_cb(lv_disp_drv_t* drv, const lv_area_t* area, lv_color_t* color_p) {
    uint32_t w = area->x2 - area->x1 + 1;
    uint32_t h = area->y2 - area->y1 + 1;
    tft.setAddrWindow(area->x1, area->y1, w, h);
    tft.pushColors((uint16_t*)&color_p->full, w * h, false);
    lv_disp_flush_ready(drv);
}

/* ================================================================== */
/* Touch (FT6236 at 0x38 / CST816 at 0x15)                             */
/* ================================================================== */
static uint8_t touchAddr_ = 0;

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
        notifyInput();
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
    if (steps != 0) notifyInput();
    data->enc_diff = steps > 8 ? 8 : (steps < -8 ? -8 : steps);
    bool pressed = controls.encoderPressed();
    if (pressed) notifyInput();
    data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void lv_tick_cb(void* arg) {
    lv_tick_inc(1);
}

/* ================================================================== */
/* Screen sleep                                                        */
/* ================================================================== */
void notifyInput() {
    lastInputMs_ = millis();
    if (sleeping_) {
        sleeping_ = false;
        SysConfig c = storage.getConfig();
        ledcWrite(TFT_BL_PWM_CH, c.brightness);
    }
}

void setLockScreen(bool on) {
    lockOn_ = on;
    if (on) lockscreen::show();
    else lockscreen::hide();
}

bool lockScreenActive() { return lockOn_ && lockscreen::active(); }

static void sleepCheck() {
    if (sleeping_ || lockOn_) return;
    SysConfig c = storage.getConfig();
    if (c.sleepTimeoutSec == 0) return;
    if (millis() - lastInputMs_ < (uint32_t)c.sleepTimeoutSec * 1000) return;
    sleeping_ = true;
    lockOn_ = true;
    lockscreen::show();
}

/* ================================================================== */
/* Strobe service (shared by app + control center)                     */
/* ================================================================== */
static void strobeTick() {
    if (!strobeOn_) return;
    SysConfig c = storage.getConfig();
    float slotMs = 60000.0f / c.strobeBpm / 4.0f;
    if (slotMs < 30) slotMs = 30;
    uint32_t now = millis();
    int step = (int)((now - strobeT0_) / slotMs);
    if (step != strobeLastStep_) {
        strobeLastStep_ = step;
        uint8_t slot = step % 8;
        bool on = STROBE_PATTERNS[c.strobePattern % STROBE_PATTERN_COUNT][slot];
        if (on) {
            uint32_t pulse = (uint32_t)(slotMs * 0.6f);
            controls.pulseKill(pulse);
            led.strobeTick(true);
            strobePulseUntil_ = now + pulse;
            lv_obj_clear_flag(flash_, LV_OBJ_FLAG_HIDDEN);
        } else {
            led.strobeTick(false);
            lv_obj_add_flag(flash_, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (now >= strobePulseUntil_) lv_obj_add_flag(flash_, LV_OBJ_FLAG_HIDDEN);
}

void setStrobe(bool on) {
    if (on == strobeOn_) return;
    strobeOn_ = on;
    if (on) {
        strobeT0_ = millis();
        strobeLastStep_ = -1;
        led.setMode(LED_MODE_STROBE);
        toast("STROBE ON", 1200);
    } else {
        controls.setLatch(controls.killLatched());
        led.strobeTick(false);
        lv_obj_add_flag(flash_, LV_OBJ_FLAG_HIDDEN);
        toast("STROBE OFF", 1200);
    }
}

bool strobeRunning() { return strobeOn_; }
bool strobeFlashing() { return strobeOn_ && millis() < strobePulseUntil_; }

/* ================================================================== */
/* Scene mode                                                          */
/* ================================================================== */
void setDnd(bool on) {
    dnd_ = on;
    shade::applyDnd(on);
    statusbar::setDndChip(on);
}

bool dnd() { return dnd_; }

/* ================================================================== */
/* Shade passthrough (implemented in ui_shade.cpp)                     */
/* ================================================================== */
bool shadeOpen() { return shade::isOpen(); }

/* ================================================================== */
/* Toast                                                               */
/* ================================================================== */
void toast(const char* msg, uint32_t ms) {
    /* Dynamic Chrome Pill replaces the old toast for all shell notifications */
    const lv_img_dsc_t* ic = icon_manager::sysIcon(icon_manager::SYS_CACHE);
    statusbar::showPill(msg, ic, ms);
    /* legacy toast object retained as a hidden fallback (removed after the pill) */
    if (!toastObj_) return;   /* skip legacy path */
#if 0
    if (!toastObj_) {
        toastObj_ = lv_obj_create(lv_layer_top());
        lv_obj_remove_style_all(toastObj_);
        lv_obj_set_style_bg_color(toastObj_, CARD(), 0);
        lv_obj_set_style_bg_opa(toastObj_, LV_OPA_90, 0);
        lv_obj_set_style_border_width(toastObj_, 1, 0);
        lv_obj_set_style_border_color(toastObj_, SILVER(), 0);
        lv_obj_set_style_radius(toastObj_, 16, 0);
        lv_obj_set_style_pad_hor(toastObj_, 14, 0);
        lv_obj_set_style_pad_ver(toastObj_, 8, 0);
        lv_obj_t* l = lv_label_create(toastObj_);
        lv_obj_set_style_text_color(l, WHITE(), 0);
        lv_label_set_text(l, "");
    }
    lv_obj_t* l = (lv_obj_t*)lv_obj_get_child(toastObj_, 0);
    lv_label_set_text(l, msg);
    lv_obj_clear_flag(toastObj_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_update_layout(toastObj_);
    lv_obj_align(toastObj_, LV_ALIGN_BOTTOM_MID, 0, -36);
    lv_obj_move_foreground(toastObj_);
    lv_timer_set_period(toastTimer_, ms);
    lv_timer_reset(toastTimer_);
    lv_timer_resume(toastTimer_);
#endif
}

static void toast_timer_cb(lv_timer_t*) {
    if (toastObj_) lv_obj_add_flag(toastObj_, LV_OBJ_FLAG_HIDDEN);
}

/* ================================================================== */
/* Gesture pill                                                        */
/* ================================================================== */
static void pill_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    if (shadeOpen()) { shade::toggle(); return; }
    if (curApp_ != APP_NONE) { closeApp(); showDesktop(); return; }
    setLockScreen(true);   /* on the desktop: tap pill = lock */
}

static void buildPill() {
    pill_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(pill_);
    lv_obj_set_size(pill_, 160, 20);
    lv_obj_align(pill_, LV_ALIGN_BOTTOM_MID, 0, -2);
    lv_obj_add_flag(pill_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(pill_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(pill_, pill_cb, LV_EVENT_CLICKED, nullptr);

    pillBar_ = lv_obj_create(pill_);
    lv_obj_remove_style_all(pillBar_);
    lv_obj_set_size(pillBar_, 64, 4);
    lv_obj_set_style_bg_color(pillBar_, WHITE(), 0);
    lv_obj_set_style_bg_opa(pillBar_, LV_OPA_80, 0);
    lv_obj_set_style_radius(pillBar_, 2, 0);
    lv_obj_align(pillBar_, LV_ALIGN_CENTER, 0, 0);
}

/* ================================================================== */
/* App lifecycle                                                       */
/* ================================================================== */
void setClickHandler(void (*fn)()) { appClickHandler_ = fn; }

void loadScreen(lv_obj_t* scr) {
    lv_scr_load_anim(scr, LV_SCR_LOAD_ANIM_MOVE_LEFT, 220, 0, false);
}

void openApp(AppId id) {
    if (id <= APP_NONE || id >= APP_COUNT) return;
    if (curApp_ != APP_NONE) closeApp();
    const launcher::AppDef& a = launcher::app(id - 1);
    a.open();
    curApp_ = id;
    /* apps that registered their own handler inside open() keep it */
    if (a.click) appClickHandler_ = a.click;
    statusbar::refresh();
}

void closeApp() {
    if (curApp_ == APP_NONE) return;
    const launcher::AppDef& a = launcher::app(curApp_ - 1);
    a.close();
    curApp_ = APP_NONE;
    appClickHandler_ = nullptr;
    /* always land on the desktop so there is a valid active screen
       for the next loadScreen() or showDesktop() */
    launcher::show();
    lv_indev_set_group(encIndev_, launcher::group());
}

void closeAppById(AppId id) {
    if (id <= APP_NONE || id >= APP_COUNT) return;
    launcher::app(id - 1).close();
}

void showDesktop() {
    launcher::show();
    lv_indev_set_group(encIndev_, launcher::group());
    statusbar::refresh();
}

AppId currentApp() { return curApp_; }

lv_obj_t* newScreenWithBar() {
    lv_obj_t* scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr, BG(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(scr, 0, 0);
    lv_obj_set_style_border_width(scr, 0, 0);
    lv_obj_set_scrollbar_mode(scr, LV_SCROLLBAR_MODE_OFF);
    return scr;
}

/* ================================================================== */
/* Timers                                                              */
/* ================================================================== */
static void otaOverlayTick() {
    bool active = ota::inProgress();
    bool done = ota::readyToReboot();
    if (!active && !done) {
        if (otaOv_ && lv_obj_is_valid(otaOv_)) lv_obj_add_flag(otaOv_, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if (!otaOv_ || !lv_obj_is_valid(otaOv_)) {
        otaOv_ = lv_obj_create(lv_layer_top());
        lv_obj_remove_style_all(otaOv_);
        lv_obj_set_size(otaOv_, TFT_HOR_RES, TFT_VER_RES);
        lv_obj_set_style_bg_color(otaOv_, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(otaOv_, LV_OPA_90, 0);
        lv_obj_t* t = lv_label_create(otaOv_);
        lv_label_set_text(t, "FIRMWARE UPDATE");
        lv_obj_set_style_text_font(t, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(t, WHITE(), 0);
        lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 90);
        lv_obj_t* w = lv_label_create(otaOv_);
        lv_label_set_text(w, "DO NOT POWER OFF");
        lv_obj_set_style_text_color(w, SILVER_DIM(), 0);
        lv_obj_align(w, LV_ALIGN_BOTTOM_MID, 0, -70);
        otaBar_ = lv_bar_create(otaOv_);
        lv_obj_set_size(otaBar_, 200, 14);
        lv_obj_align(otaBar_, LV_ALIGN_CENTER, 0, 0);
        lv_bar_set_range(otaBar_, 0, 100);
        lv_obj_set_style_bg_color(otaBar_, CARD_HI(), 0);
        lv_obj_set_style_bg_opa(otaBar_, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(otaBar_, WHITE(), LV_PART_INDICATOR);
        otaLbl_ = lv_label_create(otaOv_);
        lv_obj_set_style_text_font(otaLbl_, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(otaLbl_, SILVER(), 0);
        lv_obj_align(otaLbl_, LV_ALIGN_CENTER, 0, 30);
    }
    lv_obj_clear_flag(otaOv_, LV_OBJ_FLAG_HIDDEN);
    lv_bar_set_value(otaBar_, done ? 100 : ota::progressPct(), LV_ANIM_OFF);
    lv_label_set_text_fmt(otaLbl_, "%u KB", (unsigned)(ota::writtenBytes() / 1024));
}

static void fast_timer_cb(lv_timer_t*) {
    strobeTick();
    otaOverlayTick();
    if (lockOn_) {
        lockscreen::tick();
        /* encoder click unlocks */
        if (controls.encoderClick()) {
            setLockScreen(false);
            sleeping_ = false;
            SysConfig c = storage.getConfig();
            ledcWrite(TFT_BL_PWM_CH, c.brightness);
            return;
        }
        return;   /* shade/apps don't run behind the lock screen */
    }

    /* deferred commands from non-UI tasks (web studio) */
    int ps = pendStrobe_.exchange(-1);
    if (ps >= 0) setStrobe(ps == 1);
    int pb = pendBright_.exchange(-1);
    if (pb >= 0) {
        setBrightness((uint8_t)pb);
        SysConfig c = storage.getConfig();
        c.brightness = (uint8_t)pb;
        storage.updateConfig(c);
    }

    /* encoder click routing: double click -> shade, single -> app handler;
       while Scene mode is active a single click unlocks instead */
    if (controls.encoderClick()) {
        uint32_t now = millis();
        if (now - lastEncClickMs_ < 350) {
            encClickPending_ = false;
            lastEncClickMs_ = 0;
            shade::toggle();
        } else {
            encClickPending_ = true;
            lastEncClickMs_ = now;
        }
    }
    if (encClickPending_ && millis() - lastEncClickMs_ > 350) {
        encClickPending_ = false;
        if (dnd_) {
            setDnd(false);
            toast("SCENE OFF", 1000);
        } else if (shadeOpen()) {
            shade::toggle();
        } else if (appClickHandler_) {
            appClickHandler_();
        }
    }

    /* encoder hold -> home / wake */
    if (controls.encoderHoldMs() > 900) {
        if (sleeping_) {
            notifyInput();
        } else if (shadeOpen()) {
            shade::toggle();
        } else if (curApp_ != APP_NONE) {
            closeApp();
            showDesktop();
        }
    }
}

static void slow_timer_cb(lv_timer_t*) {
    if (lockOn_) { sleepCheck(); return; }
    statusbar::refresh();
    shade::refresh();
    launcher::refreshLive();
    sleepCheck();

    /* ECO mode transitions: clamp screen, restore on exit */
    bool eco = battery.eco();
    if (eco != ecoApplied_) {
        ecoApplied_ = eco;
        SysConfig c = storage.getConfig();
        setBrightness(c.brightness);
        toast(eco ? "ECO MODE: LED 30%, screen 50%" : "ECO MODE OFF", 2600);
    }

    /* critical battery popup */
    if (battery.critical() && !lowWarned_) {
        lowWarned_ = true;
        static const char* btns[] = {"OK", ""};
        lv_obj_t* mb = lv_msgbox_create(NULL, "Battery low",
                                        "Battery critical!\nConnect the charger.",
                                        btns, false);
        lv_obj_center(mb);
        lv_obj_set_style_bg_color(mb, CARD(), 0);
        lv_obj_set_style_border_color(mb, SILVER(), 0);
        lv_obj_t* l = lv_obj_get_child(mb, 2);
        if (l) lv_obj_set_style_text_color(l, WHITE(), 0);
    }
    if (!battery.critical()) lowWarned_ = false;
}

/* ================================================================== */
/* Brightness / rotation                                               */
/* ================================================================== */
void setBrightness(uint8_t v) {
    /* ECO: the screen is capped at 50 % below 3.35 V */
    if (battery.eco() && v > 128) v = 128;
    ledcWrite(TFT_BL_PWM_CH, v);
}

uint8_t getBrightness() {
    return storage.getConfig().brightness;
}

void applyRotation() {
    SysConfig c = storage.getConfig();
    dispDrv_.rotated = c.rotation;
    lv_disp_drv_update(disp_, &dispDrv_);
    tft.setRotation(0);
}

static lv_obj_t* delPending_ = nullptr;
static lv_timer_t* delTimer_ = nullptr;
static void delTimerCb(lv_timer_t*) {
    if (delPending_ && lv_obj_is_valid(delPending_)) lv_obj_del(delPending_);
    delPending_ = nullptr;
    if (delTimer_) { lv_timer_del(delTimer_); delTimer_ = nullptr; }
}

void deleteScreenSoon(lv_obj_t*& scr) {
    if (!scr) return;
    /* flush the previous pending delete immediately (it is guaranteed
       not to be the active screen by then) */
    if (delTimer_) {
        if (delPending_ && lv_obj_is_valid(delPending_)) lv_obj_del(delPending_);
        lv_timer_del(delTimer_);
        delTimer_ = nullptr;
    }
    delPending_ = scr;
    scr = nullptr;
    delTimer_ = lv_timer_create(delTimerCb, 260, NULL);   /* after the 220 ms anim */
}

void requestStrobe(bool on) { pendStrobe_.store(on ? 1 : 0); }
void requestBrightness(int v) { pendBright_.store(v); }

void pump(uint32_t ms) {
    uint32_t start = millis();
    while (millis() - start < ms) {
        lv_timer_handler();
        delay(4);
    }
}

/* ================================================================== */
/* Init                                                                */
/* ================================================================== */
bool begin() {
    /* backlight PWM */
    ledcSetup(TFT_BL_PWM_CH, 5000, 8);
    ledcAttachPin(PIN_TFT_BL, TFT_BL_PWM_CH);
    SysConfig c = storage.getConfig();
    ledcWrite(TFT_BL_PWM_CH, c.brightness);
    lastInputMs_ = millis();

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

    /* double draw buffer in PSRAM */
    static lv_disp_draw_buf_t drawBuf;
    static lv_color_t* buf1 = (lv_color_t*)heap_caps_malloc(
        TFT_HOR_RES * LVGL_BUF_LINES * sizeof(lv_color_t), MALLOC_CAP_SPIRAM);
    static lv_color_t* buf2 = (lv_color_t*)heap_caps_malloc(
        TFT_HOR_RES * LVGL_BUF_LINES * sizeof(lv_color_t), MALLOC_CAP_SPIRAM);
    if (!buf1) buf1 = (lv_color_t*)malloc(TFT_HOR_RES * LVGL_BUF_LINES * sizeof(lv_color_t));
    if (!buf2) buf2 = (lv_color_t*)malloc(TFT_HOR_RES * LVGL_BUF_LINES * sizeof(lv_color_t));
    lv_disp_draw_buf_init(&drawBuf, buf1, buf2, TFT_HOR_RES * LVGL_BUF_LINES);

    lv_disp_drv_init(&dispDrv_);
    dispDrv_.hor_res = TFT_HOR_RES;
    dispDrv_.ver_res = TFT_VER_RES;
    dispDrv_.flush_cb = disp_flush_cb;
    dispDrv_.draw_buf = &drawBuf;
    dispDrv_.rotated = c.rotation;
    disp_ = lv_disp_drv_register(&dispDrv_);

    lv_theme_t* th = lv_theme_default_init(disp_, SILVER(), HIGHLIGHT(), true,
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

    /* SVG icon set: deploy -> PSRAM cache (+ procedural fallback) */
    icon_manager::init();
    chrome::renderIcons();

    /* SD hot-swap notifications + icon migration */
    storage.setOnSdChange([](bool present) {
        ui::toast(present ? "SD CARD MOUNTED" : "SD LOST -> LITTLEFS", 3000);
        storage.log(present ? "ui: SD mounted" : "ui: SD lost, LittleFS active");
        icon_manager::onSdChanged(present);
    });

    /* boot splash first */
    boot::begin();

    /* top chrome, bottom -> top: flash, scene catcher, bar, pill,
       shade dim + panel. Everything except the flash stays hidden
       until bootFinish reveals it. */
    flash_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(flash_);
    lv_obj_set_size(flash_, TFT_HOR_RES, TFT_VER_RES);
    lv_obj_set_style_bg_color(flash_, WHITE(), 0);
    lv_obj_set_style_bg_opa(flash_, LV_OPA_50, 0);
    lv_obj_clear_flag(flash_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(flash_, LV_OBJ_FLAG_HIDDEN);

    shade::buildBelowChrome();
    statusbar::build();
    shade::buildDragStrip();   /* finger-follow drag surface above the bar */
    buildPill();
    shade::buildAboveChrome();

    lv_obj_add_flag(pill_, LV_OBJ_FLAG_HIDDEN);
    shade::setVisible(false);

    toastTimer_ = lv_timer_create(toast_timer_cb, 2200, NULL);
    lv_timer_pause(toastTimer_);
    fastTimer_ = lv_timer_create(fast_timer_cb, 20, NULL);
    slowTimer_ = lv_timer_create(slow_timer_cb, 500, NULL);
    return true;
}

void bootStage(const char* label, uint8_t pct, uint32_t ms) {
    boot::stage(label, pct, ms);
}

void bootFinish() {
    boot::finish();
    launcher::build();
    launcher::show();
    lv_indev_set_group(encIndev_, launcher::group());
    boot::shutdown();
    booted_ = true;

    /* reveal the persistent chrome */
    statusbar::setVisible(true);
    shade::setVisible(true);
    if (pill_ && lv_obj_is_valid(pill_)) lv_obj_clear_flag(pill_, LV_OBJ_FLAG_HIDDEN);
    statusbar::refresh();

    records.begin();

    /* first boot: calibration wizard instead of the desktop */
    if (wizard::needed()) {
        wizard::start();
    }

    if (!storage.isSD()) {
        toast("No SD card: LittleFS fallback", 3200);
    }
}

}  // namespace ui

/* ================================================================== */
/* UI task, Core 0                                                     */
/* ================================================================== */
void taskUI(void* arg) {
    for (;;) {
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(4));
    }
}
