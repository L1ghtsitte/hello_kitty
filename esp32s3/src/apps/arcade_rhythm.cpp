/**
 * Arcade mode 3: Rhythm & Killswitch Trainer.
 * The note track runs on the AUDIO clock, not millis(): synthesized
 * kick/snare/hat drums (Core-1 mixer) act as the master beat clock, a
 * metronome click or a real drum loop from /drums through the PCM5102A
 * can be selected instead. Pick attacks (or the footswitch) are judged
 * against the beat: PERFECT fires a white flash + WS2812B impulse,
 * GOOD a silver flash, MISS shakes the screen.
 */
#include "arcade_common.h"
#include "ui_desktop.h"
#include "ui_theme.h"
#include "gfx.h"
#include "storage_manager.h"
#include "guitar_dsp.h"
#include "audio_engine.h"
#include "controls.h"
#include "led_fx.h"
#include "config.h"
#include <math.h>
#include <vector>

namespace arcade {

using gfx::Gfx;

static void buildResultUI();
void rhythm_restart();

static const int HUD_H = 22;
static const int HIT_Y = 232;
static const int SPAWN_Y = HUD_H + 6;
static const int TRAVEL_MS = 1400;

static lv_obj_t* scr_ = nullptr;
static lv_obj_t* canvas_ = nullptr;
static lv_timer_t* tick_ = nullptr;
static Gfx g;
static uint16_t* buf_ = nullptr;
static lv_img_dsc_t dsc_;

enum Phase : uint8_t { PH_SETUP = 0, PH_RUN, PH_RESULT };
static Phase phase_ = PH_SETUP;

enum BeatSrc : uint8_t { SRC_SYNTH = 0, SRC_CLICK, SRC_FILE };
static lv_obj_t* spinBpm_ = nullptr;
static lv_obj_t* ddSrc_ = nullptr;
static lv_obj_t* btnStart_ = nullptr;

static float bpm_ = 120;
static BeatSrc src_ = SRC_SYNTH;
static std::vector<String> drumFiles_;

/* play state */
static uint32_t beatClockT0_ = 0;
static float beatMs_ = 500;
static int beatsTotal_ = 64;
static long score_ = 0;
static int combo_ = 0;
static int maxCombo_ = 0;
static int perfect_ = 0, good_ = 0, misses_ = 0;
static float mult_ = 1.0f;
static uint32_t lastJudgeMs_ = 0;
static int lastJudge_ = -1;              /* 0 miss, 1 good, 2 perfect */
static uint32_t flashUntil_ = 0;
static uint32_t flashT0_ = 0;
static uint32_t shakeUntil_ = 0;

/* audio-clock accumulation for looping drum files */
static uint32_t filePosLast_ = 0;
static uint64_t filePosAbs_ = 0;

static const int MAX_MARKERS = 8;
static int markerBeat_[MAX_MARKERS];
static int markerHead_ = 0;

static void judgeLabel(char* out, size_t n) {
    switch (lastJudge_) {
        case 2: strncpy(out, "PERFECT", n - 1); break;
        case 1: strncpy(out, "GOOD", n - 1); break;
        case 0: strncpy(out, "MISS", n - 1); break;
        default: out[0] = 0; break;
    }
    out[n - 1] = 0;
}

static float multFor(int combo) {
    if (combo >= 12) return 16;
    if (combo >= 9) return 8;
    if (combo >= 6) return 4;
    if (combo >= 3) return 2;
    return 1;
}

/* ================================================================== */
/* Setup screen (LVGL)                                                 */
/* ================================================================== */
static void startPlay();

static void start_cb(lv_event_t*) {
    bpm_ = (float)lv_spinbox_get_value(spinBpm_);
    int sel = lv_dropdown_get_selected(ddSrc_);
    src_ = drumFiles_.empty() ? (sel == 0 ? SRC_SYNTH : SRC_CLICK)
                              : (sel == 0 ? SRC_SYNTH : (sel == 1 ? SRC_CLICK : SRC_FILE));
    startPlay();
}

static void buildSetup() {
    phase_ = PH_SETUP;
    chrome::appHeader(scr_, "RHYTHM CHALLENGE");

    lv_obj_t* lb = lv_label_create(scr_);
    lv_label_set_text(lb, "TEMPO (BPM)");
    lv_obj_set_style_text_font(lb, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lb, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(lb, 2, 0);
    lv_obj_align(lb, LV_ALIGN_TOP_LEFT, 12, 60);

    spinBpm_ = lv_spinbox_create(scr_);
    lv_spinbox_set_range(spinBpm_, 60, 240);
    lv_spinbox_set_digit_format(spinBpm_, 3, 0);
    lv_spinbox_set_value(spinBpm_, (int32_t)bpm_);
    lv_obj_set_size(spinBpm_, 90, 38);
    lv_obj_align(spinBpm_, LV_ALIGN_TOP_LEFT, 12, 78);
    lv_obj_set_style_bg_color(spinBpm_, chrome::CARD(), 0);
    lv_obj_set_style_text_color(spinBpm_, chrome::WHITE(), 0);
    lv_obj_set_style_border_color(spinBpm_, chrome::SILVER_DIM(), 0);

    lv_obj_t* ls = lv_label_create(scr_);
    lv_label_set_text(ls, "BEAT SOURCE");
    lv_obj_set_style_text_font(ls, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(ls, chrome::SILVER_DIM(), 0);
    lv_obj_set_style_text_letter_space(ls, 2, 0);
    lv_obj_align(ls, LV_ALIGN_TOP_LEFT, 12, 126);

    String opts = "Synth drums (kick+snare)\nMetronome click";
    if (!drumFiles_.empty())
        opts += String("\nDrums: ") + drumFiles_[0].substring(drumFiles_[0].lastIndexOf('/') + 1);
    ddSrc_ = lv_dropdown_create(scr_);
    lv_dropdown_set_options(ddSrc_, opts.c_str());
    lv_obj_set_width(ddSrc_, 190);
    lv_obj_align(ddSrc_, LV_ALIGN_TOP_LEFT, 12, 144);
    lv_obj_set_style_bg_color(ddSrc_, chrome::CARD(), 0);
    lv_obj_set_style_text_color(ddSrc_, chrome::WHITE(), 0);
    lv_obj_set_style_border_color(ddSrc_, chrome::SILVER_DIM(), 0);

    btnStart_ = lv_btn_create(scr_);
    lv_obj_remove_style_all(btnStart_);
    lv_obj_set_size(btnStart_, 216, 44);
    lv_obj_align(btnStart_, LV_ALIGN_TOP_MID, 0, 196);
    lv_obj_set_style_bg_color(btnStart_, chrome::WHITE(), 0);
    lv_obj_set_style_bg_opa(btnStart_, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btnStart_, 22, 0);
    lv_obj_t* bl = lv_label_create(btnStart_);
    lv_label_set_text(bl, "START");
    lv_obj_set_style_text_color(bl, lv_color_hex(0x0A0A0A), 0);
    lv_obj_center(bl);
    lv_obj_add_event_cb(btnStart_, start_cb, LV_EVENT_CLICKED, nullptr);

    lv_obj_t* hint = lv_label_create(scr_);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(hint, chrome::MID(), 0);
    lv_label_set_text(hint, "Strike on the pulse: PERFECT flashes\n"
                            "white, MISS shakes the screen.");
    lv_obj_set_width(hint, 216);
    lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
    lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 250);
}

/* ================================================================== */
/* Audio clock                                                         */
/* ================================================================== */
static uint64_t audioPosMs() {
    switch (src_) {
        case SRC_SYNTH: return audio.drumsPosMs();
        case SRC_CLICK: return millis() - beatClockT0_;
        case SRC_FILE:  return filePosAbs_;
    }
    return millis() - beatClockT0_;
}

/* beat b (1-based) lands on the hit line at this audio time */
static inline float beatTimeMs(int b) { return b * beatMs_; }

static float markerY(int beatIdx) {
    float timeToHit = beatTimeMs(beatIdx) - (float)audioPosMs();
    float t = timeToHit / TRAVEL_MS;
    return HIT_Y - t * (HIT_Y - SPAWN_Y);
}

static void judgeHit(uint32_t now) {
    int bestI = -1;
    float bestDist = 1e9;
    for (int i = 0; i < MAX_MARKERS; i++) {
        if (markerBeat_[i] < 0) continue;
        float d = fabsf(markerY(markerBeat_[i]) - HIT_Y);
        if (d < bestDist) { bestDist = d; bestI = i; }
    }
    float windowPx = (HIT_Y - SPAWN_Y) * 140.0f / TRAVEL_MS;
    if (bestI < 0 || bestDist > windowPx * 2.2f) {
        lastJudge_ = 0;
        misses_++;
        combo_ = 0;
        mult_ = 1;
        lastJudgeMs_ = now;
        shakeUntil_ = now + 220;
        return;
    }
    if (bestDist <= windowPx * 0.5f) {
        lastJudge_ = 2;
        perfect_++;
        combo_++;
        score_ += (long)(100 * mult_);
        led.notifyOnset();                     /* WS2812B impulse */
    } else if (bestDist <= windowPx) {
        lastJudge_ = 1;
        good_++;
        combo_++;
        score_ += (long)(50 * mult_);
    } else {
        lastJudge_ = 0;
        misses_++;
        combo_ = 0;
        mult_ = 1;
        lastJudgeMs_ = now;
        shakeUntil_ = now + 220;
        return;
    }
    maxCombo_ = combo_ > maxCombo_ ? combo_ : maxCombo_;
    mult_ = multFor(combo_);
    lastJudgeMs_ = now;
    flashT0_ = now;
    flashUntil_ = now + 260;
    markerBeat_[bestI] = -1;
}

static void startPlay() {
    phase_ = PH_RUN;
    lv_obj_clean(scr_);
    canvas_ = arcade::makeCanvas(scr_, &buf_, &dsc_);
    g.buf = buf_;
    g.w = CV_W;
    g.h = CV_H;

    score_ = 0;
    combo_ = 0;
    maxCombo_ = 0;
    perfect_ = good_ = misses_ = 0;
    mult_ = 1;
    lastJudge_ = -1;
    markerHead_ = 0;
    flashUntil_ = shakeUntil_ = 0;
    for (int i = 0; i < MAX_MARKERS; i++) markerBeat_[i] = -1;

    beatMs_ = 60000.0f / bpm_;
    beatClockT0_ = millis();
    filePosLast_ = 0;
    filePosAbs_ = 0;

    audio.metroStop();
    audio.stopMusic();
    if (src_ == SRC_SYNTH) audio.drumsStart(bpm_, 0);
    else if (src_ == SRC_CLICK) audio.metroStart(bpm_, 4);
    else audio.playFile(drumFiles_[0], false);

    ui::toast("PLAY THE PULSE!", 1200);
}

static void endPlay() {
    audio.drumsStop();
    audio.metroStop();
    audio.stopMusic();
    saveBest("rhythm_best", (int)score_);
    phase_ = PH_RESULT;
    lv_obj_clean(scr_);
    canvas_ = nullptr;
    g.buf = nullptr;
    buildResultUI();
}

static void buildResultUI() {
    phase_ = PH_RESULT;
    chrome::appHeader(scr_, "RESULTS");

    lv_obj_t* card = chrome::card(scr_, 216, 150);
    lv_obj_align(card, LV_ALIGN_TOP_MID, 0, 62);

    lv_obj_t* sc = lv_label_create(card);
    lv_obj_set_style_text_font(sc, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(sc, chrome::WHITE(), 0);
    lv_label_set_text_fmt(sc, "%ld", score_);
    lv_obj_align(sc, LV_ALIGN_TOP_MID, 0, 10);

    lv_obj_t* det = lv_label_create(card);
    lv_obj_set_style_text_font(det, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(det, chrome::SILVER(), 0);
    int total = perfect_ + good_ + misses_;
    int acc = total ? (perfect_ + good_) * 100 / total : 0;
    lv_label_set_text_fmt(det, "PERFECT %d   GOOD %d   MISS %d\nAccuracy %d%%   Max combo %d\nBest %d",
                          perfect_, good_, misses_, acc, maxCombo_, best("rhythm_best"));
    lv_obj_align(det, LV_ALIGN_TOP_MID, 0, 52);

    lv_obj_t* again = lv_btn_create(scr_);
    lv_obj_remove_style_all(again);
    lv_obj_set_size(again, 216, 42);
    lv_obj_align(again, LV_ALIGN_TOP_MID, 0, 224);
    lv_obj_set_style_bg_color(again, chrome::WHITE(), 0);
    lv_obj_set_style_radius(again, 21, 0);
    lv_obj_t* al = lv_label_create(again);
    lv_label_set_text(al, "AGAIN");
    lv_obj_set_style_text_color(al, lv_color_hex(0x0A0A0A), 0);
    lv_obj_center(al);
    lv_obj_add_event_cb(again, [](lv_event_t*) { rhythm_restart(); }, LV_EVENT_CLICKED, nullptr);

    lv_obj_t* hub = chrome::backBtn(scr_, [](lv_event_t*) {
        rhythm_close();
        arcade::openHub();
    });
    (void)hub;
    lv_obj_t* t = lv_label_create(scr_);
    lv_label_set_text(t, "RHYTHM CHALLENGE");
    lv_obj_set_style_text_font(t, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(t, chrome::WHITE(), 0);
    lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 30);
}

void rhythm_restart() {
    if (scr_) { lv_obj_del(scr_); scr_ = nullptr; }
    arcade::freeCanvas(&buf_);
    canvas_ = nullptr;
    g.buf = nullptr;
    audio.drumsStop();
    audio.metroStop();
    audio.stopMusic();
    scr_ = ui::newScreenWithBar();
    buildSetup();
    ui::loadScreen(scr_);
}

/* ================================================================== */
/* Play frame                                                          */
/* ================================================================== */
static void drawPlay(uint32_t now) {
    g.clear(gfx::lv565(0x000000));

    /* lane rails */
    g.fillRect(30, HUD_H, 32, HIT_Y, gfx::lv565(0x1A1A1A));
    g.fillRect(208, HUD_H, 210, HIT_Y, gfx::lv565(0x1A1A1A));

    /* beat flash on the hit line follows the audio clock phase */
    float phase = audio.drumsRunning() ? audio.drumBeatPhase() : 0;
    bool onBeat = phase < 0.12f && (src_ == SRC_SYNTH || src_ == SRC_FILE);
    g.fillRect(30, HIT_Y, 210, HIT_Y + 2, gfx::lv565(0xE0E0E0));
    if (onBeat) g.fillRect(30, HIT_Y - 1, 210, HIT_Y + 3, gfx::lv565(0xFFFFFF));

    /* judgment flashes: PERFECT white, GOOD silver */
    if (now < flashUntil_) {
        float t = (float)(now - flashT0_) / (flashUntil_ - flashT0_);
        uint16_t c = lastJudge_ == 2 ? gfx::lv565(0xFFFFFF) : gfx::lv565(0xC0C0C0);
        int r = 8 + (int)(t * 44);
        g.arc(120, HIT_Y, r, 0, 360, t < 0.5f ? 3 : 1, c);
        if (lastJudge_ == 2) {
            /* full-width precision flash fading out */
            uint16_t fc = gfx::mix(c, gfx::lv565(0x000000), t);
            g.fillRect(30, HIT_Y - 3, 210, HIT_Y + 5, fc);
        }
    }

    /* markers on the audio clock */
    for (int i = 0; i < MAX_MARKERS; i++) {
        int b = markerBeat_[i];
        if (b < 0) continue;
        float timeToHit = beatTimeMs(b) - (float)audioPosMs();
        if (timeToHit < -150) {
            markerBeat_[i] = -1;
            misses_++;
            combo_ = 0;
            mult_ = 1;
            lastJudge_ = 0;
            lastJudgeMs_ = now;
            shakeUntil_ = now + 220;
            continue;
        }
        float y = markerY(b);
        if (y < SPAWN_Y - 8) continue;
        int cy = (int)y;
        float near = 1.0f - fabsf(y - HIT_Y) / (HIT_Y - SPAWN_Y);
        uint16_t c = gfx::mix(gfx::lv565(0x909090), gfx::lv565(0xFFFFFF), near);
        g.fillCircle(120, cy, 9, gfx::lv565(0x303030));
        g.fillCircle(120, cy, 7, c);
        g.fillCircle(120, cy, 4, gfx::lv565(0x101010));
        g.arc(120, cy, 11, 0, 360, 1, gfx::lv565(0x606060));
    }

    /* HUD */
    g.fillRect(0, 0, CV_W - 1, HUD_H - 1, gfx::lv565(0x0A0A0A));
    g.fillRect(0, HUD_H - 1, CV_W - 1, HUD_H - 1, gfx::lv565(0x303030));
    char sc[24];
    snprintf(sc, sizeof(sc), "SCORE %ld", score_);
    g.text(6, 6, sc, gfx::lv565(0xFFFFFF), 1);
    char mb[16];
    snprintf(mb, sizeof(mb), "x%d", (int)mult_);
    g.textRight(234, 6, mb, combo_ >= 3 ? gfx::lv565(0xFFFFFF) : gfx::lv565(0x808080), 1);

    /* judgment text */
    if (now - lastJudgeMs_ < 600) {
        char j[12];
        judgeLabel(j, sizeof(j));
        if (j[0]) {
            uint16_t c = lastJudge_ == 2 ? gfx::lv565(0xFFFFFF)
                       : (lastJudge_ == 1 ? gfx::lv565(0xB8B8B8) : gfx::lv565(0x606060));
            g.textCentered(120, HIT_Y - 26, j, c, 2);
        }
        if (combo_ > 1) {
            char cb[16];
            snprintf(cb, sizeof(cb), "COMBO %d", combo_);
            g.textCentered(120, HIT_Y - 44, cb, gfx::lv565(0xE0E0E0), 1);
        }
    }

    /* progress */
    int totalH = HIT_Y - SPAWN_Y;
    g.fillRect(6, SPAWN_Y, 7, SPAWN_Y + totalH, gfx::lv565(0x141414));
    int done = (int)(totalH * ((float)audioPosMs() / (beatsTotal_ * beatMs_)));
    if (done > totalH) done = totalH;
    if (done > 0) g.fillRect(6, SPAWN_Y + totalH - done, 7, SPAWN_Y + totalH, gfx::lv565(0xC0C0C0));

    lv_obj_invalidate(canvas_);
}

static void playTick() {
    uint32_t now = millis();

    /* keep the drum loop rolling; accumulate an absolute audio position */
    if (src_ == SRC_FILE) {
        if (!audio.musicPlaying()) audio.playFile(drumFiles_[0], false);
        uint32_t pos = audio.musicPosMs();
        uint32_t len = audio.musicLenMs() ? audio.musicLenMs() : 1;
        uint32_t delta = (pos >= filePosLast_) ? pos - filePosLast_
                                               : pos + (len - filePosLast_);
        filePosAbs_ += delta;
        filePosLast_ = pos;
    }

    /* spawn markers ahead on the audio clock */
    while (markerHead_ < beatsTotal_) {
        int next = markerHead_ + 1;
        if (beatTimeMs(next) - (float)audioPosMs() <= TRAVEL_MS) {
            markerHead_ = next;
            for (int i = 0; i < MAX_MARKERS; i++) {
                if (markerBeat_[i] == -1) { markerBeat_[i] = next; break; }
            }
        } else {
            break;
        }
    }

    /* run finished once the last beat has been hit or dropped */
    if (markerHead_ >= beatsTotal_ && audioPosMs() > beatTimeMs(beatsTotal_) + 900) {
        bool active = false;
        for (int i = 0; i < MAX_MARKERS; i++) active |= markerBeat_[i] >= 0;
        if (!active) {
            endPlay();
            return;
        }
    }

    /* guitar attack / footswitch / knob click = judge */
    if (dsp.takeOnset() || controls.extClick() || controls.encoderClick()) judgeHit(now);

    /* camera shake on MISS */
    if (now < shakeUntil_ && canvas_ && lv_obj_is_valid(canvas_)) {
        lv_obj_set_pos(canvas_, (esp_random() % 5) - 2, 24 + (esp_random() % 5) - 2);
    } else if (canvas_ && lv_obj_is_valid(canvas_)) {
        lv_obj_set_pos(canvas_, 0, 24);
    }

    drawPlay(now);
}

/* ---------------- tick dispatcher ---------------- */
static void tick_cb(lv_timer_t*) {
    switch (phase_) {
        case PH_SETUP: {
            GuitarSnapshot s = dsp.snapshot();
            if (s.env > 0.2f && dsp.takeOnset()) start_cb(nullptr);
            break;
        }
        case PH_RUN: playTick(); break;
        case PH_RESULT: break;
    }
}

/* ---------------- entry / exit ---------------- */
void rhythm_open() {
    drumFiles_.clear();
    std::vector<DirEntry> es;
    storage.listDir(storage.path(DIR_DRUMS), es);
    for (auto& e : es) {
        if (e.isDir) continue;
        String lo = e.name; lo.toLowerCase();
        if (lo.endsWith(".wav") || lo.endsWith(".mp3"))
            drumFiles_.push_back(storage.path(DIR_DRUMS) + "/" + e.name);
    }
    SysConfig c = storage.getConfig();
    bpm_ = c.strobeBpm ? c.strobeBpm : 120;
    if (bpm_ < 60) bpm_ = 120;

    scr_ = ui::newScreenWithBar();
    buildSetup();
    ui::loadScreen(scr_);
    tick_ = lv_timer_create(tick_cb, 33, NULL);
}

void rhythm_close() {
    if (tick_) { lv_timer_del(tick_); tick_ = nullptr; }
    audio.drumsStop();
    audio.metroStop();
    audio.stopMusic();
    arcade::freeCanvas(&buf_);
    g.buf = nullptr;
    if (scr_) { lv_obj_del(scr_); scr_ = nullptr; }
    canvas_ = nullptr;
    spinBpm_ = ddSrc_ = btnStart_ = nullptr;
    phase_ = PH_SETUP;
}

}  // namespace arcade
