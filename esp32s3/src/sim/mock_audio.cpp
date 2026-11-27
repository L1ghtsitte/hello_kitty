/** Simulator mock of AudioEngine: fake playback timeline through the
    header's private atomics, synthetic spectrum. Silent by design. */
#include "audio_engine.h"
#include "Arduino.h"
#include <atomic>
#include <cmath>
#include <thread>
#include <chrono>

AudioEngine audio;

static std::atomic<uint32_t> pos0_{0};
static std::vector<String> playlist_;
static int playlistIdx_ = -1;
static const uint32_t lenMs_ = 213000;
static const char* DEMO_TITLES[] = {"riff_jam.wav", "drum_loop_120.wav", "solo_take_2.mp3"};

bool AudioEngine::begin() {
    cmdMutex_ = xSemaphoreCreateMutex();
    sfxMutex_ = xSemaphoreCreateMutex();
    metaMutex_ = xSemaphoreCreateMutex();
    return true;
}

bool AudioEngine::playFile(const String& path, bool autoNext) {
    (void)autoNext;
    if (metaMutex_) xSemaphoreTake(metaMutex_, portMAX_DELAY);
    int slash = path.lastIndexOf('/');
    curTitle_ = slash >= 0 ? path.substring(slash + 1) : path;
    if (metaMutex_) xSemaphoreGive(metaMutex_);
    musicLen_.store(lenMs_);
    musicPos_.store(0);
    pos0_.store(millis());
    musicActive_.store(true);
    return true;
}

void AudioEngine::stopMusic() {
    musicActive_.store(false);
    musicPos_.store(0);
}

String AudioEngine::musicTitle() {
    if (metaMutex_) xSemaphoreTake(metaMutex_, portMAX_DELAY);
    String t = curTitle_;
    if (metaMutex_) xSemaphoreGive(metaMutex_);
    return t;
}

uint32_t AudioEngine::musicPosMs() {
    uint32_t pos = musicActive_.load() ? (millis() - pos0_.load()) % lenMs_ : 0;
    musicPos_.store(pos);
    return pos;
}

uint32_t AudioEngine::musicLenMs() { return musicLen_.load(); }

void AudioEngine::seekPercent(float pct) {
    pos0_.store(millis() - (uint32_t)(lenMs_ * pct));
}

void AudioEngine::nextTrack() {
    if (playlist_.empty()) return;
    playlistIdx_ = (playlistIdx_ + 1) % (int)playlist_.size();
    playFile(playlist_[playlistIdx_], true);
}

void AudioEngine::prevTrack() {
    if (playlist_.empty()) return;
    playlistIdx_ = (playlistIdx_ - 1 + (int)playlist_.size()) % (int)playlist_.size();
    playFile(playlist_[playlistIdx_], true);
}

void AudioEngine::playPause() {
    if (musicActive_.load()) {
        stopMusic();
        return;
    }
    if (!playlist_.empty()) {
        if (playlistIdx_ < 0) playlistIdx_ = 0;
        if (playlistIdx_ >= (int)playlist_.size()) playlistIdx_ = 0;
        playFile(playlist_[playlistIdx_], true);
    } else {
        playFile(DEMO_TITLES[0], false);
    }
}

void AudioEngine::setPlaylist(const std::vector<String>& files, int startIndex) {
    playlist_ = files;
    playlistIdx_ = startIndex;
}

bool AudioEngine::playlistEmpty() const { return playlist_.empty(); }

bool AudioEngine::triggerSample(const String& path) {
    /* pads flash their name in the status bar like a real playback */
    if (metaMutex_) xSemaphoreTake(metaMutex_, portMAX_DELAY);
    int slash = path.lastIndexOf('/');
    curTitle_ = slash >= 0 ? path.substring(slash + 1) : path;
    if (metaMutex_) xSemaphoreGive(metaMutex_);
    return true;
}

void AudioEngine::drumsStart(float bpm, uint8_t pattern) {
    (void)pattern;
    float b = bpm < 50 ? 50 : bpm;
    drumsBpm_.store(b);
    drumsPosMs_.store(0);
    drumPhase_.store(0);
    drumsOn_.store(true);
    /* background clock driver: keeps the header's inline getters live */
    std::thread([this, b]() {
        uint32_t t0 = millis();
        while (drumsOn_.load()) {
            uint32_t pos = millis() - t0;
            drumsPosMs_.store(pos);
            float beat = 60000.0f / b;
            drumPhase_.store((pos % (uint32_t)beat) / beat);
            delay(10);
        }
    }).detach();
}
void AudioEngine::drumsStop() { drumsOn_.store(false); }

void AudioEngine::synthNoteOn(uint8_t, uint8_t) {}
void AudioEngine::synthNoteOff(uint8_t) {}

void AudioEngine::metroStart(float bpm, uint8_t beats) {
    (void)beats;
    metroBpm_.store(bpm);
    metroOn_.store(true);
}

void AudioEngine::metroStop() { metroOn_.store(false); }

void AudioEngine::setVolumes(float, float, float, float) {}

bool AudioEngine::playSynthPad(uint8_t idx) {
    printf("[sim] synth pad: %s\n", synthPadName(idx));
    return idx <= 7;
}
const char* AudioEngine::synthPadName(uint8_t idx) {
    static const char* N[8] = {"KICK", "SNARE", "HAT", "OPEN HAT",
                               "TOM", "CLAP", "ZAP", "RISER"};
    return idx > 7 ? "-" : N[idx];
}

bool AudioEngine::getSpectrum(float out[BAND_COUNT]) {
    uint32_t now = millis();
    for (int i = 0; i < BAND_COUNT; i++) {
        out[i] = musicActive_.load()
                 ? 0.25f + 0.55f * fabsf(sinf(now * 0.003f + i * 0.9f))
                 : 0.05f + 0.05f * fabsf(sinf(now * 0.001f + i));
    }
    return true;
}
