/**
 * LED FX engine: WS2812B light-music via FastLED.
 * Modes: off, reactive (beat flashes), spectrum (8-band bars),
 * fire (RAGE), neon (SOLO), strobe (killswitch sync), calm breathing.
 */
#pragma once
#include <Arduino.h>
#include <atomic>
#include "config.h"

enum LedMode : uint8_t {
    LED_MODE_OFF = 0,
    LED_MODE_REACTIVE,
    LED_MODE_SPECTRUM,
    LED_MODE_FIRE,
    LED_MODE_NEON,
    LED_MODE_STROBE,
    LED_MODE_CALM,
};

/* Avatar emotion that can override the user mode */
enum LedEmotion : uint8_t {
    LED_EMO_NONE = 0,
    LED_EMO_IDLE,
    LED_EMO_SMILE,
    LED_EMO_RAGE,
    LED_EMO_SOLO,
    LED_EMO_SLEEP,
};

class LedFx {
public:
    bool begin();
    void applyConfig();               /* re-read count/brightness from config */
    void setMode(uint8_t m) { modeReq_.store(m); }
    uint8_t mode() const { return modeReq_.load(); }
    void notifyOnset() { onsetStamp_.store(millis()); }
    void setEmotion(uint8_t st) { emotion_.store(st); }
    void setLevels(const float b[BAND_COUNT], float rms);
    void strobeTick(bool on) { strobeOn_.store(on); }
    void blackout();

private:
    friend void taskLed(void* arg);
    void renderFrame();

    std::atomic<uint8_t> modeReq_{LED_MODE_REACTIVE};
    std::atomic<uint8_t> emotion_{LED_EMO_NONE};
    std::atomic<uint32_t> onsetStamp_{0};
    std::atomic<bool> strobeOn_{false};
    std::atomic<float> rms_{0};
    float bands_[BAND_COUNT];
    SemaphoreHandle_t bandMutex_ = nullptr;

    uint16_t count_ = LED_DEFAULT_COUNT;
    uint8_t brightness_ = 80;
    float flash_ = 0;                 /* decaying beat flash 0..1 */
    float heat_[LED_MAX_COUNT];
    uint8_t hueBase_ = 0;
    uint32_t lastFrame_ = 0;
};

extern LedFx led;

/* FreeRTOS task entry (created from main), Core 0 */
void taskLed(void* arg);
