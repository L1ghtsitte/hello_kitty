#include "guitar_dsp.h"
#include <Arduino.h>
#include <math.h>
#include <algorithm>
#include <arduinoFFT.h>

GuitarDSP dsp;

static TaskHandle_t s_dspTask = nullptr;

/* ------------------------------------------------------------------ */
/* Hardware timer ISR at 8 kHz: wake the DSP task (Core 1)             */
/* ------------------------------------------------------------------ */
void IRAM_ATTR GuitarDSP::sampleTimerISR() {
    BaseType_t hpw = pdFALSE;
    if (s_dspTask) vTaskNotifyGiveFromISR(s_dspTask, &hpw);
    if (hpw) portYIELD_FROM_ISR();
}

bool GuitarDSP::begin() {
    pubMutex_ = xSemaphoreCreateMutex();
    for (int i = 0; i < BAND_COUNT; i++) bandNorm_[i] = 0.0001f;

    analogSetPinAttenuation(PIN_GUITAR_ADC, ADC_11db);
    analogSetPinAttenuation(PIN_BAT_ADC, ADC_11db);

    if (xTaskCreatePinnedToCore(adcTaskEntry, "dsp", TASK_STACK_DSP, this,
                                4, &task_, 1) != pdPASS) {
        return false;
    }
    s_dspTask = task_;

    timer_ = timerBegin(0, GUITAR_TIMER_DIV, true);
    timerAttachInterrupt(timer_, &sampleTimerISR, true);
    timerAlarmWrite(timer_, GUITAR_TIMER_ALARM, true);
    timerAlarmEnable(timer_);
    return true;
}

void GuitarDSP::shutdown() {
    if (timer_) {
        timerAlarmDisable(timer_);
        timerDetachInterrupt(timer_);
        timerEnd(timer_);
        timer_ = nullptr;
    }
    s_dspTask = nullptr;
    if (task_) {
        vTaskDelete(task_);
        task_ = nullptr;
    }
}

/* ------------------------------------------------------------------ */
/* Task body (Core 1): one analogRead per 8 kHz tick                   */
/* ------------------------------------------------------------------ */
void GuitarDSP::adcTaskEntry(void* arg) {
    GuitarDSP* self = (GuitarDSP*)arg;
    for (;;) {
        uint32_t n = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100));
        if (n == 0) continue;

        uint16_t raw = analogRead(PIN_GUITAR_ADC);

        uint32_t h = self->head_.load(std::memory_order_relaxed);
        uint32_t t = self->tail_.load(std::memory_order_acquire);
        uint32_t next = (h + 1) % GUITAR_ADC_RING;
        if (next != t) {
            self->ring_[h] = raw;
            self->head_.store(next, std::memory_order_release);
        }
        self->lastSampleMs_.store(millis(), std::memory_order_relaxed);
        self->processChunk();
    }
}

/* ------------------------------------------------------------------ */
/* Per-sample incremental processing (runs in the dsp task)            */
/* ------------------------------------------------------------------ */
void GuitarDSP::processChunk() {
    uint32_t t = tail_.load(std::memory_order_relaxed);
    uint32_t h = head_.load(std::memory_order_acquire);
    if (t == h) return;

    uint16_t raw = ring_[t];
    tail_.store((t + 1) % GUITAR_ADC_RING, std::memory_order_release);

    /* slow DC tracker keeps the 1.65 V bias centered */
    dcEst_ += ((float)raw - dcEst_) * 0.0005f;
    float s = ((float)raw - dcEst_) / 2048.0f * gain_.load() * agcGain_.load();
    if (s > 4.0f) s = 4.0f;
    if (s < -4.0f) s = -4.0f;

    /* fast / slow envelope (attack ~4 ms, release ~120 ms) */
    float ax = fabsf(s);
    envFast_ += (ax - envFast_) * 0.12f;
    envSlow_ += (ax - envSlow_) * 0.002f;

    sampleAcc_[accCnt_++] = (int16_t)(s * 4096.0f);
    if (accCnt_ < 16) return;
    accCnt_ = 0;

    float sum = 0;
    for (int i = 0; i < 16; i++) sum += (float)sampleAcc_[i] * sampleAcc_[i];
    float r16 = sqrtf(sum / 16.0f) / 4096.0f;
    rms16_[rms16Idx_ % 64] = r16;
    rms16Idx_++;
    if (rms16Cnt_ < 64) rms16Cnt_++;

    uint32_t now = millis();
    float gateLvl = gate_.load();
    if (envFast_ > gateLvl && envFast_ > envSlow_ * 1.45f &&
        (now - lastOnsetMs_) > 60) {
        lastOnsetMs_ = now;
        onsetCount_.fetch_add(1);

        /* BPM from median of recent onset intervals */
        uint32_t iv = (onsetIdx_ > 0) ? (now - onsetIntervals_[(onsetIdx_ - 1) % 8]) : 600;
        onsetIntervals_[onsetIdx_ % 8] = iv;
        onsetIdx_++;
        if (iv > 200 && iv < 1500) {
            float arr[8];
            int n = onsetIdx_ < 8 ? onsetIdx_ : 8;
            for (int i = 0; i < n; i++) arr[i] = onsetIntervals_[(onsetIdx_ - 1 - i) % 8];
            std::sort(arr, arr + n);
            float med = arr[n / 2];
            bpm_ = 60000.0f / med;
            if (bpm_ > 240) bpm_ = 240;
            if (bpm_ < 40) bpm_ = 40;
        }
    }

    /* sliding windows for pitch and spectrum */
    const int shift = 16;
    memmove(window_, window_ + shift, (DSP_YIN_WINDOW - shift) * sizeof(float));
    for (int i = 0; i < 16; i++) window_[DSP_YIN_WINDOW - 16 + i] = sampleAcc_[i] / 4096.0f;
    memmove(fftIn_, fftIn_ + shift, (DSP_FFT_SAMPLES - shift) * sizeof(float));
    for (int i = 0; i < 16; i++) fftIn_[DSP_FFT_SAMPLES - 16 + i] = sampleAcc_[i] / 4096.0f;

    static int tick = 0;
    tick++;
    if ((tick & 7) == 2 && envFast_ > 0.02f) processPitch();   /* ~16 ms */
    if ((tick & 7) == 6) processBands();                       /* ~16 ms */
    publish();
}

/* ------------------------------------------------------------------ */
/* YIN pitch detection on the sliding window                           */
/* ------------------------------------------------------------------ */
void GuitarDSP::processPitch() {
    const int W = DSP_YIN_WINDOW;
    const int TMAX = DSP_YIN_TMAX;

    float running = 0;
    diff_[0] = 0;
    for (int tau = 1; tau <= TMAX; tau++) {
        float d = 0;
        for (int i = 0; i < W - TMAX; i++) {
            float x = window_[i] - window_[i + tau];
            d += x * x;
        }
        running += d;
        diff_[tau] = (running > 1e-9f) ? d * tau / running : 1.0f;
    }

    int tau = -1;
    const float thresh = 0.22f;
    for (int t = DSP_YIN_TMIN; t <= TMAX; t++) {
        if (diff_[t] < thresh) {
            while (t + 1 <= TMAX && diff_[t + 1] < diff_[t]) t++;
            tau = t;
            break;
        }
    }
    if (tau < 0) {
        /* fallback: global minimum if nothing crossed the threshold */
        float best = 0.55f;
        for (int t = DSP_YIN_TMIN; t <= TMAX; t++) {
            if (diff_[t] < best) { best = diff_[t]; tau = t; }
        }
        if (tau < 0) {
            lastPitch_ = 0;
            return;
        }
    }

    /* parabolic interpolation around the minimum */
    float t0 = (float)tau;
    if (tau > 1 && tau < TMAX) {
        float a = diff_[tau - 1], b = diff_[tau], c = diff_[tau + 1];
        float denom = (a + c - 2.0f * b);
        if (fabsf(denom) > 1e-9f) t0 += 0.5f * (a - c) / denom;
        if (t0 < 1) t0 = (float)tau;
    }
    lastPitch_ = (float)GUITAR_SAMPLE_RATE / t0;
    pitchHold_ = 12;
}

/* ------------------------------------------------------------------ */
/* 8-band log spectrum via FFT                                         */
/* ------------------------------------------------------------------ */
void GuitarDSP::processBands() {
    static const float edges[BAND_COUNT + 1] = BAND_EDGES_GUITAR;
    for (int i = 0; i < DSP_FFT_SAMPLES; i++) {
        fftReal_[i] = fftIn_[i];
        fftImag_[i] = 0;
    }
    arduinoFFT fft(fftReal_, fftImag_, DSP_FFT_SAMPLES, GUITAR_SAMPLE_RATE);
    fft.Windowing(FFTWindow::Hamming, FFTDirection::Forward);
    fft.Compute(FFTDirection::Forward);
    fft.ComplexToMagnitude();

    int bins[BAND_COUNT + 1];
    for (int b = 0; b <= BAND_COUNT; b++) {
        int bin = (int)(edges[b] / (GUITAR_SAMPLE_RATE / (float)DSP_FFT_SAMPLES));
        bins[b] = bin < 1 ? 1 : (bin > DSP_FFT_SAMPLES / 2 ? DSP_FFT_SAMPLES / 2 : bin);
        if (b > 0 && bins[b] <= bins[b - 1]) bins[b] = bins[b - 1] + 1;
    }
    for (int b = 0; b < BAND_COUNT; b++) {
        float s = 0;
        for (int k = bins[b]; k < bins[b + 1]; k++) s += fftReal_[k];
        float v = (s / (float)(bins[b + 1] - bins[b])) / 4096.0f;
        bandNorm_[b] += (v - bandNorm_[b]) * 0.25f;
        live_.bands[b] = bandNorm_[b] * 12.0f;
        if (live_.bands[b] > 1) live_.bands[b] = 1;
        if (live_.bands[b] < 0) live_.bands[b] = 0;
    }
    float low = live_.bands[0] + live_.bands[1];
    float sum = 0.0001f;
    for (int b = 0; b < BAND_COUNT; b++) sum += live_.bands[b];
    rageShare_.store(low / sum);
}

/* ------------------------------------------------------------------ */
/* Publish thread-safe snapshot                                        */
/* ------------------------------------------------------------------ */
void GuitarDSP::publish() {
    float gate = gate_.load();

    /* AGC: track the average active envelope (~8 s window) and steer the
       extra gain so quiet fingerpicking and heavy chugs land in the same
       analysis range. Slew is limited to avoid pumping. */
    if (agcEnabled_.load() && envFast_ > gate * 1.5f && envFast_ > 0.02f) {
        agcAvg_ += (envFast_ - agcAvg_) * 0.0008f;
        if (agcAvg_ > 0.004f) {
            float want = 0.22f / agcAvg_;
            if (want < 0.25f) want = 0.25f;
            if (want > 12.0f) want = 12.0f;
            float g = agcGain_.load();
            g += (want - g) * 0.0006f;
            if (g < 0.25f) g = 0.25f;
            if (g > 12.0f) g = 12.0f;
            agcGain_.store(g);
        }
    } else if (!agcEnabled_.load()) {
        agcGain_.store(1.0f);
    }

    /* noise-floor calibration: track the minimum envelope for 1.5 s */
    if (calibActive_.load()) {
        float v = envFast_ < calibFloor_ ? envFast_ : calibFloor_;
        calibFloor_ = v;
        if (millis() - calibT0_ > 1500) {
            float g = calibFloor_ * 2.5f;
            if (g < 0.008f) g = 0.008f;
            if (g > 0.15f) g = 0.15f;
            gate_.store(g);
            calibResult_.store(g);
            calibActive_.store(false);
        }
    }

    if (envFast_ > gate * 1.5f) live_.env += (envFast_ - live_.env) * 0.4f;
    else live_.env += (envFast_ - live_.env) * 0.1f;
    if (live_.env < 0) live_.env = 0;
    if (live_.env > 1) live_.env = 1;
    live_.rms = envFast_;

    /* peak: max |sample| across the analysis window tail */
    float pk = 0;
    for (int i = DSP_YIN_WINDOW - 64; i < DSP_YIN_WINDOW; i++) {
        float a = fabsf(window_[i]);
        if (a > pk) pk = a;
    }
    live_.peak = pk > 1 ? 1 : pk;

    if (pitchHold_ > 0 && lastPitch_ > 0) {
        pitchHold_--;
        live_.pitchHz = lastPitch_;
        live_.midiNote = (int)lroundf(69.0f + 12.0f * log2f(lastPitch_ / 440.0f));
        float noteF = 440.0f * powf(2.0f, (live_.midiNote - 69) / 12.0f);
        live_.cents = 1200.0f * log2f(lastPitch_ / noteF);
        if (live_.cents > 50) live_.cents = 50;
        if (live_.cents < -50) live_.cents = -50;
    } else {
        live_.pitchHz = 0;
        live_.midiNote = -1;
        live_.cents = 0;
    }

    /* tone classification with ~300 ms hold to avoid flicker */
    GuitarTone t = TONE_NONE;
    if (live_.env > gate) {
        bool strong = live_.env > 0.16f;
        if (live_.pitchHz > soloHz_.load()) t = TONE_SOLO;
        else if (rageShare_.load() > rageThresh_.load() && strong) t = TONE_RIFF;
        else t = TONE_MID;
    }
    if (t != tone_) {
        if (stateHold_ > 0) stateHold_--;
        else { tone_ = t; stateHold_ = 18; }
    } else {
        stateHold_ = 18;
    }
    live_.tone = tone_;

    live_.bpm = bpm_;
    live_.lastOnsetMs = lastOnsetMs_;

    /* waveform strip: last 256 samples of the analysis window, 64 points */
    for (int i = 0; i < WAVE_POINTS; i++) {
        live_.wave[i] = window_[DSP_YIN_WINDOW - 256 + i * 4];
    }

    if (pubMutex_) xSemaphoreTake(pubMutex_, portMAX_DELAY);
    pub_ = live_;
    if (pubMutex_) xSemaphoreGive(pubMutex_);
}

void GuitarDSP::startNoiseCalibrate() {
    calibFloor_ = 1e9f;
    calibT0_ = millis();
    calibResult_.store(-1.0f);
    calibActive_.store(true);
}

GuitarSnapshot GuitarDSP::snapshot() {
    if (pubMutex_) xSemaphoreTake(pubMutex_, portMAX_DELAY);
    GuitarSnapshot s = pub_;
    if (pubMutex_) xSemaphoreGive(pubMutex_);
    return s;
}

bool GuitarDSP::takeOnset() {
    uint32_t c = onsetCount_.load();
    if (c != onsetSeen_) {
        onsetSeen_ = c;
        return true;
    }
    return false;
}
