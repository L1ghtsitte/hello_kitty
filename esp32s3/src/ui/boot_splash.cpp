#include "boot_splash.h"
#include "gfx.h"
#include <Arduino.h>
#include "config.h"
#include <lvgl.h>
#include <esp_heap_caps.h>
#include <math.h>

namespace boot {

using gfx::Gfx;

static Gfx g;
static lv_obj_t* scr_ = nullptr;
static lv_obj_t* canvas_ = nullptr;
static uint16_t* buf_ = nullptr;
static lv_img_dsc_t dsc_;
static float progress_ = 0;      /* 0..100 currently shown */
static char stageLabel_[24] = "INIT";
static uint32_t t0_ = 0;

static const int CX = 120, CY = 128;

/* ------------------------------------------------------------------ */
/* Chrome Hello Kitty logo                                             */
/* ------------------------------------------------------------------ */
static void drawLogo(uint32_t now) {
    /* breathing scale */
    float breath = 1.0f + 0.02f * sinf(now * 0.0018f);

    /* head with vertical chrome gradient */
    int rx = (int)(68 * breath), ry = (int)(52 * breath);
    g.ellipseGradient(CX, CY, rx, ry, gfx::lv565(0xFAFAFA), gfx::lv565(0x8E8E8E));
    /* ears */
    g.fillTri(CX - 58, CY - 30, CX - 44, CY - 60, CX - 18, CY - 42, gfx::lv565(0xE4E4E4));
    g.fillTri(CX + 58, CY - 30, CX + 44, CY - 60, CX + 18, CY - 42, gfx::lv565(0xE4E4E4));
    g.fillTri(CX - 50, CY - 34, CX - 44, CY - 50, CX - 30, CY - 40, gfx::lv565(0x707070));
    g.fillTri(CX + 50, CY - 34, CX + 44, CY - 50, CX + 30, CY - 40, gfx::lv565(0x707070));

    /* horizontal metal glint across the head */
    for (int y = CY - 40; y < CY - 18; y++) {
        int dy = y - (CY - 40);
        float f = 1.0f - fabsf(dy / 22.0f - 0.35f);
        if (f <= 0) continue;
        for (int x = CX - 60; x <= CX + 60; x++) {
            uint16_t o = g.get(x, y);
            if (o == 0x0000) continue;
            g.px(x, y, gfx::mix(o, gfx::lv565(0xFFFFFF), f * 0.45f));
        }
    }

    /* eyes */
    g.fillEllipse(CX - 28, CY - 2, 8, 11, gfx::lv565(0x050505));
    g.fillEllipse(CX + 28, CY - 2, 8, 11, gfx::lv565(0x050505));
    /* eye glints */
    g.fillCircle(CX - 30, CY - 6, 2, gfx::lv565(0xD0D0D0));
    g.fillCircle(CX + 26, CY - 6, 2, gfx::lv565(0xD0D0D0));
    /* nose */
    g.fillEllipse(CX, CY + 12, 6, 4, gfx::lv565(0x585858));
    /* mouth */
    g.thickLine(CX - 2, CY + 22, CX - 8, CY + 26, 2, gfx::lv565(0x101010));
    g.thickLine(CX + 2, CY + 22, CX + 8, CY + 26, 2, gfx::lv565(0x101010));
    /* whiskers */
    for (int i = -1; i <= 1; i++) {
        g.thickLine(CX - 26, CY + 10 + i * 8, CX - 62, CY + 4 + i * 12, 1, gfx::lv565(0x181818));
        g.thickLine(CX + 26, CY + 10 + i * 8, CX + 62, CY + 4 + i * 12, 1, gfx::lv565(0x181818));
    }

    /* chrome bow on the left ear side */
    float shine = 0.5f + 0.5f * sinf(now * 0.002f);
    g.fillTri(CX - 78, CY - 46, CX - 62, CY - 60, CX - 58, CY - 36,
              gfx::mix(gfx::lv565(0xC8C8C8), gfx::lv565(0xFFFFFF), shine * 0.6f));
    g.fillTri(CX - 40, CY - 46, CX - 54, CY - 60, CX - 58, CY - 36, gfx::lv565(0xB0B0B0));
    g.fillCircle(CX - 58, CY - 46, 6, gfx::lv565(0xE8E8E8));
    g.fillCircle(CX - 58, CY - 46, 3, gfx::lv565(0x808080));
}

/* ------------------------------------------------------------------ */
/* Frame                                                               */
/* ------------------------------------------------------------------ */
static void drawFrame(uint32_t now, float bootSpeed) {
    g.clear(gfx::lv565(0x000000));

    /* faint top vignette */
    for (int y = 0; y < 40; y++) {
        uint16_t c = gfx::mix(gfx::lv565(0x000000), gfx::lv565(0x1C1C1C), 1.0f - y / 40.0f);
        g.fillRect(0, y, TFT_HOR_RES - 1, y, c);
    }

    /* orbital comet rings: outer fast, inner counter-rotating on high speed */
    float a1 = now * 0.004f * bootSpeed;
    g.cometRing(CX, CY, 96, 38, a1, 3, gfx::lv565(0xFFFFFF), 0.65f);
    g.cometRing(CX, CY, 96, 38, a1 + (float)M_PI, 2, gfx::lv565(0x909090), 0.45f);
    if (bootSpeed > 1.5f) {
        float a2 = -now * 0.006f;
        g.cometRing(CX, CY, 108, 44, a2, 2, gfx::lv565(0xC8C8C8), 0.5f);
    }

    drawLogo(now);

    g.textCentered(CX, 214, "HELLO KITTY", gfx::lv565(0xFFFFFF), 2);
    g.textCentered(CX, 234, "CHROME EDITION", gfx::lv565(0xA0A0A0), 1);
    g.textCentered(CX, 250, "GUITAROS v" GUITAROS_VERSION, gfx::lv565(0x606060), 1);

    /* progress bar */
    g.textCentered(CX, 274, stageLabel_, gfx::lv565(0x8C8C8C), 1);
    int bx = 30, by = 286, bw = 180, bh = 8;
    g.roundedBorder(bx, by, bx + bw, by + bh, 4, 1, gfx::lv565(0x8C8C8C));
    g.fillRounded(bx + 2, by + 2, bx + bw - 2, by + bh - 2, 3, gfx::lv565(0x141414));
    int fill = (int)((bw - 4) * progress_ / 100.0f);
    if (fill > 0) {
        for (int x = bx + 2; x < bx + 2 + fill; x++) {
            float t = (float)(x - bx) / bw;
            uint16_t c = gfx::mix(gfx::lv565(0xC8C8C8), gfx::lv565(0xFFFFFF), t);
            g.fillRect(x, by + 2, x, by + bh - 2, c);
        }
    }

    lv_obj_invalidate(canvas_);
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */
static void pumpFor(uint32_t ms, float bootSpeed) {
    uint32_t start = millis();
    while (millis() - start < ms) {
        drawFrame(millis(), bootSpeed);
        uint32_t frameStart = millis();
        lv_timer_handler();
        uint32_t spent = millis() - frameStart;
        delay(spent < 33 ? 33 - spent : 1);   /* ~30 FPS boot animation */
    }
}

bool begin() {
    buf_ = (uint16_t*)heap_caps_malloc(TFT_HOR_RES * TFT_VER_RES * 2, MALLOC_CAP_SPIRAM);
    if (!buf_) buf_ = (uint16_t*)malloc(TFT_HOR_RES * TFT_VER_RES * 2);
    if (!buf_) return false;
    g.buf = buf_;
    g.w = TFT_HOR_RES;
    g.h = TFT_VER_RES;
    g.clear(gfx::lv565(0x000000));

    dsc_.header.always_zero = 0;
    dsc_.header.reserved = 0;
    dsc_.header.w = TFT_HOR_RES;
    dsc_.header.h = TFT_VER_RES;
    dsc_.header.cf = LV_IMG_CF_TRUE_COLOR;
    dsc_.data_size = TFT_HOR_RES * TFT_VER_RES * 2;
    dsc_.data = (const uint8_t*)buf_;

    scr_ = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(scr_, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(scr_, 0, 0);
    canvas_ = lv_canvas_create(scr_);
    lv_canvas_set_buffer(canvas_, buf_, TFT_HOR_RES, TFT_VER_RES, LV_IMG_CF_TRUE_COLOR);
    lv_obj_align(canvas_, LV_ALIGN_TOP_MID, 0, 0);
    t0_ = millis();
    lv_scr_load(scr_);
    drawFrame(millis(), 1.0f);
    lv_timer_handler();
    return true;
}

void stage(const char* label, uint8_t pct, uint32_t ms) {
    if (label && label[0]) {
        strncpy(stageLabel_, label, sizeof(stageLabel_) - 1);
        stageLabel_[sizeof(stageLabel_) - 1] = 0;
    }
    float target = pct;
    /* animate progress smoothly to the target across the stage duration */
    float from = progress_;
    uint32_t start = millis();
    while (millis() - start < ms) {
        float t = (float)(millis() - start) / ms;
        progress_ = from + (target - from) * t;
        drawFrame(millis(), 1.0f);
        uint32_t frameStart = millis();
        lv_timer_handler();
        uint32_t spent = millis() - frameStart;
        delay(spent < 33 ? 33 - spent : 1);
    }
    progress_ = target;
}

void finish(uint32_t ms) {
    pumpFor(ms, 3.0f);   /* rings spin up for the outro */
}

void shutdown() {
    if (canvas_ && lv_obj_is_valid(canvas_)) {
        lv_canvas_set_buffer(canvas_, nullptr, 1, 1, LV_IMG_CF_TRUE_COLOR);
    }
    if (scr_ && lv_obj_is_valid(scr_)) lv_obj_del(scr_);
    scr_ = nullptr;
    canvas_ = nullptr;
    if (buf_) {
        heap_caps_free(buf_);
        buf_ = nullptr;
    }
    g.buf = nullptr;
}

}  // namespace boot
