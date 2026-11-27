/**
 * GuitarOS desktop: LVGL-based mini-OS shell with a status bar
 * (Wi-Fi, Bluetooth, guitar level, battery, Home button) and a grid of
 * large touch icons. Navigable by finger or by the EC11 encoder.
 */
#pragma once
#include <lvgl.h>
#include <TFT_eSPI.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "config.h"

enum AppId : uint8_t {
    APP_NONE = 0,
    APP_AVATAR,
    APP_PLAYER,
    APP_KILLSWITCH,
    APP_LEDSTUDIO,
    APP_TUNER,
    APP_ARCADE,
    APP_SETTINGS,
    APP_COUNT
};

namespace ui {

/* Cyber-Kawaii theme colors */
extern const lv_color_t COL_BG;      /* deep night */
extern const lv_color_t COL_CARD;    /* panel */
extern const lv_color_t COL_TXT;
extern const lv_color_t COL_DIM;
extern const lv_color_t COL_PINK;    /* accent */
extern const lv_color_t COL_CYAN;    /* secondary accent */
extern const lv_color_t COL_WARN;

bool begin();
void showDesktop();
void openApp(AppId id);
void closeApp();
AppId currentApp();

/* Creates a screen with the status bar and registers its widgets */
lv_obj_t* newScreenWithBar(const char* title);
void refreshBar();
void setGroup(lv_group_t* g);

void setBrightness(uint8_t v);
void applyRotation();
void toast(const char* msg, uint32_t ms = 2200);

/* Raw touch probe used by the input device driver */
bool touchReadRaw(int16_t& x, int16_t& y, bool& pressed);

/* UI Getters for runtime theme */
lv_color_t themeBackground();
lv_color_t themeCard();
lv_color_t themeText();
lv_color_t themeDim();
lv_color_t themeAccent();
lv_color_t themeAccent2();
lv_color_t themeWarning();

}  // namespace ui

/* FreeRTOS task entry (created from main), Core 0 */
void taskUI(void* arg);
