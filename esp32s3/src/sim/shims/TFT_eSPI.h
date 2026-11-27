#pragma once
#include <stdint.h>
/* Simulator display sink: sim_main wires the framebuffer before ui::begin() */
extern uint16_t* g_simFB;            /* 240 x 320 RGB565, owned by sim_main */
extern bool g_simDirty;              /* set after each pushColors batch */
class TFT_eSPI {
public:
    void init() {}
    void setRotation(int r) { (void)r; }
    void fillScreen(uint32_t c) {
        if (!g_simFB) return;
        for (int i = 0; i < 240 * 320; i++) g_simFB[i] = (uint16_t)c;
        g_simDirty = true;
    }
    void setAddrWindow(int x, int y, int w, int h) {
        ax_ = x; ay_ = y; aw_ = w; ah_ = h;
    }
    void pushColors(uint16_t* p, uint32_t n, bool swap) {
        if (!g_simFB) return;
        int x = ax_, y = ay_;
        for (uint32_t i = 0; i < n; i++) {
            uint16_t v = p[i];
            if (swap) v = (uint16_t)((v << 8) | (v >> 8));
            g_simFB[y * 240 + x] = v;
            if (++x >= ax_ + aw_) { x = ax_; if (++y >= ay_ + ah_) y = ay_; }
        }
        g_simDirty = true;
    }
private:
    int ax_ = 0, ay_ = 0, aw_ = 0, ah_ = 0;
};
