/**
 * Arcade mode 1: Live Metal Avatar.
 * Two built-in high-detail profiles (Chrome Kitty, Cyber Skull) are
 * pre-rendered into PSRAM at startup and composited per frame; custom
 * sprite sets from /avatars/<profile>/ are still supported. Reacts to
 * the live guitar signal: headbangs on palm-mutes, the skull jaw opens
 * with the volume, orbit rings accelerate with loudness, laser eyes on
 * solos, glitch on the killswitch, silver spark bursts + shock rings on
 * pick attacks and OVERDRIVE explosions.
 */
#include "arcade_common.h"
#include "avatar_builtin.h"
#include "ui_desktop.h"
#include "ui_theme.h"
#include "gfx.h"
#include "storage_manager.h"
#include "guitar_dsp.h"
#include "audio_engine.h"
#include "controls.h"
#include "led_fx.h"
#include "config.h"
#include <ArduinoJson.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <vector>

namespace arcade {

using gfx::Gfx;

enum AvState : uint8_t { ST_IDLE = 0, ST_SMILE, ST_RAGE, ST_SOLO, ST_SLEEP, ST_STROBE, ST_COUNT };
static const char* STATE_KEYS[ST_COUNT] = { "idle", "smile", "rage", "solo", "sleep", "strobe" };
static const char* STATE_NAMES[ST_COUNT] = { "IDLE", "PLAY", "RAGE", "SOLO", "ZZZ", "STROBE" };

enum CharStyle : uint8_t { CH_KITTY = 0, CH_SKULL, CH_BONGO };

struct AvatarProfile {
    String dir;
    String name;
    uint8_t fps = 24;
    bool hasJson = false;
    bool builtin = false;
    uint8_t builtinId = 0;
    std::vector<String> frames[ST_COUNT];
};

/* ---------------- module state ---------------- */
static lv_obj_t* scr_ = nullptr;
static lv_obj_t* canvas_ = nullptr;
static lv_timer_t* tick_ = nullptr;
static Gfx g;
static uint16_t* buf_ = nullptr;
static lv_img_dsc_t dsc_;

static std::vector<AvatarProfile> profiles_;
static int curProfile_ = -1;
static CharStyle style_ = CH_KITTY;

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

static long score_ = 0;
static int combo_ = 0;
static uint32_t lastComboOnset_ = 0;
static float overdrive_ = 0;
static uint32_t explodeUntil_ = 0;
static uint16_t perfectHits_ = 0;

/* ================================================================== */
/* Particle system: silver sparks + shock rings                        */
/* ================================================================== */
struct Spark {
    float x, y, vx, vy, life;    /* life 1 -> 0 */
    uint8_t size;
};
struct ShockRing {
    float x, y, r, life;
};
static const int MAX_SPARKS = 48;
static const int MAX_RINGS = 5;
static Spark sparks_[MAX_SPARKS];
static ShockRing rings_[MAX_RINGS];

static void spawnBurst(float x, float y, int n, float power) {
    for (int i = 0; i < MAX_SPARKS && n > 0; i++) {
        Spark& s = sparks_[i];
        if (s.life > 0) continue;
        float ang = (esp_random() % 3600) / 572.95f;   /* 0..2pi */
        float spd = 1.4f + (esp_random() % 100) / 100.0f * 3.2f * (0.6f + power);
        s.x = x;
        s.y = y;
        s.vx = cosf(ang) * spd;
        s.vy = sinf(ang) * spd - 1.2f;                 /* slight upward bias */
        s.life = 0.7f + (esp_random() % 40) / 100.0f;
        s.size = 1 + esp_random() % 3;
        n--;
    }
}

static void spawnShock(float x, float y) {
    for (int i = 0; i < MAX_RINGS; i++) {
        ShockRing& r = rings_[i];
        if (r.life > 0) continue;
        r.x = x;
        r.y = y;
        r.r = 6;
        r.life = 1;
        return;
    }
}

static void updateParticles(float dt) {
    for (int i = 0; i < MAX_SPARKS; i++) {
        Spark& s = sparks_[i];
        if (s.life <= 0) continue;
        s.x += s.vx * dt;
        s.y += s.vy * dt;
        s.vy += 4.5f * dt;              /* gravity */
        s.vx *= (1.0f - 0.6f * dt);     /* drag */
        s.life -= dt * 1.4f;
    }
    for (int i = 0; i < MAX_RINGS; i++) {
        ShockRing& r = rings_[i];
        if (r.life <= 0) continue;
        r.r += 95.0f * dt;
        r.life -= dt * 1.8f;
    }
}

static void drawParticles() {
    for (int i = 0; i < MAX_SPARKS; i++) {
        Spark& s = sparks_[i];
        if (s.life <= 0) continue;
        uint16_t c;
        if (s.life > 0.66f) c = gfx::lv565(0xFFFFFF);
        else if (s.life > 0.33f) c = gfx::lv565(0xE0E0E0);
        else c = gfx::mix(gfx::lv565(0xE0E0E0), gfx::lv565(0x303030), 1.0f - s.life / 0.33f);
        g.fillRect((int)s.x, (int)s.y, (int)s.x + s.size - 1, (int)s.y + s.size - 1, c);
    }
    for (int i = 0; i < MAX_RINGS; i++) {
        ShockRing& r = rings_[i];
        if (r.life <= 0) continue;
        uint16_t c = gfx::mix(gfx::lv565(0xFFFFFF), gfx::lv565(0x282828), 1.0f - r.life);
        g.arc((int)r.x, (int)r.y, (int)r.r, 0, 360, r.life > 0.5f ? 2 : 1, c);
    }
}

/* ================================================================== */
/* FX: Zzz, lasers, glitch                                             */
/* ================================================================== */
static void drawZzz(uint32_t t) {
    for (int i = 0; i < 3; i++) {
        float ph = (t / 700.0f) + i * 0.33f;
        float frac = ph - floorf(ph);
        int x = 150 + i * 18;
        int y = 60 - (int)(frac * 24) + i * 6;
        int s = 5 + i * 2;
        g.thickLine(x, y, x + s, y, 2, gfx::lv565(0xC8C8C8));
        g.thickLine(x + s, y, x, y + s, 2, gfx::lv565(0xC8C8C8));
        g.thickLine(x, y + s, x + s, y + s, 2, gfx::lv565(0xC8C8C8));
    }
}

static void drawLasers(int ex0, int ey0, int ex1, int ey1) {
    g.thickLine(ex0, ey0, 0, 30, 2, gfx::lv565(0xFFFFFF));
    g.thickLine(ex0, ey0, 0, 100, 2, gfx::lv565(0xB0B0B0));
    g.thickLine(ex1, ey1, 239, 30, 2, gfx::lv565(0xFFFFFF));
    g.thickLine(ex1, ey1, 239, 100, 2, gfx::lv565(0xB0B0B0));
}

static void drawGlitch() {
    for (int i = 0; i < 6; i++) {
        int x = esp_random() % 200;
        int y = esp_random() % 240;
        int w = 20 + esp_random() % 60;
        int h = 3 + esp_random() % 8;
        uint16_t c = (esp_random() & 1) ? gfx::lv565(0xFFFFFF) : gfx::lv565(0x909090);
        g.fillRect(x, y, x + w, y + h, c);
    }
}

/* ================================================================== */
/* SD frame loading (bmp / bin) with scaling                           */
/* ================================================================== */
static bool loadFrameTo(const String& path, uint16_t* dst) {
    for (int i = 0; i < CV_W * CV_H; i++) dst[i] = gfx::lv565(0x000000);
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
                    for (int y = 0; y < CV_H; y++) {
                        int sy = y * side / CV_H;
                        for (int x = 0; x < CV_W; x++) {
                            int sx = x * side / CV_W;
                            dst[y * CV_W + x] = tmp[sy * side + sx];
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
        for (int y = 0; y < CV_H && ok; y++) {
            int sy = y * hh / CV_H;
            int srcRow = topDown ? sy : (hh - 1 - sy);
            storage.lock();
            bool rOk = f.seek(dataOff + (uint32_t)srcRow * rowBytes) &&
                       f.read(row, rowBytes) == (size_t)rowBytes;
            storage.unlock();
            if (!rOk) { ok = false; break; }
            for (int x = 0; x < CV_W; x++) {
                int sx = x * w / CV_W;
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
                    if (bpp == 32 && q[3] < 128) out = gfx::lv565(0x000000);
                    else out = lv_color_hex(((r8 << 16) | (g8 << 8) | b8) & 0xFFFFFF).full;
                }
                dst[y * CV_W + x] = out;
            }
        }
        free(row);
        f.close();
        return ok;
    }
    return false;
}

static void loaderLoop(void* arg) {
    (void)arg;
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
/* Profiles                                                            */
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
    /* built-in HD profiles first: out-of-the-box without an SD card */
    AvatarProfile kit;
    kit.name = "chrome_kitty";
    kit.builtin = true;
    kit.builtinId = avatar_builtin::BUILTIN_KITTY;
    profiles_.push_back(kit);

    AvatarProfile sk;
    sk.name = "cyber_skull";
    sk.builtin = true;
    sk.builtinId = avatar_builtin::BUILTIN_SKULL;
    profiles_.push_back(sk);

    std::vector<DirEntry> entries;
    storage.listDir(storage.path(DIR_AVATARS), entries);
    for (auto& e : entries) {
        if (!e.isDir) continue;
        if (e.name == "chrome_kitty" || e.name == "cyber_skull") continue;  /* no dupes */
        AvatarProfile p;
        p.dir = storage.path(DIR_AVATARS) + "/" + e.name;
        p.name = e.name;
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

    if (p.builtin) {
        avatar_builtin::init();
        p.fps = 30;
        p.hasJson = false;
    } else {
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
    arcade::saveBest("avatar_best", (int)score_);
    /* OVERDRIVE shockwave: double ring + heavy spark burst */
    spawnShock(120, 110);
    spawnShock(120, 110);
    spawnBurst(120, 110, 26, 1.6f);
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
    if (s.env > 0.025f && state_ != ST_SLEEP && state_ != ST_IDLE && state_ != ST_STROBE) {
        overdrive_ += s.rms * 0.0025f;
        if (onset) {
            uint32_t iv = now - lastComboOnset_;
            float beat = s.bpm > 40.0f ? 60000.0f / s.bpm : 500.0f;
            bool inRhythm = lastComboOnset_ == 0 || (iv >= beat * 0.25f && iv <= beat * 1.75f);
            if (inRhythm) {
                combo_++;
                perfectHits_++;
                overdrive_ += 0.018f;
                score_ += 10 * comboMult(combo_);
            } else {
                combo_ = 1;
                overdrive_ *= 0.94f;
            }
            lastComboOnset_ = now;
            /* pick attack FX: sparks from the head + small shock ring */
            float power = s.peak > 0.1f ? s.peak : s.rms * 3.0f;
            spawnBurst(120, 104, 6 + (int)(power * 8), power);
            if (state_ == ST_RAGE || power > 0.6f) spawnShock(120, 104);
            led.notifyOnset();
        }
        if (combo_ > 0 && now - lastComboOnset_ > 2200) {
            combo_ = 0;
            if (perfectHits_ > 5) perfectHits_ -= 5;
        }
    } else {
        overdrive_ *= 0.995f;
        if (now - lastComboOnset_ > 2200) combo_ = 0;
    }
    if (overdrive_ > 1.0f) overdrive_ = 1.0f;
    if (overdrive_ >= 0.999f && now >= explodeUntil_) explode();
}

/* ================================================================== */
/* Dynamic faces for the built-in sprites                              */
/* ================================================================== */
struct FaceParams {
    AvState st;
    uint32_t t;
    float rms;
    float beatPhase;
    float bangAmt;
    bool blink;
    float breath;
};

static void drawFaceKitty(int hx, int hy, const FaceParams& p) {
    int ex0 = hx - 28, ex1 = hx + 28;
    int ey = hy - 2;
    if (p.st == ST_SLEEP) {
        g.thickLine(ex0 - 8, ey, ex0 + 8, ey, 3, gfx::lv565(0x101010));
        g.thickLine(ex1 - 8, ey, ex1 + 8, ey, 3, gfx::lv565(0x101010));
    } else if (p.st == ST_SMILE && p.blink) {
        g.thickLine(ex0 - 8, ey, ex0 + 8, ey, 3, gfx::lv565(0x101010));
        g.fillEllipse(ex1, ey, 8, 11, gfx::lv565(0x101010));
    } else if (p.st == ST_RAGE) {
        g.fillEllipse(ex0, ey, 9, 12, gfx::lv565(0x101010));
        g.fillEllipse(ex1, ey, 9, 12, gfx::lv565(0x101010));
        g.arc(ex0, ey, 14, 0, 360, 3, gfx::lv565(0xFFFFFF));
        g.arc(ex1, ey, 14, 0, 360, 3, gfx::lv565(0xFFFFFF));
        g.thickLine(ex0 - 12, ey - 18, ex0 + 10, ey - 10, 5, gfx::lv565(0x101010));
        g.thickLine(ex1 + 12, ey - 18, ex1 - 10, ey - 10, 5, gfx::lv565(0x101010));
    } else if (p.st == ST_SOLO) {
        g.fillEllipse(ex0, ey, 9, 12, gfx::lv565(0xFFFFFF));
        g.fillEllipse(ex1, ey, 9, 12, gfx::lv565(0xFFFFFF));
        drawLasers(ex0, ey, ex1, ey);
    } else if (p.blink) {
        g.thickLine(ex0 - 8, ey, ex0 + 8, ey, 3, gfx::lv565(0x101010));
        g.thickLine(ex1 - 8, ey, ex1 + 8, ey, 3, gfx::lv565(0x101010));
    } else {
        g.fillEllipse(ex0, ey, 8, 11, gfx::lv565(0x101010));
        g.fillEllipse(ex1, ey, 8, 11, gfx::lv565(0x101010));
        g.fillCircle(ex0 - 2, ey - 3, 2, gfx::lv565(0xC8C8C8));
        g.fillCircle(ex1 - 2, ey - 3, 2, gfx::lv565(0xC8C8C8));
    }

    g.fillEllipse(hx, hy + 12, 6, 4, gfx::lv565(0xB4B4B4));

    int my = hy + 26;
    if (p.st == ST_RAGE || (p.st == ST_SOLO && p.rms > 0.2f)) {
        g.fillEllipse(hx, my, 16, 12, gfx::lv565(0x101010));
        g.fillRect(hx - 12, my - 12, hx - 4, my - 8, gfx::lv565(0xE8E8E8));
        g.fillRect(hx + 4, my - 12, hx + 12, my - 8, gfx::lv565(0xE8E8E8));
    } else if (p.st == ST_SLEEP) {
        g.fillEllipse(hx, my, 5, 5 + (int)(p.breath * 2), gfx::lv565(0x101010));
    } else {
        g.thickLine(hx - 14, my - 4, hx - 4, my + 2, 3, gfx::lv565(0x101010));
        g.thickLine(hx + 14, my - 4, hx + 4, my + 2, 3, gfx::lv565(0x101010));
        g.thickLine(hx - 4, my + 2, hx + 4, my + 2, 3, gfx::lv565(0x101010));
    }
}

static void drawFaceSkull(int hx, int hy, const FaceParams& p, float open) {
    int ex0 = hx - 26, ex1 = hx + 26;
    int ey = hy - 4;
    uint16_t glow;
    switch (p.st) {
        case ST_RAGE: glow = gfx::lv565(0xFFFFFF); break;
        case ST_SOLO: glow = gfx::lv565(0xFFFFFF); break;
        case ST_SLEEP: glow = gfx::lv565(0x303030); break;
        case ST_IDLE: glow = gfx::lv565(0x484848); break;
        default: glow = gfx::lv565(0x909090); break;
    }
    if (p.st == ST_SLEEP) {
        g.fillRect(ex0 - 10, ey - 1, ex0 + 10, ey + 1, gfx::lv565(0x181818));
        g.fillRect(ex1 - 10, ey - 1, ex1 + 10, ey + 1, gfx::lv565(0x181818));
    } else {
        int r = (p.st == ST_RAGE || p.st == ST_SOLO) ? 8 : 5;
        g.fillEllipse(ex0, ey, r, r + 2, glow);
        g.fillEllipse(ex1, ey, r, r + 2, glow);
        if (p.st == ST_RAGE || p.st == ST_SOLO) {
            g.arc(ex0, ey, 12, 0, 360, 2, gfx::lv565(0x808080));
            g.arc(ex1, ey, 12, 0, 360, 2, gfx::lv565(0x808080));
        }
        if (p.st == ST_SOLO) drawLasers(ex0, ey, ex1, ey);
    }

    /* mouth cavity between the upper teeth and the dropped jaw */
    int cavityTop = hy + 42;
    int jawY = hy + 46 + (int)open;
    g.fillRect(hx - 36, cavityTop, hx + 36, jawY + 6, gfx::lv565(0x060606));
    if (p.st == ST_RAGE || open > 14) {
        for (int y = cavityTop; y < jawY + 6; y++) {
            float t = (float)(y - cavityTop) / (jawY + 6 - cavityTop);
            g.fillRect(hx - 34, y, hx + 34, y,
                       gfx::mix(gfx::lv565(0x181818), gfx::lv565(0x3C3C3C), 0.5f + 0.5f * sinf(t * 6)));
        }
    }
    /* lower jaw drops with the volume */
    avatar_builtin::blitKey(g, *avatar_builtin::skullJaw(), hx - 52, jawY);
}

/* ================================================================== */
/* Frame                                                               */
/* ================================================================== */
static void renderBuiltin(const AvatarProfile& prof, const FaceParams& p, const GuitarSnapshot& s) {
    int headY = (prof.builtinId == avatar_builtin::BUILTIN_KITTY) ? 110 : 104;
    int bang = (int)(sinf(p.beatPhase * 2 * (float)M_PI) * 8 * p.bangAmt);
    int sway = (int)(sinf(p.beatPhase * 2 * (float)M_PI) * 3 * p.bangAmt);
    int hx = 120 + sway;
    int hy = headY + bang;

    const avatar_builtin::Layer* base = (prof.builtinId == avatar_builtin::BUILTIN_KITTY)
                                        ? avatar_builtin::kittyBase()
                                        : avatar_builtin::skullBase();
    if (!base) return;   /* PSRAM sprite init failed */
    if (prof.builtinId == avatar_builtin::BUILTIN_KITTY) {
        avatar_builtin::blitKey(g, *base, hx - 88, hy - 78);
        drawFaceKitty(hx, hy, p);
    } else {
        avatar_builtin::blitKey(g, *base, hx - 75, hy - 56);
        /* jaw opens proportionally to the guitar volume */
        float open = 3.0f + s.env * 20.0f + s.peak * 8.0f;
        if (open > 30) open = 30;
        drawFaceSkull(hx, hy, p, open);
    }
}

static void applyStateFx(const FaceParams& p, const GuitarSnapshot& s) {
    if (p.st == ST_SLEEP) {
        drawZzz(p.t);
    } else if (p.st == ST_STROBE) {
        for (int i = 0; i < CV_W * CV_H; i++) buf_[i] ^= 0xFFFF;
        drawGlitch();
    }
    (void)s;
}

static void tick_cb(lv_timer_t*) {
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
    p.beatPhase = (float)((now - s.lastOnsetMs) % (uint32_t)beat) / beat;
    p.breath = 0.5f + 0.5f * sinf(now * 0.0011f);
    p.blink = ((now % 3800) < 150);

    g.clear(gfx::lv565(0x000000));

    AvatarProfile& prof = profiles_[curProfile_];
    bool sdFrames = !prof.builtin && prof.hasJson && !prof.frames[state_].empty();

    if (prof.builtin) {
        renderBuiltin(prof, p, s);
    } else if (sdFrames) {
        uint8_t fps = prof.fps ? prof.fps : 24;
        if (now - lastFrameMs_ > 1000 / fps) {
            lastFrameMs_ = now;
            frameIdx_ = (frameIdx_ + 1) % (int)prof.frames[state_].size();
        }
        if (frameDoneSeq_ == frameReqSeq_ && frameReqSeq_ != consumedSeq_) {
            memcpy(buf_, frameBuf_, CV_W * CV_H * 2);
            consumedSeq_ = frameReqSeq_;
        }
        if (frameDoneSeq_ == frameReqSeq_) {
            if (frameMutex_) xSemaphoreTake(frameMutex_, portMAX_DELAY);
            frameReqPath_ = prof.frames[state_][frameIdx_];
            frameReqSeq_++;
            if (frameMutex_) xSemaphoreGive(frameMutex_);
        }
    } else {
        /* legacy procedural fallback */
        int hy = 110;
        g.ellipseGradient(120, hy, 70, 56, gfx::lv565(0xEDEDED), gfx::lv565(0x828282));
        drawFaceKitty(120, hy, p);
    }

    /* orbital comet rings, speed scales with loudness */
    float ringSpeed = 0.6f + s.env * 4.0f;
    float a1 = now * 0.0035f * ringSpeed;
    g.cometRing(120, 104, 100, 40, a1, 2, gfx::lv565(0xFFFFFF), 0.6f);
    if (s.env > 0.3f) {
        g.cometRing(120, 104, 110, 46, -a1 * 0.7f, 2, gfx::lv565(0x9A9A9A), 0.4f);
    }

    /* state FX + particles */
    applyStateFx(p, s);
    updateParticles(0.033f);
    drawParticles();

    /* in-canvas HUD: bottom strip */
    g.fillRect(0, CV_H - 22, CV_W - 1, CV_H - 1, gfx::lv565(0x0A0A0A));
    g.fillRect(0, CV_H - 22, CV_W - 1, CV_H - 22, gfx::lv565(0x303030));
    g.text(6, CV_H - 18, STATE_NAMES[state_], gfx::lv565(0xFFFFFF), 1);
    char sc[24];
    snprintf(sc, sizeof(sc), "SCORE %ld", score_);
    g.textRight(234, CV_H - 18, sc, gfx::lv565(0xB8B8B8), 1);
    if (combo_ > 1) {
        char cm[24];
        snprintf(cm, sizeof(cm), "COMBO x%d", comboMult(combo_));
        g.text(6, CV_H - 30, cm, gfx::lv565(0xFFFFFF), 1);
    }
    int obx = 130, oby = CV_H - 32, obw = 104, obh = 6;
    g.fillRect(obx, oby, obx + obw, oby + obh, gfx::lv565(0x1E1E1E));
    int of = (int)(obw * overdrive_);
    if (of > 0) {
        for (int x = 0; x < of; x++) {
            float t = (float)x / obw;
            g.fillRect(obx + x, oby, obx + x, oby + obh,
                       gfx::mix(gfx::lv565(0x9A9A9A), gfx::lv565(0xFFFFFF), t));
        }
    }
    g.text(obx, oby - 9, "OVERDRIVE", gfx::lv565(0x8A8A8A), 1);

    lv_obj_invalidate(canvas_);

    led.setEmotion(state_ == ST_RAGE ? LED_EMO_RAGE
                  : state_ == ST_SOLO ? LED_EMO_SOLO
                  : state_ == ST_SLEEP ? LED_EMO_SLEEP : LED_EMO_NONE);
}

/* ================================================================== */
/* Entry / exit                                                        */
/* ================================================================== */
static void hub_back_cb(lv_event_t*) {
    avatar_close();
    arcade::openHub();
}

void avatar_open() {
    score_ = 0;
    combo_ = 0;
    overdrive_ = 0;
    state_ = ST_IDLE;
    stateSince_ = 0;
    lastPlayMs_ = millis();
    perfectHits_ = 0;
    memset(sparks_, 0, sizeof(sparks_));
    memset(rings_, 0, sizeof(rings_));
    scanProfiles();
    loadProfile(curProfile_);

    frameBuf_ = (uint16_t*)heap_caps_malloc(CV_W * CV_H * 2, MALLOC_CAP_SPIRAM);
    frameMutex_ = xSemaphoreCreateMutex();
    loaderRun_ = true;
    xTaskCreatePinnedToCore(loaderLoop, "avload", TASK_STACK_LOADER, NULL, 1, &loaderTask_, 0);

    scr_ = ui::newScreenWithBar();
    canvas_ = arcade::makeCanvas(scr_, &buf_, &dsc_);
    g.buf = buf_;
    g.w = CV_W;
    g.h = CV_H;

    lv_obj_t* back = chrome::backBtn(scr_, hub_back_cb);
    (void)back;
    lv_obj_t* title = lv_label_create(scr_);
    lv_label_set_text(title, "LIVE METAL AVATAR");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(title, chrome::WHITE(), 0);
    lv_obj_set_style_text_letter_space(title, 2, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 30);
    lv_obj_t* hint = lv_label_create(scr_);
    lv_label_set_text(hint, "knob: avatar");
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(hint, chrome::MID(), 0);
    lv_obj_align(hint, LV_ALIGN_TOP_RIGHT, -8, 30);

    ui::loadScreen(scr_);
    tick_ = lv_timer_create(tick_cb, 33, NULL);

    ui::setClickHandler([]() {
        int n = (int)profiles_.size();
        if (n <= 0) return;
        loadProfile((curProfile_ + 1) % n);
        ui::toast(profiles_[curProfile_].name.c_str(), 1200);
    });
}

void avatar_close() {
    if (tick_) { lv_timer_del(tick_); tick_ = nullptr; }
    loaderRun_ = false;
    if (frameBuf_) {
        uint32_t t0 = millis();
        while (frameDoneSeq_ != frameReqSeq_ && millis() - t0 < 800) {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
        heap_caps_free(frameBuf_);
        frameBuf_ = nullptr;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
    loaderTask_ = nullptr;
    if (frameMutex_) { vSemaphoreDelete(frameMutex_); frameMutex_ = nullptr; }
    led.setEmotion(LED_EMO_NONE);
    arcade::freeCanvas(&buf_);
    g.buf = nullptr;
    if (scr_) { lv_obj_del(scr_); scr_ = nullptr; }
    canvas_ = nullptr;
    ui::setClickHandler(nullptr);
}

}  // namespace arcade
