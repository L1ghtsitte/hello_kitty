/**
 * GuitarDSP: live guitar analyzer for the baritone.
 * 8 kHz sampling from ADC1 (GPIO3) driven by a hardware timer,
 * YIN pitch detection, RMS/envelope, onset & BPM, 8-band spectrum.
 * Runs pinned to Core 1 together with the audio engine.
 */
#pragma once
#include <Arduino.h>
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "config.h"

enum GuitarTone : uint8_t {
    TONE_NONE = 0,   /* silence / below gate */
    TONE_RIFF,       /* low strings, palm-muted attack */
    TONE_MID,        /* general playing */
    TONE_SOLO        /* high lead / harmonics */
};

#define WAVE_POINTS 64

struct GuitarSnapshot {
    float env = 0;        /* smoothed envelope 0..1 */
    float rms = 0;        /* instantaneous RMS 0..1 */
    float peak = 0;       /* max |sample| of the current window 0..1 */
    float pitchHz = 0;    /* 0 if no confident pitch */
    int midiNote = -1;    /* nearest MIDI note */
    float cents = 0;      /* deviation from the note, -50..50 */
    float bands[BAND_COUNT] = {0};   /* 0..1 normalized log bands */
    float wave[WAVE_POINTS] = {0};   /* last 256 samples, ~-1..1, for the scope */
    float bpm = 0;
    uint32_t lastOnsetMs = 0;   /* millis() of last pick attack (attack_detected) */
    GuitarTone tone = TONE_NONE;
};

class GuitarDSP {
public:
    bool begin();
    void shutdown();

    GuitarSnapshot snapshot();
    bool takeOnset();                    /* returns true once per new onset */
    uint16_t batteryMillivolts() const { return batMv_.load(); }

    void setGain(float g) { gain_.store(g); }
    float gain() const { return gain_.load(); }
    void setRageThresh(float t) { rageThresh_.store(t); }
    float rageThresh() const { return rageThresh_.load(); }
    void setSoloHz(float h) { soloHz_.store(h); }
    float soloHz() const { return soloHz_.load(); }

    /* noise gate + AGC (studio-quality note tracking on any playing
       style, from quiet fingerpicking to a high-output baritone) */
    void setGate(float g) { gate_.store(g < 0 ? 0 : (g > 0.5f ? 0.5f : g)); }
    float gate() const { return gate_.load(); }
    void setAgc(bool on) { agcEnabled_.store(on); }
    bool agcEnabled() const { return agcEnabled_.load(); }
    float agcGain() const { return agcGain_.load(); }
    /* 1.5 s noise-floor calibration: play nothing, then read the result */
    void startNoiseCalibrate();
    bool noiseCalibRunning() const { return calibActive_.load(); }
    /* returns calibrated gate value once finished, -1 while running */
    float noiseCalibResult() const { return calibResult_.load(); }
    void noiseCalibResultReset() { calibResult_.store(-1.0f); }

    float rageShare() const { return rageShare_.load(); }  /* low-band energy share 0..1 */
    uint32_t lastSampleMs() const { return lastSampleMs_.load(); }

private:
    static void IRAM_ATTR sampleTimerISR();
    static void adcTaskEntry(void* arg);

    void processChunk();
    void processPitch();
    void processBands();
    void publish();

    /* hardware timer + task */
    hw_timer_t* timer_ = nullptr;
    TaskHandle_t task_ = nullptr;

    /* ADC sample ring (single producer ISR, single consumer task) */
    uint16_t ring_[GUITAR_ADC_RING];
    std::atomic<uint32_t> head_{0};
    std::atomic<uint32_t> tail_{0};

    /* atomics shared with other cores */
    std::atomic<uint16_t> batMv_{0};
    std::atomic<float> gain_{1.0f};
    std::atomic<float> gate_{0.02f};
    std::atomic<bool> agcEnabled_{true};
    std::atomic<float> agcGain_{1.0f};
    std::atomic<bool> calibActive_{false};
    std::atomic<float> calibResult_{-1.0f};
    float calibFloor_ = 1e9f;
    uint32_t calibT0_ = 0;
    float agcAvg_ = 0;
    std::atomic<float> rageThresh_{0.45f};
    std::atomic<float> soloHz_{350.0f};
    std::atomic<float> rageShare_{0};
    std::atomic<uint32_t> lastSampleMs_{0};
    std::atomic<uint32_t> onsetCount_{0};
    uint32_t onsetSeen_{0};

    /* DSP state (owned by the dsp task) */
    float window_[DSP_YIN_WINDOW];
    float fftIn_[DSP_FFT_SAMPLES];
    double fftReal_[DSP_FFT_SAMPLES];
    double fftImag_[DSP_FFT_SAMPLES];
    float diff_[DSP_YIN_TMAX + 1];
    float dcEst_ = 2048.0f;
    float envFast_ = 0, envSlow_ = 0, envPub_ = 0;
    float rms16_[64];
    int rms16Idx_ = 0, rms16Cnt_ = 0;
    int16_t sampleAcc_[16];
    int accCnt_ = 0;
    uint32_t lastOnsetMs_ = 0;
    uint32_t onsetIntervals_[8];
    int onsetIdx_ = 0;
    float bpm_ = 0;
    float bandNorm_[BAND_COUNT];
    GuitarTone tone_ = TONE_NONE;
    int pitchHold_ = 0;
    float lastPitch_ = 0;
    int stateHold_ = 0;

    /* published snapshot */
    SemaphoreHandle_t pubMutex_ = nullptr;
    GuitarSnapshot live_;   /* written only by the dsp task */
    GuitarSnapshot pub_;    /* mutex-guarded copy for other cores */
};

extern GuitarDSP dsp;
