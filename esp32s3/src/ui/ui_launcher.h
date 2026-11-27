/**
 * Home screen launcher: swipeable pages, Guitar Telemetry scope widget,
 * chrome app grid and page dots. Also owns the app registry used by the
 * shell lifecycle.
 */
#pragma once
#include <lvgl.h>
#include "ui_theme.h"

namespace launcher {

struct AppDef {
    const char* label;
    chrome::IconId icon;
    void (*open)();
    void (*close)();
    void (*click)();            /* optional single encoder click handler */
};

void build();
void show();
void refreshLive();            /* scope, battery, note, system info */
bool isActive();
lv_group_t* group();           /* encoder group for the app grid */
const AppDef& app(int idx);    /* idx 0..APP_COUNT-2 */

}  // namespace launcher
