/**
 * Liquid Chrome & Obsidian design system: color tokens, chrome widget
 * factories and the procedural monochrome icon renderer.
 */
#pragma once
#include <lvgl.h>

namespace chrome {

/* ---------------- color tokens ---------------- */
inline lv_color_t BG()        { return lv_color_hex(0x000000); }
inline lv_color_t WHITE()     { return lv_color_hex(0xFFFFFF); }
inline lv_color_t SILVER()    { return lv_color_hex(0xC0C0C0); }
inline lv_color_t SILVER_DIM(){ return lv_color_hex(0xA0A0A0); }
inline lv_color_t CARD()      { return lv_color_hex(0x1A1A1A); }
inline lv_color_t CARD_HI()   { return lv_color_hex(0x2A2A2A); }
inline lv_color_t HIGHLIGHT() { return lv_color_hex(0xE0E0E0); }
inline lv_color_t MID()       { return lv_color_hex(0x606060); }
/* named INK, not LOW: Arduino's LOW macro would collide */
inline lv_color_t INK()       { return lv_color_hex(0x3A3A3A); }
inline lv_color_t DEEP()      { return lv_color_hex(0x0D0D0D); }

/* ---------------- widget factory ---------------- */
/* Dark rounded card with polished-metal bevel: three-zone chrome
   gradient (#C0C0C0 cap -> #2A2A2A body -> #1A1A1A bottom), thin 1 px
   #E0E0E0 inner highlights along the top and left edges and 1 px black
   shade along the bottom and right edges. */
lv_obj_t* card(lv_obj_t* parent, int w, int h, int radius = 16);
/* Slanted brushed-metal highlight strip (used by cards and headers) */
lv_obj_t* metalCap(lv_obj_t* parent, int w, int h, lv_opa_t opa = LV_OPA_60);
/* Full-black app base container */
lv_obj_t* screenBase(lv_obj_t* scr);
/* Chrome slider: silver track, white fill, metallic knob */
lv_obj_t* slider(lv_obj_t* parent, int w, int h, int32_t min, int32_t max, int32_t val,
                 lv_event_cb_t cb, void* user_data = nullptr);
/* Circular chrome transport button (filled = primary) */
lv_obj_t* roundBtn(lv_obj_t* parent, int d, const char* symbol, bool filled,
                   lv_event_cb_t cb, void* user_data = nullptr);
/* Quick toggle tile for the control center (touch-sized).
   Callers may attach an SVG image glyph as child 0 and a caption as child 1. */
lv_obj_t* toggleTileGlyph(lv_obj_t* parent, const char* caption, int w = 66, int h = 48);
/* Phone-style list row card */
lv_obj_t* listRow(lv_obj_t* parent, int w, int h, const char* title);

/* App header strip (title centered below the status bar) */
void appHeader(lv_obj_t* scr, const char* title);
/* Back arrow button used inside subpages */
lv_obj_t* backBtn(lv_obj_t* scr, lv_event_cb_t cb);

/* ---------------- icon renderer ---------------- */
enum IconId : uint8_t {
    ICON_ARCADE = 0, ICON_MUSIC, ICON_KILLSWITCH, ICON_LED,
    ICON_TUNER, ICON_SETTINGS, ICON_AVATAR, ICON_RUNNER, ICON_RHYTHM,
    ICON_FX, ICON_SETLIST, ICON_COUNT
};

/* Renders all app icons into PSRAM canvases. Call once from ui::begin(). */
bool renderIcons();
const lv_img_dsc_t* icon(IconId id);
void freeIcons();

}  // namespace chrome
