#include "guitar_fx.h"
#include "config.h"
#include "storage_manager.h"
#include "audio_engine.h"
#include "guitar_dsp.h"
#include "espnow_audio.h"
#include "controls.h"
#include <esp_now.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <math.h>
#include <string.h>
#include <driver/timer.h>

GuitarFx fx;
TaskHandle_t GuitarFx::s_task = nullptr;

static TaskHandle_t s_notifyTask = nullptr;
static hw_timer_t* s_timer = nullptr;

/* ---------------- biquad (RBJ cookbook, fs = 32 kHz) ---------------- */
struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float x1 = 0, x2 = 0, y1 = 0, y2 = 0;

    void process(float* s, int n) {
        for (int i = 0; i < n; i++) {
            float x = s[i];
            float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1; x1 = x;
            y2 = y1; y1 = y;
            s[i] = y;
        }
    }
    void reset() { x1 = x2 = y1 = y2 = 0; }

    void makeLPF(float f0, float q) {
        float w0 = 2 * (float)M_PI * f0 / 32000.0f;
        float cw = cosf(w0), sw = sinf(w0);
        float al = sw / (2 * q), aa = 1 + al;
        b0 = (1 - cw) / 2 / aa; b1 = (1 - cw) / aa; b2 = b0;
        a1 = -2 * cw / aa; a2 = (1 - al) / aa;
    }
    void makeHPF(float f0, float q) {
        float w0 = 2 * (float)M_PI * f0 / 32000.0f;
        float cw = cosf(w0), sw = sinf(w0);
        float al = sw / (2 * q), aa = 1 + al;
        b0 = (1 + cw) / 2 / aa; b1 = -(1 + cw) / aa; b2 = b0;
        a1 = -2 * cw / aa; a2 = (1 - al) / aa;
    }
    void makePeak(float f0, float q, float dB) {
        float A = powf(10, dB / 40);
        float w0 = 2 * (float)M_PI * f0 / 32000.0f;
        float cw = cosf(w0), sw = sinf(w0);
        float al = sw / (2 * q);
        float aa = 1 + al / A, ab = 1 - al / A;
        b0 = (1 + al * A) / aa; b1 = -2 * cw / aa; b2 = (1 - al * A) / aa;
        a1 = -2 * cw / aa; a2 = ab / aa;
    }
};

static Biquad hpfTight;     /* tight boost: 90 Hz HPF */
static Biquad toneLPF;      /* tone stack */
static Biquad cabLPF;       /* cab 4.8 kHz */
static Biquad cabPeak;      /* cab 110 Hz resonance */
static Biquad cabPres;      /* presence shelf ~3 kHz */
static float toneLState = 0;
static float lastTone = -1;

/* 1st-order tone LPF, cutoff 1.5..8 kHz mapped from tone 0..1 */
static inline float toneLp(float x, float tone) {
    if (tone != lastTone) {
        lastTone = tone;
        toneLState = x;   /* reset on change */
    }
    float f = 1500.0f + tone * 6500.0f;
    float a = expf(-2 * (float)M_PI * f / 32000.0f);
    toneLState = a * toneLState + (1 - a) * x;
    return toneLState;
}

/* asymmetric soft clip: even harmonics + diode-ish hard knee */
static inline float drive(float x, float gain) {
    float k = x * gain;
    float kn = k < 0 ? 1.25f : 0.8f;              /* asymmetric */
    float soft = tanhf(k * (k > 0 ? 1.6f : 1.15f));
    /* diode hard clip blend */
    float hard = fmaxf(-1.35f, fminf(1.2f, k));
    return soft * 0.72f + hard * 0.28f;
}

bool GuitarFx::begin() {
    if (!delayBuf_) {
        delayBuf_ = (float*)heap_caps_malloc(delayLen_ * sizeof(float), MALLOC_CAP_SPIRAM);
        if (!delayBuf_) delayBuf_ = (float*)malloc(delayLen_ * sizeof(float));
        if (!delayBuf_) return false;
        memset(delayBuf_, 0, delayLen_ * sizeof(float));
    }
    if (!fir_) {
        fir_ = (float*)heap_caps_malloc(64 * sizeof(float), MALLOC_CAP_SPIRAM);
        if (!fir_) fir_ = (float*)malloc(64 * sizeof(float));
        if (!fir_) return false;
        /* cabinet IR: windowed sinc LPF @ ~5 kHz + decaying dispersion noise */
        float sum = 0;
        for (int i = 0; i < 64; i++) {
            float t = (float)i - 31.5f;
            float fc = 5200.0f;
            float h = (t == 0) ? 2 * fc / 32000.0f
                               : sinf(2 * (float)M_PI * fc * t / 32000.0f) / ((float)M_PI * t);
            float w = 0.5f * (1 + cosf((float)M_PI * i / 63.0f));   /* Hann */
            h *= w;
            h += 0.035f * ((esp_random() % 2000) / 1000.0f - 1.0f) * expf(-(float)i / 14.0f);
            fir_[i] = h;
            sum += h;
        }
        for (int i = 0; i < 64; i++) fir_[i] /= sum;
        memset(firLine_, 0, sizeof(firLine_));
    }
    /* fixed cab response */
    cabLPF.makeLPF(4800, 0.85f);
    cabPeak.makePeak(110, 1.1f, 5.0f);
    cabPres.makePeak(3100, 0.9f, 2.5f);
    hpfTight.makeHPF(90, 0.7f);

    /* load persisted params */
    SysConfig c = storage.getConfig();
    gain_.store(c.fxGain);
    tone_.store(c.fxTone);
    timeMs_.store(c.fxTime);
    fb_.store(c.fxFb);
    mix_.store(c.fxMix);
    master_.store(c.fxMaster);
    bypass_.store(c.fxBypass);
    return true;
}

void GuitarFx::teardownTask() {
    if (s_timer) {
        timerAlarmDisable(s_timer);
        timerDetachInterrupt(s_timer);
        timerEnd(s_timer);
        s_timer = nullptr;
    }
    if (s_task) xTaskNotifyGive(s_task);   /* wake it out of the wait */
    uint32_t t0 = millis();
    while (task_ && millis() - t0 < 120) delay(2);
    task_ = nullptr;
    s_notifyTask = nullptr;
}

void GuitarFx::setBypass(bool b) {
    bypass_.store(b);
    SysConfig c = storage.getConfig();
    c.fxBypass = b;
    c.fxOn = b ? c.fxOn : true;
    storage.updateConfig(c);
    if (b && enabled_.load()) {
        /* dry bypass: release the ADC, analog path goes straight to amp */
        teardownTask();
        enabled_.store(false);
        if (!espnow.enabled()) dsp.begin();
        storage.log("guitar FX bypassed (dry)");
    }
}

bool GuitarFx::active() const {
    return enabled_.load() && !bypass_.load();
}

/* ---------------- parameter setters (persisted) ---------------- */
void GuitarFx::setGain(float v) {
    if (v < 0) v = 0; if (v > 1) v = 1;
    gain_.store(v);
    SysConfig c = storage.getConfig(); c.fxGain = v; storage.updateConfig(c);
}
void GuitarFx::setTone(float v) {
    if (v < 0) v = 0; if (v > 1) v = 1;
    tone_.store(v);
    SysConfig c = storage.getConfig(); c.fxTone = v; storage.updateConfig(c);
}
void GuitarFx::setDelayTimeMs(float ms) {
    if (ms < 0) ms = 0; if (ms > 800) ms = 800;
    timeMs_.store(ms);
    SysConfig c = storage.getConfig(); c.fxTime = ms; storage.updateConfig(c);
}
void GuitarFx::setDelayFeedback(float v) {
    if (v < 0) v = 0; if (v > 0.85f) v = 0.85f;
    fb_.store(v);
    SysConfig c = storage.getConfig(); c.fxFb = v; storage.updateConfig(c);
}
void GuitarFx::setDelayMix(float v) {
    if (v < 0) v = 0; if (v > 1) v = 1;
    mix_.store(v);
    SysConfig c = storage.getConfig(); c.fxMix = v; storage.updateConfig(c);
}
void GuitarFx::setMaster(float v) {
    if (v < 0) v = 0; if (v > 1) v = 1;
    master_.store(v);
    SysConfig c = storage.getConfig(); c.fxMaster = v; storage.updateConfig(c);
}

const char* GuitarFx::presetName(uint8_t idx) {
    static const char* N[4] = {"CLEAN", "CRUNCH", "CHUG", "LEAD"};
    return idx > 3 ? "?" : N[idx];
}

void GuitarFx::applyPreset(uint8_t idx) {
    switch (idx) {
        case 0: setGain(0.15f); setTone(0.70f); setDelayMix(0.25f);
                setDelayTimeMs(350); setDelayFeedback(0.30f); break;
        case 1: setGain(0.45f); setTone(0.55f); setDelayMix(0.15f);
                setDelayTimeMs(220); setDelayFeedback(0.25f); break;
        case 2: setGain(0.80f); setTone(0.35f); setDelayMix(0.08f);
                setDelayTimeMs(180); setDelayFeedback(0.20f); break;
        case 3: setGain(0.70f); setTone(0.85f); setDelayMix(0.40f);
                setDelayTimeMs(450); setDelayFeedback(0.45f); break;
    }
    SysConfig c = storage.getConfig();
    c.fxPreset = idx % 4;
    storage.updateConfig(c);
}

/* ---------------- ADC ownership / task ---------------- */
void GuitarFx::sampleIsr() {
    if (s_notifyTask) {
        BaseType_t hpw = pdFALSE;
        vTaskNotifyGiveFromISR(s_notifyTask, &hpw);
        if (hpw) portYIELD_FROM_ISR();
    }
}

void GuitarFx::processBlock(float* in, int n, float* outL, float* outR) {
    float g = gain_.load();
    float driveK = 1.5f + g * g * 26.0f;
    float thr = 0.012f + (1.0f - g) * 0.05f;    /* gate threshold follows drive */

    for (int i = 0; i < n; i++) {
        float x = in[i];

        /* 1) noise gate with hysteresis + smooth release */
        float ax = fabsf(x);
        gateEnv_ += (ax - gateEnv_) * (ax > gateEnv_ ? 0.5f : 0.02f);
        float gateTarget = gateEnv_ > thr ? 1.0f : 0.0f;
        gateGain_ += (gateTarget - gateGain_) * 0.0015f;   /* ~20 ms fade */
        x *= gateGain_;

        /* 2) tight boost + asymmetric distortion */
        float tight[1] = { x };
        hpfTight.process(tight, 1);
        x = drive(tight[0] * driveK, 1.0f);

        /* 3) tone stack */
        x = toneLp(x, tone_.load());

        /* 4) cabinet sim: biquads + FIR */
        float c1[1] = { x * 0.9f };
        cabPeak.process(c1, 1);
        cabLPF.process(c1, 1);
        cabPres.process(c1, 1);
        firLine_[firPos_] = c1[0];
        float acc = 0;
        for (int k = 0; k < 64; k++)
            acc += fir_[k] * firLine_[(firPos_ + 64 - k) & 63];
        firPos_ = (firPos_ + 1) & 63;
        x = acc;

        /* 5) ping-pong delay (PSRAM ring) */
        uint32_t dSamples = (uint32_t)(timeMs_.load() * 32.0f);
        if (dSamples >= delayLen_) dSamples = delayLen_ - 1;
        uint32_t dIdx = (delayPos_ + delayLen_ - dSamples) % delayLen_;
        float wet = delayBuf_[dIdx];
        float mixv = mix_.load();
        float fbv = fb_.load();
        delayBuf_[delayPos_] = x + wet * fbv;
        float l = x * (1 - mixv) + delayR_ * mixv;    /* ping-pong */
        float r = x * (1 - mixv) + wet * mixv;
        delayL_ = wet;
        delayR_ = delayBuf_[(delayPos_ + delayLen_ / 2) % delayLen_];
        delayPos_ = (delayPos_ + 1) % delayLen_;

        /* 6) master soft limiter */
        float m = master_.load();
        l = tanhf(l * m * 1.4f) * 0.9f;
        r = tanhf(r * m * 1.4f) * 0.9f;
        outL[i] = l;
        outR[i] = r;
    }
}

bool GuitarFx::enable() {
    if (active()) return true;
    if (!begin()) return false;

    /* ADC single-owner rule: pause the analyzer; ESP-NOW switches to the tap */
    dsp.shutdown();

    bypass_.store(false);
    SysConfig c = storage.getConfig();
    c.fxBypass = false;
    c.fxOn = true;
    storage.updateConfig(c);

    memset(delayBuf_, 0, delayLen_ * sizeof(float));
    delayPos_ = 0;
    gateEnv_ = gateGain_ = 0;
    dc_ = 2048;

    enabled_.store(true);
    if (xTaskCreatePinnedToCore([](void* arg) {
            GuitarFx* e = (GuitarFx*)arg;
            float inBuf[64], outL[64], outR[64];
            uint16_t n = 0;
            for (;;) {
                ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
                int raw = analogRead(PIN_GUITAR_ADC);
                e->dc_ += ((float)raw - e->dc_) * 0.001f;
                float v = ((float)raw - e->dc_) / 2048.0f;
                inBuf[n++] = v;
                if (n >= 64) {
                    n = 0;
                    e->processBlock(inBuf, 64, outL, outR);
                    for (int i = 0; i < 64; i++) {
                        int16_t l = (int16_t)(fmaxf(-1, fminf(1, outL[i])) * 30000);
                        int16_t r = (int16_t)(fmaxf(-1, fminf(1, outR[i])) * 30000);
                        audio.feedExternal(l, r);
                        /* ESP-NOW tap: mono sum */
                        int16_t mono = (int16_t)(((int32_t)l + r) >> 1);
                        uint16_t head = e->tapHead_.load();
                        uint16_t next = head + 1;
                        if (next != e->tapTail_.load()) {
                            e->tap_[head & 255] = mono;
                            e->tapHead_.store(next);
                        } else {
                            e->tapDrop_.fetch_add(1);
                        }
                    }
                }
                if (!e->enabled_.load() || e->bypass_.load()) break;
            }
            vTaskDelete(nullptr);
        }, "guitarfx", 8192, this, 5, &task_, 1) != pdPASS) {
        enabled_.store(false);
        dsp.begin();
        return false;
    }
    s_task = task_;

    /* 32 kHz sampler: timer 2 (0 = analyzer, 1 = espnow) */
    s_notifyTask = task_;
    s_timer = timerBegin(2, 1, true);
    timerAttachInterrupt(s_timer, &sampleIsr, true);
    timerAlarmWrite(s_timer, 2500, true);
    timerAlarmEnable(s_timer);

    storage.log("guitar FX enabled (32 kHz DSP chain)");
    return true;
}

void GuitarFx::disable() {
    if (!enabled_.exchange(false)) return;
    bypass_.store(false);
    teardownTask();

    SysConfig c = storage.getConfig();
    c.fxOn = false;
    storage.updateConfig(c);

    /* hand the ADC back: analyzer unless ESP-NOW still owns it */
    if (!espnow.enabled()) dsp.begin();
    storage.log("guitar FX disabled");
}

bool GuitarFx::tapRead(int16_t& out) {
    uint16_t head = tapHead_.load();
    uint16_t tail = tapTail_.load();
    if (head == tail) return false;
    out = tap_[tail & 255];
    tapTail_.store(tail + 1);
    return true;
}
