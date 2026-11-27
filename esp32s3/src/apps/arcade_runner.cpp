/**
 * Arcade mode 2: Riff Runner / Cyber-Dodge.
 * Guitar-only controls: low notes / palm-mute chug = duck,
 * high notes / bends = jump, sharp pick attack = sound-wave shot.
 * Chrome-runner through an endless neon-silver corridor, spheres to
 * collect, barriers to jump, drones to duck, walls to blast.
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
static const int GROUND_Y = 238;         /* playfield floor */
static const int PX = 44;                /* player x */

enum ObType : uint8_t { OB_BARRIER = 0, OB_DRONE, OB_WALL, OB_SPHERE };

struct Obstacle {
    bool used = false;
    ObType type = OB_BARRIER;
    float x = 0, y = 0;
    int w = 0, h = 0;
};
struct Wave { bool used = false; float x = 0, y = 0, r = 2; };
struct Debris { bool used = false; float x, y, vx, vy; uint8_t life; };

static void drawGlitchFx();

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
static int bestKeyInt_ = 0;

static Obstacle obs_[10];
static Wave waves_[3];
static Debris debris_[16];
static float trailX_[6], trailY_[6];

static float mult_ = 1.0f;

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
    rs_ = RS_RUN;
    for (int i = 0; i < 6; i++) { trailX_[i] = PX; trailY_[i] = py_; }
}

static void manualJump() {
    if (rs_ == RS_RUN && py_ >= GROUND_Y - 10 && !duck_) vy_ = -8.2f;
}

static void spawnObstacle() {
    for (int i = 0; i < 10; i++) {
        Obstacle& o = obs_[i];
        if (o.used) continue;
        uint32_t r = esp_random() % 100;
        uint8_t diff = difficulty();
        /* brutal: more walls, easy: fewer */
        if (r < 40) {                        /* barrier: jump it */
            o.type = OB_BARRIER;
            o.w = 16;
            o.h = 26;
            o.x = 244;
            o.y = GROUND_Y - o.h;
        } else if (r < 70) {                 /* drone: duck under it */
            o.type = OB_DRONE;
            o.w = 18;
            o.h = 12;
            o.x = 244;
            o.y = 196 + (esp_random() % 22);
        } else if (r < 70 + (diff == DIFF_BRUTAL ? 16 : (diff == DIFF_EASY ? 6 : 11))) {
            o.type = OB_WALL;                /* must shoot it */
            o.w = 14;
            o.h = 58;
            o.x = 244;
            o.y = GROUND_Y - o.h;
        } else {                             /* sphere: collect */
            o.type = OB_SPHERE;
            o.w = 12;
            o.h = 12;
            o.x = 244;
            o.y = (esp_random() % 2) ? 150 : 190;
        }
        o.used = true;
        return;
    }
}

static bool hitTest(float ax, float ay, int aw, int ah, const Obstacle& o) {
    return ax + aw > o.x && ax < o.x + o.w && ay + ah > o.y && ay < o.y + o.h;
}

static void gameOver() {
    rs_ = RS_OVER;
    deathMs_ = millis();
    shakeX_ = 8;
    spawnDebris(PX, py_, 12);
    saveBest("runner_best", (int)score_);
}

/* ---------------- guitar controls ---------------- */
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

    if (wantJump && py_ >= GROUND_Y - 10 && !duck_) {
        vy_ = -8.2f;
    }
    duck_ = wantDuck && py_ >= GROUND_Y - 10;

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
    if (py_ > GROUND_Y - (duck_ ? 6 : 9)) {
        py_ = GROUND_Y - (duck_ ? 6 : 9);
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

    /* obstacles */
    for (int i = 0; i < 10; i++) {
        Obstacle& o = obs_[i];
        if (!o.used) continue;
        o.x -= speed_ * (o.type == OB_DRONE ? 1.2f : 1.0f);
        if (o.x < -30) { o.used = false; continue; }

        int pw = 14, ph = duck_ ? 10 : 18;
        float pyy = py_ - ph;

        if (o.type == OB_SPHERE) {
            if (hitTest(PX - 6, pyy, pw + 6, ph, o)) {
                o.used = false;
                score_ += 25;
                spawnDebris(o.x + 6, o.y + 6, 6);
            }
            continue;
        }
        if (hitTest(PX, pyy, pw, ph, o)) {
            if (o.type == OB_WALL) {
                /* wall only breaks to a sound wave */
                bool broke = false;
                for (int k = 0; k < 3; k++) {
                    Wave& w = waves_[k];
                    if (w.used && fabsf(w.x - (o.x + o.w / 2)) < w.r + 10 &&
                        fabsf(w.y - (o.y + o.h / 2)) < w.r + 30) {
                        o.used = false;
                        w.used = false;
                        broke = true;
                        score_ += 15;
                        spawnDebris(o.x + o.w / 2, o.y + o.h / 2, 10);
                        break;
                    }
                }
                if (!broke) { gameOver(); return; }
            } else {
                gameOver();
                return;
            }
        }
    }

    /* waves fly right */
    for (int i = 0; i < 3; i++) {
        Wave& w = waves_[i];
        if (!w.used) continue;
        w.x += 7;
        w.r += 0.35f;
        if (w.x > 250) w.used = false;
        for (int k = 0; k < 10; k++) {
            Obstacle& o = obs_[k];
            if (!o.used || o.type == OB_SPHERE || o.type == OB_WALL) continue;
            if (w.x + w.r > o.x && w.x - w.r < o.x + o.w &&
                w.y + w.r > o.y && w.y - w.r < o.y + o.h) {
                o.used = false;
                w.used = false;
                score_ += 15;
                spawnDebris(o.x + o.w / 2, o.y + o.h / 2, 8);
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

/* ---------------- rendering ---------------- */
static void drawChromeBall(int cx, int cy, int r) {
    g.fillCircle(cx, cy, r + 2, gfx::lv565(0x505050));
    g.fillCircle(cx, cy, r, gfx::lv565(0xFFFFFF));
    g.fillCircle(cx - r / 3, cy - r / 3, r / 3, gfx::lv565(0xFFFFFF));
    g.arc(cx, cy, r + 2, 180, 360, 1, gfx::lv565(0xE0E0E0));
}

static void drawGame(uint32_t now) {
    g.clear(gfx::lv565(0x000000));
    if (shakeX_ > 0 && millis() - deathMs_ < 500) shakeX_ = (int)((esp_random() % 7) - 3);
    else shakeX_ = 0;

    /* parallax corridor lines */
    int off = (int)(runFrames_ * speed_) % 40;
    for (int x = -off; x < CV_W; x += 40) {
        g.fillRect(x, HUD_H, x, GROUND_Y, gfx::lv565(0x141414));
    }
    for (int y = 0; y < 4; y++) {
        int yy = GROUND_Y - 6 - y * 26 - (int)((long)(runFrames_ * speed_ * (0.5f + y * 0.2f)) % 26);
        if (yy < HUD_H + 4) continue;
        g.fillRect(0, yy, CV_W - 1, yy, gfx::lv565(y == 0 ? 0x3A3A3A : 0x1C1C1C));
    }
    /* floor */
    g.fillRect(0, GROUND_Y, CV_W - 1, GROUND_Y + 2, gfx::lv565(0xE0E0E0));
    g.fillRect(0, GROUND_Y + 3, CV_W - 1, GROUND_Y + 3, gfx::lv565(0x606060));
    /* ceiling hint */
    g.fillRect(0, HUD_H, CV_W - 1, HUD_H, gfx::lv565(0x303030));

    /* obstacles */
    for (int i = 0; i < 10; i++) {
        Obstacle& o = obs_[i];
        if (!o.used) continue;
        int x0 = (int)o.x + shakeX_, x1 = x0 + o.w;
        int y0 = (int)o.y, y1 = y0 + o.h;
        switch (o.type) {
            case OB_BARRIER:
            case OB_WALL:
                g.fillRect(x0, y0, x1, y1, gfx::lv565(0x141414));
                g.roundedBorder(x0, y0, x1, y1, 2, 1,
                                o.type == OB_WALL ? gfx::lv565(0xFFFFFF) : gfx::lv565(0xB8B8B8));
                if (o.type == OB_WALL) {
                    for (int yy = y0 + 4; yy < y1 - 4; yy += 8)
                        g.fillRect(x0 + 3, yy, x1 - 3, yy + 1, gfx::lv565(0x606060));
                }
                break;
            case OB_DRONE:
                g.fillRounded(x0, y0, x1, y1, 5, gfx::lv565(0x141414));
                g.roundedBorder(x0, y0, x1, y1, 5, 1, gfx::lv565(0xB8B8B8));
                g.fillCircle(x0 + o.w / 2, y0 + o.h / 2, 2,
                             ((now / 200) & 1) ? gfx::lv565(0xFFFFFF) : gfx::lv565(0x505050));
                break;
            case OB_SPHERE: {
                int cx = x0 + 6, cy = y0 + 6 + (int)(sinf(now * 0.006f + i) * 4);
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
            g.fillEllipse(PX + shakeX_, cy + 4, 9, 5, gfx::lv565(0xFFFFFF));
            g.fillEllipse(PX + shakeX_ - 2, cy + 3, 3, 2, gfx::lv565(0x3A3A3A));
        } else {
            drawChromeBall(PX + shakeX_, cy, 7);
        }
        /* jet trail under the ball when jumping */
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
    /* speed bar */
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
        g.textCentered(120, 90, "RIFF RUNNER", gfx::lv565(0xFFFFFF), 2);
        g.textCentered(120, 118, "LOW NOTE = DUCK", gfx::lv565(0xB0B0B0), 1);
        g.textCentered(120, 132, "HIGH NOTE = JUMP", gfx::lv565(0xB0B0B0), 1);
        g.textCentered(120, 146, "ATTACK = SHOOT", gfx::lv565(0xB0B0B0), 1);
        char db[32];
        snprintf(db, sizeof(db), "DIFFICULTY: %s", diffName(difficulty()));
        g.textCentered(120, 168, db, gfx::lv565(0x8A8A8A), 1);
        g.textCentered(120, 196, "PLAY A CHORD OR", gfx::lv565(0xFFFFFF), 1);
        g.textCentered(120, 208, "TAP TO LAUNCH", gfx::lv565(0xFFFFFF), 1);
        if ((now / 500) & 1) g.fillRect(0, 222, CV_W - 1, 223, gfx::lv565(0xC0C0C0));
    } else if (rs_ == RS_OVER) {
        if (millis() - deathMs_ < 700) drawGlitchFx();
        g.fillRect(20, 88, 220, 176, gfx::lv565(0x0A0A0A));
        g.roundedBorder(20, 88, 220, 176, 10, 1, gfx::lv565(0xC0C0C0));
        g.textCentered(120, 104, "WRECKED", gfx::lv565(0xFFFFFF), 2);
        char s1[32], s2[32], s3[32];
        snprintf(s1, sizeof(s1), "SCORE %ld", score_);
        snprintf(s2, sizeof(s2), "BEST %d", best("runner_best"));
        snprintf(s3, sizeof(s3), "DIST %ldm", (long)(runFrames_ * speed_ / 30));
        g.textCentered(120, 128, s1, gfx::lv565(0xE8E8E8), 1);
        g.textCentered(120, 142, s2, gfx::lv565(0x909090), 1);
        g.textCentered(120, 156, s3, gfx::lv565(0x909090), 1);
        if ((now / 400) & 1)
            g.textCentered(120, 164, "TAP TO RETRY", gfx::lv565(0xFFFFFF), 1);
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
        if (controls.encoderClick() || s.env > 0.12f || dsp.takeOnset()) resetGame();
    } else if (rs_ == RS_OVER) {
        if (millis() - deathMs_ > 900 &&
            (controls.encoderClick() || dsp.takeOnset())) {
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
    mult_ = diffSpeed(difficulty());
    (void)mult_;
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

    /* tap anywhere on the canvas = jump / start */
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
