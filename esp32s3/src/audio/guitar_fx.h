/**
 * GuitarFX: embedded amp & FX processor, Core 1, float32.
 * Chain: noise gate -> tight-boost HPF -> asymmetric distortion ->
 * tone LPF -> cabinet sim (biquads + 64-tap PSRAM FIR) -> ping-pong
 * delay (PSRAM ring) -> limiter. Samples the guitar ADC at 32 kHz in
 * 64-frame blocks (2 ms DSP block), pushes the result into the PCM5102A
 * mix through AudioEngine::feedExternal() and into the ESP-NOW tap.
 *
 * ADC single-owner rule: enable() pauses the 8 kHz analyzer; disable()
 * resumes it unless the ESP-NOW monitor is active. Dry bypass keeps the
 * analog path untouched (real amp) while the PCM5102A still plays
 * backing tracks / drums.
 */
#pragma once
#include <Arduino.h>
#include <atomic>

class GuitarFx {
public:
    bool begin();                    /* allocate PSRAM buffers, load config */
    void teardownTask();             /* stop sampler + task, wake it out */
    bool enable();                   /* own the ADC, start the DSP task */
    void disable();                  /* stop; release the ADC */
    bool toggle(bool on) { if (on) enable(); else disable(); return active(); }
    bool active() const;             /* ADC owner with DSP running */
    bool enabled() const { return enabled_.load(); }

    void setBypass(bool b);          /* true = dry bypass: ADC released,
                                        analog path untouched */
    bool bypassed() const { return bypass_.load(); }

    void setGain(float v);           /* 0..1 drive */
    void setTone(float v);           /* 0..1 post-clip LPF */
    void setDelayTimeMs(float ms);   /* 0..800 */
    void setDelayFeedback(float v);  /* 0..0.85 */
    void setDelayMix(float v);       /* 0..1 wet */
    void setMaster(float v);         /* 0..1 output */

    float gain() const { return gain_.load(); }
    float tone() const { return tone_.load(); }
    float delayTimeMs() const { return timeMs_.load(); }
    float delayFeedback() const { return fb_.load(); }
    float delayMix() const { return mix_.load(); }
    float master() const { return master_.load(); }

    void applyPreset(uint8_t idx);   /* 0 Clean, 1 Crunch, 2 Chug, 3 Lead */
    static const char* presetName(uint8_t idx);

    /* ESP-NOW tap: one mono frame of the processed output */
    bool tapRead(int16_t& out);

private:
    static void sampleIsr();
    void processBlock(float* in, int n, float* outL, float* outR);

    std::atomic<bool> enabled_{false};
    std::atomic<bool> bypass_{false};
    std::atomic<float> gain_{0.45f};
    std::atomic<float> tone_{0.55f};
    std::atomic<float> timeMs_{220};
    std::atomic<float> fb_{0.25f};
    std::atomic<float> mix_{0.15f};
    std::atomic<float> master_{0.8f};

    hw_timer_t* timer_ = nullptr;
    TaskHandle_t task_ = nullptr;
    static TaskHandle_t s_task;

    /* gate state */
    float gateEnv_ = 0, gateGain_ = 0;
    float dc_ = 2048;

    /* delay ring (PSRAM) */
    float* delayBuf_ = nullptr;
    uint32_t delayLen_ = 25600;      /* 800 ms @ 32 kHz */
    uint32_t delayPos_ = 0;
    float delayL_ = 0, delayR_ = 0;  /* ping-pong state */

    /* cab FIR */
    float* fir_ = nullptr;           /* 64 taps, PSRAM */
    float firLine_[64] = {0};
    int firPos_ = 0;

    /* tap ring for ESP-NOW (SPSC: producer = FX task, consumer = TX task) */
    int16_t tap_[256];
    std::atomic<uint16_t> tapHead_{0};
    std::atomic<uint16_t> tapTail_{0};
    std::atomic<uint32_t> tapDrop_{0};

    friend void fxTaskEntry(void* arg);
};

extern GuitarFx fx;
