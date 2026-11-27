/**
 * gfx: minimal software rasterizer shared by the boot splash, chrome
 * icon renderer and the Arcade canvas games. RGB565 buffers, any size.
 */
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <lvgl.h>

namespace gfx {

struct Gfx {
    uint16_t* buf = nullptr;
    int w = 0;
    int h = 0;

    void clear(uint16_t c) { if (buf) for (int i = 0; i < w * h; i++) buf[i] = c; }
    inline void px(int x, int y, uint16_t c) {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        buf[(size_t)y * w + x] = c;
    }
    inline uint16_t get(int x, int y) {
        if (x < 0 || y < 0 || x >= w || y >= h) return 0;
        return buf[(size_t)y * w + x];
    }
    void fillRect(int x0, int y0, int x1, int y1, uint16_t c);
    void fillRounded(int x0, int y0, int x1, int y1, int r, uint16_t c);
    void roundedBorder(int x0, int y0, int x1, int y1, int r, int thick, uint16_t c);
    void fillEllipse(int cx, int cy, int rx, int ry, uint16_t c);
    void ellipseGradient(int cx, int cy, int rx, int ry, uint16_t top, uint16_t bottom);
    void fillCircle(int cx, int cy, int r, uint16_t c);
    void fillTri(int ax, int ay, int bx, int by, int cx, int cy, uint16_t c);
    void thickLine(int x0, int y0, int x1, int y1, int width, uint16_t c);
    void vGradient(int x0, int y0, int x1, int y1, uint16_t top, uint16_t bottom);
    void hLineFade(int x0, int x1, int y, uint16_t center, uint16_t edge);
    /* polished-metal panel for canvas HUDs: vertical chrome gradient,
       1 px #E0E0E0 bevel on top/left, 1 px black shade on bottom/right */
    void bevelPanel(int x0, int y0, int x1, int y1, int r,
                    uint16_t top = 0, uint16_t bottom = 0);
    /* orbit / comet ring: brightness fades with angle distance behind head */
    void cometRing(int cx, int cy, int rx, int ry, float headAngle, int thick,
                   uint16_t bright, float trailRev = 0.8f);
    /* arc band from a0 to a1 degrees, fixed color */
    void arc(int cx, int cy, int r, float a0, float a1, int thick, uint16_t c);
    /* 5x7 bitmap font */
    int textWidth(const char* s, int scale = 1);
    void text(int x, int y, const char* s, uint16_t c, int scale = 1);
    void textRight(int rightX, int y, const char* s, uint16_t c, int scale = 1);
    void textCentered(int cx, int y, const char* s, uint16_t c, int scale = 1);
};

/* color mix: t = 0 -> a, t = 1 -> b (per-channel linear in 8-bit) */
uint16_t mix(uint16_t a, uint16_t b, float t);

/* lv_color_t -> raw rgb565 */
static inline uint16_t lv565(uint32_t hex888) { return lv_color_hex(hex888).full; }

}  // namespace gfx
