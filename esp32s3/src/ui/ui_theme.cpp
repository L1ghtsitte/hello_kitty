#include "ui_theme.h"
#include "icon_manager.h"
#include "config.h"
#include "gfx.h"
#include <esp_heap_caps.h>
#include <math.h>

namespace chrome {

using gfx::Gfx;

/* ================================================================== */
/* Widget factory                                                      */
/* ================================================================== */
/* 1 px bevel edge overlay (never intercepts clicks) */
static lv_obj_t* bevelEdge(lv_obj_t* parent, int x, int y, int w, int h,
                           uint32_t col, lv_opa_t opa) {
    lv_obj_t* l = lv_obj_create(parent);
    lv_obj_remove_style_all(l);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_size(l, w, h);
    lv_obj_set_style_bg_color(l, lv_color_hex(col), 0);
    lv_obj_set_style_bg_opa(l, opa, 0);
    lv_obj_set_style_radius(l, 0, 0);
    lv_obj_set_style_border_width(l, 0, 0);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    return l;
}

lv_obj_t* metalCap(lv_obj_t* parent, int w, int h, lv_opa_t opa) {
    lv_obj_t* cap = lv_obj_create(parent);
    lv_obj_remove_style_all(cap);
    lv_obj_set_size(cap, w, h);
    /* silver polishing gradient: #C0C0C0 -> #2A2A2A */
    lv_obj_set_style_bg_color(cap, lv_color_hex(0xC0C0C0), 0);
    lv_obj_set_style_bg_grad_color(cap, lv_color_hex(0x2A2A2A), 0);
    lv_obj_set_style_bg_grad_dir(cap, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(cap, opa, 0);
    lv_obj_set_style_radius(cap, h / 2, 0);
    lv_obj_set_style_border_width(cap, 0, 0);
    lv_obj_clear_flag(cap, LV_OBJ_FLAG_CLICKABLE);
    return cap;
}

lv_obj_t* card(lv_obj_t* parent, int w, int h, int radius) {
    lv_obj_t* c = lv_obj_create(parent);
    lv_obj_remove_style_all(c);
    lv_obj_set_size(c, w, h);
    /* brushed metal body: #2A2A2A -> #1A1A1A */
    lv_obj_set_style_bg_color(c, CARD_HI(), 0);
    lv_obj_set_style_bg_grad_color(c, lv_color_hex(0x111111), 0);
    lv_obj_set_style_bg_grad_dir(c, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(c, radius, 0);
    lv_obj_set_style_border_width(c, 1, 0);
    lv_obj_set_style_border_color(c, lv_color_hex(0x4A4A4A), 0);
    lv_obj_set_style_shadow_color(c, lv_color_hex(0x000000), 0);
    lv_obj_set_style_shadow_width(c, 12, 0);
    lv_obj_set_style_shadow_opa(c, LV_OPA_70, 0);
    lv_obj_set_style_pad_all(c, 0, 0);

    int r = radius < 4 ? 4 : radius;
    /* polished bevel: 1 px #E0E0E0 highlights on the top and left */
    bevelEdge(c, r, 1, w - 2 * r, 1, 0xE0E0E0, LV_OPA_50);
    bevelEdge(c, 1, r + 1, 1, h - r - 3, 0xE0E0E0, LV_OPA_30);
    /* soft black shade on the bottom and right */
    bevelEdge(c, r, h - 2, w - 2 * r, 1, 0x000000, LV_OPA_70);
    bevelEdge(c, w - 2, r + 1, 1, h - r - 3, 0x000000, LV_OPA_40);

    /* chrome cap strip under the top bevel */
    lv_obj_t* cap = metalCap(c, w - 2 * r - 8, 2);
    lv_obj_set_pos(cap, r + 4, 2);

    return c;
}

lv_obj_t* screenBase(lv_obj_t* scr) {
    lv_obj_t* root = lv_obj_create(scr);
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, TFT_HOR_RES, TFT_VER_RES);
    lv_obj_set_style_bg_color(root, BG(), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    return root;
}

lv_obj_t* slider(lv_obj_t* parent, int w, int h, int32_t min, int32_t max, int32_t val,
                 lv_event_cb_t cb, void* user_data) {
    lv_obj_t* s = lv_slider_create(parent);
    lv_obj_set_size(s, w, h);
    lv_slider_set_range(s, min, max);
    lv_slider_set_value(s, val, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(s, CARD_HI(), 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s, h / 2, 0);
    lv_obj_set_style_bg_color(s, WHITE(), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_color(s, SILVER(), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_dir(s, LV_GRAD_DIR_HOR, LV_PART_INDICATOR);
    lv_obj_set_style_radius(s, h / 2, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s, HIGHLIGHT(), LV_PART_KNOB);
    lv_obj_set_style_border_color(s, SILVER(), LV_PART_KNOB);
    lv_obj_set_style_border_width(s, 1, LV_PART_KNOB);
    lv_obj_set_style_pad_all(s, 3, LV_PART_KNOB);
    if (cb) lv_obj_add_event_cb(s, cb, LV_EVENT_VALUE_CHANGED, user_data);
    return s;
}

lv_obj_t* roundBtn(lv_obj_t* parent, int d, const char* symbol, bool filled,
                   lv_event_cb_t cb, void* user_data) {
    lv_obj_t* b = lv_btn_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, d, d);
    lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
    if (filled) {
        lv_obj_set_style_bg_color(b, WHITE(), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    } else {
        lv_obj_set_style_bg_color(b, CARD(), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, SILVER(), 0);
    }
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, symbol);
    lv_obj_set_style_text_color(l, filled ? lv_color_hex(0x0A0A0A) : WHITE(), 0);
    lv_obj_center(l);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user_data);
    return b;
}

lv_obj_t* toggleTileGlyph(lv_obj_t* parent, const char* caption, int w, int h) {
    lv_obj_t* t = lv_btn_create(parent);
    lv_obj_remove_style_all(t);
    lv_obj_set_size(t, w, h);
    lv_obj_set_style_radius(t, 12, 0);
    lv_obj_set_style_bg_color(t, CARD(), 0);
    lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(t, 1, 0);
    lv_obj_set_style_border_color(t, lv_color_hex(0x3A3A3A), 0);
    lv_obj_set_style_pad_all(t, 0, 0);
    /* glyph (child 0) and caption (child 1) are attached by the caller */
    return t;
}

lv_obj_t* listRow(lv_obj_t* parent, int w, int h, const char* title) {
    lv_obj_t* row = lv_btn_create(parent);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, w, h);
    lv_obj_set_style_bg_color(row, CARD(), 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(row, 14, 0);
    lv_obj_set_style_border_width(row, 1, 0);
    lv_obj_set_style_border_color(row, lv_color_hex(0x333333), 0);
    if (title && title[0]) {
        lv_obj_t* l = lv_label_create(row);
        lv_label_set_text(l, title);
        lv_obj_set_style_text_color(l, WHITE(), 0);
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 12, 0);
    }
    return row;
}

void appHeader(lv_obj_t* scr, const char* title) {
    lv_obj_t* l = lv_label_create(scr);
    lv_label_set_text(l, title);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, WHITE(), 0);
    lv_obj_set_style_text_letter_space(l, 2, 0);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 30);
    lv_obj_t* line = lv_obj_create(scr);
    lv_obj_remove_style_all(line);
    lv_obj_set_size(line, 200, 1);
    lv_obj_set_style_bg_color(line, lv_color_hex(0x3A3A3A), 0);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
    lv_obj_align(line, LV_ALIGN_TOP_MID, 0, 50);
}

lv_obj_t* backBtn(lv_obj_t* scr, lv_event_cb_t cb) {
    lv_obj_t* b = lv_btn_create(scr);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, 36, 28);   /* comfortable finger target */
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_bg_color(b, CARD(), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, INK(), 0);
    lv_obj_align(b, LV_ALIGN_TOP_LEFT, 6, 25);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, LV_SYMBOL_LEFT);
    lv_obj_set_style_text_color(l, WHITE(), 0);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
    return b;
}

/* ================================================================== */
/* Icon renderer: 64x64 chrome tiles with glyphs                       */
/* ================================================================== */
static lv_img_dsc_t g_dsc[ICON_COUNT];
static uint16_t* g_buf[ICON_COUNT];
static bool g_ready = false;

static const int ISZ = 64;

static void iconBase(Gfx& g) {
    /* dark metal tile with rounded corners: per-row gradient + corner inset */
    const int R = 16;
    for (int y = 0; y < ISZ; y++) {
        float t = (float)y / (ISZ - 1);
        uint16_t c = gfx::mix(gfx::lv565(0x2E2E2E), gfx::lv565(0x0E0E0E), t);
        int fromTop = y - 0;
        int fromBottom = (ISZ - 1) - y;
        int d = fromTop < fromBottom ? fromTop : fromBottom;
        int ins = 0;
        if (d < R) ins = R - (int)sqrtf((float)(R * R - d * d));
        for (int x = ins; x < ISZ - ins; x++) g.px(x, y, c);
    }
    /* top gloss */
    for (int y = 2; y < 20; y++) {
        float f = 1.0f - fabsf((float)(y - 6) / 14.0f);
        if (f <= 0) continue;
        uint16_t c = gfx::mix(gfx::lv565(0x303030), gfx::lv565(0x555555), f * 0.8f);
        for (int x = 3; x <= ISZ - 4; x++) {
            uint16_t o = g.get(x, y);
            g.px(x, y, gfx::mix(o, c, 0.7f));
        }
    }
    /* silver border ring + inner dark keyline + top highlight arc */
    g.roundedBorder(0, 0, ISZ - 1, ISZ - 1, 16, 2, gfx::lv565(0xC0C0C0));
    g.roundedBorder(2, 2, ISZ - 3, ISZ - 3, 14, 1, gfx::lv565(0x050505));
    g.arc(ISZ / 2, ISZ / 2, 28, 205, 335, 1, gfx::lv565(0xE0E0E0));
}

static void drawArcade(Gfx& g, uint16_t c) {
    g.fillRounded(14, 24, 50, 40, 8, c);
    /* dpad */
    g.fillRect(19, 29, 22, 35, gfx::lv565(0x0A0A0A));
    g.fillRect(16, 31, 25, 33, gfx::lv565(0x0A0A0A));
    /* buttons */
    g.fillCircle(40, 30, 2, gfx::lv565(0x0A0A0A));
    g.fillCircle(45, 34, 2, gfx::lv565(0x0A0A0A));
}

static void drawMusic(Gfx& g, uint16_t c) {
    g.fillEllipse(28, 42, 8, 6, c);
    g.fillRect(34, 20, 37, 41, c);
    g.fillTri(34, 20, 34, 30, 46, 24, c);
    g.fillRect(43, 22, 46, 27, c);
}

static void drawKillswitch(Gfx& g, uint16_t c) {
    g.fillTri(36, 14, 22, 34, 32, 34, c);
    g.fillTri(28, 34, 42, 34, 28, 50, c);
    g.fillRect(28, 34, 34, 38, c);
    g.fillTri(28, 38, 34, 38, 28, 50, c);
}

static void drawLed(Gfx& g, uint16_t c) {
    g.fillCircle(32, 30, 9, c);
    g.fillRect(28, 39, 36, 44, c);
    g.fillRect(29, 45, 35, 48, c);
    for (int i = 0; i < 8; i++) {
        float a = i * 45.0f * 0.01745329f;
        g.thickLine(32 + (int)(cosf(a) * 13), 30 + (int)(sinf(a) * 13),
                    32 + (int)(cosf(a) * 18), 30 + (int)(sinf(a) * 18), 2, c);
    }
}

static void drawTuner(Gfx& g, uint16_t c) {
    g.arc(32, 46, 16, 200, 340, 3, c);
    g.thickLine(32, 44, 44, 26, 3, c);
    g.fillCircle(32, 44, 4, c);
}

static void drawSettings(Gfx& g, uint16_t c) {
    g.arc(32, 32, 12, 0, 360, 6, c);
    for (int i = 0; i < 8; i++) {
        float a = i * 45.0f * 0.01745329f;
        int x = 32 + (int)(cosf(a) * 17);
        int y = 32 + (int)(sinf(a) * 17);
        g.fillCircle(x, y, 3, c);
    }
    g.fillCircle(32, 32, 7, gfx::lv565(0x0A0A0A));
    g.fillCircle(32, 32, 3, c);
}

static void drawAvatar(Gfx& g, uint16_t c) {
    g.fillTri(20, 26, 24, 14, 30, 24, c);
    g.fillTri(44, 26, 40, 14, 34, 24, c);
    g.fillEllipse(32, 36, 15, 12, c);
    g.fillEllipse(26, 34, 2, 3, gfx::lv565(0x0A0A0A));
    g.fillEllipse(38, 34, 2, 3, gfx::lv565(0x0A0A0A));
    g.fillEllipse(32, 40, 3, 2, gfx::lv565(0x5A5A5A));
}

static void drawRunner(Gfx& g, uint16_t c) {
    g.fillTri(24, 18, 24, 46, 44, 32, c);
    g.fillRect(14, 28, 20, 31, c);
    g.fillRect(10, 35, 20, 38, c);
    g.fillRect(14, 42, 20, 45, c);
}

static void drawRhythm(Gfx& g, uint16_t c) {
    g.arc(32, 32, 15, 0, 360, 3, c);
    g.arc(32, 32, 8, 0, 360, 2, c);
    g.fillCircle(32, 32, 3, c);
    g.fillCircle(46, 22, 3, c);
    g.thickLine(32, 32, 44, 23, 1, c);
}

static void drawFx(Gfx& g, uint16_t c) {
    /* amp head: chrome chassis, knobs, power LED */
    g.fillRounded(12, 20, 52, 38, 5, c);
    g.fillCircle(21, 28, 4, gfx::lv565(0x0A0A0A));
    g.fillCircle(21, 28, 2, c);
    g.fillCircle(33, 28, 4, gfx::lv565(0x0A0A0A));
    g.fillCircle(33, 28, 2, c);
    g.fillCircle(45, 28, 3, gfx::lv565(0x0A0A0A));
    g.fillRect(16, 33, 48, 34, gfx::lv565(0x0A0A0A));
    /* speaker cabinet below */
    g.fillRounded(14, 42, 50, 56, 4, c);
    g.fillCircle(32, 49, 6, gfx::lv565(0x0A0A0A));
    g.fillCircle(32, 49, 3, c);
}

static void drawSetlist(Gfx& g, uint16_t c) {
    /* three song rows + a playing note marker */
    for (int i = 0; i < 3; i++) {
        int y = 22 + i * 13;
        g.fillCircle(18, y, 3, i == 1 ? c : gfx::lv565(0x0A0A0A));
        g.fillRect(26, y - 1, 50, y + 1, i == 1 ? c : gfx::lv565(0x505050));
    }
    g.fillEllipse(40, 35, 6, 4, c);
    g.fillRect(45, 22, 47, 34, c);
}

typedef void (*GlyphFn)(Gfx&, uint16_t);
static GlyphFn GLYPHS[ICON_COUNT] = {
    drawArcade, drawMusic, drawKillswitch, drawLed,
    drawTuner, drawSettings, drawAvatar, drawRunner, drawRhythm, drawFx,
    drawSetlist
};

bool renderIcons() {
    if (g_ready) return true;
    for (int i = 0; i < ICON_COUNT; i++) {
        uint16_t* buf = (uint16_t*)heap_caps_malloc(ISZ * ISZ * 2, MALLOC_CAP_SPIRAM);
        if (!buf) buf = (uint16_t*)malloc(ISZ * ISZ * 2);
        if (!buf) return false;
        g_buf[i] = buf;

        Gfx g;
        g.buf = buf;
        g.w = ISZ;
        g.h = ISZ;
        iconBase(g);
        /* glyph drop shadow at +1,+1, then the white glyph on top */
        Gfx sh = g;
        sh.buf = buf + 1 * ISZ + 1;   /* draw offset by shifting origin */
        GLYPHS[i](sh, gfx::lv565(0x101010));
        GLYPHS[i](g, gfx::lv565(0xFFFFFF));

        g_dsc[i].header.always_zero = 0;
        g_dsc[i].header.reserved = 0;
        g_dsc[i].header.w = ISZ;
        g_dsc[i].header.h = ISZ;
        g_dsc[i].header.cf = LV_IMG_CF_TRUE_COLOR;
        g_dsc[i].data_size = ISZ * ISZ * 2;
        g_dsc[i].data = (const uint8_t*)buf;
    }
    g_ready = true;
    return true;
}

const lv_img_dsc_t* icon(IconId id) {
    /* SVG-rasterized icons first, procedural chrome tiles as fallback */
    const lv_img_dsc_t* m = icon_manager::appIcon((uint8_t)id);
    if (m) return m;
    if (!g_ready || id >= ICON_COUNT) return nullptr;
    return &g_dsc[id];
}

void freeIcons() {
    for (int i = 0; i < ICON_COUNT; i++) {
        if (g_buf[i]) {
            heap_caps_free(g_buf[i]);
            g_buf[i] = nullptr;
        }
        g_dsc[i].data = nullptr;
    }
    g_ready = false;
}

}  // namespace chrome
