#include "avatar_builtin.h"
#include <esp_heap_caps.h>
#include <math.h>
#include <string.h>

namespace avatar_builtin {

using gfx::Gfx;
using gfx::lv565;
using gfx::mix;

static Layer kitty_;
static Layer skull_;
static Layer jaw_;
static bool ready_ = false;

bool ready() { return ready_; }
const Layer* kittyBase() { return ready_ ? &kitty_ : nullptr; }
const Layer* skullBase() { return ready_ ? &skull_ : nullptr; }
const Layer* skullJaw() { return ready_ ? &jaw_ : nullptr; }

/* ------------------------------------------------------------------ */
/* helpers                                                             */
/* ------------------------------------------------------------------ */
static void blendRow(Gfx& g, int x0, int x1, int y, uint16_t over, float k) {
    for (int x = x0; x <= x1; x++) {
        uint16_t o = g.get(x, y);
        if (o == 0x0000) continue;
        g.px(x, y, gfx::mix(o, over, k));
    }
}

/* chrome rim contour around an ellipse */
static void rim(Gfx& g, int cx, int cy, int rx, int ry, uint16_t c, int thick = 1) {
    for (float a = 0; a < 360; a += 1.5f) {
        float rad = a * 0.01745329f;
        for (int t = 0; t < thick; t++) {
            float k = 1.0f + t * (1.5f / rx);
            g.px(cx + (int)(rx * k * cosf(rad)), cy + (int)(ry * k * sinf(rad)), c);
        }
    }
}

static void topArc(Gfx& g, int cx, int cy, int rx, int ry, uint16_t c) {
    for (float a = 195; a < 345; a += 2.0f) {
        float rad = a * 0.01745329f;
        g.px(cx + (int)(rx * cosf(rad)), cy + (int)(ry * sinf(rad)), c);
    }
}

/* ------------------------------------------------------------------ */
/* Chrome Kitty base: head + ears + bow + whiskers                     */
/* 176x148, head center (88, 78), head rx 76 ry 62                     */
/* ------------------------------------------------------------------ */
static void renderKitty() {
    static Gfx s;
    s.buf = kitty_.pix;
    s.w = kitty_.w;
    s.h = kitty_.h;
    s.clear(0x0000);
    const int CX = 88, CY = 78;

    /* ears: chrome gradient toward the tip + inner shadow */
    for (int y = CY - 66; y < CY - 34; y++) {
        float t = (float)(y - (CY - 66)) / 32.0f;
        uint16_t c = mix(lv565(0xEDEDED), lv565(0x8A8A8A), t);
        int span = (int)(20 * t);          /* triangle narrows downward */
        s.fillRect(CX - 58 + span, y, CX - 18 - span / 2, y, c);
        s.fillRect(CX + 18 + span / 2, y, CX + 58 - span, y, c);
    }
    s.fillTri(CX - 50, CY - 38, CX - 41, CY - 54, CX - 28, CY - 44, lv565(0x6E6E6E));
    s.fillTri(CX + 50, CY - 38, CX + 41, CY - 54, CX + 28, CY - 44, lv565(0x6E6E6E));

    /* head: vertical chrome gradient */
    s.ellipseGradient(CX, CY, 76, 62, lv565(0xFAFAFA), lv565(0x7E7E7E));
    rim(s, CX, CY, 76, 62, lv565(0x6A6A6A), 2);
    rim(s, CX, CY, 76, 62, lv565(0xB9B9B9), 1);

    /* polished specular bands */
    for (int y = CY - 44; y < CY - 18; y++) {
        float f = 1.0f - fabsf((y - (CY - 44)) / 26.0f - 0.35f);
        if (f > 0) blendRow(s, CX - 62, CX + 62, y, lv565(0xFFFFFF), f * 0.5f);
    }
    blendRow(s, CX - 56, CX + 56, CY - 6, lv565(0xFFFFFF), 0.30f);
    blendRow(s, CX - 58, CX + 58, CY - 7, lv565(0xFFFFFF), 0.18f);
    for (int y = CY + 30; y < CY + 44; y++) {
        float f = 1.0f - fabsf((y - (CY + 30)) / 14.0f - 0.4f);
        if (f > 0) blendRow(s, CX - 46, CX + 46, y, lv565(0xD8D8D8), f * 0.22f);
    }
    /* window-reflection glint */
    s.fillEllipse(CX - 34, CY - 38, 10, 5, lv565(0xFFFFFF));
    s.fillEllipse(CX - 44, CY - 46, 4, 2, lv565(0xFFFFFF));
    /* cheek shading */
    s.fillEllipse(CX - 42, CY + 18, 15, 8, lv565(0xD4D4D4));
    s.fillEllipse(CX + 42, CY + 18, 15, 8, lv565(0xD4D4D4));

    /* whiskers: 3 per side, dark core fading toward the tips */
    for (int i = -1; i <= 1; i++) {
        int y0 = CY + 10 + i * 9;
        int y1 = CY + 2 + i * 13;
        for (int side = -1; side <= 1; side += 2) {
            int x0 = CX + side * 28;
            int x1 = CX + side * 86;   /* whiskers extend past the head edge */
            for (int seg = 0; seg < 3; seg++) {
                float t0 = seg / 3.0f, t1 = (seg + 1) / 3.0f;
                int ax = x0 + (int)((x1 - x0) * t0);
                int bx = x0 + (int)((x1 - x0) * t1);
                int ay = y0 + (int)((y1 - y0) * t0);
                int by = y0 + (int)((y1 - y0) * t1);
                uint16_t c = mix(lv565(0x141414), lv565(0x585858), t1);
                s.thickLine(ax, ay, bx, by, 1, c);
            }
        }
    }

    /* bow: chrome wings + knot + stitching, on the left ear side */
    int bx = CX - 58, by = CY - 46;
    s.fillEllipse(bx + 10, by + 8, 14, 7, lv565(0xA8A8A8));   /* shadow on head */
    for (int y = by - 12; y <= by + 10; y++) {
        float t = (float)(y - (by - 12)) / 22.0f;
        uint16_t cl = mix(lv565(0xE8E8E8), lv565(0x8A8A8A), t);
        uint16_t cr = mix(lv565(0xB6B6B6), lv565(0x6E6E6E), t);
        s.fillRect(bx - 24, y, bx - 6, y, cl);
        s.fillRect(bx + 6, y, bx + 24, y, cr);
    }
    s.thickLine(bx - 24, by - 12, bx - 6, by - 14, 1, lv565(0x4A4A4A));
    s.thickLine(bx - 24, by + 10, bx - 6, by + 12, 1, lv565(0x4A4A4A));
    s.thickLine(bx + 24, by - 12, bx + 6, by - 14, 1, lv565(0x4A4A4A));
    s.thickLine(bx + 24, by + 10, bx + 6, by + 12, 1, lv565(0x4A4A4A));
    for (int k = 0; k < 3; k++) {
        s.fillRect(bx - 20 + k * 6, by - 6, bx - 18 + k * 6, by - 2, lv565(0x3A3A3A));
        s.fillRect(bx + 8 + k * 6, by - 6, bx + 10 + k * 6, by - 2, lv565(0x3A3A3A));
    }
    for (int dy = -8; dy <= 8; dy++)
        for (int dx = -8; dx <= 8; dx++) {
            float d = sqrtf((float)(dx * dx + dy * dy)) / 8.0f;
            if (d <= 1.0f) s.px(bx + dx, by + dy, mix(lv565(0xFCFCFC), lv565(0x787878), d));
        }
    s.fillCircle(bx - 3, by - 3, 2, lv565(0xFFFFFF));
}

/* ------------------------------------------------------------------ */
/* Cyber Skull base: cranium with panel details + upper teeth          */
/* 150x118, dome center (75, 56)                                       */
/* ------------------------------------------------------------------ */
static void renderSkull() {
    static Gfx s;
    s.buf = skull_.pix;
    s.w = skull_.w;
    s.h = skull_.h;
    s.clear(0x0000);
    const int CX = 75, CY = 56;

    /* dome */
    s.ellipseGradient(CX, CY, 70, 56, lv565(0xEDEDED), lv565(0x828282));
    rim(s, CX, CY, 70, 56, lv565(0x5A5A5A), 2);
    rim(s, CX, CY, 70, 56, lv565(0xC8C8C8), 1);
    for (int y = CY - 40; y < CY - 16; y++) {
        float f = 1.0f - fabsf((y - (CY - 40)) / 24.0f - 0.4f);
        if (f > 0) blendRow(s, CX - 56, CX + 56, y, lv565(0xFFFFFF), f * 0.45f);
    }
    s.fillEllipse(CX - 30, CY - 34, 9, 4, lv565(0xFFFFFF));

    /* engraved panel grooves: dark line + light underline */
    s.arc(CX, CY, 46, 200, 340, 1, lv565(0x585858));
    s.arc(CX, CY + 1, 46, 200, 340, 1, lv565(0xF0F0F0));
    s.arc(CX, CY, 34, 210, 330, 1, lv565(0x585858));
    s.arc(CX, CY + 1, 34, 210, 330, 1, lv565(0xEDEDED));

    /* rivets */
    const int rivets[4][2] = {{CX - 54, CY - 14}, {CX - 54, CY + 12},
                              {CX + 54, CY - 14}, {CX + 54, CY + 12}};
    for (auto& r : rivets) {
        s.fillCircle(r[0], r[1], 3, lv565(0x585858));
        s.fillCircle(r[0], r[1], 2, lv565(0x8A8A8A));
        s.px(r[0] - 1, r[1] - 1, lv565(0xFFFFFF));
    }

    /* brow ridge */
    s.thickLine(CX - 36, CY - 22, CX + 36, CY - 22, 3, lv565(0x303030));
    s.thickLine(CX - 36, CY - 20, CX + 36, CY - 20, 1, lv565(0xE0E0E0));

    /* eye sockets with depth */
    s.fillEllipse(CX - 26, CY - 4, 17, 21, lv565(0x080808));
    s.fillEllipse(CX + 26, CY - 4, 17, 21, lv565(0x080808));
    s.fillEllipse(CX - 26, CY - 2, 13, 17, lv565(0x050505));
    s.fillEllipse(CX + 26, CY - 2, 13, 17, lv565(0x050505));
    topArc(s, CX - 26, CY - 4, 17, 21, lv565(0xE8E8E8));
    topArc(s, CX + 26, CY - 4, 17, 21, lv565(0xE8E8E8));

    /* nasal slot */
    s.fillTri(CX, CY + 2, CX - 7, CY + 20, CX + 7, CY + 20, lv565(0x0A0A0A));
    s.fillTri(CX, CY + 4, CX - 5, CY + 18, CX + 5, CY + 18, lv565(0x060606));

    /* cheek bolts */
    for (int side = -1; side <= 1; side += 2) {
        int x = CX + side * 40, y = CY + 22;
        s.fillCircle(x, y, 6, lv565(0x505050));
        s.fillCircle(x, y, 4, lv565(0x383838));
        s.fillCircle(x, y, 2, lv565(0x787878));
        s.px(x - 2, y - 2, lv565(0xFFFFFF));
    }

    /* upper jaw plate with teeth */
    int ty = CY + 34;
    s.fillRounded(CX - 34, ty - 4, CX + 34, ty + 12, 5, lv565(0xB4B4B4));
    s.thickLine(CX - 34, ty - 4, CX + 34, ty - 4, 1, lv565(0x2A2A2A));
    for (int i = 0; i < 5; i++) {
        int x0 = CX - 32 + i * 13;
        for (int y = ty; y < ty + 10; y++) {
            float t = (float)(y - ty) / 10.0f;
            uint16_t c = mix(lv565(0xF2F2F2), lv565(0x9A9A9A), t);
            s.fillRect(x0 + 1, y, x0 + 11, y, c);
        }
        s.fillRect(x0 + 11, ty, x0 + 12, ty + 9, lv565(0x101010));
    }
    /* jaw hinge pivots */
    s.fillCircle(CX - 38, ty + 2, 4, lv565(0x3C3C3C));
    s.fillCircle(CX + 38, ty + 2, 4, lv565(0x3C3C3C));
    s.px(CX - 40, ty, lv565(0xC8C8C8));
    s.px(CX + 36, ty, lv565(0xC8C8C8));
}

/* ------------------------------------------------------------------ */
/* Cyber Skull lower jaw (translates with guitar volume)               */
/* 104x48                                                              */
/* ------------------------------------------------------------------ */
static void renderJaw() {
    static Gfx s;
    s.buf = jaw_.pix;
    s.w = jaw_.w;
    s.h = jaw_.h;
    s.clear(0x0000);
    const int CXj = jaw_.w / 2;

    /* chin plate, trapezoid widening upward */
    for (int y = 12; y < jaw_.h; y++) {
        float t = (float)(y - 12) / (jaw_.h - 12);
        int half = 30 + (int)(t * 6);
        uint16_t c = mix(lv565(0xC0C0C0), lv565(0x6E6E6E), t);
        s.fillRect(CXj - half, y, CXj + half, y, c);
    }
    for (int y = 12; y < 18; y++)
        blendRow(s, CXj - 30, CXj + 30, y, lv565(0xFFFFFF), 0.5f);
    /* center emboss */
    s.fillEllipse(CXj, 30, 12, 8, lv565(0x9A9A9A));
    s.fillEllipse(CXj, 29, 10, 6, lv565(0xC4C4C4));
    /* lower teeth (rooted at the top edge of the sprite) */
    for (int i = 0; i < 5; i++) {
        int x0 = CXj - 30 + i * 12;
        for (int y = 0; y < 12; y++) {
            float t = (float)y / 12.0f;
            uint16_t c = mix(lv565(0xB8B8B8), lv565(0xF0F0F0), t);
            s.fillRect(x0 + 1, y, x0 + 10, y, c);
        }
        s.fillRect(x0 + 10, 0, x0 + 11, 11, lv565(0x101010));
    }
    /* hinge joints */
    s.fillCircle(CXj - 34, 8, 6, lv565(0x444444));
    s.fillCircle(CXj - 34, 8, 3, lv565(0x808080));
    s.fillCircle(CXj + 34, 8, 6, lv565(0x444444));
    s.fillCircle(CXj + 34, 8, 3, lv565(0x808080));
}

bool init() {
    if (ready_) return true;
    kitty_.w = 176;
    kitty_.h = 148;
    skull_.w = 150;
    skull_.h = 118;
    jaw_.w = 104;
    jaw_.h = 48;
    kitty_.pix = (uint16_t*)heap_caps_malloc(kitty_.w * kitty_.h * 2, MALLOC_CAP_SPIRAM);
    skull_.pix = (uint16_t*)heap_caps_malloc(skull_.w * skull_.h * 2, MALLOC_CAP_SPIRAM);
    jaw_.pix = (uint16_t*)heap_caps_malloc(jaw_.w * jaw_.h * 2, MALLOC_CAP_SPIRAM);
    if (!kitty_.pix || !skull_.pix || !jaw_.pix) {
        shutdown();
        return false;
    }
    memset(kitty_.pix, 0, kitty_.w * kitty_.h * 2);
    memset(skull_.pix, 0, skull_.w * skull_.h * 2);
    memset(jaw_.pix, 0, jaw_.w * jaw_.h * 2);
    renderKitty();
    renderSkull();
    renderJaw();
    ready_ = true;
    return true;
}

void shutdown() {
    if (kitty_.pix) {
        heap_caps_free(kitty_.pix);
        kitty_.pix = nullptr;
    }
    if (skull_.pix) {
        heap_caps_free(skull_.pix);
        skull_.pix = nullptr;
    }
    if (jaw_.pix) {
        heap_caps_free(jaw_.pix);
        jaw_.pix = nullptr;
    }
    ready_ = false;
}

void blitKey(gfx::Gfx& g, const Layer& l, int dx, int dy) {
    if (!l.pix) return;
    for (int y = 0; y < l.h; y++) {
        int ty = dy + y;
        if (ty < 0 || ty >= g.h) continue;
        const uint16_t* src = l.pix + (size_t)y * l.w;
        uint16_t* dst = g.buf + (size_t)ty * g.w;
        for (int x = 0; x < l.w; x++) {
            int tx = dx + x;
            if (tx < 0 || tx >= g.w) continue;
            uint16_t c = src[x];
            if (c != 0x0000) dst[tx] = c;
        }
    }
}

}  // namespace avatar_builtin
