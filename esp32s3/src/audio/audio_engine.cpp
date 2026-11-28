#include "audio_engine.h"
#include "storage_manager.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <driver/i2s.h>
#include "AudioOutput.h"
#include "AudioFileSource.h"
#include "AudioFileSourceSD.h"
#include "AudioGeneratorMP3.h"
#include <arduinoFFT.h>

AudioEngine audio;

/* ================================================================== */
/* Stereo ring buffer in PSRAM (SPSC)                                  */
/* ================================================================== */
struct StereoRing {
    int16_t* buf = nullptr;
    uint32_t cap = 0;
    std::atomic<uint32_t> head{0};
    std::atomic<uint32_t> tail{0};

    void init(uint32_t frames) {
        cap = frames;
        buf = (int16_t*)heap_caps_malloc(frames * 2 * sizeof(int16_t), MALLOC_CAP_SPIRAM);
        if (!buf) buf = (int16_t*)malloc(frames * 2 * sizeof(int16_t));
        head.store(0);
        tail.store(0);
    }
    bool push(int16_t l, int16_t r) {
        uint32_t h = head.load(std::memory_order_relaxed);
        uint32_t t = tail.load(std::memory_order_acquire);
        uint32_t next = (h + 1) % cap;
        if (next == t) return false;               /* full -> caller stalls */
        buf[h * 2] = l;
        buf[h * 2 + 1] = r;
        head.store(next, std::memory_order_release);
        return true;
    }
    bool pop(int16_t& l, int16_t& r) {
        uint32_t t = tail.load(std::memory_order_relaxed);
        uint32_t h = head.load(std::memory_order_acquire);
        if (t == h) { l = 0; r = 0; return false; }
        l = buf[t * 2];
        r = buf[t * 2 + 1];
        tail.store((t + 1) % cap, std::memory_order_release);
        return true;
    }
    void clear() { tail.store(head.load()); }
};

static StereoRing s_ring;

/* ================================================================== */
/* Linear resampler to the fixed 44100 Hz mix rate                     */
/* ================================================================== */
struct Resampler {
    float step = 1.0f;
    float frac = 0;
    int16_t lastL = 0, lastR = 0;

    /* Feed one input frame; returns false when the ring is full (stall). */
    bool feed(StereoRing& ring, int16_t l, int16_t r) {
        double pre = frac;
        frac += step;
        while (frac >= 1.0) {
            frac -= 1.0;
            float t = 1.0f - (float)frac;
            int32_t il = lastL + (int32_t)((l - lastL) * t);
            int32_t ir = lastR + (int32_t)((r - lastR) * t);
            if (!ring.push((int16_t)il, (int16_t)ir)) {
                frac = pre;
                return false;
            }
        }
        lastL = l;
        lastR = r;
        return true;
    }
    void reset(float rate) {
        step = rate / (float)AUDIO_SAMPLE_RATE;
        if (step < 0.03f) step = 0.03f;
        frac = 0;
        lastL = lastR = 0;
    }
};

/* ================================================================== */
/* ESP8266Audio sink: pushes decoded music into the PSRAM ring         */
/* ================================================================== */
class RingSink : public AudioOutput {
public:
    Resampler rs;
    bool SetRate(int hz) override { rs.reset((float)hz); return true; }
    bool SetChannels(int ch) override { channels = ch; return true; }
    bool SetBitsPerSample(int b) override { return b == 16; }
    bool begin() override { return true; }
    bool stop() override { return true; }
    bool ConsumeSample(int16_t sample[2]) override {
        int16_t l = sample[0];
        int16_t r = (channels == 1) ? sample[0] : sample[1];
        return rs.feed(s_ring, l, r);
    }
};

/* ================================================================== */
/* SD source with the global storage mutex (safe parallel access)      */
/* ================================================================== */
class AudioFileSourceSDMutex : public AudioFileSourceSD {
public:
    bool open(const char* filename) override {
        storage.lock();
        bool r = AudioFileSourceSD::open(filename);
        storage.unlock();
        return r;
    }
    uint32_t read(void* data, uint32_t len) override {
        storage.lock();
        uint32_t r = AudioFileSourceSD::read(data, len);
        storage.unlock();
        return r;
    }
    bool seek(int32_t pos, int dir) override {
        storage.lock();
        bool r = AudioFileSourceSD::seek(pos, dir);
        storage.unlock();
        return r;
    }
    uint32_t getSize() override {
        storage.lock();
        uint32_t r = AudioFileSourceSD::getSize();
        storage.unlock();
        return r;
    }
    uint32_t getPos() override {
        storage.lock();
        uint32_t r = AudioFileSourceSD::getPos();
        storage.unlock();
        return r;
    }
    bool close() override {
        storage.lock();
        bool r = AudioFileSourceSD::close();
        storage.unlock();
        return r;
    }
};

/* ================================================================== */
/* Sink that decodes a short MP3 straight into a PSRAM buffer (sfx)    */
/* ================================================================== */
class CollectSink : public AudioOutput {
public:
    int16_t* out = nullptr;
    uint32_t capFrames = 0;
    uint32_t frames = 0;
    int chans = 2;
    int rate = 44100;
    bool SetRate(int hz) override { rate = hz; return true; }
    bool SetChannels(int ch) override { chans = ch; return true; }
    bool SetBitsPerSample(int b) override { return b == 16; }
    bool begin() override { return true; }
    bool stop() override { return true; }
    bool ConsumeSample(int16_t sample[2]) override {
        if (frames >= capFrames) return false;
        out[frames * 2] = sample[0];
        out[frames * 2 + 1] = (chans == 1) ? sample[0] : sample[1];
        frames++;
        return true;
    }
};

/* ================================================================== */
/* Minimal WAV reader used by the player (accurate seek, PCM 8/16 bit) */
/* ================================================================== */
bool WavReader::open(const String& path) {
    storage.lock();
    f = storage.fs().open(path, "r");
    storage.unlock();
    ok = false;
    if (!f) return false;
    uint8_t hdr[12];
    if (f.read(hdr, 12) != 12 || memcmp(hdr, "RIFF", 4) || memcmp(hdr + 8, "WAVE", 4)) {
        f.close();
        return false;
    }
    bool gotFmt = false;
    while (true) {
        uint8_t ch[8];
        if (f.read(ch, 8) != 8) break;
        uint32_t sz = ch[4] | (ch[5] << 8) | (ch[6] << 16) | ((uint32_t)ch[7] << 24);
        if (!memcmp(ch, "fmt ", 4)) {
            uint8_t fmt[16];
            uint32_t rd = sz < 16 ? sz : 16;
            if (f.read(fmt, rd) != rd) break;
            if (sz > 16) f.seek(f.position() + (sz - 16));
            uint16_t audioFmt = fmt[0] | (fmt[1] << 8);
            channels = fmt[2] | (fmt[3] << 8);
            rate = fmt[4] | (fmt[5] << 8) | (fmt[6] << 16) | ((uint32_t)fmt[7] << 24);
            bits = fmt[14] | (fmt[15] << 8);
            gotFmt = (audioFmt == 1 || audioFmt == 0xFFFE) &&
                     (bits == 16 || bits == 8) &&
                     (channels == 1 || channels == 2);
        } else if (!memcmp(ch, "data", 4)) {
            dataStart = f.position();
            uint32_t fsize = f.size();
            dataBytes = sz;
            if (dataStart + dataBytes > fsize) dataBytes = fsize - dataStart;
            ok = gotFmt && dataBytes > 0;
            break;
        } else {
            f.seek(f.position() + sz + (sz & 1));
        }
    }
    if (!ok) f.close();
    return ok;
}

uint32_t WavReader::posFrames() {
    storage.lock();
    uint32_t p = f.position();
    storage.unlock();
    if (p < dataStart) p = dataStart;
    p -= dataStart;
    return p / (channels * (bits / 8));
}

uint32_t WavReader::readFramesInterleaved(int16_t* dst, uint32_t maxFrames) {
    uint32_t bytesPerFrame = channels * (bits / 8);
    uint32_t toRead = maxFrames * bytesPerFrame;
    storage.lock();
    uint32_t rd = f.read((uint8_t*)dst, toRead);
    storage.unlock();
    uint32_t frames = rd / bytesPerFrame;
    if (bits == 8) {
        for (int i = frames * bytesPerFrame - 1; i >= 0; i--)
            dst[i] = ((int16_t)((uint8_t*)dst)[i] - 128) << 8;
    }
    return frames;
}

bool WavReader::seekFrame(uint32_t frame) {
    storage.lock();
    bool r = f.seek(dataStart + frame * channels * (bits / 8));
    storage.unlock();
    return r;
}

void WavReader::close() {
    storage.lock();
    if (f) f.close();
    storage.unlock();
    ok = false;
}

/* ================================================================== */
/* MP3 bitrate probe for duration estimate                             */
/* ================================================================== */
static int mp3BitrateKbps(const String& path) {
    static const uint16_t V1L3[] = {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320};
    static const uint16_t V2L3[] = {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160};
    File f;
    storage.lock();
    f = storage.fs().open(path, "r");
    storage.unlock();
    if (!f) return 128;
    uint32_t start = 0;
    uint8_t hdr[10];
    if (f.read(hdr, 10) == 10 && !memcmp(hdr, "ID3", 3)) {
        start = 10 + ((hdr[6] & 0x7F) << 21) + ((hdr[7] & 0x7F) << 14) +
                ((hdr[8] & 0x7F) << 7) + (hdr[9] & 0x7F);
    }
    int br = 0;
    f.seek(start);
    uint8_t buf[4096];
    uint32_t scan = f.size() - start;
    if (scan > 65536) scan = 65536;
    while (scan > 0) {
        uint32_t chunk = scan > sizeof(buf) ? sizeof(buf) : scan;
        if (f.read(buf, chunk) != chunk) break;
        scan -= chunk;
        for (uint32_t i = 0; i + 4 <= chunk; i++) {
            if (buf[i] == 0xFF && (buf[i + 1] & 0xE0) == 0xE0) {
                uint8_t ver = (buf[i + 1] >> 3) & 3;
                uint8_t layer = (buf[i + 1] >> 1) & 3;
                uint8_t bidx = (buf[i + 2] >> 4) & 0xF;
                if (layer == 1 && bidx > 0 && bidx < 15) {
                    if (ver == 3) br = V1L3[bidx];
                    else if (ver == 2 || ver == 0) br = V2L3[bidx];
                    break;
                }
            }
        }
        if (br) break;
        f.seek(f.position() - 1);
    }
    f.close();
    return br ? br : 128;
}

/* ================================================================== */
/* Public API                                                          */
/* ================================================================== */
bool AudioEngine::begin() {
    cmdMutex_ = xSemaphoreCreateMutex();
    sfxMutex_ = xSemaphoreCreateMutex();
    metaMutex_ = xSemaphoreCreateMutex();
    s_ring.init(16384);   /* ~371 ms of buffering */

    i2s_config_t cfg = {};
    cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
    cfg.sample_rate = AUDIO_SAMPLE_RATE;
    cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    cfg.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    cfg.dma_buf_count = AUDIO_I2S_DMA_BUF;
    cfg.dma_buf_len = AUDIO_I2S_DMA_LEN;
    cfg.use_apll = false;
    cfg.tx_desc_auto_clear = true;
    cfg.fixed_mclk = 0;
    if (i2s_driver_install(I2S_PORT_NUM, &cfg, 0, nullptr) != ESP_OK) return false;

    i2s_pin_config_t pins = {};
    pins.mck_io_num = I2S_PIN_NO_CHANGE;
    pins.bck_io_num = PIN_I2S_BCK;
    pins.ws_io_num = PIN_I2S_WS;
    pins.data_out_num = PIN_I2S_DOUT;
    pins.data_in_num = I2S_PIN_NO_CHANGE;
    if (i2s_set_pin(I2S_PORT_NUM, &pins) != ESP_OK) return false;
    i2s_zero_dma_buffer(I2S_PORT_NUM);

    if (xTaskCreatePinnedToCore(taskMixer, "mix", TASK_STACK_MIXER, this, 5, nullptr, 1) != pdPASS)
        return false;
    if (xTaskCreatePinnedToCore(taskPlayer, "play", TASK_STACK_PLAYER, this, 3, nullptr, 1) != pdPASS)
        return false;
    if (xTaskCreatePinnedToCore(taskSfxLoader, "sfx", TASK_STACK_SFX, this, 1, nullptr, 0) != pdPASS)
        return false;
    return true;
}

void AudioEngine::setVolumes(float master, float music, float sfx, float synth) {
    volMaster_.store(master);
    volMusic_.store(music);
    volSfx_.store(sfx);
    volSynth_.store(synth);
}

void AudioEngine::setPlaylist(const std::vector<String>& files, int startIndex) {
    if (metaMutex_) xSemaphoreTake(metaMutex_, portMAX_DELAY);
    playlist_ = files;
    playlistIdx_ = startIndex;
    if (metaMutex_) xSemaphoreGive(metaMutex_);
}

bool AudioEngine::playlistEmpty() const { return playlist_.empty(); }

String AudioEngine::musicTitle() {
    if (metaMutex_) xSemaphoreTake(metaMutex_, portMAX_DELAY);
    String t = curTitle_;
    if (metaMutex_) xSemaphoreGive(metaMutex_);
    return t;
}

uint32_t AudioEngine::musicPosMs() { return musicPos_.load(); }
uint32_t AudioEngine::musicLenMs() { return musicLen_.load(); }

bool AudioEngine::playFile(const String& path, bool autoNext) {
    if (cmdMutex_) xSemaphoreTake(cmdMutex_, portMAX_DELAY);
    cmd_.type = CMD_PLAY;
    cmd_.path = path;
    cmd_.seek = 0;
    cmd_.autoNext = autoNext;
    cmdPending_ = true;
    if (cmdMutex_) xSemaphoreGive(cmdMutex_);
    return true;
}

void AudioEngine::stopMusic() {
    if (cmdMutex_) xSemaphoreTake(cmdMutex_, portMAX_DELAY);
    cmd_.type = CMD_STOP;
    cmdPending_ = true;
    if (cmdMutex_) xSemaphoreGive(cmdMutex_);
}

void AudioEngine::seekPercent(float pct) {
    if (pct < 0) pct = 0;
    if (pct > 1) pct = 1;
    if (cmdMutex_) xSemaphoreTake(cmdMutex_, portMAX_DELAY);
    cmd_.type = CMD_SEEK;
    cmd_.seek = pct;
    cmdPending_ = true;
    if (cmdMutex_) xSemaphoreGive(cmdMutex_);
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
    if (musicPlaying()) {
        stopMusic();
    } else if (!playlist_.empty()) {
        if (playlistIdx_ < 0) playlistIdx_ = 0;
        if (playlistIdx_ >= (int)playlist_.size()) playlistIdx_ = 0;
        playFile(playlist_[playlistIdx_], true);
    }
}

/* ---------------- samples ---------------- */
bool AudioEngine::triggerSample(const String& path) {
    /* cached in an existing voice? restart it instantly */
    if (sfxMutex_) xSemaphoreTake(sfxMutex_, portMAX_DELAY);
    for (int i = 0; i < SFX_MAX_VOICES; i++) {
        if (sfx_[i].active && sfxPath_[i] == path) {
            sfx_[i].pos = 0;
            sfx_[i].gain = 1;
            if (sfxMutex_) xSemaphoreGive(sfxMutex_);
            return true;
        }
    }
    if (sfxMutex_) xSemaphoreGive(sfxMutex_);

    if (sampleLoadBusy_) return false;   /* one background load at a time */
    if (sfxMutex_) xSemaphoreTake(sfxMutex_, portMAX_DELAY);
    sfxReqPath_ = path;
    sfxReqPending_ = true;
    if (sfxMutex_) xSemaphoreGive(sfxMutex_);
    return true;
}

/* ---------------- synth ---------------- */
bool AudioEngine::feedExternal(int16_t l, int16_t r) {
    if (!resamplerExt_) {
        resamplerExt_ = new Resampler();
        ((Resampler*)resamplerExt_)->reset(32000.0f);
    }
    return ((Resampler*)resamplerExt_)->feed(s_ring, l, r);
}

bool AudioEngine::playSynthPad(uint8_t idx) {
    if (idx > 7) return false;
    /* two rotating pad slots */
    PadVoice* slot = &pads_[0];
    if (slot->type != 255 && pads_[1].type == 255) slot = &pads_[1];
    slot->type = idx;
    slot->t = 0;
    slot->phase = 0;
    slot->seed = (uint32_t)(esp_random() | 1);
    return true;
}

const char* AudioEngine::synthPadName(uint8_t idx) {
    static const char* N[8] = {"KICK", "SNARE", "HAT", "OPEN HAT",
                               "TOM", "CLAP", "ZAP", "RISER"};
    return idx > 7 ? "-" : N[idx];
}

void AudioEngine::synthNoteOn(uint8_t note, uint8_t velocity) {
    for (int i = 0; i < SYNTH_MAX_VOICES; i++) {
        if (!synth_[i].active) {
            synth_[i].active = true;
            synth_[i].gate = true;
            synth_[i].note = note;
            synth_[i].freq = 440.0f * powf(2.0f, (note - 69) / 12.0f);
            synth_[i].vel = velocity / 255.0f;
            synth_[i].phase = 0;
            synth_[i].env = 0;
            return;
        }
    }
    /* steal the first voice */
    synth_[0].active = true;
    synth_[0].gate = true;
    synth_[0].note = note;
    synth_[0].freq = 440.0f * powf(2.0f, (note - 69) / 12.0f);
    synth_[0].vel = velocity / 255.0f;
    synth_[0].phase = 0;
}

void AudioEngine::synthNoteOff(uint8_t note) {
    for (int i = 0; i < SYNTH_MAX_VOICES; i++) {
        if (synth_[i].active && synth_[i].note == note) synth_[i].gate = false;
    }
}

/* ---------------- metronome ---------------- */
void AudioEngine::metroStart(float bpm, uint8_t beatsPerBar) {
    metroBpm_.store(bpm);
    metroBeats_ = beatsPerBar ? beatsPerBar : 4;
    metroLen_ = (uint32_t)(AUDIO_SAMPLE_RATE * 60.0f / bpm);
    metroPos_ = 0;
    metroBeat_ = 0;
    metroOn_.store(true);
}

void AudioEngine::metroStop() { metroOn_.store(false); }

/* ---------------- drum engine (voices rendered in taskMixer) -------- */
void AudioEngine::drumsStart(float bpm, uint8_t pattern) {
    float b = bpm < 50 ? 50 : (bpm > 240 ? 240 : bpm);
    drumsBpm_.store(b);
    drumPattern_ = pattern;
    drumLen_ = (uint32_t)(AUDIO_SAMPLE_RATE * 60.0f / b);
    drumPos_ = 0;
    drumTotal_ = 0;
    drumBeatIdx_ = 0;
    kickEnv_ = 1;
    kickT_ = 1;
    snareT_ = 1;
    hatT_ = 1;
    drumsPosMs_.store(0);
    drumPhase_.store(0);
    drumsOn_.store(true);
}

void AudioEngine::drumsStop() { drumsOn_.store(false); }

/* ================================================================== */
/* Mixer (Core 1, highest priority): player + sfx + synth + click      */
/* ================================================================== */
void taskMixer(void* arg) {
    AudioEngine* e = (AudioEngine*)arg;
    static int32_t acc[AUDIO_MIX_FRAMES * 2];
    int16_t out[AUDIO_MIX_FRAMES * 2];
    size_t written;

    for (;;) {
        memset(acc, 0, sizeof(acc));

        /* background music from the ring */
        float vm = e->volMusic_.load() * e->volMaster_.load();
        for (int i = 0; i < AUDIO_MIX_FRAMES; i++) {
            int16_t l, r;
            s_ring.pop(l, r);
            acc[i * 2] += (int32_t)(l * vm);
            acc[i * 2 + 1] += (int32_t)(r * vm);
        }

        /* one-shot sample voices */
        float vs = e->volSfx_.load() * e->volMaster_.load();
        if (e->sfxMutex_) xSemaphoreTake(e->sfxMutex_, portMAX_DELAY);
        for (int v = 0; v < SFX_MAX_VOICES; v++) {
            AudioEngine::SfxVoice& s = e->sfx_[v];
            if (!s.active || !s.data) continue;
            float step = (float)s.rate / AUDIO_SAMPLE_RATE;
            for (int i = 0; i < AUDIO_MIX_FRAMES; i++) {
                uint32_t idx = (uint32_t)s.pos;
                if (idx >= s.frames - 1) { s.active = false; break; }
                float t = s.pos - (float)idx;
                int32_t l = s.data[idx * 2];
                int32_t r = s.data[idx * 2 + 1];
                int32_t l2 = s.data[(idx + 1) * 2];
                int32_t r2 = s.data[(idx + 1) * 2 + 1];
                int32_t il = l + (int32_t)((l2 - l) * t);
                int32_t ir = r + (int32_t)((r2 - r) * t);
                acc[i * 2] += (int32_t)(il * s.gain * vs);
                acc[i * 2 + 1] += (int32_t)(ir * s.gain * vs);
                s.pos += step;
            }
        }
        if (e->sfxMutex_) xSemaphoreGive(e->sfxMutex_);

        /* synth voices */
        float vsy = e->volSynth_.load() * e->volMaster_.load();
        for (int v = 0; v < SYNTH_MAX_VOICES; v++) {
            AudioEngine::SynthVoice& s = e->synth_[v];
            if (!s.active) continue;
            float dPhase = s.freq / AUDIO_SAMPLE_RATE;
            for (int i = 0; i < AUDIO_MIX_FRAMES; i++) {
                float saw = 2.0f * s.phase - 1.0f;
                float wave = 0.6f * saw + 0.4f * sinf(s.phase * 2.0f * PI);
                if (s.gate) s.env += (s.vel - s.env) * 0.01f;
                else s.env *= 0.9997f;
                acc[i * 2] += (int32_t)(wave * s.env * vsy * 20000);
                acc[i * 2 + 1] += (int32_t)(wave * s.env * vsy * 20000);
                s.phase += dPhase;
                if (s.phase >= 1) s.phase -= 1;
            }
            if (!s.gate && s.env < 0.002f) s.active = false;
        }

        /* metronome click */
        if (e->metroOn_.load()) {
            float bpm = e->metroBpm_.load();
            uint32_t len = (uint32_t)(AUDIO_SAMPLE_RATE * 60.0f / bpm);
            if (len < 1000) len = 1000;
            for (int i = 0; i < AUDIO_MIX_FRAMES; i++) {
                if (e->metroPos_ >= len) {
                    e->metroPos_ = 0;
                    e->clickActive_ = true;
                    e->clickEnv_ = 1.0f;
                    e->clickPhase_ = 0;
                    e->clickAccent_ = (e->metroBeat_ == 0);
                    e->metroBeat_ = (e->metroBeat_ + 1) % (e->metroBeats_ ? e->metroBeats_ : 4);
                }
                e->metroPos_++;
                if (e->clickActive_) {
                    float f = e->clickAccent_ ? 1760.0f : 1175.0f;
                    float smp = sinf(e->clickPhase_ * 2.0f * PI) * e->clickEnv_;
                    acc[i * 2] += (int32_t)(smp * 12000 * e->volSfx_.load() * e->volMaster_.load());
                    acc[i * 2 + 1] += (int32_t)(smp * 12000 * e->volSfx_.load() * e->volMaster_.load());
                    e->clickPhase_ += f / AUDIO_SAMPLE_RATE;
                    e->clickEnv_ *= 0.9985f;
                    if (e->clickEnv_ < 0.01f) e->clickActive_ = false;
                }
            }
        }

        /* synthesized drum engine: kick / snare / hat, master beat clock */
        if (e->drumsOn_.load()) {
            float drumGain = e->volSfx_.load() * e->volMaster_.load();
            uint32_t half = e->drumLen_ / 2;
            for (int i = 0; i < AUDIO_MIX_FRAMES; i++) {
                uint32_t posInHalf = e->drumPos_ % half;
                if (posInHalf == 0) {
                    e->hatT_ = 0;                       /* hat on every 1/8 */
                    if (e->drumPos_ == 0) {             /* strong beat */
                        e->kickPhase_ = 0;
                        e->kickT_ = 0;
                        e->kickEnv_ = 1;
                        if (e->drumBeatIdx_ % 2 == 1) e->snareT_ = 0;  /* backbeat */
                        e->drumBeatIdx_++;
                    }
                }

                float mix = 0;
                /* kick: pitched sine sweep 120 -> 45 Hz */
                if (e->kickT_ < 1.0f) {
                    float t = e->kickT_;
                    float f = 45.0f + 110.0f * expf(-t * 38.0f);
                    e->kickPhase_ += f / (float)AUDIO_SAMPLE_RATE;
                    if (e->kickPhase_ >= 1) e->kickPhase_ -= 1;
                    mix += sinf(e->kickPhase_ * 2 * PI) * expf(-t * 26.0f);
                    e->kickT_ += 1.0f / AUDIO_SAMPLE_RATE;
                }
                /* snare: LCG noise + 190 Hz body */
                if (e->snareT_ < 1.0f) {
                    float t = e->snareT_;
                    e->drumNoise_ = e->drumNoise_ * 1664525u + 1013904223u;
                    float n = (float)((int32_t)e->drumNoise_ >> 9) / 8388608.0f;
                    float body = sinf(t * 190.0f * 2 * PI) * 0.45f;
                    mix += (n * 0.75f + body) * expf(-t * 30.0f) * 0.8f;
                    e->snareT_ += 1.0f / AUDIO_SAMPLE_RATE;
                }
                /* hat: short bright noise */
                if (e->hatT_ < 1.0f) {
                    float t = e->hatT_;
                    e->drumNoise_ = e->drumNoise_ * 48271u + 11u;
                    float n = (float)((int32_t)e->drumNoise_ >> 10) / 4194304.0f;
                    mix += n * expf(-t * 90.0f) * 0.30f;
                    e->hatT_ += 1.0f / AUDIO_SAMPLE_RATE;
                }

                acc[i * 2] += (int32_t)(mix * 9500 * drumGain);
                acc[i * 2 + 1] += (int32_t)(mix * 9500 * drumGain);

                e->drumPos_++;
                e->drumTotal_++;
                if (e->drumPos_ >= e->drumLen_) e->drumPos_ = 0;
            }
            e->drumsPosMs_.store((uint32_t)((uint64_t)e->drumTotal_ * 1000 / AUDIO_SAMPLE_RATE));
            e->drumPhase_.store((float)e->drumPos_ / e->drumLen_);
        }

        /* volumes, mute, clamp */
        bool muted = e->muted_.load();
        for (int i = 0; i < AUDIO_MIX_FRAMES * 2; i++) {
            int32_t v = muted ? 0 : acc[i];
            if (v > 32000) v = 32000;
            if (v < -32000) v = -32000;
            out[i] = (int16_t)v;
        }

        /* synthesized pad voices */
        for (int v = 0; v < 2; v++) {
            AudioEngine::PadVoice& pv = e->pads_[v];
            if (pv.type == 255) continue;
            float pg = e->volSfx_.load() * e->volMaster_.load();
            for (int i = 0; i < AUDIO_MIX_FRAMES && pv.type != 255; i++) {
                float t = pv.t;
                float smp = 0;
                pv.seed = pv.seed * 1664525u + 1013904223u;
                float n = (float)((int32_t)pv.seed >> 9) / 8388608.0f;
                switch (pv.type) {
                    case 0: {  /* kick */
                        float f = 45.0f + 110.0f * expf(-t * 38.0f);
                        pv.phase += f / (float)AUDIO_SAMPLE_RATE;
                        if (pv.phase >= 1) pv.phase -= 1;
                        smp = sinf(pv.phase * 2 * PI) * expf(-t * 26.0f);
                        break;
                    }
                    case 1: {  /* snare */
                        float body = sinf(t * 190.0f * 2 * PI) * 0.45f;
                        smp = (n * 0.75f + body) * expf(-t * 30.0f) * 0.8f;
                        break;
                    }
                    case 2: smp = n * expf(-t * 90.0f) * 0.4f; break;            /* hat */
                    case 3: smp = n * expf(-t * 18.0f) * 0.4f; break;            /* open hat */
                    case 4: {  /* tom: 200 -> 90 Hz */
                        float f = 90.0f + 110.0f * expf(-t * 22.0f);
                        pv.phase += f / (float)AUDIO_SAMPLE_RATE;
                        if (pv.phase >= 1) pv.phase -= 1;
                        smp = sinf(pv.phase * 2 * PI) * expf(-t * 12.0f);
                        break;
                    }
                    case 5: {  /* clap: three bursts */
                        float env = 0;
                        for (int b = 0; b < 3; b++) {
                            float t0 = b * 0.012f;
                            if (t >= t0 && t < t0 + 0.010f) env = 1.0f - (t - t0) / 0.010f;
                        }
                        smp = n * env * 0.9f;
                        break;
                    }
                    case 6: {  /* zap: 1400 -> 120 Hz sweep */
                        float f = 120.0f + 1280.0f * expf(-t * 30.0f);
                        pv.phase += f / (float)AUDIO_SAMPLE_RATE;
                        if (pv.phase >= 1) pv.phase -= 1;
                        smp = sinf(pv.phase * 2 * PI) * expf(-t * 24.0f) * 0.8f;
                        break;
                    }
                    case 7: {  /* riser: noise swelling + sine sweep up */
                        float f = 200.0f + 1600.0f * t;
                        pv.phase += f / (float)AUDIO_SAMPLE_RATE;
                        if (pv.phase >= 1) pv.phase -= 1;
                        smp = (n * 0.5f + sinf(pv.phase * 2 * PI) * 0.5f) * sinf((float)M_PI * fminf(t * 1.2f, 1.0f)) * 0.7f;
                        break;
                    }
                }
                acc[i * 2] += (int32_t)(smp * 11000 * pg);
                acc[i * 2 + 1] += (int32_t)(smp * 11000 * pg);
                pv.t += 1.0f / AUDIO_SAMPLE_RATE;
                if (pv.t >= 1.0f) pv.type = 255;
            }
        }

        /* spectrum snapshot for the UI (mono sum) */
        for (int i = 0; i < AUDIO_MIX_FRAMES; i++)
            e->specBuf_[i] = (int16_t)(((int32_t)out[i * 2] + out[i * 2 + 1]) >> 1);
        e->specSeq_.fetch_add(1);

        i2s_write(I2S_PORT_NUM, out, AUDIO_MIX_FRAMES * 2 * sizeof(int16_t), &written, portMAX_DELAY);
    }
}

/* ================================================================== */
/* Player task: commands + decode loops                                */
/* ================================================================== */
void taskPlayer(void* arg) {
    AudioEngine* e = (AudioEngine*)arg;
    uint32_t posTick = 0;

    for (;;) {
        /* process pending command */
        bool hadCmd = false;
        if (e->cmdPending_) {
            if (e->cmdMutex_) xSemaphoreTake(e->cmdMutex_, portMAX_DELAY);
            AudioEngine::PlayerRequest req = e->cmd_;
            e->cmdPending_ = false;
            if (e->cmdMutex_) xSemaphoreGive(e->cmdMutex_);
            hadCmd = true;

            if (req.type == AudioEngine::CMD_STOP) {
                e->playerCleanup();
                e->musicActive_.store(false);
                e->musicPos_.store(0);
            } else if (req.type == AudioEngine::CMD_PLAY) {
                e->playerCleanup();
                e->openPlayerLocked(req.path, req.autoNext);
            } else if (req.type == AudioEngine::CMD_SEEK) {
                e->seekLocked(req.seek);
            }
        }

        if (e->modeMp3_ && e->genMp3_) {
            AudioGeneratorMP3* g = (AudioGeneratorMP3*)e->genMp3_;
            g->loop();
            if (!g->isRunning()) {
                e->playerCleanup();
                e->musicActive_.store(false);
                if (e->autoNext_ && !e->playlist_.empty()) e->nextTrack();
            }
        } else if (e->wav_.ok && e->resampler_) {
            /* WAV: pump frames straight into the ring */
            static int16_t buf[1024];
            Resampler* rs = (Resampler*)e->resampler_;
            while (true) {
                uint32_t frames = e->wav_.readFramesInterleaved(buf, 512);
                if (frames == 0) {
                    e->playerCleanup();
                    e->musicActive_.store(false);
                    if (e->autoNext_ && !e->playlist_.empty()) e->nextTrack();
                    break;
                }
                for (uint32_t i = 0; i < frames; i++) {
                    int16_t l = buf[i * e->wav_.channels];
                    int16_t r = (e->wav_.channels == 1) ? l : buf[i * 2 + 1];
                    if (!rs->feed(s_ring, l, r)) goto stall;   /* ring full */
                }
                if (hadCmd) break;
            }
        stall:;
        }

        /* publish position every ~100 ms */
        if ((posTick++ & 15) == 0 && e->musicActive_.load()) {
            uint32_t len = e->musicLen_.load();
            if (len > 0) {
                uint32_t pos = 0;
                if (e->modeMp3_ && e->src_) {
                    AudioFileSource* src = (AudioFileSource*)e->src_;
                    uint32_t p = src->getPos();
                    pos = (uint32_t)((uint64_t)(p > e->metaDataStart_ ? p - e->metaDataStart_ : 0) *
                                     len / (e->metaDataBytes_ ? e->metaDataBytes_ : 1));
                } else if (e->wav_.ok) {
                    pos = (uint32_t)((uint64_t)e->wav_.posFrames() * 1000 / e->wav_.rate);
                }
                if (pos > len) pos = len;
                e->musicPos_.store(pos);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

/* ---------------- player internals (player task only) ---------------- */
void AudioEngine::playerCleanup() {
    if (genMp3_) {
        ((AudioGeneratorMP3*)genMp3_)->stop();
        delete (AudioGeneratorMP3*)genMp3_;
        genMp3_ = nullptr;
    }
    if (src_) {
        ((AudioFileSource*)src_)->close();
        delete (AudioFileSource*)src_;
        src_ = nullptr;
    }
    if (resampler_) {
        delete (Resampler*)resampler_;
        resampler_ = nullptr;
    }
    if (wav_.ok) wav_.close();
    modeMp3_ = false;
    s_ring.clear();
}

bool AudioEngine::openPlayerLocked(const String& path, bool autoNext) {
    autoNext_ = autoNext;
    String lo = path; lo.toLowerCase();
    musicLen_.store(0);
    musicPos_.store(0);

    if (metaMutex_) xSemaphoreTake(metaMutex_, portMAX_DELAY);
    int slash = path.lastIndexOf('/');
    curTitle_ = slash >= 0 ? path.substring(slash + 1) : path;
    if (metaMutex_) xSemaphoreGive(metaMutex_);

    if (lo.endsWith(".wav")) {
        if (!wav_.open(path)) return false;
        resampler_ = new Resampler();
        ((Resampler*)resampler_)->reset((float)wav_.rate);
        musicLen_.store(wav_.durationMs());
        musicActive_.store(true);
        return true;
    }

    if (lo.endsWith(".mp3")) {
        int kbps = mp3BitrateKbps(path);
        src_ = new AudioFileSourceSDMutex();
        if (!((AudioFileSource*)src_)->open(path.c_str())) {
            delete (AudioFileSource*)src_;
            src_ = nullptr;
            return false;
        }
        metaDataStart_ = 0;
        metaDataBytes_ = ((AudioFileSource*)src_)->getSize();
        musicLen_.store((uint32_t)((uint64_t)metaDataBytes_ * 8 / (kbps * 1000)));
        if (!sink_) sink_ = new RingSink();
        genMp3_ = new AudioGeneratorMP3();
        if (!((AudioGeneratorMP3*)genMp3_)->begin((AudioFileSource*)src_, (AudioOutput*)sink_)) {
            playerCleanup();
            return false;
        }
        modeMp3_ = true;
        musicActive_.store(true);
        return true;
    }
    return false;
}

void AudioEngine::seekLocked(float pct) {
    if (!musicActive_.load()) return;
    uint32_t len = musicLen_.load();
    if (!len) return;
    if (modeMp3_ && src_ && genMp3_) {
        uint32_t target = (uint32_t)((uint64_t)metaDataBytes_ * pct);
        ((AudioGeneratorMP3*)genMp3_)->stop();
        ((AudioFileSource*)src_)->seek((int32_t)target, SEEK_SET);
        s_ring.clear();
        ((AudioGeneratorMP3*)genMp3_)->begin((AudioFileSource*)src_, (AudioOutput*)sink_);
    } else if (wav_.ok && resampler_) {
        uint32_t frames = (uint32_t)((uint64_t)wav_.totalFrames() * pct);
        wav_.seekFrame(frames);
    }
    musicPos_.store((uint32_t)((uint64_t)len * pct));
}

/* ================================================================== */
/* Sample loader (Core 0, low priority)                                */
/* ================================================================== */
bool AudioEngine::loadSampleToPSRAM(const String& path, int16_t** data, uint32_t* frames,
                                    int* channels, uint32_t* rate) {
    *data = nullptr;
    *frames = 0;
    *channels = 1;
    *rate = 44100;
    String lo = path; lo.toLowerCase();

    if (lo.endsWith(".wav")) {
        WavReader w;
        if (!w.open(path)) return false;
        uint64_t bytes = (uint64_t)w.dataBytes;
        uint32_t bpf = w.channels * (w.bits / 8);
        uint64_t fr = bytes / bpf;
        if (fr > SFX_MAX_BYTES / (2 * bpf)) fr = SFX_MAX_BYTES / (2 * bpf);
        int16_t* buf = (int16_t*)heap_caps_malloc(fr * 2 * sizeof(int16_t), MALLOC_CAP_SPIRAM);
        if (!buf) { w.close(); return false; }
        /* read converting to interleaved stereo int16 */
        static int16_t tmp[2048];
        uint32_t got = 0;
        while (got < fr) {
            uint32_t want = fr - got;
            if (want > 1024) want = 1024;
            uint32_t rd = w.readFramesInterleaved(tmp, want);
            if (!rd) break;
            for (uint32_t i = 0; i < rd; i++) {
                int16_t l = tmp[i * w.channels];
                int16_t r = (w.channels == 1) ? l : tmp[i * w.channels + 1];
                buf[(got + i) * 2] = l;
                buf[(got + i) * 2 + 1] = r;
            }
            got += rd;
        }
        w.close();
        if (!got) { heap_caps_free(buf); return false; }
        *data = buf;
        *frames = got;
        *channels = 2;
        *rate = w.rate;
        return true;
    }

    if (lo.endsWith(".mp3")) {
        int16_t* buf = (int16_t*)heap_caps_malloc(SFX_MAX_BYTES, MALLOC_CAP_SPIRAM);
        if (!buf) return false;
        AudioFileSourceSDMutex* src = new AudioFileSourceSDMutex();
        if (!src->open(path.c_str())) { delete src; heap_caps_free(buf); return false; }
        CollectSink* sink = new CollectSink();
        sink->out = buf;
        sink->capFrames = SFX_MAX_BYTES / (2 * sizeof(int16_t));
        AudioGeneratorMP3* gen = new AudioGeneratorMP3();
        bool ok = gen->begin(src, sink);
        if (ok) {
            while (gen->isRunning() && sink->frames < sink->capFrames) gen->loop();
        }
        gen->stop();
        *rate = sink->rate;
        *channels = 2;
        *frames = sink->frames;
        *data = buf;
        delete gen;
        delete src;
        delete sink;
        if (!ok || !*frames) { heap_caps_free(buf); *data = nullptr; *frames = 0; return false; }
        return true;
    }
    return false;
}

void taskSfxLoader(void* arg) {
    AudioEngine* e = (AudioEngine*)arg;
    for (;;) {
        bool pending = false;
        String path;
        if (e->sfxMutex_) xSemaphoreTake(e->sfxMutex_, portMAX_DELAY);
        pending = e->sfxReqPending_;
        if (pending) {
            path = e->sfxReqPath_;
            e->sfxReqPending_ = false;
        }
        if (e->sfxMutex_) xSemaphoreGive(e->sfxMutex_);
        if (!pending) {
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }

        e->sampleLoadBusy_.store(true);
        int16_t* data = nullptr;
        uint32_t frames = 0, rate = 44100;
        int channels = 2;
        bool ok = e->loadSampleToPSRAM(path, &data, &frames, &channels, &rate);
        e->sampleLoadBusy_.store(false);
        if (!ok) continue;

        /* pick a slot: free, inactive, or the biggest stale buffer */
        if (e->sfxMutex_) xSemaphoreTake(e->sfxMutex_, portMAX_DELAY);
        int pick = -1;
        for (int i = 0; i < SFX_MAX_VOICES; i++) {
            if (!e->sfx_[i].data) { pick = i; break; }
        }
        if (pick < 0) {
            for (int i = 0; i < SFX_MAX_VOICES; i++) {
                if (!e->sfx_[i].active) { pick = i; break; }
            }
        }
        if (pick < 0) pick = 0;
        AudioEngine::SfxVoice& s = e->sfx_[pick];
        if (s.data) heap_caps_free(s.data);
        s.data = data;
        s.frames = frames;
        s.channels = channels;
        s.rate = rate;
        s.pos = 0;
        s.gain = 1;
        s.active = true;
        e->sfxPath_[pick] = path;
        if (e->sfxMutex_) xSemaphoreGive(e->sfxMutex_);
    }
}

/* ================================================================== */
/* Output spectrum for the UI (computed lazily in the calling task)    */
/* ================================================================== */
bool AudioEngine::getSpectrum(float out[BAND_COUNT]) {
    static uint32_t lastSeq = 0;
    static float bands[BAND_COUNT];
    static double real[DSP_FFT_SAMPLES];
    static double imag[DSP_FFT_SAMPLES];
    static int16_t snap[AUDIO_MIX_FRAMES];

    uint32_t seq = specSeq_.load();
    if (seq != lastSeq) {
        lastSeq = seq;
        memcpy(snap, specBuf_, sizeof(snap));
        for (int i = 0; i < DSP_FFT_SAMPLES; i++) {
            real[i] = snap[i] / 32768.0;
            imag[i] = 0;
        }
        arduinoFFT fft(real, imag, DSP_FFT_SAMPLES, AUDIO_SAMPLE_RATE);
        fft.Windowing(FFTWindow::Hamming, FFTDirection::Forward);
        fft.Compute(FFTDirection::Forward);
        fft.ComplexToMagnitude();
        static const float edges[BAND_COUNT + 1] = BAND_EDGES_AUDIO;
        float maxV = 0.0001f;
        for (int b = 0; b < BAND_COUNT; b++) {
            int lo = (int)(edges[b] / (AUDIO_SAMPLE_RATE / (float)DSP_FFT_SAMPLES));
            int hi = (int)(edges[b + 1] / (AUDIO_SAMPLE_RATE / (float)DSP_FFT_SAMPLES));
            if (lo < 1) lo = 1;
            if (hi <= lo) hi = lo + 1;
            if (hi > DSP_FFT_SAMPLES / 2) hi = DSP_FFT_SAMPLES / 2;
            float s = 0;
            for (int k = lo; k < hi; k++) s += real[k];
            bands[b] = s / (float)(hi - lo);
            if (bands[b] > maxV) maxV = bands[b];
        }
        for (int b = 0; b < BAND_COUNT; b++) {
            bands[b] = bands[b] / maxV;
            if (bands[b] > 1) bands[b] = 1;
        }
    }
    for (int b = 0; b < BAND_COUNT; b++) out[b] = bands[b];
    return true;
}
