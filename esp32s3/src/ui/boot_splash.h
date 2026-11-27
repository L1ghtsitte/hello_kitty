/**
 * Boot splash: monochrome chrome Hello Kitty logo with a rotating
 * orbital comet ring and a hardware init progress bar.
 */
#pragma once
#include <stdint.h>

namespace boot {

/* Allocates the PSRAM canvas and shows the splash screen. */
bool begin();
/* Animates one boot stage (~ms duration) and pumps LVGL. */
void stage(const char* label, uint8_t pct, uint32_t ms = 500);
/* Outro animation, then returns (caller loads the desktop). */
void finish(uint32_t ms = 700);
/* Frees the canvas and removes the splash screen. */
void shutdown();

}  // namespace boot
