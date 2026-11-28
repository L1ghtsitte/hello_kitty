/**
 * ESP-NOW wireless audio TX: streams the live guitar input to a
 * belt-pack receiver (ESP32-S3/C3 + PCM5102A) at 32 kHz / 16-bit mono,
 * 64-sample packets every 2 ms (< 6 ms glass-to-glass latency), fixed
 * WiFi channel, WIFI_PS_NONE. Every 25th packet carries telemetry:
 * battery millivolts, last tuner note, killswitch state.
 *
 * While the monitor is enabled the 8 kHz DSP analyzer is paused (both
 * tasks drive the same ADC pin), and it resumes on disable.
 */
#pragma once
#include <Arduino.h>
#include <atomic>

class EspnowAudio {
public:
    bool begin();                    /* init ESP-NOW + RX callback */
    bool enable();                   /* start sampling + TX (pauses DSP) */
    void disable();                  /* stop, resume DSP */
    bool toggle(bool on) { if (on) enable(); else disable(); return enabled(); }
    bool enabled() const { return enabled_.load(); }

    bool startPairing();             /* listen for the receiver beacon */
    bool pairing() const { return pairing_.load(); }
    bool paired() const;             /* peer MAC stored in config */

    void setChannel(uint8_t ch) { if (ch >= 1 && ch <= 13) chan_ = ch; }
    uint8_t channel() const { return chan_; }

    uint32_t packetsSent() const { return sent_.load(); }
    uint32_t sendFails() const { return fails_.load(); }

private:
    static void rxStatic(const uint8_t* mac, const uint8_t* data, int len);
    static void sampleIsrStatic();
    void onRx(const uint8_t* mac, const uint8_t* data, int len);
    static void sampleIsr();

    std::atomic<bool> enabled_{false};
    std::atomic<bool> pairing_{false};
    std::atomic<uint32_t> sent_{0};
    std::atomic<uint32_t> fails_{0};
    uint8_t chan_ = 1;
    uint8_t peer_[6] = {0, 0, 0, 0, 0, 0};
    bool peerSet_ = false;

    hw_timer_t* sampleTimer_ = nullptr;
    TaskHandle_t dspTask_ = nullptr;      /* sampler + TX task */
    std::atomic<uint32_t> notifyCount_{0};

    int16_t ring_[256];
    std::atomic<uint16_t> ringHead_{0};   /* producer: sampler path */
    uint16_t ringTail_ = 0;               /* consumer: TX path (same task) */
    uint16_t seq_ = 0;

    friend void espnowTxTaskEntry(void* arg);
};

extern EspnowAudio espnow;
