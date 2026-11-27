/**
 * Control Center: swipe-down quick settings shade with background
 * dimming, 2x2 quick toggles, brightness/volume sliders and a mini
 * player. Also owns the Scene-mode touch catcher (unlock: swipe or
 * encoder click).
 */
#pragma once
#include <lvgl.h>

namespace shade {

void buildBelowChrome();   /* scene catcher: below the status bar */
void buildAboveChrome();   /* dim catcher + shade panel: above the pill */
void setVisible(bool v);   /* panel visibility (hidden during boot) */
void toggle();
bool isOpen();
void refresh();            /* toggle states + mini player widgets */
void applyDnd(bool on);    /* scene catcher + tile state */

}  // namespace shade
