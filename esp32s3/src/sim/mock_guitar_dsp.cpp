/** Simulator mock of GuitarDSP: keyboard-driven synthetic guitar signal. */
#include "sim_hooks.h"
#include "guitar_dsp.h"
#include "Arduino.h"
#include <atomic>
#include <math.h>

GuitarDSP dsp;

static std::atomic<float> simEnvTarget{0};
static std::atomic<float> simEnvNow{0};
static std::atomic<float> simPitch{0};
static std::atomic<int> simTone{0};
static std::atomic<uint32_t> simOnsetAt{0};
static std::atomic<uint32_t> simOnsetCnt{0};
static uint32_t simOnsetSeen = 0;
static std::atomic<bool> simGated{false};
static std::atomic<uint32_t> simDecayT0{0};
static std::atomic<float> simBpm{120};

bool GuitarDSP::begin() { return true; }
void GuitarDSP::shutdown() {}

GuitarSnapshot GuitarDSP::snapshot() {
    uint32_t now = millis();
    float target = simEnvTarget.load();
    if (!simGated.load()) {
        uint32_t dt = now - simDecayT0.load();
        target *= expf(-(float)dt / 300.0f);
    }
    simEnvNow.store(target);
    float env = target;

    GuitarSnapshot s;
    s.env = env > 1 ? 1 : (env < 0 ? 0 : env);
    s.rms = s.env;
    s.peak = s.env * (0.85f + 0.15f * sinf((float)now * 0.02f));
    float p = simPitch.load();
    s.tone = (GuitarTone)simTone.load();
    s.bpm = simBpm.load();
    s.lastOnsetMs = simOnsetAt.load();

    if (s.env > 0.02f && p > 0) {
        s.pitchHz = p;
        s.midiNote = (int)lroundf(69.0f + 12.0f * log2f(p / 440.0f));
        s.cents = 0;
    } else {
        s.pitchHz = 0;
        s.midiNote = -1;
    }

    /* synthetic bands: low-heavy for riffs, high-heavy for solos */
    int tone = s.tone;
    for (int i = 0; i < BAND_COUNT; i++) {
        float center = (float)i / (BAND_COUNT - 1);
        float w;
        if (tone == TONE_RIFF) w = 1.0f - center * 0.9f;
        else if (tone == TONE_SOLO) w = 0.15f + center * 0.85f;
        else w = 0.35f + 0.3f * sinf(center * 7.0f + now * 0.002f);
        s.bands[i] = s.env * (w < 0 ? 0 : (w > 1 ? 1 : w));
    }
    /* waveform: decaying sine + harmonic, exactly like a plucked string */
    for (int i = 0; i < WAVE_POINTS; i++) {
        float t = (float)(i * 4) / 8000.0f;                    /* 256 samples @ 8 kHz */
        float v = 0;
        if (p > 0 && s.env > 0.01f) {
            v = sinf(2 * (float)M_PI * p * t) * 0.75f +
                sinf(2 * (float)M_PI * p * 2 * t) * 0.30f +
                sinf(2 * (float)M_PI * p * 3.01f * t) * 0.12f;
            v *= s.env;
        }
        s.wave[i] = v;
    }
    return s;
}

bool GuitarDSP::takeOnset() {
    uint32_t c = simOnsetCnt.load();
    if (c != simOnsetSeen) {
        simOnsetSeen = c;
        return true;
    }
    return false;
}

/* gate/AGC getters+setters are inline in guitar_dsp.h; only the
   calibration starter is out-of-line on the device */
void GuitarDSP::startNoiseCalibrate() {
    calibFloor_ = 1e9f;
    calibT0_ = millis();
    calibResult_.store(-1.0f);
    calibActive_.store(true);
}

/* ---------------- simulator injections ---------------- */
namespace sim {

void strum(float pitchHz, float power, GuitarTone tone) {
    simEnvTarget.store(power > 1 ? 1 : (power < 0 ? 0 : power));
    simPitch.store(pitchHz);
    simTone.store((int)tone);
    simGated.store(false);
    simDecayT0.store(millis());
    simOnsetAt.store(millis());
    simOnsetCnt.fetch_add(1);
}

void gate(bool held) {
    if (held) {
        simGated.store(true);
        simDecayT0.store(millis());
    } else {
        /* release: keep current env, decay starts from now */
        simEnvTarget.store(simEnvNow.load());
        simGated.store(false);
        simDecayT0.store(millis());
    }
}

void silence() {
    simEnvTarget.store(0);
    simGated.store(false);
    simPitch.store(0);
    simTone.store(0);
}

}  // namespace sim
