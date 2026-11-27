/**
 * Persistent top status bar (24 px) drawn on lv_layer_top above every
 * screen: guitar level + killswitch state, clock / track, radio and
 * battery indicators. Owned by ui_desktop (shell core).
 */
#pragma once
#include <lvgl.h>

namespace statusbar {

lv_obj_t* build();            /* create on lv_layer_top, hidden */
void setVisible(bool v);
void refresh();               /* battery, radios, guitar, clock/track, KS text */
void setDndChip(bool on);

}  // namespace statusbar
