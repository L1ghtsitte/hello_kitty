/**
 * IconManager: Liquid Chrome SVG icon set.
 *
 * - Deploys the embedded SVG sources to <fs>/themes/liquid_chrome/icons/
 *   on first boot (SD preferred, LittleFS fallback).
 * - Rasterizes each SVG once with nanosvg into PSRAM (RGB565A8) and
 *   caches the raw result in <fs>/themes/liquid_chrome/cache/*.bin so
 *   boots are instant and the UI never re-parses vectors per frame.
 * - Migrates icons + cache from LittleFS to SD automatically when a
 *   card appears, freeing the fallback copy.
 * - Procedural chrome glyphs (ui_theme) remain as last-resort fallback.
 */
#pragma once
#include "ui_theme.h"
#include <lvgl.h>

namespace icon_manager {

using chrome::ICON_COUNT;

enum SystemIcon : uint8_t {
    SYS_WIFI = 0, SYS_BT, SYS_MIDI, SYS_ESPNOW, SYS_SD, SYS_BATTERY,
    SYS_BRIGHTNESS, SYS_VOLUME, SYS_SCENE, SYS_REBOOT, SYS_CACHE,
    SYS_LED, SYS_RADIO, SYS_PAIR,
    SYS_COUNT
};

bool init();                       /* deploy + rasterize (falls back to procedural) */
void rasterizeAllIfNeeded();       /* fill gaps (e.g. after SD migration) */
bool svgDeployed();                /* icons present on the active FS */
bool migratedToSd();

const lv_img_dsc_t* appIcon(uint8_t appId);      /* IconId; null = use procedural */
const lv_img_dsc_t* sysIcon(uint8_t sysId);      /* SystemIcon; null = use symbol font */

void onSdChanged(bool present);    /* storage hot-swap hook: migrate + rerasterize */

}  // namespace icon_manager
