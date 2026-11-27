#include "app_arcade.h"
#include "ui_desktop.h"
#include "controls.h"
#include "guitar_dsp.h"
#include "storage_manager.h"
#include "i18n.h"
#include "led_fx.h"
#include <lvgl.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <ArduinoJson.h>

using namespace ui;

enum class ArcadeGame : uint8_t { MENU, SNAKE, FLAPPY, BEAT_RUSH };

static lv_obj_t* scr_ = nullptr;
static lv_obj_t* canvas_ = nullptr;
static lv_canvas_t* canvasData_ = nullptr;
static lv_obj_t* lblHud_ = nullptr;
static lv_timer_t* tick_ = nullptr;
static uint16_t* pixels_ = nullptr;
static lv_color_t palette_[6];

static ArcadeGame game_ = ArcadeGame::MENU;
static int menuItem_ = 0;
static uint32_t score_ = 0;
static uint32_t highSnake_ = 0, highFlappy_ = 0, highBeat_ = 0;
static uint32_t lastTick_ = 0;

struct Pt { int8_t x, y; };
static Pt snake_[128];
static int snakeLen_ = 3;
static Pt snakeDir_{1, 0};
static Pt snakeFood_{10, 8};
static uint32_t snakeMoveMs_ = 0;

static float birdY_ = 120, birdVy_ = 0;
static int pipeX_[3] = {280, 360, 440};
static int pipeGap_[3] = {100, 80, 120};
static int pipeGapY_[3] = {120, 90, 150};

static int beatLane_ = 0;
static int beatTargetLane_ = 0;
static int beatTargetY_ = 180;
static float beatY_[4] = {240, 240, 240, 240};
static bool beatMiss_ = false;

static void fill(uint16_t c) {
    if (!pixels_) return;
    for (int i = 0; i < 240 * 240; i++) pixels_[i] = c;
}

static inline void px(int x, int y, uint16_t c) {
    if (!pixels_ || x < 0 || y < 0 || x >= 240 || y >= 240) return;
    pixels_[y * 240 + x] = c;
}

static void rect(int x0, int y0, int x1, int y1, uint16_t c) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
    if (x1 >= 240) x1 = 239; if (y1 >= 240) y1 = 239;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) px(x, y, c);
}

static void text(int cx, int y, const char* text, uint16_t c) {
    int len = (int)strlen(text);
    int x = cx - len * 4;
    for (int i = 0; text[i]; i++) {
        char ch = text[i];
        if (ch == ' ') { x += 8; continue; }
        if (ch >= 'A' && ch <= 'Z') ch = ch - 'A' + 'a';
        for (int dy = 0; dy < 7; dy++) {
            uint8_t b = 1u << ((i * 7 + dy) & 7);
            if ((b & (uint8_t)ch) != 0) rect(x + i * 8, y + dy, x + i * 8 + 5, y + dy + 1, c);
        }
        x += 8;
    }
}

static void loadScores() {
    String data;
    if (storage.readFileToString(storage.path("/system/arcade.json"), data)) {
        JsonDocument doc;
        if (!deserializeJson(doc, data)) {
            highSnake_ = doc["snake"] | 0;
            highFlappy_ = doc["flappy"] | 0;
            highBeat_ = doc["beat"] | 0;
        }
    }
}

static void saveScores() {
    JsonDocument doc;
    doc["snake"] = highSnake_; doc["flappy"] = highFlappy_; doc["beat"] = highBeat_;
    String out; serializeJson(doc, out);
    storage.writeStringToFile(storage.path("/system/arcade.json"), out);
}

static void saveCurrentHigh() {
    bool changed = false;
    if (game_ == ArcadeGame::SNAKE && score_ > highSnake_) { highSnake_ = score_; changed = true; }
    if (game_ == ArcadeGame::FLAPPY && score_ > highFlappy_) { highFlappy_ = score_; changed = true; }
    if (game_ == ArcadeGame::BEAT_RUSH && score_ > highBeat_) { highBeat_ = score_; changed = true; }
    if (changed) saveScores();
}

static void resetSnake() {
    snakeLen_ = 3; snakeDir_ = {1, 0};
    snake_[0] = {6, 6}; snake_[1] = {5, 6}; snake_[2] = {4, 6};
    snakeFood_ = {16, 8}; score_ = 0; snakeMoveMs_ = millis();
}

static void resetFlappy() {
    birdY_ = 110; birdVy_ = 0; score_ = 0;
    pipeX_[0] = 250; pipeX_[1] = 330; pipeX_[2] = 410;
    pipeGap_[0] = 86; pipeGap_[1] = 82; pipeGap_[2] = 78;
    pipeGapY_[0] = 110; pipeGapY_[1] = 150; pipeGapY_[2] = 90;
}

static void resetBeat() {
    score_ = 0; beatLane_ = 0; beatTargetLane_ = 0;
    beatTargetY_ = 180; beatMiss_ = false;
    for (int i = 0; i < 4; i++) beatY_[i] = 240;
}

static void drawMenu(uint32_t now) {
    fill(lv_color_hex(0x0b0b14).full);
    text(120, 28, "GUITAROS ARCADE", lv_color_hex(0xff5fa2).full);
    static const char* names[] = { "SNAKE", "FLAPPY", "BEAT RUSH" };
    for (int i = 0; i < 3; i++) {
        uint16_t c = i == menuItem_ ? lv_color_hex(0x37e6ff).full : lv_color_hex(0x8a8aa0).full;
        rect(42, 72 + i * 52, 198, 112 + i * 52, i == menuItem_ ? lv_color_hex(0x25243a).full : lv_color_hex(0x171724).full);
        text(120, 83 + i * 52, names[i], c);
    }
    text(120, 226, "ENCODER / EXT / GUITAR", lv_color_hex(0xf4f4f8).full);
}

static void drawSnake() {
    fill(lv_color_hex(0x0b0b14).full);
    rect(0, 0, 239, 239, lv_color_hex(0x171724).full);
    const int cell = 12;
    for (int x = 0; x < 20; x++) rect(x * cell, 0, x * cell, 239, lv_color_hex(0x20202f).full);
    rect(snakeFood_.x * cell + 2, snakeFood_.y * cell + 2, snakeFood_.x * cell + 9, snakeFood_.y * cell + 9, lv_color_hex(0xffd644).full);
    for (int i = 0; i < snakeLen_; i++) {
        rect(snake_[i].x * cell + 1, snake_[i].y * cell + 1,
             snake_[i].x * cell + 10, snake_[i].y * cell + 10,
             i == 0 ? lv_color_hex(0xff5fa2).full : lv_color_hex(0x37e6ff).full);
    }
    text(120, 220, "SNAKE", lv_color_hex(0xf4f4f8).full);
}

static void snakeStep() {
    for (int i = snakeLen_ - 1; i > 0; i--) snake_[i] = snake_[i - 1];
    snake_[0].x += snakeDir_.x; snake_[0].y += snakeDir_.y;
    if (snake_[0].x < 0 || snake_[0].x >= 20 || snake_[0].y < 0 || snake_[0].y >= 20) {
        saveCurrentHigh(); resetSnake(); return;
    }
    for (int i = 1; i < snakeLen_; i++) {
        if (snake_[i].x == snake_[0].x && snake_[i].y == snake_[0].y) {
            saveCurrentHigh(); resetSnake(); return;
        }
    }
    if (snake_[0].x == snakeFood_.x && snake_[0].y == snakeFood_.y) {
        if (snakeLen_ < 128) snakeLen_++;
        score_ += 10;
        snakeFood_.x = esp_random() % 20;
        snakeFood_.y = esp_random() % 20;
    }
}

static void drawFlappy() {
    fill(lv_color_hex(0x0b0b14).full);
    for (int i = 0; i < 3; i++) {
        int x = pipeX_[i];
        rect(x, 0, x + 34, pipeGapY_[i] - pipeGap_[i] / 2, lv_color_hex(0x37e6ff).full);
        rect(x, pipeGapY_[i] + pipeGap_[i] / 2, x + 34, 239, lv_color_hex(0x37e6ff).full);
    }
    rect(42, (int)birdY_ - 8, 58, (int)birdY_ + 8, lv_color_hex(0xffd644).full);
    text(120, 16, "FLAPPY", lv_color_hex(0xf4f4f8).full);
}

static void flappyStep() {
    birdVy_ += 0.42f;
    birdY_ += birdVy_;
    if (birdY_ < 8 || birdY_ > 232) { saveCurrentHigh(); resetFlappy(); return; }
    for (int i = 0; i < 3; i++) {
        pipeX_[i] -= 3;
        if (pipeX_[i] < -35) {
            pipeX_[i] = 250;
            pipeGapY_[i] = 55 + esp_random() % 130;
            pipeGap_[i] = 80 - (score_ > 20 ? 8 : 0);
            score_++;
        }
        if (pipeX_[i] < 58 && pipeX_[i] + 34 > 42) {
            int top = pipeGapY_[i] - pipeGap_[i] / 2;
            int bottom = pipeGapY_[i] + pipeGap_[i] / 2;
            if (birdY_ - 8 < top || birdY_ + 8 > bottom) { saveCurrentHigh(); resetFlappy(); return; }
        }
    }
}

static void drawBeat() {
    fill(lv_color_hex(0x11111a).full);
    for (int lane = 0; lane < 4; lane++) {
        rect(lane * 60, 0, lane * 60 + 58, 239, lv_color_hex(lane == beatLane_ ? 0x25243a : 0x171724).full);
        rect(lane * 60 + 4, 194, lane * 60 + 56, 218, lv_color_hex(lane == beatLane_ ? 0xff5fa2 : 0x373750).full);
    }
    if (beatTargetY_ < 240) rect(beatTargetLane_ * 60 + 8, beatTargetY_ - 8, beatTargetLane_ * 60 + 52, beatTargetY_ + 8, lv_color_hex(0x37e6ff).full);
    text(120, 220, beatMiss_ ? "MISS" : "BEAT RUSH", lv_color_hex(beatMiss_ ? 0xff4d4d : 0xf4f4f8).full);
}

static void beatStep() {
    beatTargetY_ += 5;
    if (beatTargetY_ > 238) {
        beatMiss_ = true; beatTargetY_ = 180;
        if (score_ > 0) score_--;
        beatTargetLane_ = esp_random() % 4;
    }
}

static void action() {
    if (game_ == ArcadeGame::MENU) {
        game_ = menuItem_ == 0 ? ArcadeGame::SNAKE : (menuItem_ == 1 ? ArcadeGame::FLAPPY : ArcadeGame::BEAT_RUSH);
        if (game_ == ArcadeGame::SNAKE) resetSnake();
        if (game_ == ArcadeGame::FLAPPY) resetFlappy();
        if (game_ == ArcadeGame::BEAT_RUSH) resetBeat();
    } else if (game_ == ArcadeGame::FLAPPY) {
        birdVy_ = -6.0f;
    } else {
        saveCurrentHigh(); game_ = ArcadeGame::MENU;
    }
}

static void tick_cb(lv_timer_t*) {
    uint32_t now = millis();
    int32_t enc = controls.takeEncoderSteps();

    if (game_ == ArcadeGame::MENU) {
        if (enc > 0) menuItem_ = (menuItem_ + 1) % 3;
        if (enc < 0) menuItem_ = (menuItem_ + 2) % 3;
    } else if (game_ == ArcadeGame::SNAKE) {
        if (enc > 0) { Pt d = snakeDir_; snakeDir_.x = d.y; snakeDir_.y = (int8_t)(-d.x); }
        if (enc < 0) { Pt d = snakeDir_; snakeDir_.x = (int8_t)(-d.y); snakeDir_.y = d.x; }
    } else if (game_ == ArcadeGame::BEAT_RUSH) {
        if (enc) beatLane_ = (beatLane_ + (enc > 0 ? 1 : 3)) % 4;
    }

    if (controls.encoderClick() || controls.extClick()) action();

    if (game_ == ArcadeGame::SNAKE && now - snakeMoveMs_ >= 160) {
        snakeMoveMs_ = now; snakeStep();
    } else if (game_ == ArcadeGame::FLAPPY) {
        flappyStep();
    } else if (game_ == ArcadeGame::BEAT_RUSH) {
        beatStep();
        GuitarSnapshot s = dsp.snapshot();
        if (dsp.takeOnset()) {
            beatMiss_ = true;
            if (beatLane_ == beatTargetLane_ && beatTargetY_ >= 150 && beatTargetY_ <= 215) {
                score_ += 100; beatMiss_ = false; beatTargetY_ = 180;
                beatTargetLane_ = esp_random() % 4;
                led.notifyOnset();
            }
        }
    }

    if (game_ == ArcadeGame::MENU) drawMenu(now);
    else if (game_ == ArcadeGame::SNAKE) drawSnake();
    else if (game_ == ArcadeGame::FLAPPY) drawFlappy();
    else drawBeat();

    lv_label_set_text(lblHud_, game_ == ArcadeGame::MENU ? i18n.tr("app.arcade").c_str() : (String("Score ") + score_).c_str());
    lv_canvas_set_buffer(canvas_, pixels_, 240, 240, LV_IMG_CF_TRUE_COLOR);
    lv_obj_invalidate(canvas_);
    lastTick_ = now;
}

static void arcade_touch_cb(lv_event_t* e) {
    lv_indev_t* indev = lv_indev_get_act();
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    p.y -= 26;

    if (game_ == ArcadeGame::MENU) {
        menuItem_ = p.y < 80 ? 0 : (p.y < 132 ? 1 : 2);
        action();
    } else if (game_ == ArcadeGame::FLAPPY) {
        birdVy_ = -6.0f;
    } else if (game_ == ArcadeGame::BEAT_RUSH) {
        beatLane_ = p.x / 60;
        if (beatLane_ > 3) beatLane_ = 3;
    } else if (game_ == ArcadeGame::SNAKE) {
        int cx = p.x - 120, cy = p.y - 120;
        if (abs(cx) > abs(cy)) {
            if (cx > 0 && snakeDir_.x != -1) snakeDir_ = {1, 0};
            if (cx < 0 && snakeDir_.x != 1) snakeDir_ = {-1, 0};
        } else {
            if (cy > 0 && snakeDir_.y != -1) snakeDir_ = {0, 1};
            if (cy < 0 && snakeDir_.y != 1) snakeDir_ = {0, -1};
        }
    }
}

void app_arcade_open() {
    loadScores();
    scr_ = ui::newScreenWithBar(i18n.tr("app.arcade").c_str());
    pixels_ = (uint16_t*)heap_caps_malloc(240 * 240 * 2, MALLOC_CAP_SPIRAM);
    if (!pixels_) pixels_ = (uint16_t*)malloc(240 * 240 * 2);
    if (pixels_) fill(lv_color_hex(0x0b0b14).full);

    canvas_ = lv_canvas_create(scr_);
    lv_canvas_set_buffer(canvas_, pixels_, 240, 240, LV_IMG_CF_TRUE_COLOR);
    lv_obj_align(canvas_, LV_ALIGN_TOP_MID, 0, 26);

    lblHud_ = lv_label_create(scr_);
    lv_obj_align(lblHud_, LV_ALIGN_TOP_MID, 0, 278);
    lv_obj_set_style_text_color(lblHud_, COL_PINK, 0);

    game_ = ArcadeGame::MENU;
    lv_scr_load(scr_);
    tick_ = lv_timer_create(tick_cb, 33, nullptr);
    lv_obj_add_event_cb(canvas_, arcade_touch_cb, LV_EVENT_PRESSED, nullptr);
}

void app_arcade_close() {
    saveCurrentHigh();
    if (tick_) lv_timer_del(tick_); tick_ = nullptr;
    if (pixels_) { heap_caps_free(pixels_); pixels_ = nullptr; }
    if (scr_) lv_obj_del(scr_); scr_ = nullptr;
    canvas_ = nullptr; lblHud_ = nullptr;
}
