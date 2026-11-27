/**
 * Arcade common: canvas factory and shared difficulty handling for the
 * three guitar-driven game modes.
 */
#pragma once
#include <lvgl.h>
#include "gfx.h"

namespace arcade {

enum Diff : uint8_t { DIFF_EASY = 0, DIFF_NORMAL, DIFF_BRUTAL };
enum Mode : uint8_t { MODE_AVATAR = 0, MODE_RUNNER, MODE_RHYTHM, MODE_COUNT };

/* game canvas size: fills the content area under the status bar */
static const int CV_W = 240;
static const int CV_H = 272;

/* mode entry points (each builds + loads its own screen) */
void avatar_open();
void avatar_close();
void runner_open();
void runner_close();
void rhythm_open();
void rhythm_close();

/* hub entry point (used by the in-game back buttons too) */
void openHub();
void closeHub();
void refreshBests();

/* shared difficulty (persisted into records.json as "difficulty") */
void setDifficulty(uint8_t d);
uint8_t difficulty();
const char* diffName(uint8_t d);
float diffSpeed(uint8_t d);       /* global speed multiplier */

/* canvas helpers: PSRAM-backed TRUE_COLOR buffer wired into an lv_canvas */
lv_obj_t* makeCanvas(lv_obj_t* scr, uint16_t** buf, lv_img_dsc_t* dsc);
void freeCanvas(uint16_t** buf);

/* records helpers */
int best(const char* key);
void saveBest(const char* key, int score);

}  // namespace arcade
