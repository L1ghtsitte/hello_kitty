/**
 * Control Center: interactive swipe-down quick settings shade.
 *
 * The shade follows the finger: a drag strip above the status bar and
 * the dim layer both convert touch movement into panel position, with
 * fling detection. On release the panel settles with an ease-out
 * spring. Also owns the Scene-mode touch catcher (unlock: swipe or
 * encoder click).
 */
#pragma once
#include <lvgl.h>

namespace shade {

void buildBelowChrome();   /* scene catcher: below the status bar */
void buildDragStrip();     /* top edge drag surface: above the bar */
void buildAboveChrome();   /* dim catcher + shade panel: above the pill */
void setVisible(bool v);   /* panel + strip visibility (boot) */
void toggle();             /* animated open/close */
bool isOpen();
void refresh();            /* toggle states + mini player widgets */
void applyDnd(bool on);    /* scene catcher + tile state */

}  // namespace shade
