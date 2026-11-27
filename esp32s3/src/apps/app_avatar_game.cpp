#include "app_avatar_game.h"
#include "ui_desktop.h"
#include "storage_manager.h"
#include "guitar_dsp.h"
#include "audio_engine.h"
#include "controls.h"
#include "led_fx.h"
#include "battery_monitor.h"
#include <ArduinoJson.h>
#include <esp_heap_caps.h>
#include <math.h>

using namespace ui;

/* ================================================================== */
/* Types and module state                                              */
/* ================================================================== */
enum AvState : uint8_t { ST_IDLE = 0, ST_SMILE, ST_RAGE, ST_SOLO, ST_SLEEP, ST_STROBE, ST_COUNT };
static const char* STATE_KEYS[ST_COUNT] = { "idle", "smile", "rage", "solo", "sleep", "strobe" };
static const char* STATE_NAMES[ST_COUNT] = { "IDLE", "PLAY", "RAGE", "SOLO", "ZZZ", "STROBE" };

enum CharStyle : uint8_t { CH_KITTY = 0, CH_SKULL, CH_BONGO };

struct AvatarProfile {
    String dir;
    String name;
    uint8_t fps = 24;
    bool hasJson = false;
    std::vector<String> frames[ST_COUNT];
};

static std::vector<AvatarProfile> profiles_;
static int curProfile_ = -1;
static CharStyle style_ = CH_KITTY;

static lv_obj_t* scr_ = nullptr;
static lv_obj_t* img_ = nullptr;
static lv_obj_t* lblState_ = nullptr;
static lv_obj_t* lblScore_ = nullptr;
static lv_obj_t* lblCombo_ = nullptr;
static lv_obj_t* lblBpm_ = nullptr;
static lv_obj_t* lblBest_ = nullptr;
static lv_obj_t* barOver_ = nullptr;
static lv_timer_t* tick_ = nullptr;

static uint16_t* workBuf_ = nullptr;
static uint16_t* frameBuf_ = nullptr;

static volatile uint32_t frameReqSeq_ = 0;
static volatile uint32_t frameDoneSeq_ = 0;
static String frameReqPath_;
static SemaphoreHandle_t frameMutex_ = nullptr;
static TaskHandle_t loaderTask_ = nullptr;
static volatile bool loaderRun_ = false;

static AvState state_ = ST_IDLE;
static uint32_t stateSince_ = 0;
static uint32_t lastPlayMs_ = 0;
static uint32_t consumedSeq_ = 0;
static int frameIdx_ = 0;
static uint32_t lastFrameMs_ = 0;

/* game */
static bool gameOn_ = false;
static long score_ = 0;
static int best_ = 0;
static int combo_ = 0;
static uint32_t lastComboOnset_ = 0;
static float overdrive_ = 0;
static uint32_t explodeUntil_ = 0;
static uint32_t streakPoints_ = 0;
static uint16_t perfectHits_ = 0;
static uint16_t missHits_ = 0;

static lv_img_dsc_t avatarDsc_;

/* ================================================================== */
/* Pixel primitives                                                    */
/* ================================================================== */
static const uint16_t C_BG    = lv_color_hex(0x0b0b14).full;
static const uint16_t C_WHITE = lv_color_hex(0xfafaff).full;
static const uint16_t C_PINK  = lv_color_hex(0xff5fa2).full;
static const uint16_t C_PINKD = lv_color_hex(0xd13f7f).full;
static const uint16_t C_BLACK = lv_color_hex(0x11101a).full;
static const uint16_t C_RED   = lv_color_hex(0xff3b30).full;
static const uint16_t C_YELL  = lv_color_hex(0xffd644).full;
static const uint16_t C_CYAN  = lv_color_hex(0x37e6ff).full;
static const uint16_t C_ORNG  = lv_color_hex(0xff8a1f).full;
static const uint16_t C_GRAY  = lv_color_hex(0xb9b9cf).full;
static const uint16_t C_BROWN = lv_color_hex(0x8a5a2b).full;

static inline void px(uint16_t* b, int x, int y, uint16_t c) {
    if (x < 0 || y < 0 || x >= 240 || y >= 240) return;
    b[y * 240 + x] = c;
}

static void fillRect(uint16_t* b, int x0, int y0, int x1, int y1, uint16_t c) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            px(b, x, y, c);
}

static void fillEllipse(uint16_t* b, int cx, int cy, int rx, int ry, uint16_t c) {
    if (rx <= 0 || ry <= 0) return;
    for (int dy = -ry; dy <= ry; dy++) {
        float ty = (float)dy / ry;
        int half = (int)(rx * sqrtf(fmaxf(0.0f, 1.0f - ty * ty)));
        for (int x = cx - half; x <= cx + half; x++)
            px(b, x, cy + dy, c);
    }
}

static void fillCircle(uint16_t* b, int cx, int cy, int r, uint16_t c) {
    fillEllipse(b, cx, cy, r, r, c);
}

static void thickLine(uint16_t* b, int x0, int y0, int x1, int y1, int w, uint16_t c) {
    int dx = x1 - x0, dy = y1 - y0;
    int steps = (abs(dx) > abs(dy) ? abs(dx) : abs(dy)) + 1;
    for (int i = 0; i <= steps; i++) {
        float t = (float)i / steps;
        int x = x0 + (int)(dx * t);
        int y = y0 + (int)(dy * t);
        fillCircle(b, x, y, w / 2, c);
    }
}

static void fillTri(uint16_t* b, int ax, int ay, int bx, int by, int cx, int cy, uint16_t c) {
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
                px(b, x, y, c);
        }
    }
}

static void glowRing(uint16_t* b, int cx, int cy, int r0, int r1, uint16_t c) {
    for (int r = r0; r <= r1; r++) {
        for (int a = 0; a < 360; a += 4) {
            int x = cx + (int)(r * cosf(a * 0.01745f));
            int y = cy + (int)(r * sinf(a * 0.01745f));
            px(b, x, y, c);
        }
    }
}

/* ================================================================== */
/* Animated FX: fire, lightning, Zzz, lasers, glitch                   */
/* ================================================================== */
struct Particle { float x, y, vx, vy, life; };
static Particle fire_[14];

static void resetFire() {
    for (int i = 0; i < 14; i++) {
        fire_[i].x = 30 + (i % 2) * 180 + (esp_random() % 30 - 15);
        fire_[i].y = 200 + esp_random() % 40;
        fire_[i].vy = -(0.6f + (esp_random() % 100) / 100.0f);
        fire_[i].vx = ((esp_random() % 20) - 10) / 30.0f;
        fire_[i].life = 0.4f + (esp_random() % 60) / 100.0f;
    }
}

static void drawFire(uint16_t* b, uint32_t now) {
    static uint32_t lastT = 0;
    float dt = (lastT && now > lastT) ? (now - lastT) : 33;
    lastT = now;
    for (int i = 0; i < 14; i++) {
        Particle& p = fire_[i];
        p.y += p.vy * dt * 0.06f;
        p.x += p.vx * dt * 0.06f;
        p.life -= dt * 0.0012f;
        if (p.life <= 0 || p.y < 40) {
            p.x = 30 + (i % 2) * 180 + (esp_random() % 30 - 15);
            p.y = 200;
            p.life = 0.5f + (esp_random() % 50) / 100.0f;
        }
        uint16_t c = p.life > 0.7f ? C_YELL : (p.life > 0.4f ? C_ORNG : C_RED);
        fillCircle(b, (int)p.x, (int)p.y, 3 + (int)(p.life * 4), c);
    }
}

static void drawLightning(uint16_t* b) {
    for (int bolt = 0; bolt < 2; bolt++) {
        int x = bolt ? 200 : 40;
        int y = 30;
        int side = bolt ? -1 : 1;
        for (int seg = 0; seg < 6; seg++) {
            int nx = x + side * (esp_random() % 26);
            int ny = y + 20 + esp_random() % 26;
            thickLine(b, x, y, nx, ny, 3, C_YELL);
            x = nx;
            y = ny;
        }
    }
}

static void drawZzz(uint16_t* b, uint32_t t) {
    for (int i = 0; i < 3; i++) {
        float ph = (t / 700.0f) + i * 0.33f;
        float frac = ph - floorf(ph);
        int x = 150 + i * 18;
        int y = 60 - (int)(frac * 24) + i * 6;
        int s = 5 + i * 2;
        thickLine(b, x, y, x + s, y, 2, C_CYAN);
        thickLine(b, x + s, y, x, y + s, 2, C_CYAN);
        thickLine(b, x, y + s, x + s, y + s, 2, C_CYAN);
    }
}

static void drawLasers(uint16_t* b, int ex0, int ey0, int ex1, int ey1) {
    thickLine(b, ex0, ey0, 0, 30, 2, C_CYAN);
    thickLine(b, ex0, ey0, 0, 90, 2, C_CYAN);
    thickLine(b, ex1, ey1, 239, 30, 2, C_CYAN);
    thickLine(b, ex1, ey1, 239, 90, 2, C_CYAN);
}

static void drawGlitch(uint16_t* b) {
    for (int i = 0; i < 6; i++) {
        int x = esp_random() % 200;
        int y = esp_random() % 200;
        int w = 20 + esp_random() % 60;
        int h = 3 + esp_random() % 8;
        uint16_t c = (esp_random() & 1) ? C_CYAN : C_PINK;
        fillRect(b, x, y, x + w, y + h, c);
    }
}

static void drawExplosion(uint16_t* b, uint32_t now) {
    if (now >= explodeUntil_) return;
    float t = 1.0f - (float)(explodeUntil_ - now) / 900.0f;
    int r = (int)(t * 220);
    if (r > 14) glowRing(b, 120, 120, r - 14, r, C_YELL);
    if (r > 30) glowRing(b, 120, 120, r - 30, r - 26, C_ORNG);
    if (t > 0.9f) fillRect(b, 0, 0, 239, 239, C_WHITE);
}

/* ================================================================== */
/* Procedural characters                                               */
/* ================================================================== */
struct FaceParams {
    AvState st;
    uint32_t t;
    float rms;
    float beatPhase;
    float bangAmt;
    float onsetFlash;
    bool blink;
    float breath;
};

static void drawKitty(uint16_t* b, const FaceParams& p) {
    int hx = 120;
    int hy = 130 + (int)(sinf(p.beatPhase * 2 * PI) * 7 * p.bangAmt);
    int breathe = (int)(p.breath * 2);
    int rx = 76, ry = 62 + breathe;

    fillTri(b, hx - 62, hy - 34, hx - 40, hy - 64, hx - 18, hy - 46, C_WHITE);
    fillTri(b, hx + 62, hy - 34, hx + 40, hy - 64, hx + 18, hy - 46, C_WHITE);
    fillTri(b, hx - 54, hy - 38, hx - 40, hy - 56, hx - 27, hy - 44, C_PINKD);
    fillTri(b, hx + 54, hy - 38, hx + 40, hy - 56, hx + 27, hy - 44, C_PINKD);

    fillEllipse(b, hx, hy, rx, ry, C_WHITE);

    int bwx = (int)(sinf(p.t * 0.004f) * 3);
    int bx = hx - 62 + bwx, by = hy - 58;
    fillTri(b, bx - 26, by - 12, bx - 26, by + 12, bx, by, C_PINK);
    fillTri(b, bx + 26, by - 12, bx + 26, by + 12, bx, by, C_PINK);
    fillCircle(b, bx, by, 7, C_PINKD);

    int ey = hy - 8;
    int ex0 = hx - 30, ex1 = hx + 30;
    if (p.st == ST_SLEEP) {
        thickLine(b, ex0 - 8, ey, ex0 + 8, ey, 3, C_BLACK);
        thickLine(b, ex1 - 8, ey, ex1 + 8, ey, 3, C_BLACK);
    } else if (p.st == ST_SMILE && p.blink) {
        thickLine(b, ex0 - 8, ey, ex0 + 8, ey, 3, C_BLACK);
        fillEllipse(b, ex1, ey, 8, 11, C_BLACK);
    } else if (p.st == ST_RAGE) {
        fillEllipse(b, ex0, ey, 9, 12, C_RED);
        fillEllipse(b, ex1, ey, 9, 12, C_RED);
        glowRing(b, ex0, ey, 13, 15, C_RED);
        glowRing(b, ex1, ey, 13, 15, C_RED);
        thickLine(b, ex0 - 12, ey - 18, ex0 + 10, ey - 10, 5, C_BLACK);
        thickLine(b, ex1 + 12, ey - 18, ex1 - 10, ey - 10, 5, C_BLACK);
    } else if (p.st == ST_SOLO) {
        fillEllipse(b, ex0, ey, 9, 12, C_CYAN);
        fillEllipse(b, ex1, ey, 9, 12, C_CYAN);
        glowRing(b, ex0, ey, 12, 18, C_CYAN);
        glowRing(b, ex1, ey, 12, 18, C_CYAN);
        drawLasers(b, ex0, ey, ex1, ey);
    } else if (p.blink) {
        thickLine(b, ex0 - 8, ey, ex0 + 8, ey, 3, C_BLACK);
        thickLine(b, ex1 - 8, ey, ex1 + 8, ey, 3, C_BLACK);
    } else {
        fillEllipse(b, ex0, ey, 8, 11, C_BLACK);
        fillEllipse(b, ex1, ey, 8, 11, C_BLACK);
    }

    fillEllipse(b, hx, hy + 12, 6, 4, C_YELL);

    int my = hy + 26;
    if (p.st == ST_RAGE || (p.st == ST_SOLO && p.rms > 0.2f)) {
        fillEllipse(b, hx, my, 16, 12, C_BLACK);
        fillRect(b, hx - 12, my - 12, hx - 4, my - 8, C_WHITE);
        fillRect(b, hx + 4, my - 12, hx + 12, my - 8, C_WHITE);
    } else if (p.st == ST_SLEEP) {
        fillEllipse(b, hx, my, 5, 5 + (int)(p.breath * 2), C_BLACK);
    } else {
        thickLine(b, hx - 14, my - 4, hx - 4, my + 2, 3, C_BLACK);
        thickLine(b, hx + 14, my - 4, hx + 4, my + 2, 3, C_BLACK);
        thickLine(b, hx - 4, my + 2, hx + 4, my + 2, 3, C_BLACK);
    }

    for (int i = -1; i <= 1; i++) {
        thickLine(b, hx - 30, hy + 8 + i * 8, hx - 68, hy + 2 + i * 12, 2, C_BLACK);
        thickLine(b, hx + 30, hy + 8 + i * 8, hx + 68, hy + 2 + i * 12, 2, C_BLACK);
    }

    if (p.st == ST_RAGE) {
        drawFire(b, p.t);
        if (p.onsetFlash > 0.55f) drawLightning(b);
    }
    if (p.st == ST_SLEEP) drawZzz(b, p.t);
}

static void drawSkull(uint16_t* b, const FaceParams& p) {
    int hx = 120;
    int hy = 118 + (int)(sinf(p.beatPhase * 2 * PI) * 8 * p.bangAmt);

    fillEllipse(b, hx, hy, 72, 62, C_GRAY);
    fillRect(b, hx - 34, hy + 44, hx + 34, hy + 76, C_GRAY);
    thickLine(b, hx - 34, hy + 44, hx + 34, hy + 44, 2, C_BLACK);
    for (int i = 0; i < 4; i++)
        fillRect(b, hx - 28 + i * 16, hy + 48, hx - 18 + i * 16, hy + 62, C_BLACK);

    uint16_t eyeC = (p.st == ST_SOLO) ? C_CYAN : (p.st == ST_RAGE ? C_RED : C_BLACK);
    fillEllipse(b, hx - 28, hy - 8, 18, 22, C_BLACK);
    fillEllipse(b, hx + 28, hy - 8, 18, 22, C_BLACK);
    if (p.st == ST_RAGE || p.st == ST_SOLO) {
        fillEllipse(b, hx - 28, hy - 8, 10, 12, eyeC);
        fillEllipse(b, hx + 28, hy - 8, 10, 12, eyeC);
        glowRing(b, hx - 28, hy - 8, 20, 24, eyeC);
        glowRing(b, hx + 28, hy - 8, 20, 24, eyeC);
        if (p.st == ST_SOLO) drawLasers(b, hx - 28, hy - 8, hx + 28, hy - 8);
    }

    fillTri(b, hx, hy + 6, hx - 8, hy + 24, hx + 8, hy + 24, C_BLACK);

    for (int i = 0; i < 5; i++) {
        thickLine(b, 6, 60 + i * 18, 20, 60 + i * 18, 2, (p.st == ST_SOLO) ? C_CYAN : C_PINK);
        thickLine(b, 234, 60 + i * 18, 220, 60 + i * 18, 2, (p.st == ST_SOLO) ? C_CYAN : C_PINK);
    }

    if (p.st == ST_RAGE) {
        drawFire(b, p.t);
        if (p.onsetFlash > 0.5f) drawLightning(b);
    }
    if (p.st == ST_SLEEP) drawZzz(b, p.t);
}

static void drawBongo(uint16_t* b, const FaceParams& p) {
    int hx = 120, hy = 78;
    fillTri(b, hx - 40, hy - 26, hx - 28, hy - 52, hx - 14, hy - 28, C_GRAY);
    fillTri(b, hx + 40, hy - 26, hx + 28, hy - 52, hx + 14, hy - 28, C_GRAY);
    fillEllipse(b, hx, hy, 52, 44, C_GRAY);
    int ey = hy - 4;
    if (p.st == ST_SLEEP) {
        thickLine(b, hx - 29, ey, hx - 15, ey, 3, C_BLACK);
        thickLine(b, hx + 15, ey, hx + 29, ey, 3, C_BLACK);
    } else {
        fillEllipse(b, hx - 22, ey, 7, 9, C_BLACK);
        fillEllipse(b, hx + 22, ey, 7, 9, C_BLACK);
    }
    fillEllipse(b, hx, hy + 10, 5, 4, C_PINKD);

    int dy = 178;
    fillEllipse(b, 120, dy + 26, 62, 14, C_BROWN);
    fillRect(b, 58, dy, 182, dy + 26, C_BROWN);
    fillEllipse(b, 120, dy, 62, 14, C_PINK);
    fillEllipse(b, 120, dy, 52, 11, C_PINKD);

    uint32_t slot = (uint32_t)(p.beatPhase * 4) & 1;
    float hitL = (slot == 0) ? sinf(p.beatPhase * 8 * PI) : 0;
    float hitR = (slot == 1) ? sinf(p.beatPhase * 8 * PI) : 0;
    int p0y = 128 + (int)(fabsf(hitL) * 26);
    int p1y = 128 + (int)(fabsf(hitR) * 26);
    fillCircle(b, 62, p0y, 16, C_GRAY);
    fillCircle(b, 178, p1y, 16, C_GRAY);
    thickLine(b, 62, p0y + 14, 90, dy + 2, 4, C_BROWN);
    thickLine(b, 178, p1y + 14, 150, dy + 2, 4, C_BROWN);

    if (p.st == ST_RAGE) drawFire(b, p.t);
    if (p.st == ST_SLEEP) drawZzz(b, p.t);
    if (p.st == ST_SOLO) {
        fillEllipse(b, 120, hy + 30, 14, 10, C_BLACK);
        glowRing(b, hx - 22, ey, 9, 12, C_CYAN);
        glowRing(b, hx + 22, ey, 9, 12, C_CYAN);
    }
}

static void renderProcedural(uint16_t* b, const FaceParams& p) {
    fillRect(b, 0, 0, 239, 239, C_BG);
    switch (style_) {
        case CH_SKULL: drawSkull(b, p); break;
        case CH_BONGO: drawBongo(b, p); break;
        default: drawKitty(b, p); break;
    }
    drawExplosion(b, p.t);
}

/* FX overlay on top of SD frames */
static void applyStateFx(uint16_t* b, const FaceParams& p) {
    if (p.st == ST_RAGE) {
        drawFire(b, p.t);
        if (p.onsetFlash > 0.55f) drawLightning(b);
    } else if (p.st == ST_SLEEP) {
        drawZzz(b, p.t);
    } else if (p.st == ST_SOLO) {
        drawLasers(b, 60, 110, 180, 110);
    } else if (p.st == ST_STROBE) {
        for (int i = 0; i < 240 * 240; i++) b[i] ^= 0xFFFF;
        drawGlitch(b);
    }
    drawExplosion(b, p.t);
}

/* ================================================================== */
/* SD frame loading (bmp / bin) with scaling into 240x240              */
/* ================================================================== */
static bool loadFrameTo(const String& path, uint16_t* dst) {
    for (int i = 0; i < 240 * 240; i++) dst[i] = C_BG;
    String lo = path; lo.toLowerCase();

    if (lo.endsWith(".bin")) {
        storage.lock();
        File f = storage.fs().open(path, "r");
        storage.unlock();
        if (!f) return false;
        uint32_t size = f.size();
        int side = (int)sqrtf((float)(size / 2));
        bool ok = false;
        if (side >= 8 && side <= 512 && size >= (uint32_t)side * side * 2) {
            uint16_t* tmp = (uint16_t*)heap_caps_malloc(side * side * 2, MALLOC_CAP_SPIRAM);
            if (tmp) {
                storage.lock();
                size_t rd = f.read((uint8_t*)tmp, side * side * 2);
                storage.unlock();
                if (rd == side * side * 2) {
                    for (int y = 0; y < 240; y++) {
                        int sy = y * side / 240;
                        for (int x = 0; x < 240; x++) {
                            int sx = x * side / 240;
                            dst[y * 240 + x] = tmp[sy * side + sx];
                        }
                    }
                    ok = true;
                }
                heap_caps_free(tmp);
            }
        }
        f.close();
        return ok;
    }

    if (lo.endsWith(".bmp")) {
        storage.lock();
        File f = storage.fs().open(path, "r");
        storage.unlock();
        if (!f) return false;
        uint8_t hdr[54];
        if (f.read(hdr, 54) != 54 || hdr[0] != 'B' || hdr[1] != 'M') { f.close(); return false; }
        uint32_t dataOff = hdr[10] | (hdr[11] << 8) | (hdr[12] << 16) | ((uint32_t)hdr[13] << 24);
        int32_t w = hdr[18] | (hdr[19] << 8) | (hdr[20] << 16) | ((int32_t)hdr[21] << 24);
        int32_t h = hdr[22] | (hdr[23] << 8) | (hdr[24] << 16) | ((int32_t)hdr[25] << 24);
        uint16_t bpp = hdr[28] | (hdr[29] << 8);
        uint32_t comp = hdr[30] | (hdr[31] << 8) | (hdr[32] << 16) | ((uint32_t)hdr[33] << 24);
        bool topDown = h < 0;
        int32_t hh = h < 0 ? -h : h;
        if (w <= 0 || hh <= 0 || w > 512 || hh > 512 ||
            (bpp != 16 && bpp != 24 && bpp != 32) || (comp != 0 && comp != 3)) {
            f.close();
            return false;
        }
        uint32_t rMask = (bpp == 16) ? 0xF800 : 0xFF0000;
        uint32_t gMask = (bpp == 16) ? 0x07E0 : 0x00FF00;
        uint32_t bMask = (bpp == 16) ? 0x001F : 0x0000FF;
        if (comp == 3) {
            uint8_t masks[12];
            storage.lock();
            bool mOk = f.seek(14 + 40) && f.read(masks, 12) == 12;
            storage.unlock();
            if (mOk) {
                rMask = masks[0] | (masks[1] << 8) | (masks[2] << 16) | ((uint32_t)masks[3] << 24);
                gMask = masks[4] | (masks[5] << 8) | (masks[6] << 16) | ((uint32_t)masks[7] << 24);
                bMask = masks[8] | (masks[9] << 8) | (masks[10] << 16) | ((uint32_t)masks[11] << 24);
            }
        }
        int rowBytes = ((w * bpp + 31) / 32) * 4;
        uint8_t* row = (uint8_t*)malloc(rowBytes);
        if (!row) { f.close(); return false; }
        bool ok = true;
        for (int y = 0; y < 240 && ok; y++) {
            int sy = y * hh / 240;
            int srcRow = topDown ? sy : (hh - 1 - sy);
            storage.lock();
            bool rOk = f.seek(dataOff + (uint32_t)srcRow * rowBytes) &&
                       f.read(row, rowBytes) == (size_t)rowBytes;
            storage.unlock();
            if (!rOk) { ok = false; break; }
            for (int x = 0; x < 240; x++) {
                int sx = x * w / 240;
                const uint8_t* q = row + (uint32_t)sx * (bpp / 8);
                uint16_t out;
                if (bpp == 16) {
                    uint16_t v = q[0] | (q[1] << 8);
                    int r8 = (((v & rMask) >> 11) << 3) | 7;
                    int g8 = (((v & gMask) >> 5) << 2) | 3;
                    int b8 = ((v & bMask) << 3) | 7;
                    out = lv_color_hex(((r8 << 16) | (g8 << 8) | b8) & 0xFFFFFF).full;
                } else {
                    int r8 = q[2], g8 = q[1], b8 = q[0];
                    if (bpp == 32 && q[3] < 128) out = C_BG;
                    else out = lv_color_hex(((r8 << 16) | (g8 << 8) | b8) & 0xFFFFFF).full;
                }
                dst[y * 240 + x] = out;
            }
        }
        free(row);
        f.close();
        return ok;
    }
    return false;
}

static void loaderLoop(void* arg) {
    while (loaderRun_) {
        uint32_t req = frameReqSeq_;
        if (req != frameDoneSeq_) {
            String path;
            if (frameMutex_) xSemaphoreTake(frameMutex_, portMAX_DELAY);
            path = frameReqPath_;
            if (frameMutex_) xSemaphoreGive(frameMutex_);
            loadFrameTo(path, frameBuf_);
            frameDoneSeq_ = req;
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    vTaskDelete(nullptr);
}

/* ================================================================== */
/* Profile management                                                  */
/* ================================================================== */
static void detectStyle(const String& name) {
    String lo = name; lo.toLowerCase();
    if (lo.indexOf("kitty") >= 0) style_ = CH_KITTY;
    else if (lo.indexOf("skull") >= 0 || lo.indexOf("cyber") >= 0) style_ = CH_SKULL;
    else if (lo.indexOf("bongo") >= 0) style_ = CH_BONGO;
    else style_ = CH_KITTY;
}

static void scanProfiles() {
    profiles_.clear();
    std::vector<DirEntry> entries;
    storage.listDir(storage.path(DIR_AVATARS), entries);
    for (auto& e : entries) {
        if (!e.isDir) continue;
        AvatarProfile p;
        p.dir = storage.path(DIR_AVATARS) + "/" + e.name;
        p.name = e.name;
        profiles_.push_back(p);
    }
    if (profiles_.empty()) {
        AvatarProfile p;
        p.dir = storage.path(DIR_AVATARS);
        p.name = "procedural";
        profiles_.push_back(p);
    }
    String want = storage.getConfig().avatarProfile;
    curProfile_ = 0;
    for (int i = 0; i < (int)profiles_.size(); i++) {
        if (profiles_[i].name == want) curProfile_ = i;
    }
}

static void loadProfile(int idx) {
    if (idx < 0 || idx >= (int)profiles_.size()) idx = 0;
    curProfile_ = idx;
    AvatarProfile& p = profiles_[idx];

    detectStyle(p.name);
    p.hasJson = false;
    for (int s = 0; s < ST_COUNT; s++) p.frames[s].clear();
    p.fps = 24;

    String jsonPath = p.dir + "/profile.json";
    String data;
    if (storage.readFileToString(jsonPath, data)) {
        JsonDocument doc;
        if (!deserializeJson(doc, data)) {
            p.hasJson = true;
            p.fps = doc["fps"] | 24;
            for (int s = 0; s < ST_COUNT; s++) {
                JsonArray arr = doc["states"][STATE_KEYS[s]].as<JsonArray>();
                for (const char* fn : arr) p.frames[s].push_back(p.dir + "/" + fn);
            }
        }
    }

    SysConfig c = storage.getConfig();
    strlcpy(c.avatarProfile, p.name.c_str(), sizeof(c.avatarProfile));
    c.avatarFps = p.fps;
    storage.updateConfig(c);

    frameIdx_ = 0;
    frameDoneSeq_ = 0;
    frameReqSeq_ = 0;
    consumedSeq_ = 0;
}

/* ================================================================== */
/* Game logic                                                          */
/* ================================================================== */
static int comboMult(int combo) {
    if (combo >= 24 || perfectHits_ >= 40) return 8;
    if (combo >= 12 || perfectHits_ >= 20) return 4;
    if (combo >= 5) return 2;
    return 1;
}

static void explode() {
    score_ += 250;
    overdrive_ = 0;
    combo_ = 0;
    explodeUntil_ = millis() + 900;
    if (score_ > best_) {
        best_ = score_;
        storage.saveScore(best_);
    }
    String s = storage.randomSample();
    if (s.length()) audio.triggerSample(s);
    led.notifyOnset();
}

static AvState pickState(const GuitarSnapshot& s, uint32_t now) {
    if (controls.killActive()) return ST_STROBE;
    if (s.env < 0.025f) {
        if (now - lastPlayMs_ > 15000) return ST_SLEEP;
        return ST_IDLE;
    }
    lastPlayMs_ = now;
    if (s.tone == TONE_RIFF) return ST_RAGE;
    if (s.tone == TONE_SOLO) return ST_SOLO;
    return ST_SMILE;
}

static void gameTick(const GuitarSnapshot& s, uint32_t now) {
    bool onset = dsp.takeOnset();
    if (gameOn_ && s.env > 0.025f && state_ != ST_SLEEP && state_ != ST_IDLE) {
        overdrive_ += s.rms * 0.0025f;
        if (onset) {
            uint32_t iv = now - lastComboOnset_;
            float beat = s.bpm > 40.0f ? 60000.0f / s.bpm : 500.0f;
            bool inRhythm = lastComboOnset_ == 0 || (iv >= beat * 0.25f && iv <= beat * 1.75f);
            if (inRhythm) {
                combo_++;
                perfectHits_++;
                streakPoints_ += comboMult(combo_);
                overdrive_ += 0.018f;
            } else {
                combo_ = 1;
                missHits_++;
                overdrive_ *= 0.94f;
            }
            lastComboOnset_ = now;
            score_ += 10 * comboMult(combo_) + (int)streakPoints_ / 100;
            led.notifyOnset();
        }
        if (combo_ > 0 && now - lastComboOnset_ > 2200) {
            combo_ = 0;
            perfectHits_ = perfectHits_ > 5 ? perfectHits_ - 5 : 0;
        }
    } else {
        overdrive_ *= 0.995f;
        if (now - lastComboOnset_ > 2200) combo_ = 0;
    }
    if (overdrive_ > 1.0f) overdrive_ = 1.0f;
    if (overdrive_ >= 0.999f && now >= explodeUntil_) explode();
}

/* ================================================================== */
/* UI tick                                                             */
/* ================================================================== */
static void tick_cb(lv_timer_t* t) {
    uint32_t now = millis();
    GuitarSnapshot s = dsp.snapshot();

    AvState want = pickState(s, now);
    if (want != state_ && now - stateSince_ > 300) {
        state_ = want;
        stateSince_ = now;
        frameIdx_ = 0;
        consumedSeq_ = frameReqSeq_;
    }

    gameTick(s, now);

    FaceParams p;
    p.st = state_;
    p.t = now;
    p.rms = s.rms;
    p.bangAmt = (state_ == ST_RAGE) ? 1.0f : 0.0f;
    float beat = s.bpm > 40 ? 60000.0f / s.bpm : 500;
    float ph = (float)((now - s.lastOnsetMs) % (uint32_t)beat) / beat;
    p.beatPhase = ph;
    p.onsetFlash = (now - s.lastOnsetMs < 90) ? 1.0f : 0.0f;
    p.breath = 0.5f + 0.5f * sinf(now * 0.0011f);
    p.blink = ((now % 3800) < 150);

    AvatarProfile& prof = profiles_[curProfile_];
    bool sdFrames = prof.hasJson && !prof.frames[state_].empty();

    if (!sdFrames) {
        renderProcedural(workBuf_, p);
    } else {
        uint8_t fps = prof.fps ? prof.fps : 24;
        if (now - lastFrameMs_ > 1000 / fps) {
            lastFrameMs_ = now;
            frameIdx_ = (frameIdx_ + 1) % (int)prof.frames[state_].size();
        }
        /* a freshly loaded frame -> composite once */
        if (frameDoneSeq_ == frameReqSeq_ && frameReqSeq_ != consumedSeq_) {
            memcpy(workBuf_, frameBuf_, 240 * 240 * 2);
            applyStateFx(workBuf_, p);
            consumedSeq_ = frameReqSeq_;
        }
        /* request the next frame */
        if (frameDoneSeq_ == frameReqSeq_) {
            if (frameMutex_) xSemaphoreTake(frameMutex_, portMAX_DELAY);
            frameReqPath_ = prof.frames[state_][frameIdx_];
            frameReqSeq_++;
            if (frameMutex_) xSemaphoreGive(frameMutex_);
        }
    }

    lv_obj_invalidate(img_);

    lv_label_set_text(lblState_, STATE_NAMES[state_]);
    lv_label_set_text_fmt(lblScore_, "SCORE %ld", score_);
    if (combo_ > 0) lv_label_set_text_fmt(lblCombo_, "COMBO x%d  %s", comboMult(combo_), perfectHits_ > missHits_ ? "GREAT" : "WARM");
    else lv_label_set_text(lblCombo_, "COMBO -");
    lv_label_set_text_fmt(lblBpm_, "%d BPM", (int)s.bpm);
    lv_label_set_text_fmt(lblBest_, "BEST %d", best_);
    lv_bar_set_value(barOver_, (int)(overdrive_ * 100), LV_ANIM_OFF);

    led.setEmotion(state_ == ST_RAGE ? LED_EMO_RAGE
                  : state_ == ST_SOLO ? LED_EMO_SOLO
                  : state_ == ST_SLEEP ? LED_EMO_SLEEP : LED_EMO_NONE);
}

/* ================================================================== */
/* Open / close                                                        */
/* ================================================================== */
static void btn_game_cb(lv_event_t* e) {
    gameOn_ = !gameOn_;
    lv_obj_t* b = lv_event_get_target(e);
    lv_label_set_text((lv_obj_t*)lv_obj_get_child(b, 0), gameOn_ ? "GAME ON" : "GAME OFF");
    if (!gameOn_) { combo_ = 0; overdrive_ = 0; }
}

static void btn_prev_cb(lv_event_t* e) {
    loadProfile((curProfile_ - 1 + (int)profiles_.size()) % (int)profiles_.size());
    ui::toast(profiles_[curProfile_].name.c_str(), 1200);
}

static void btn_next_cb(lv_event_t* e) {
    loadProfile((curProfile_ + 1) % (int)profiles_.size());
    ui::toast(profiles_[curProfile_].name.c_str(), 1200);
}

static void btn_reset_cb(lv_event_t* e) {
    best_ = storage.loadScore(0);
    score_ = 0;
    combo_ = 0;
    overdrive_ = 0;
    ui::toast("Score reset", 1200);
}

static void btn_make(lv_obj_t* parent, const char* txt, lv_coord_t w, lv_coord_t h,
                     lv_align_t align, int xofs, int yofs, lv_event_cb_t cb) {
    lv_obj_t* b = lv_btn_create(parent);
    lv_obj_set_size(b, w, h);
    lv_obj_align(b, align, xofs, yofs);
    lv_obj_set_style_bg_color(b, COL_CARD, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_80, 0);
    lv_obj_set_style_border_color(b, COL_PINK, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_color(l, COL_TXT, 0);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
}

void app_avatar_open() {
    best_ = storage.loadScore(0);
    score_ = 0;
    combo_ = 0;
    overdrive_ = 0;
    state_ = ST_IDLE;
    stateSince_ = 0;
    lastPlayMs_ = millis();

    workBuf_ = (uint16_t*)heap_caps_malloc(240 * 240 * 2, MALLOC_CAP_SPIRAM);
    frameBuf_ = (uint16_t*)heap_caps_malloc(240 * 240 * 2, MALLOC_CAP_SPIRAM);
    if (workBuf_) for (int i = 0; i < 240 * 240; i++) workBuf_[i] = C_BG;
    resetFire();
    scanProfiles();
    loadProfile(curProfile_);

    frameMutex_ = xSemaphoreCreateMutex();
    loaderRun_ = true;
    xTaskCreatePinnedToCore(loaderLoop, "avload", TASK_STACK_LOADER, NULL, 1, &loaderTask_, 0);

    scr_ = ui::newScreenWithBar("Live Avatar & Riff Game");

    avatarDsc_.header.always_zero = 0;
    avatarDsc_.header.reserved = 0;
    avatarDsc_.header.w = 240;
    avatarDsc_.header.h = 240;
    avatarDsc_.header.cf = LV_IMG_CF_TRUE_COLOR;
    avatarDsc_.data_size = 240 * 240 * 2;
    avatarDsc_.data = (const uint8_t*)workBuf_;

    img_ = lv_img_create(scr_);
    lv_img_set_src(img_, &avatarDsc_);
    lv_obj_align(img_, LV_ALIGN_TOP_MID, 0, 26);
    lv_obj_clear_flag(img_, LV_OBJ_FLAG_CLICKABLE);

    /* HUD row 1 */
    lblState_ = lv_label_create(scr_);
    lv_obj_set_style_text_font(lblState_, LV_FONT_DEFAULT, 0);
    lv_obj_set_style_text_color(lblState_, COL_CYAN, 0);
    lv_label_set_text(lblState_, "IDLE");
    lv_obj_align(lblState_, LV_ALIGN_TOP_LEFT, 4, 268);

    lblScore_ = lv_label_create(scr_);
    lv_obj_set_style_text_color(lblScore_, COL_PINK, 0);
    lv_label_set_text(lblScore_, "SCORE 0");
    lv_obj_align(lblScore_, LV_ALIGN_TOP_LEFT, 74, 270);

    lblCombo_ = lv_label_create(scr_);
    lv_obj_set_style_text_color(lblCombo_, lv_color_hex(0xffd644), 0);
    lv_label_set_text(lblCombo_, "COMBO -");
    lv_obj_align(lblCombo_, LV_ALIGN_TOP_LEFT, 160, 270);

    /* HUD row 2 */
    lblBpm_ = lv_label_create(scr_);
    lv_obj_set_style_text_color(lblBpm_, COL_DIM, 0);
    lv_label_set_text(lblBpm_, "0 BPM");
    lv_obj_align(lblBpm_, LV_ALIGN_TOP_LEFT, 4, 292);

    lblBest_ = lv_label_create(scr_);
    lv_obj_set_style_text_color(lblBest_, COL_DIM, 0);
    lv_label_set_text(lblBest_, "BEST 0");
    lv_obj_align(lblBest_, LV_ALIGN_TOP_LEFT, 74, 292);

    barOver_ = lv_bar_create(scr_);
    lv_obj_set_size(barOver_, 96, 10);
    lv_bar_set_range(barOver_, 0, 100);
    lv_obj_align(barOver_, LV_ALIGN_TOP_LEFT, 138, 294);
    lv_obj_set_style_bg_color(barOver_, lv_color_hex(0x101020), 0);
    lv_obj_set_style_bg_color(barOver_, lv_color_hex(0xff3b30), LV_PART_INDICATOR);

    /* control strip over the bottom edge of the picture */
    btn_make(scr_, "<", 56, 28, LV_ALIGN_BOTTOM_LEFT, 4, -4, btn_prev_cb);
    btn_make(scr_, ">", 56, 28, LV_ALIGN_BOTTOM_RIGHT, -4, -4, btn_next_cb);

    lv_scr_load(scr_);
    tick_ = lv_timer_create(tick_cb, 33, NULL);
}

void app_avatar_close() {
    if (tick_) { lv_timer_del(tick_); tick_ = nullptr; }
    loaderRun_ = false;
    /* wait for the loader to go idle before releasing its buffers */
    uint32_t t0 = millis();
    while (frameDoneSeq_ != frameReqSeq_ && millis() - t0 < 800) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    vTaskDelay(pdMS_TO_TICKS(20));
    loaderTask_ = nullptr;
    if (frameMutex_) { vSemaphoreDelete(frameMutex_); frameMutex_ = nullptr; }
    if (workBuf_) { heap_caps_free(workBuf_); workBuf_ = nullptr; }
    if (frameBuf_) { heap_caps_free(frameBuf_); frameBuf_ = nullptr; }
    led.setEmotion(LED_EMO_NONE);
    if (scr_) { lv_obj_del(scr_); scr_ = nullptr; }
}
