#include "led_fx.h"
#include "storage_manager.h"
#include "battery_monitor.h"
#include <FastLED.h>

LedFx led;

CRGB leds[LED_MAX_COUNT];

bool LedFx::begin() {
    bandMutex_ = xSemaphoreCreateMutex();
    for (int i = 0; i < BAND_COUNT; i++) bands_[i] = 0;
    for (int i = 0; i < LED_MAX_COUNT; i++) heat_[i] = 0;
    applyConfig();
    if (xTaskCreatePinnedToCore(taskLed, "led", TASK_STACK_LED, this,
                                2, nullptr, 0) != pdPASS) return false;
    return true;
}

void LedFx::applyConfig() {
    SysConfig c = storage.getConfig();
    count_ = c.ledCount;
    if (count_ < 1) count_ = 1;
    if (count_ > LED_MAX_COUNT) count_ = LED_MAX_COUNT;
    brightness_ = c.ledBrightness;
    modeReq_.store(c.ledMode);
    FastLED.addLeds<WS2812B, PIN_LED_DATA, GRB>(leds, LED_MAX_COUNT);
    FastLED.setBrightness(brightness_);
    FastLED.clear(true);
}

void LedFx::blackout() {
    FastLED.clear();
    FastLED.show();
}

void LedFx::setLevels(const float b[BAND_COUNT], float rms) {
    if (bandMutex_) xSemaphoreTake(bandMutex_, portMAX_DELAY);
    for (int i = 0; i < BAND_COUNT; i++) bands_[i] = b[i];
    rms_.store(rms);
    if (bandMutex_) xSemaphoreGive(bandMutex_);
}

void LedFx::renderFrame() {
    uint32_t now = millis();
    uint32_t dt = now - lastFrame_;
    lastFrame_ = now;
    if (dt == 0) dt = 33;

    float rms = rms_.load();
    float bands[BAND_COUNT];
    if (bandMutex_) xSemaphoreTake(bandMutex_, portMAX_DELAY);
    for (int i = 0; i < BAND_COUNT; i++) bands[i] = bands_[i];
    if (bandMutex_) xSemaphoreGive(bandMutex_);

    /* beat flash decays in ~350 ms */
    if (now - onsetStamp_.load() < 40) flash_ = 1.0f;
    flash_ *= 0.90f;
    if (flash_ < 0.02f) flash_ = 0;

    uint8_t emo = emotion_.load();
    uint8_t mode = modeReq_.load();
    if (emo == LED_EMO_RAGE) mode = LED_MODE_FIRE;
    if (emo == LED_EMO_SOLO) mode = LED_MODE_NEON;
    if (emo == LED_EMO_SLEEP) mode = LED_MODE_CALM;

    float energy = rms;
    for (int i = 0; i < BAND_COUNT; i++) energy += bands[i] * 0.05f;

    /* battery protection: ECO caps the strip at 30 % so the MT3608 boost
       survives flash bursts; critical still blacks out */
    uint8_t cap = 255;
    if (battery.critical()) cap = 30;
    else if (battery.eco()) cap = 76;
    else if (battery.low()) cap = 120;
    FastLED.setBrightness(brightness_ < cap ? brightness_ : cap);

    switch (mode) {
        case LED_MODE_OFF:
            for (int i = 0; i < count_; i++) leds[i] = CRGB::Black;
            break;

        case LED_MODE_REACTIVE: {
            hueBase_ += (uint8_t)(energy * 40);
            /* chrome pulse: warm white body, silver edges */
            CRGB base = CHSV(30, 18, 120 + (int)(energy * 130));
            for (int i = 0; i < count_; i++) {
                CRGB c = base;
                float w = flash_;
                if (w > 0) {
                    float d = fabsf((float)i / count_ * 2.0f - 1.0f);
                    float g = (1.0f - d) * w;
                    if (g > 0) c = c.lerp8(CRGB(255, 250, 240), (uint8_t)(g * 255));
                }
                leds[i] = c.nscale8(60 + (int)(rms * 190));
            }
            break;
        }

        case LED_MODE_SPECTRUM: {
            for (int i = 0; i < count_; i++) {
                int bIdx = i * BAND_COUNT / count_;
                float v = bands[bIdx];
                float h = v * count_ / (float)BAND_COUNT;
                float lit = (float)(i % (count_ / BAND_COUNT)) /
                            (float)(count_ / BAND_COUNT ? count_ / BAND_COUNT : 1);
                uint8_t on = (lit < h) ? 1 : 0;
                CRGB c = on ? CHSV(35, 12, 220)          /* warm silver */
                            : CRGB(12, 12, 14);
                if (flash_ > 0.4f && v > 0.5f) c = CRGB(255, 250, 245);
                leds[i] = c;
            }
            break;
        }

        case LED_MODE_FIRE: {
            /* simple heat diffusion + sparks on onsets */
            for (int i = count_ - 1; i > 0; i--) {
                heat_[i] = (heat_[i] * 0.82f + heat_[i - 1] * 0.18f);
            }
            heat_[0] = rms * 0.9f + bands[0] * 0.6f;
            if (flash_ > 0.5f) heat_[0] = 1.0f;
            for (int i = 0; i < count_; i++) {
                float h = heat_[i];
                if (h > 1) h = 1;
                uint8_t r = (uint8_t)(h * 255);
                uint8_t g = (uint8_t)(h * h * 160);
                uint8_t bl = (uint8_t)(h * h * h * 40);
                leds[i] = CRGB(r, g, bl);
            }
            break;
        }

        case LED_MODE_NEON: {
            /* liquid chrome sweep: alternating white / silver shimmer */
            float pulse = 0.5f + 0.5f * sinf(now * 0.008f);
            float a = 0.25f + pulse * 0.4f + rms * 0.6f;
            if (a > 1) a = 1;
            for (int i = 0; i < count_; i++) {
                bool bright = ((i / 3) & 1) == 0;
                CRGB c = bright ? CRGB(255, 255, 255) : CRGB(150, 150, 160);
                leds[i] = c.nscale8((uint8_t)(a * 255));
                if (flash_ > 0.6f) leds[i] = CRGB(255, 253, 250);
            }
            break;
        }

        case LED_MODE_STROBE: {
            bool on = strobeOn_.load();
            for (int i = 0; i < count_; i++)
                leds[i] = on ? CRGB(255, 250, 255) : CRGB(6, 6, 10);
            break;
        }

        case LED_MODE_CALM: {
            /* moonlight breathing: soft white, cool silver tail */
            float br = 0.25f + 0.35f * (0.5f + 0.5f * sinf(now * 0.0012f));
            for (int i = 0; i < count_; i++) {
                uint8_t t = (uint8_t)((float)i / count_ * 255);
                CRGB c = blend(CRGB(255, 255, 255), CRGB(120, 120, 130), t);
                leds[i] = c.nscale8((uint8_t)(br * 255));
            }
            break;
        }

        default:
            for (int i = 0; i < count_; i++) leds[i] = CRGB::Black;
            break;
    }

    /* unused tail stays dark */
    for (int i = count_; i < LED_MAX_COUNT; i++) leds[i] = CRGB::Black;
    FastLED.show();
}

void taskLed(void* arg) {
    LedFx* l = (LedFx*)arg;
    for (;;) {
        l->renderFrame();
        vTaskDelay(pdMS_TO_TICKS(33));   /* ~30 FPS */
    }
}
