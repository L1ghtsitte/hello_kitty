/**
 * GuitarOS Chrome Edition LVGL 8.3 configuration.
 * LVGL fills every other option with its internal defaults.
 */
#pragma once

/* Color settings: plain RGB565 in memory, TFT_eSPI pushes words MSB-first */
#define LV_COLOR_DEPTH 16
#define LV_COLOR_16_SWAP 0

/* Memory */
#define LV_MEM_CUSTOM 0
#define LV_MEM_SIZE (96U * 1024U)

/* Timing: 60 FPS refresh target */
#define LV_DISP_DEF_REFR_PERIOD 16
#define LV_INDEV_DEF_READ_PERIOD 20
#define LV_DPI_DEF 130
#define LV_TICK_CUSTOM 0

/* Theme */
#define LV_USE_THEME_DEFAULT 1
#define LV_THEME_DEFAULT_DARK 1
#define LV_THEME_DEFAULT_GROW 0
#define LV_THEME_DEFAULT_TRANSITION_TIME 60

/* Layout engines */
#define LV_USE_FLEX 1
#define LV_USE_GRID 1

/* printf: float support for labels like "4.08 V" */
#define LV_SPRINTF_CUSTOM 0
#define LV_SPRINTF_USE_FLOAT 1

/* Fonts */
#define LV_FONT_MONTSERRAT_10 1
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_MONTSERRAT_36 1
#define LV_FONT_MONTSERRAT_48 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14

/* Widgets used by GuitarOS Chrome Edition */
#define LV_USE_BTN 1
#define LV_USE_BTNMATRIX 1
#define LV_USE_LABEL 1
#define LV_USE_BAR 1
#define LV_USE_SLIDER 1
#define LV_USE_LIST 1
#define LV_USE_DROPDOWN 1
#define LV_USE_ROLLER 1
#define LV_USE_TEXTAREA 1
#define LV_USE_KEYBOARD 1
#define LV_USE_TABVIEW 1
#define LV_USE_SWITCH 1
#define LV_USE_CHECKBOX 1
#define LV_USE_SPINBOX 1
#define LV_USE_MSGBOX 1
#define LV_USE_IMG 1
#define LV_USE_CANVAS 1
#define LV_USE_ARC 1

/* Diagnostics off */
#define LV_USE_LOG 0
#define LV_USE_PERF_MONITOR 0
#define LV_USE_MEM_MONITOR 0
