/**
 * Arcade mode 2: Riff Runner / Cyber-Dodge.
 * Guitar-only controls (plus footswitch / touch fallback):
 *   low notes / palm-mute chug = duck under laser gates,
 *   high notes / bends = jump over ground spikes,
 *   sharp pick attack = sound-wave shot that shatters chrome monoliths.
 * Synthwave perspective grid parallax, ramping speed, runner_best.
 */
#include "arcade_common.h"
#include "ui_desktop.h"
#include "ui_theme.h"
#include "gfx.h"
#include "storage_manager.h"
#include "guitar_dsp.h"
#include "controls.h"
#include "config.h"
#include <math.h>

namespace arcade {

using gfx::Gfx;

/* ---------------- world layout ---------------- */
static const int HUD_H = 22;
static const int GROUND_Y = 238;
static const int PX = 44;                /* player x */
static const int HY = 100;               /* synthwave horizon */

enum ObType : uint8_t {
    OB_SPIKES = 0,     /* ground spikes: jump over */
    OB_LASER,          /* overhead laser gate: duck under */
    OB_MONOLITH,       /* chrome monolith: blast it with a sound wave */
    OB_SPHERE          /* collectible */
};

struct Obstacle {
    bool used = false;
    ObType type = OB_SPIKES;
    float x = 0, y = 0;
    int w = 0, h = 0;
    uint8_t hp = 1;
};
struct Wave { bool used = false; float x = 0, y = 0, r = 2; };
struct Debris { bool used = false; float x, y, vx, vy; uint8_t life; };

static lv_obj_t* scr_ = nullptr;
static lv_obj_t* canvas_ = nullptr;
static lv_timer_t* tick_ = nullptr;
static Gfx g;
static uint16_t* buf_ = nullptr;
static lv_img_dsc_t dsc_;

enum RunState : uint8_t { RS_READY = 0, RS_RUN, RS_OVER };
static RunState rs_ = RS_READY;

static float py_ = 0, vy_ = 0;
static bool duck_ = false;
static float speed_ = 3.0f;
static long score_ = 0;
static uint32_t runFrames_ = 0;
static int spawnCountdown_ = 60;
static uint32_t lastShotMs_ = 0;
static uint32_t deathMs_ = 0;
static int shakeX_ = 0;

/* jump feel: coyote time + input buffer */
static uint32_t lastGroundedMs_ = 0;
static uint32_t bufferedJumpMs_ = 0;

static Obstacle obs_[10];
static Wave waves_[3];
static Debris debris_[16];
static float trailX_[6], trailY_[6];

/* synthwave starfield (fixed seeds, drawn with slow drift) */
struct Star { uint8_t x, y, tw; };
static Star stars_[26];
static bool starsInit_ = false;

static void drawGlitchFx();

/* ---------------- helpers ---------------- */
static void spawnDebris(float x, float y, int n) {
    for (int i = 0; i < 16 && n > 0; i++) {
        Debris& d = debris_[i];
        if (d.used) continue;
        d.used = true;
        d.x = x;
        d.y = y;
        d.vx = (float)((esp_random() % 60) - 30) / 10.0f + 1.0f;
        d.vy = -(float)((esp_random() % 50) / 10.0f) - 1.0f;
        d.life = 6 + esp_random() % 10;
        n--;
    }
}

static void resetGame() {
    for (int i = 0; i < 10; i++) obs_[i].used = false;
    for (int i = 0; i < 3; i++) waves_[i].used = false;
    for (int i = 0; i < 16; i++) debris_[i].used = false;
    py_ = GROUND_Y - 9;
    vy_ = 0;
    duck_ = false;
    speed_ = 3.0f * diffSpeed(difficulty());
    score_ = 0;
    runFrames_ = 0;
    spawnCountdown_ = 60;
    lastShotMs_ = 0;
    lastGroundedMs_ = millis();
    bufferedJumpMs_ = 0;
    rs_ = RS_RUN;
    for (int i = 0; i < 6; i++) { trailX_[i] = PX; trailY_[i] = py_; }
}

static void manualJump() {
    if (rs_ != RS_RUN) return;
    bool grounded = py_ >= GROUND_Y - 10 && !duck_;
    if (grounded) {
        vy_ = -8.2f;
        lastGroundedMs_ = 0;
    } else {
        bufferedJumpMs_ = millis();   /* jump buffer: fire on landing */
    }
}

static void spawnObstacle() {
    for (int i = 0; i < 10; i++) {
        Obstacle& o = obs_[i];
        if (o.used) continue;
        uint32_t r = esp_random() % 100;
        uint8_t diff = difficulty();
        if (r < 38) {                        /* ground spikes: jump */
            o.type = OB_SPIKES;
            o.w = 26;
            o.h = 22;
            o.x = 244;
            o.y = GROUND_Y - o.h;
            o.hp = 255;                      /* indestructible */
        } else if (r < 64) {                 /* laser gate: duck */
            o.type = OB_LASER;
            o.w = 26;
            o.h = 0;                         /* hitbox computed vertically */
            o.x = 244;
            o.y = HUD_H;
            o.hp = 1;                        /* emitter can be shot out */
        } else if (r < 64 + (diff == DIFF_BRUTAL ? 16 : (diff == DIFF_EASY ? 6 : 11))) {
            o.type = OB_MONOLITH;            /* must blast it */
            o.w = 22;
            o.h = 62;
            o.x = 244;
            o.y = GROUND_Y - o.h;
            o.hp = 1;
        } else {                             /* sphere: collect */
            o.type = OB_SPHERE;
            o.w = 12;
            o.h = 12;
            o.x = 244;
            o.y = (esp_random() % 2) ? 150 : 190;
            o.hp = 255;
        }
        o.used = true;
        return;
    }
}

/* laser gate hitbox: the full hanging column + beam band */
static bool laserBox(const Obstacle& o, int& x0, int& y0, int& x1, int& y1) {
    x0 = (int)o.x;
    y0 = HUD_H;
    x1 = x0 + o.w;
    y1 = 220;                    /* beam band bottom; standing body enters it */
    return true;
}

static bool hitBox(float ax, float ay, int aw, int ah, int x0, int y0, int x1, int y1) {
    return ax + aw > x0 && ax < x1 && ay + ah > y0 && ay < y1;
}

static void gameOver() {
    rs_ = RS_OVER;
    deathMs_ = millis();
    shakeX_ = 8;
    spawnDebris(PX, py_, 12);
    saveBest("runner_best", (int)score_);
}

/* ---------------- guitar + fallback controls ---------------- */
static void readControls(const GuitarSnapshot& s, uint32_t now) {
    SysConfig c = storage.getConfig();

    /* high notes / bends -> jump */
    bool wantJump = s.pitchHz > c.soloHz && s.env > 0.06f;
    /* low palm-mute chug -> duck */
    bool wantDuck = s.env > 0.02f && s.pitchHz > 0 && s.pitchHz < 110.0f;
    if (s.env > 0.02f && s.pitchHz == 0 && s.bands[0] + s.bands[1] > 0.8f) wantDuck = true;

    if (controls.encoderClick() || controls.extClick()) wantJump = true;
    int32_t enc = controls.takeEncoderSteps();
    if (enc != 0) wantJump = true;

    bool grounded = py_ >= GROUND_Y - 10 && !duck_;
    if (grounded) lastGroundedMs_ = now;

    if (wantJump) {
        if (grounded || now - lastGroundedMs_ < 80) {   /* coyote time */
            vy_ = -8.2f;
            lastGroundedMs_ = 0;
        } else {
            bufferedJumpMs_ = now;                       /* input buffer */
        }
    }
    duck_ = wantDuck && py_ >= GROUND_Y - 10;

    /* landing fires a buffered jump */
    if (!grounded && py_ >= GROUND_Y - 10 && vy_ > 0 &&
        bufferedJumpMs_ && now - bufferedJumpMs_ < 120) {
        vy_ = -8.2f;
        bufferedJumpMs_ = 0;
    }
    if (py_ >= GROUND_Y - 10) bufferedJumpMs_ = 0;

    /* sharp attack -> sound wave */
    if (dsp.takeOnset() && now - lastShotMs_ > 280) {
        for (int i = 0; i < 3; i++) {
            Wave& w = waves_[i];
            if (!w.used) {
                w.used = true;
                w.x = PX + 10;
                w.y = py_ - 6;
                w.r = 3;
                lastShotMs_ = now;
                break;
            }
        }
    }
}

/* ---------------- simulation ---------------- */
static void stepGame(uint32_t now) {
    float dm = diffSpeed(difficulty());

    /* player physics */
    vy_ += 0.45f;
    py_ += vy_;
    if (py_ > GROUND_Y - (duck_ ? 7 : 9)) {
        py_ = GROUND_Y - (duck_ ? 7 : 9);
        vy_ = 0;
    }
    if (py_ < 40) { py_ = 40; vy_ = 0; }

    /* trail */
    for (int i = 5; i > 0; i--) { trailX_[i] = trailX_[i - 1]; trailY_[i] = trailY_[i - 1]; }
    trailX_[0] = PX;
    trailY_[0] = py_ - 6;

    speed_ += 0.0022f * dm;
    if (speed_ > 6.8f * dm) speed_ = 6.8f * dm;
    runFrames_++;

    /* spawner */
    if (--spawnCountdown_ <= 0) {
        spawnObstacle();
        spawnCountdown_ = (int)((95 + esp_random() % 60) / dm);
    }

    /* player hitbox */
    int ph = duck_ ? 8 : 18;
    int pw = 14;
    float pyy = py_ - ph - (duck_ ? 1 : 0);

    /* obstacles */
    for (int i = 0; i < 10; i++) {
        Obstacle& o = obs_[i];
        if (!o.used) continue;
        o.x -= speed_ * 1.0f;
        if (o.x < -40) { o.used = false; continue; }

        if (o.type == OB_SPHERE) {
            if (hitBox(PX - 6, pyy, pw + 6, ph, (int)o.x, (int)o.y, (int)o.x + o.w, (int)o.y + o.h)) {
                o.used = false;
                score_ += 25;
                spawnDebris(o.x + 6, o.y + 6, 6);
            }
            continue;
        }

        int x0, y0, x1, y1;
        if (o.type == OB_LASER) {
            laserBox(o, x0, y0, x1, y1);
        } else {
            x0 = (int)o.x; y0 = (int)o.y;
            x1 = x0 + o.w; y1 = y0 + o.h;
        }
        if (hitBox(PX, pyy, pw, ph, x0, y0, x1, y1)) {
            gameOver();
            return;
        }
    }

    /* sound waves fly right; they shatter monoliths and laser emitters */
    for (int i = 0; i < 3; i++) {
        Wave& w = waves_[i];
        if (!w.used) continue;
        w.x += 7;
        w.r += 0.35f;
        if (w.x > 250) w.used = false;
        for (int k = 0; k < 10; k++) {
            Obstacle& o = obs_[k];
            if (!o.used || (o.type != OB_MONOLITH && o.type != OB_LASER)) continue;
            int x0, y0, x1, y1;
            if (o.type == OB_LASER) laserBox(o, x0, y0, x1, y1);
            else { x0 = (int)o.x; y0 = (int)o.y; x1 = x0 + o.w; y1 = y0 + o.h; }
            if (w.x + w.r > x0 && w.x - w.r < x1 && w.y + w.r > y0 && w.y - w.r < y1) {
                o.used = false;
                w.used = false;
                score_ += 15;
                spawnDebris((x0 + x1) / 2, (y0 + y1) / 2, 10);
                break;
            }
        }
    }

    /* debris */
    for (int i = 0; i < 16; i++) {
        Debris& d = debris_[i];
        if (!d.used) continue;
        d.x += d.vx;
        d.y += d.vy;
        d.vy += 0.25f;
        d.x -= speed_ * 0.4f;
        if (--d.life <= 0 || d.y > GROUND_Y) d.used = false;
    }

    score_ += (long)(speed_ * 0.4f);
}

/* ---------------- rendering: synthwave parallax ---------------- */
static void drawParallax(uint32_t now) {
    /* starfield above the horizon with slow drift + twinkle */
    if (!starsInit_) {
        for (auto& st : stars_) {
            st.x = esp_random() % 240;
            st.y = HUD_H + 4 + esp_random() % (HY - HUD_H - 10);
            st.tw = esp_random() % 255;
        }
        starsInit_ = true;
    }
    int drift = (int)(runFrames_ * speed_ * 0.10f) % 260;
    for (auto& st : stars_) {
        int sx = st.x - drift;
        if (sx < 0) sx += 260;
        if (sx >= 240) continue;
        uint8_t tw = st.tw + (now / 300 & 0xFF);
        uint16_t c = gfx::mix(gfx::lv565(0x303030), gfx::lv565(0x909090), (tw % 255) / 255.0f);
        g.px(sx, st.y, c);
    }

    /* horizon glow */
    g.hLineFade(0, 239, HY, gfx::lv565(0xFFFFFF), gfx::lv565(0x303030));
    g.fillRect(0, HY + 1, 239, HY + 1, gfx::lv565(0x606060));

    /* converging vertical grid lines (static walls) */
    for (int k = -6; k <= 6; k++) {
        if (k == 0) continue;
        float bx = 120 + k * 38.0f;
        float dx = (bx - 120) / 22.0f;
        float dy = (GROUND_Y - HY) / 22.0f;
        float fx = 120, fy = HY;
        for (int step = 0; step < 22; step++) {
            fx += dx;
            fy += dy;
            float t = step / 22.0f;
            uint16_t c = gfx::mix(gfx::lv565(0x141414), gfx::lv565(0x4A4A4A), t);
            g.px((int)fx, (int)fy, c);
        }
    }

    /* horizontal z-lines rushing toward the viewer */
    float dm = diffSpeed(difficulty());
    int SP = 24;
    float phi = fmodf(runFrames_ * speed_ * dm * 0.9f, SP);
    float C = (GROUND_Y - HY) * SP;
    for (int zi = 1; zi <= 9; zi++) {
        float d = zi * SP - phi;
        if (d < SP * 0.45f) continue;
        float y = HY + C / d;
        if (y < HY + 3 || y > GROUND_Y - 2) continue;
        float prox = 1.0f - (d / (SP * 9));
        uint16_t c = gfx::mix(gfx::lv565(0x181818), gfx::lv565(0xB0B0B0), prox * prox);
        g.fillRect(0, (int)y, 239, (int)y, c);
    }
}

static void drawChromeBall(int cx, int cy, int r) {
    g.fillCircle(cx, cy, r + 2, gfx::lv565(0x505050));
    g.fillCircle(cx, cy, r, gfx::lv565(0xFFFFFF));
    g.arc(cx, cy, r + 2, 180, 360, 1, gfx::lv565(0xE0E0E0));
}

static void drawGame(uint32_t now) {
    g.clear(gfx::lv565(0x000000));
    if (shakeX_ > 0 && millis() - deathMs_ < 500) shakeX_ = (int)((esp_random() % 7) - 3);
    else shakeX_ = 0;

    drawParallax(now);

    /* ground strip */
    g.fillRect(0, GROUND_Y, CV_W - 1, GROUND_Y + 2, gfx::lv565(0xE0E0E0));
    g.fillRect(0, GROUND_Y + 3, CV_W - 1, GROUND_Y + 3, gfx::lv565(0x606060));

    /* obstacles */
    for (int i = 0; i < 10; i++) {
        Obstacle& o = obs_[i];
        if (!o.used) continue;
        int x0 = (int)o.x + shakeX_, x1 = x0 + o.w;
        switch (o.type) {
            case OB_SPIKES: {
                int base = GROUND_Y;
                for (int t = 0; t < 3; t++) {
                    int sx = x0 + t * 9;
                    g.fillTri(sx, base, sx + 4, base - o.h, sx + 8, base, gfx::lv565(0x8A8A8A));
                    g.fillTri(sx + 3, base, sx + 4, base - o.h, sx + 5, base, gfx::lv565(0xFFFFFF));
                }
                g.fillRect(x0, base - 2, x1, base - 1, gfx::lv565(0x303030));
                break;
            }
            case OB_LASER: {
                int ex0 = (int)o.x, ex1 = ex0 + o.w;
                /* hanging emitter column */
                g.fillRect(ex0 + 4, HUD_H, ex1 - 4, 196, gfx::lv565(0x101010));
                g.roundedBorder(ex0 + 4, HUD_H, ex1 - 4, 196, 3, 1, gfx::lv565(0x8A8A8A));
                for (int yy = HUD_H + 8; yy < 192; yy += 12)
                    g.fillRect(ex0 + 8, yy, ex1 - 8, yy + 1, gfx::lv565(0x3A3A3A));
                /* lens */
                g.fillCircle((ex0 + ex1) / 2, 206, 6, gfx::lv565(0x2A2A2A));
                g.fillCircle((ex0 + ex1) / 2, 206, 4,
                             ((now / 160) & 1) ? gfx::lv565(0xFFFFFF) : gfx::lv565(0xB0B0B0));
                /* beam band */
                bool beamOn = ((now / 160) & 1);
                g.fillRect(ex0, 208, ex1, 218, gfx::lv565(beamOn ? 0x101010 : 0x181818));
                g.fillRect(ex0, 211, ex1, 214, gfx::lv565(beamOn ? 0xFFFFFF : 0xC0C0C0));
                g.fillRect(ex0, 210, ex1, 210, gfx::lv565(0x707070));
                g.fillRect(ex0, 215, ex1, 215, gfx::lv565(0x707070));
                break;
            }
            case OB_MONOLITH: {
                int y0 = (int)o.y, y1 = y0 + o.h;
                g.fillRect(x0, y0, x1, y1, gfx::lv565(0x181818));
                g.roundedBorder(x0, y0, x1, y1, 2, 1, gfx::lv565(0xFFFFFF));
                /* engraved seams + rivets */
                for (int yy = y0 + 6; yy < y1 - 6; yy += 10)
                    g.fillRect(x0 + 3, yy, x1 - 3, yy + 1, gfx::lv565(0x505050));
                for (int yy = y0 + 8; yy < y1 - 4; yy += 16) {
                    g.fillCircle(x0 + 6, yy, 2, gfx::lv565(0xC0C0C0));
                    g.fillCircle(x1 - 6, yy, 2, gfx::lv565(0xC0C0C0));
                }
                /* core glow pulses: the weak point */
                int cy = (y0 + y1) / 2;
                g.fillCircle((x0 + x1) / 2, cy, 5,
                             ((now / 200) & 1) ? gfx::lv565(0xFFFFFF) : gfx::lv565(0x909090));
                break;
            }
            case OB_SPHERE: {
                int cx = x0 + 6, cy = (int)o.y + 6 + (int)(sinf(now * 0.006f + i) * 4);
                g.fillCircle(cx, cy, 7, gfx::lv565(0x707070));
                g.fillCircle(cx, cy, 5, gfx::lv565(0xE8E8E8));
                g.fillCircle(cx - 2, cy - 2, 2, gfx::lv565(0xFFFFFF));
                break;
            }
        }
    }

    /* sound waves */
    for (int i = 0; i < 3; i++) {
        Wave& w = waves_[i];
        if (!w.used) continue;
        g.arc((int)w.x, (int)w.y, (int)w.r, 0, 360, 2, gfx::lv565(0xFFFFFF));
        g.arc((int)w.x, (int)w.y, (int)w.r + 4, 0, 360, 1, gfx::lv565(0x808080));
    }

    /* debris */
    for (int i = 0; i < 16; i++) {
        Debris& d = debris_[i];
        if (!d.used) continue;
        g.fillCircle((int)d.x, (int)d.y, 2, gfx::lv565(d.life > 6 ? 0xFFFFFF : 0x808080));
    }

    /* player + trail */
    if (rs_ == RS_RUN || rs_ == RS_READY) {
        for (int i = 5; i >= 1; i--) {
            g.fillCircle((int)trailX_[i] - i * 4, (int)trailY_[i], 4 - i / 2,
                         gfx::lv565(0x2E2E2E + (0x20 * (6 - i))));
        }
        int cy = (int)py_ - (duck_ ? 5 : 9);
        if (duck_) {
            g.fillEllipse(PX + shakeX_, cy + 4, 10, 4, gfx::lv565(0xFFFFFF));
            g.fillEllipse(PX + shakeX_ - 2, cy + 3, 3, 2, gfx::lv565(0x3A3A3A));
        } else {
            drawChromeBall(PX + shakeX_, cy, 7);
        }
        if (py_ < GROUND_Y - 12) {
            g.thickLine(PX + shakeX_, cy + 9, PX + shakeX_ - 6, cy + 16, 2, gfx::lv565(0x909090));
        }
    }

    /* HUD strip */
    g.fillRect(0, 0, CV_W - 1, HUD_H - 1, gfx::lv565(0x0A0A0A));
    g.fillRect(0, HUD_H - 1, CV_W - 1, HUD_H - 1, gfx::lv565(0x303030));
    char sc[24];
    snprintf(sc, sizeof(sc), "SCORE %ld", score_);
    g.text(6, 6, sc, gfx::lv565(0xFFFFFF), 1);
    char bs[24];
    snprintf(bs, sizeof(bs), "BEST %d", best("runner_best"));
    g.textRight(234, 6, bs, gfx::lv565(0x909090), 1);
    int sbw = 60;
    float sf = (speed_ - 3.0f * diffSpeed(difficulty())) / (3.8f * diffSpeed(difficulty()));
    if (sf < 0) sf = 0;
    if (sf > 1) sf = 1;
    g.fillRect(90, 10, 90 + sbw, 14, gfx::lv565(0x1E1E1E));
    g.fillRect(90, 10, 90 + (int)(sbw * sf), 14, gfx::lv565(0xE0E0E0));
    g.text(90, 1, "VELOCITY", gfx::lv565(0x606060), 1);

    /* overlays */
    if (rs_ == RS_READY) {
        g.fillRect(0, HUD_H, CV_W - 1, GROUND_Y, gfx::lv565(0x000000));
        drawParallax(now);
        g.bevelPanel(16, 66, 224, 208, 10);
        g.textCentered(120, 80, "RIFF RUNNER", gfx::lv565(0xFFFFFF), 2);
        g.textCentered(120, 106, "LOW NOTE = DUCK LASERS", gfx::lv565(0xB8B8B8), 1);
        g.textCentered(120, 120, "HIGH NOTE = JUMP SPIKES", gfx::lv565(0xB8B8B8), 1);
        g.textCentered(120, 134, "ATTACK = BLAST MONOLITHS", gfx::lv565(0xB8B8B8), 1);
        char db[32];
        snprintf(db, sizeof(db), "DIFFICULTY: %s", diffName(difficulty()));
        g.textCentered(120, 156, db, gfx::lv565(0x8A8A8A), 1);
        g.textCentered(120, 180, "PLAY A CHORD OR TAP", gfx::lv565(0xFFFFFF), 1);
        if ((now / 500) & 1) g.fillRect(0, 218, CV_W - 1, 219, gfx::lv565(0xC0C0C0));
    } else if (rs_ == RS_OVER) {
        if (millis() - deathMs_ < 700) drawGlitchFx();
        g.bevelPanel(20, 88, 220, 176, 10);
        g.textCentered(120, 102, "WRECKED", gfx::lv565(0xFFFFFF), 2);
        char s1[32], s2[32], s3[32];
        snprintf(s1, sizeof(s1), "SCORE %ld", score_);
        snprintf(s2, sizeof(s2), "BEST %d", best("runner_best"));
        snprintf(s3, sizeof(s3), "DIST %ldm", (long)(runFrames_ * speed_ / 30));
        g.textCentered(120, 126, s1, gfx::lv565(0xE8E8E8), 1);
        g.textCentered(120, 140, s2, gfx::lv565(0x909090), 1);
        g.textCentered(120, 154, s3, gfx::lv565(0x909090), 1);
        if ((now / 400) & 1)
            g.textCentered(120, 162, "TAP TO RETRY", gfx::lv565(0xFFFFFF), 1);
    }

    lv_obj_invalidate(canvas_);
}

static void drawGlitchFx() {
    for (int i = 0; i < 5; i++) {
        int x = esp_random() % 180;
        int y = esp_random() % 240;
        int w = 30 + esp_random() % 50;
        g.fillRect(x, y, x + w, y + 3 + esp_random() % 5,
                   (esp_random() & 1) ? gfx::lv565(0xFFFFFF) : gfx::lv565(0x808080));
    }
}

/* ---------------- tick ---------------- */
static void tick_cb(lv_timer_t*) {
    uint32_t now = millis();
    GuitarSnapshot s = dsp.snapshot();

    if (rs_ == RS_RUN) {
        readControls(s, now);
        stepGame(now);
    } else if (rs_ == RS_READY) {
        if (controls.encoderClick() || controls.extClick() || s.env > 0.12f || dsp.takeOnset())
            resetGame();
    } else if (rs_ == RS_OVER) {
        if (millis() - deathMs_ > 900 &&
            (controls.encoderClick() || controls.extClick() || dsp.takeOnset())) {
            rs_ = RS_READY;
        }
    }

    drawGame(now);
}

/* ---------------- entry / exit ---------------- */
static void hub_back_cb(lv_event_t*) {
    runner_close();
    arcade::openHub();
}

void runner_open() {
    rs_ = RS_READY;
    scr_ = ui::newScreenWithBar();
    canvas_ = arcade::makeCanvas(scr_, &buf_, &dsc_);
    g.buf = buf_;
    g.w = CV_W;
    g.h = CV_H;
    lv_obj_add_flag(canvas_, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* back = chrome::backBtn(scr_, hub_back_cb);
    (void)back;
    lv_obj_t* title = lv_label_create(scr_);
    lv_label_set_text(title, "RIFF RUNNER");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(title, chrome::WHITE(), 0);
    lv_obj_set_style_text_letter_space(title, 2, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 30);

    lv_obj_add_event_cb(canvas_, [](lv_event_t*) {
        if (rs_ == RS_READY) resetGame();
        else if (rs_ == RS_OVER && millis() - deathMs_ > 900) rs_ = RS_READY;
        else if (rs_ == RS_RUN) manualJump();
    }, LV_EVENT_CLICKED, nullptr);

    ui::loadScreen(scr_);
    tick_ = lv_timer_create(tick_cb, 33, NULL);
    ui::setClickHandler([]() {
        if (rs_ == RS_READY) resetGame();
        else if (rs_ == RS_OVER && millis() - deathMs_ > 900) rs_ = RS_READY;
        else manualJump();
    });
}

void runner_close() {
    if (tick_) { lv_timer_del(tick_); tick_ = nullptr; }
    arcade::freeCanvas(&buf_);
    g.buf = nullptr;
    if (scr_) { lv_obj_del(scr_); scr_ = nullptr; }
    canvas_ = nullptr;
    rs_ = RS_READY;
    ui::setClickHandler(nullptr);
}

}  // namespace arcade
