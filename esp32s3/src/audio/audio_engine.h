/**
 * GuitarOS audio engine (Core 1): I2S out to PCM5102A, mixing of
 * background music player (MP3 via ESP8266Audio / WAV via own reader,
 * both into a PSRAM ring), one-shot samples from PSRAM, a small synth
 * and a procedural metronome.
 */
#pragma once
#include <Arduino.h>
#include <FS.h>
#include <atomic>
#include <vector>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "config.h"
#include "storage_manager.h"

/* Minimal WAV reader used by the player (PCM 8/16 bit, accurate seek) */
struct WavReader {
    File f;
    uint32_t rate = 44100;
    int channels = 2;
    int bits = 16;
    uint32_t dataStart = 0;
    uint32_t dataBytes = 0;
    bool ok = false;

    bool open(const String& path);
    uint32_t totalFrames() const { return dataBytes / (channels * (bits / 8)); }
    uint32_t durationMs() const { return (uint32_t)((uint64_t)totalFrames() * 1000 / rate); }
    uint32_t posFrames();
    uint32_t readFramesInterleaved(int16_t* dst, uint32_t maxFrames);
    bool seekFrame(uint32_t frame);
    void close();
};

class AudioEngine {
public:
    bool begin();

    /* Background player (music from storage) */
    bool playFile(const String& path, bool autoNext = false);
    void stopMusic();
    bool musicPlaying() const { return musicActive_; }
    String musicTitle();
    uint32_t musicPosMs();
    uint32_t musicLenMs();
    void seekPercent(float pct);
    void nextTrack();
    void prevTrack();
    void playPause();            /* stop if playing, else resume playlist */
    void setPlaylist(const std::vector<String>& files, int startIndex);
    bool playlistEmpty() const;

    /* One-shot samples (loaded to PSRAM, up to 3 concurrent voices) */
    bool triggerSample(const String& path);
    bool sampleLoading() const { return sampleLoadBusy_; }

    /* Built-in synthesized sample pads: play right after flashing with an
       empty SD card. Index: 0 kick, 1 snare, 2 hat, 3 open hat, 4 tom,
       5 clap, 6 zap, 7 riser. Two concurrent pad voices. */
    bool playSynthPad(uint8_t idx);
    static const char* synthPadName(uint8_t idx);

    /* GuitarFX feed: one frame of the 32 kHz processed guitar output;
       resampled to the 44.1 kHz mix and pushed into the shared ring */
    bool feedExternal(int16_t l, int16_t r);

    /* Tiny synth (BLE MIDI / game overdrive voice) */
    void synthNoteOn(uint8_t note, uint8_t velocity);
    void synthNoteOff(uint8_t note);

    /* Metronome with procedural click */
    void metroStart(float bpm, uint8_t beatsPerBar);
    void metroStop();
    bool metroRunning() const { return metroOn_; }
    void metroSetBpm(float bpm) { metroBpm_.store(bpm); }
    float metroBpm() const { return metroBpm_.load(); }

    /* Synthesized drum engine for the Rhythm trainer (kick / snare / hat
       pattern rendered inside the Core-1 mixer). Acts as the master beat
       clock: visuals read drumsPosMs() / drumBeatPhase() for perfect
       note-track sync. */
    void drumsStart(float bpm, uint8_t pattern = 0);
    void drumsStop();
    bool drumsRunning() const { return drumsOn_; }
    uint32_t drumsPosMs() const { return drumsPosMs_.load(); }   /* ms since start */
    float drumBeatPhase() const { return drumPhase_.load(); }    /* 0..1 inside beat */

    /* Volumes 0..1 */
    void setVolumes(float master, float music, float sfx, float synth);
    void setMuted(bool m) { muted_.store(m); }
    bool muted() const { return muted_.load(); }

    /* 8-band spectrum of the mixed output; call from the UI task only */
    bool getSpectrum(float out[BAND_COUNT]);

private:
    friend void taskMixer(void* arg);
    friend void taskPlayer(void* arg);
    friend void taskSfxLoader(void* arg);

    /* music player command channel */
    enum PlayerCmd : uint8_t { CMD_NONE, CMD_PLAY, CMD_STOP, CMD_SEEK };
    struct PlayerRequest { PlayerCmd type; String path; float seek; bool autoNext; };
    SemaphoreHandle_t cmdMutex_ = nullptr;
    PlayerRequest cmd_{};
    volatile bool cmdPending_ = false;

    /* player state */
    void* genMp3_ = nullptr;
    void* src_ = nullptr;
    void* sink_ = nullptr;
    void* resampler_ = nullptr;
    WavReader wav_;
    bool modeMp3_ = false;
    std::atomic<bool> musicActive_{false};
    std::atomic<uint32_t> musicPos_{0};
    std::atomic<uint32_t> musicLen_{0};
    String curTitle_;
    std::vector<String> playlist_;
    int playlistIdx_ = -1;
    bool autoNext_ = false;
    uint32_t metaDataStart_ = 0;
    uint32_t metaDataBytes_ = 0;
    SemaphoreHandle_t metaMutex_ = nullptr;

    /* sample voices (PSRAM buffers) */
    struct SfxVoice {
        int16_t* data = nullptr;
        uint32_t frames = 0;
        int channels = 2;
        uint32_t rate = 44100;
        float pos = 0;
        float gain = 1.0f;
        bool active = false;
    };
    SfxVoice sfx_[SFX_MAX_VOICES];
    String sfxPath_[SFX_MAX_VOICES];
    std::atomic<bool> sampleLoadBusy_{false};
    SemaphoreHandle_t sfxMutex_ = nullptr;
    String sfxReqPath_;
    volatile bool sfxReqPending_ = false;

    /* synthesized pad voices */
    struct PadVoice {
        uint8_t type = 255;      /* 255 = idle */
        float t = 1.0f;          /* normalized voice time */
        float phase = 0;
        uint32_t seed = 0;
    };
    PadVoice pads_[2];

    /* external (FX) resampler */
    void* resamplerExt_ = nullptr;

    /* synth voices */
    struct SynthVoice {
        bool active = false;
        bool gate = false;
        uint8_t note = 0;
        float freq = 440, phase = 0, env = 0, vel = 0;
    };
    SynthVoice synth_[SYNTH_MAX_VOICES];

    /* metronome */
    std::atomic<bool> metroOn_{false};
    std::atomic<float> metroBpm_{140};
    uint8_t metroBeats_ = 4;
    uint32_t metroPos_ = 0;
    uint32_t metroLen_ = 44100;
    uint8_t metroBeat_ = 0;
    float clickPhase_ = 0;
    float clickEnv_ = 0;
    bool clickActive_ = false;
    bool clickAccent_ = false;

    /* drum engine */
    std::atomic<bool> drumsOn_{false};
    std::atomic<float> drumsBpm_{120};
    std::atomic<uint32_t> drumsPosMs_{0};
    std::atomic<float> drumPhase_{0};
    uint8_t drumPattern_ = 0;
    uint32_t drumPos_ = 0;          /* sample position inside beat */
    uint32_t drumLen_ = 22050;      /* samples per beat */
    uint32_t drumTotal_ = 0;        /* samples since start */
    uint8_t drumBeatIdx_ = 0;
    /* voices */
    float kickPhase_ = 0, kickEnv_ = 0, kickT_ = 1;
    float snareT_ = 1, snareNoise_ = 0;
    float hatT_ = 1;
    uint32_t drumNoise_ = 0x1234567;

    /* output snapshot for the spectrum analyzer */
    int16_t specBuf_[AUDIO_MIX_FRAMES];
    std::atomic<uint32_t> specSeq_{0};

    /* volumes */
    std::atomic<float> volMaster_{0.9f}, volMusic_{0.85f}, volSfx_{1.0f}, volSynth_{0.6f};
    std::atomic<bool> muted_{false};

    /* player task internals */
    void playerCleanup();
    bool openPlayerLocked(const String& path, bool autoNext);
    void seekLocked(float pct);
    bool loadSampleToPSRAM(const String& path, int16_t** data, uint32_t* frames,
                           int* channels, uint32_t* rate);
};

extern AudioEngine audio;

/* FreeRTOS task entries (created from main) */
void taskMixer(void* arg);
void taskPlayer(void* arg);
void taskSfxLoader(void* arg);
