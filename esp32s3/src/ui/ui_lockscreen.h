/**
 * Lock Screen: deep-black Always-On display with chrome clock, live
 * orbit ring reacting to string attacks, tuning/battery/mini-player
 * widgets. Unlock: swipe up on the pill zone or a single encoder click.
 */
#pragma once
#include <lvgl.h>

namespace lockscreen {

void show();
void hide();
void tick();              /* shell fast timer: orbit + clock + player */
bool active();

}  // namespace lockscreen
