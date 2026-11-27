/**
 * GuitarOS Chrome Edition shell core: LVGL + drivers, input devices,
 * top-layer chrome ownership (strobe flash, gesture pill, toast),
 * strobe service, screen sleep, Scene mode and the app lifecycle.
 *
 * Shell modules:
 *   ui_theme      - Liquid Chrome design system + icon renderer
 *   ui_statusbar  - persistent 24 px status bar
 *   ui_shade      - control center + Scene-mode catcher
 *   ui_launcher   - home screen, telemetry, app grid + registry
 *   boot_splash   - boot animation
 *
 * Layers on lv_layer_top (bottom -> top):
 *   strobe flash, scene catcher, status bar, gesture pill,
 *   shade dim, shade panel, toast.
 */
#pragma once
#include <lvgl.h>
#include <TFT_eSPI.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "config.h"

enum AppId : uint8_t {
    APP_NONE = 0,
    APP_ARCADE,
    APP_PLAYER,
    APP_KILLSWITCH,
    APP_LEDSTUDIO,
    APP_TUNER,
    APP_SETTINGS,
    APP_COUNT
};

namespace ui {

bool begin();                  /* LVGL + drivers + boot splash */
void bootStage(const char* label, uint8_t pct, uint32_t ms = 450);
void bootFinish();             /* build desktop, load it, start timers */

void showDesktop();
void openApp(AppId id);
void closeApp();
AppId currentApp();

/* Top-of-screen chrome, shared by all apps */
lv_obj_t* newScreenWithBar();  /* black screen (status bar lives on layer_top) */
/* Loads an app screen with a slide-in animation */
void loadScreen(lv_obj_t* scr);
/* Register a single encoder-click handler for the active app (optional).
   Without a handler apps can poll controls.encoderClick() themselves. */
void setClickHandler(void (*fn)());

void setBrightness(uint8_t v);
uint8_t getBrightness();
void applyRotation();
void toast(const char* msg, uint32_t ms = 2200);

/* Quick settings state */
void setDnd(bool on);
bool dnd();
void setStrobe(bool on);
bool strobeRunning();
bool strobeFlashing();
void toggleShade();
bool shadeOpen();

/* Called from the input readers and long jobs to keep the screen awake */
void notifyInput();

/* Raw touch probe used by the input device driver */
bool touchReadRaw(int16_t& x, int16_t& y, bool& pressed);

/* Block pump helper for boot (no-op after hand-over) */
void pump(uint32_t ms);

}  // namespace ui

/* FreeRTOS task entry (created from main), Core 0 */
void taskUI(void* arg);
