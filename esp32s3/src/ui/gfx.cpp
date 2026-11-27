#include "gfx.h"

namespace gfx {

/* ------------------------------------------------------------------ */
/* Color helpers                                                       */
/* ------------------------------------------------------------------ */
uint16_t mix(uint16_t a, uint16_t b, float t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    int ar = (a >> 8) & 0xF8, ag = (a >> 3) & 0xFC, ab = (a << 3) & 0xF8;
    int br = (b >> 8) & 0xF8, bg = (b >> 3) & 0xFC, bb = (b << 3) & 0xF8;
    ar += (int)((br - ar) * t);
    ag += (int)((bg - ag) * t);
    ab += (int)((bb - ab) * t);
    return (uint16_t)(((ar & 0xF8) << 8) | ((ag & 0xFC) << 3) | (ab >> 3));
}

/* ------------------------------------------------------------------ */
/* Shapes                                                              */
/* ------------------------------------------------------------------ */
void Gfx::fillRect(int x0, int y0, int x1, int y1, uint16_t c) {
    if (!buf) return;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= w) x1 = w - 1;
    if (y1 >= h) y1 = h - 1;
    for (int y = y0; y <= y1; y++) {
        uint16_t* row = buf + (size_t)y * w;
        for (int x = x0; x <= x1; x++) row[x] = c;
    }
}

/* chord inset of a rounded-rect row (distance from edge due to corner) */
static inline int roundedInset(int y, int top, int bottom, int r) {
    int fromTop = y - top;
    int fromBottom = bottom - y;
    int d = fromTop < fromBottom ? fromTop : fromBottom;
    if (d >= r) return 0;
    if (d < 0) return r;
    int s = r * r - d * d;
    return r - (int)sqrtf((float)(s > 0 ? s : 0));
}

void Gfx::fillRounded(int x0, int y0, int x1, int y1, int r, uint16_t c) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (r > (x1 - x0) / 2) r = (x1 - x0) / 2;
    if (r > (y1 - y0) / 2) r = (y1 - y0) / 2;
    for (int y = y0; y <= y1; y++) {
        int ins = roundedInset(y, y0, y1, r);
        fillRect(x0 + ins, y, x1 - ins, y, c);
    }
}

void Gfx::roundedBorder(int x0, int y0, int x1, int y1, int r, int thick, uint16_t c) {
    if (thick < 1) thick = 1;
    if (r > (x1 - x0) / 2) r = (x1 - x0) / 2;
    if (r > (y1 - y0) / 2) r = (y1 - y0) / 2;
    int ri = r - thick > 0 ? r - thick : 1;
    for (int y = y0; y <= y1; y++) {
        int o = roundedInset(y, y0, y1, r);
        int i = roundedInset(y, y0 + thick, y1 - thick, ri);
        if (i < o) i = o;
        int l0 = x0 + o, l1 = x0 + i - 1;
        int r0 = x1 - i + 1, r1 = x1 - o;
        if (l1 >= l0) fillRect(l0, y, l1, y, c);
        if (r1 >= r0) fillRect(r0, y, r1, y, c);
    }
}

void Gfx::fillEllipse(int cx, int cy, int rx, int ry, uint16_t c) {
    if (rx <= 0 || ry <= 0) return;
    for (int dy = -ry; dy <= ry; dy++) {
        float ty = (float)dy / ry;
        int half = (int)(rx * sqrtf(fmaxf(0.0f, 1.0f - ty * ty)));
        fillRect(cx - half, cy + dy, cx + half, cy + dy, c);
    }
}

void Gfx::ellipseGradient(int cx, int cy, int rx, int ry, uint16_t top, uint16_t bottom) {
    if (rx <= 0 || ry <= 0) return;
    for (int dy = -ry; dy <= ry; dy++) {
        float ty = (float)(dy + ry) / (float)(2 * ry);
        uint16_t c = mix(top, bottom, ty);
        float ty2 = (float)dy / ry;
        int half = (int)(rx * sqrtf(fmaxf(0.0f, 1.0f - ty2 * ty2)));
        if (half <= 0) continue;
        fillRect(cx - half, cy + dy, cx + half, cy + dy, c);
    }
}

void Gfx::fillCircle(int cx, int cy, int r, uint16_t c) {
    fillEllipse(cx, cy, r, r, c);
}

void Gfx::fillTri(int ax, int ay, int bx, int by, int cx, int cy, uint16_t c) {
    int minx = ax < bx ? (ax < cx ? ax : cx) : (bx < cx ? bx : cx);
    int maxx = ax > bx ? (ax > cx ? ax : cx) : (bx > cx ? bx : cx);
    int miny = ay < by ? (ay < cy ? ay : cy) : (by < cy ? by : cy);
    int maxy = ay > by ? (ay > cy ? ay : cy) : (by > cy ? by : cy);
    for (int y = miny; y <= maxy; y++) {
        for (int x = minx; x <= maxx; x++) {
            float l1 = (float)(x - bx) * (ay - by) - (ax - bx) * (float)(y - by);
            float l2 = (float)(x - cx) * (by - cy) - (bx - cx) * (float)(y - cy);
            float l3 = (float)(x - ax) * (cy - ay) - (cx - ax) * (float)(y - ay);
            if ((l1 >= 0 && l2 >= 0 && l3 >= 0) || (l1 <= 0 && l2 <= 0 && l3 <= 0))
                px(x, y, c);
        }
    }
}

void Gfx::thickLine(int x0, int y0, int x1, int y1, int width, uint16_t c) {
    int dx = x1 - x0, dy = y1 - y0;
    int steps = (abs(dx) > abs(dy) ? abs(dx) : abs(dy)) + 1;
    int r = width / 2;
    for (int i = 0; i <= steps; i++) {
        float t = (float)i / steps;
        int x = x0 + (int)(dx * t);
        int y = y0 + (int)(dy * t);
        if (r <= 0) px(x, y, c);
        else fillCircle(x, y, r, c);
    }
}

void Gfx::vGradient(int x0, int y0, int x1, int y1, uint16_t top, uint16_t bottom) {
    int hh = y1 - y0;
    if (hh <= 0) return;
    for (int y = y0; y <= y1; y++) {
        float t = (float)(y - y0) / hh;
        fillRect(x0, y, x1, y, mix(top, bottom, t));
    }
}

void Gfx::hLineFade(int x0, int x1, int y, uint16_t center, uint16_t edge) {
    int ww = x1 - x0;
    if (ww <= 0) return;
    for (int x = x0; x <= x1; x++) {
        float t = fabsf((float)(x - x0) / ww - 0.5f) * 2.0f;
        px(x, y, mix(center, edge, t));
    }
}

void Gfx::bevelPanel(int x0, int y0, int x1, int y1, int r, uint16_t top, uint16_t bottom) {
    if (x1 <= x0 || y1 <= y0) return;
    if (top == 0) top = lv565(0x2A2A2A);
    if (bottom == 0) bottom = lv565(0x1A1A1A);
    vGradient(x0, y0, x1, y1, top, bottom);
    int r2 = r < 2 ? 2 : r;
    /* light bevel: top + left */
    uint16_t lite = mix(lv565(0xE0E0E0), top, 0.45f);
    fillRect(x0 + r2, y0, x1 - r2, y0, lite);
    fillRect(x0, y0 + r2, x0, y1 - r2, mix(lv565(0xE0E0E0), top, 0.62f));
    /* dark bevel: bottom + right */
    uint16_t dark = mix(lv565(0x000000), bottom, 0.5f);
    fillRect(x0 + r2, y1, x1 - r2, y1, dark);
    fillRect(x1, y0 + r2, x1, y1 - r2, dark);
    /* chrome cap glint one row below the top bevel */
    int capY = y0 + 1;
    int ww = x1 - x0 - 2 * r2;
    if (ww > 0) {
        for (int x = x0 + r2; x <= x1 - r2; x++) {
            float t = (float)(x - x0 - r2) / ww;
            uint16_t o = get(x, capY);
            px(x, capY, mix(o, mix(lv565(0xC0C0C0), lv565(0x2A2A2A), t), 0.55f));
        }
    }
}

void Gfx::cometRing(int cx, int cy, int rx, int ry, float headAngle, int thick,
                    uint16_t bright, float trailRev) {
    if (!buf || rx <= 0 || ry <= 0) return;
    float base = (rx < ry ? rx : ry);
    for (float a = 0; a < 360.0f; a += 1.5f) {
        float rad = a * 0.01745329f;
        /* angular distance behind the comet head, normalized 0..1 over trail */
        float d = headAngle - rad;
        while (d < 0) d += 2 * M_PI;
        while (d > 2 * M_PI) d -= 2 * M_PI;
        float f = 1.0f - d / (trailRev * 2 * M_PI);
        if (f <= 0.02f) continue;
        if (f > 1) f = 1;
        uint16_t c = mix(0x101010, bright, f * f);
        for (int t = 0; t < thick; t++) {
            float k = 1.0f + (t - (thick - 1) * 0.5f) * (2.0f / base);
            int x = cx + (int)(rx * k * cosf(rad));
            int y = cy + (int)(ry * k * sinf(rad));
            px(x, y, c);
        }
    }
}

void Gfx::arc(int cx, int cy, int r, float a0, float a1, int thick, uint16_t c) {
    if (a1 < a0) a1 = a0;
    float base = r;
    for (float a = a0; a <= a1; a += 1.5f) {
        float rad = a * 0.01745329f;
        for (int t = 0; t < thick; t++) {
            float rr = r + (t - (thick - 1) * 0.5f) * (2.0f / base);
            int x = cx + (int)(rr * cosf(rad));
            int y = cy + (int)(rr * sinf(rad));
            px(x, y, c);
        }
    }
}

/* ------------------------------------------------------------------ */
/* 5x7 classic GLCD font (public domain), chars 0x20..0x7E             */
/* ------------------------------------------------------------------ */
static const uint8_t FONT5X7[95][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},
    {0x14,0x7F,0x14,0x7F,0x14},{0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},
    {0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},{0x00,0x1C,0x22,0x41,0x00},
    {0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},
    {0x20,0x10,0x08,0x04,0x02},{0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},
    {0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},
    {0x00,0x56,0x36,0x00,0x00},{0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},
    {0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},{0x32,0x49,0x79,0x41,0x3E},
    {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},
    {0x3E,0x41,0x49,0x49,0x7A},{0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},
    {0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},
    {0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},
    {0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,0x08,0x14,0x63},
    {0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},{0x00,0x7F,0x41,0x41,0x00},
    {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x7F,0x00},{0x04,0x02,0x01,0x02,0x04},
    {0x40,0x40,0x40,0x40,0x40},{0x00,0x01,0x02,0x04,0x00},{0x20,0x54,0x54,0x54,0x78},
    {0x7F,0x48,0x44,0x44,0x38},{0x38,0x44,0x44,0x44,0x20},{0x38,0x44,0x44,0x48,0x7F},
    {0x38,0x54,0x54,0x54,0x18},{0x08,0x7E,0x09,0x01,0x02},{0x0C,0x52,0x52,0x52,0x3E},
    {0x7F,0x08,0x04,0x04,0x78},{0x00,0x44,0x7D,0x40,0x00},{0x20,0x40,0x44,0x3D,0x00},
    {0x7F,0x10,0x28,0x44,0x00},{0x00,0x41,0x7F,0x40,0x00},{0x7C,0x04,0x18,0x04,0x78},
    {0x7C,0x08,0x04,0x04,0x78},{0x38,0x44,0x44,0x44,0x38},{0x7C,0x14,0x14,0x14,0x08},
    {0x08,0x14,0x14,0x18,0x7C},{0x7C,0x08,0x04,0x04,0x08},{0x48,0x54,0x54,0x54,0x20},
    {0x04,0x3F,0x44,0x40,0x20},{0x3C,0x40,0x40,0x20,0x7C},{0x1C,0x20,0x40,0x20,0x1C},
    {0x3C,0x40,0x30,0x40,0x3C},{0x44,0x28,0x10,0x28,0x44},{0x0C,0x50,0x50,0x50,0x3C},
    {0x44,0x64,0x54,0x4C,0x44},{0x00,0x08,0x36,0x41,0x00},{0x00,0x00,0x7F,0x00,0x00},
    {0x00,0x41,0x36,0x08,0x00},{0x08,0x08,0x2A,0x1C,0x08}
};

int Gfx::textWidth(const char* s, int scale) {
    if (scale < 1) scale = 1;
    int n = 0;
    for (const char* p = s; *p; p++) n++;
    return n * 6 * scale;
}

void Gfx::text(int x, int y, const char* s, uint16_t c, int scale) {
    if (!buf || scale < 1) return;
    for (const char* p = s; *p; p++, x += 6 * scale) {
        char ch = *p;
        if (ch < 0x20 || ch > 0x7E) ch = '?';
        const uint8_t* g = FONT5X7[ch - 0x20];
        for (int col = 0; col < 5; col++) {
            uint8_t bits = g[col];
            for (int row = 0; row < 7; row++) {
                if (bits & (1u << row)) {
                    if (scale == 1) px(x + col, y + row, c);
                    else fillRect(x + col * scale, y + row * scale,
                                  x + col * scale + scale - 1,
                                  y + row * scale + scale - 1, c);
                }
            }
        }
    }
}

void Gfx::textRight(int rightX, int y, const char* s, uint16_t c, int scale) {
    text(rightX - textWidth(s, scale), y, s, c, scale);
}

void Gfx::textCentered(int cx, int y, const char* s, uint16_t c, int scale) {
    text(cx - textWidth(s, scale) / 2, y, s, c, scale);
}

}  // namespace gfx
