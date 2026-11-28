#include "espnow_audio.h"
#include "guitar_fx.h"
#include "config.h"
#include "storage_manager.h"
#include "guitar_dsp.h"
#include "controls.h"
#include "battery_monitor.h"
#include <esp_now.h>
#include <esp_wifi.h>
#include <WiFi.h>
#include <driver/timer.h>

EspnowAudio espnow;

static const uint8_t BCAST_MAC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static const uint8_t BEACON_MAGIC[4] = {'P', 'A', 'I', 'R'};
static const uint8_t ACK_MAGIC[4] = {'A', 'C', 'K', '!'};

/* packet: magic + seq + 64 x int16 + telemetry tail (<= 250 B) */
struct __attribute__((packed)) AudioPacket {
    uint8_t magic[4];
    uint16_t seq;
    int16_t samples[64];
    /* telemetry block (only meaningful every 25th packet) */
    uint16_t batMv;
    int8_t note;
    int8_t cents;
    uint8_t ks;
    uint8_t flags;
};
static_assert(sizeof(AudioPacket) == 140, "ESP-NOW payload too large");

static TaskHandle_t s_txTask = nullptr;

void IRAM_ATTR EspnowAudio::sampleIsr() {
    if (s_txTask) {
        BaseType_t hpw = pdFALSE;
        vTaskNotifyGiveFromISR(s_txTask, &hpw);
        if (hpw) portYIELD_FROM_ISR();
    }
}

void EspnowAudio::rxStatic(const uint8_t* mac, const uint8_t* data, int len) {
    espnow.onRx(mac, data, len);
}

void EspnowAudio::onRx(const uint8_t* mac, const uint8_t* data, int len) {
    if (!pairing_.load()) return;
    if (len >= 4 && memcmp(data, BEACON_MAGIC, 4) == 0) {
        memcpy(peer_, mac, 6);
        peerSet_ = true;
        pairing_.store(false);
        esp_now_peer_info_t peer = {};
        memcpy(peer.peer_addr, mac, 6);
        peer.channel = 0;
        peer.ifidx = WIFI_IF_STA;
        peer.encrypt = false;
        esp_now_del_peer(mac);
        esp_now_add_peer(&peer);
        esp_now_send(mac, ACK_MAGIC, 4);
        /* persist */
        SysConfig c = storage.getConfig();
        snprintf(c.espnowPeer, sizeof(c.espnowPeer), "%02X:%02X:%02X:%02X:%02X:%02X",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        c.espnowEnabled = true;
        storage.updateConfig(c);
        storage.log("espnow paired with receiver " + String(c.espnowPeer));
    }
}

bool EspnowAudio::begin() {
    if (esp_now_init() == ESP_OK) return true;
    WiFi.mode(WIFI_STA);
    if (esp_now_init() != ESP_OK) return false;
    esp_now_register_recv_cb(reinterpret_cast<esp_now_recv_cb_t>(&rxStatic));
    /* broadcast peer for pairing beacons */
    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, BCAST_MAC, 6);
    peer.channel = 0;
    peer.ifidx = WIFI_IF_STA;
    peer.encrypt = false;
    esp_now_add_peer(&peer);
    /* restore saved peer */
    SysConfig c = storage.getConfig();
    if (strlen(c.espnowPeer) == 17) {
        unsigned m[6];
        if (sscanf(c.espnowPeer, "%02X:%02X:%02X:%02X:%02X:%02X",
                   &m[0], &m[1], &m[2], &m[3], &m[4], &m[5]) == 6) {
            for (int i = 0; i < 6; i++) peer_[i] = (uint8_t)m[i];
            peerSet_ = true;
        }
    }
    return true;
}

bool EspnowAudio::paired() const {
    SysConfig c = storage.getConfig();
    return strlen(c.espnowPeer) == 17;
}

bool EspnowAudio::startPairing() {
    if (!begin()) return false;
    pairing_.store(true);
    return true;
}

bool EspnowAudio::enable() {
    if (enabled_.load()) return true;
    if (!begin()) return false;

    /* peer must be paired before streaming */
    if (!peerSet_) {
        if (paired()) {
            SysConfig c = storage.getConfig();
            unsigned m[6];
            sscanf(c.espnowPeer, "%02X:%02X:%02X:%02X:%02X:%02X",
                   &m[0], &m[1], &m[2], &m[3], &m[4], &m[5]);
            for (int i = 0; i < 6; i++) peer_[i] = (uint8_t)m[i];
            peerSet_ = true;
        } else {
            startPairing();
            return false;
        }
    }

    /* fixed channel + no power save for the lowest latency */
    esp_wifi_set_ps(WIFI_PS_NONE);

    /* pause the 8 kHz analyzer: one owner per ADC pin */
    dsp.shutdown();

    analogSetPinAttenuation(PIN_GUITAR_ADC, ADC_11db);
    memset(ring_, 0, sizeof(ring_));
    ringHead_.store(0);
    ringTail_ = 0;
    seq_ = 0;

    if (xTaskCreatePinnedToCore([](void* arg) {
            EspnowAudio* e = (EspnowAudio*)arg;
            uint16_t n = 0;
            for (;;) {
                ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
                int16_t sv;
                if (fx.active() && fx.tapRead(sv)) {
                    /* the FX chain owns the ADC: stream its processed output */
                } else if (fx.bypassed() || !fx.enabled()) {
                    sv = (int16_t)((analogRead(PIN_GUITAR_ADC) - 2048) << 3);
                } else {
                    sv = 0;   /* FX starting up: brief silence */
                }
                e->ring_[e->ringHead_.load() & 255] = sv;
                e->ringHead_.fetch_add(1);
                if (++n >= 64) {
                    n = 0;
                    AudioPacket pkt;
                    memcpy(pkt.magic, "GAX1", 4);
                    pkt.seq = e->seq_++;
                    uint16_t head = e->ringHead_.load();
                    for (int i = 0; i < 64; i++)
                        pkt.samples[i] = e->ring_[(head - 64 + i) & 255];
                    if ((pkt.seq & 0x1F) == 0) {
                        pkt.batMv = (uint16_t)(battery.volts() * 1000);
                        pkt.note = 0;
                        pkt.cents = 0;
                        pkt.ks = controls.killLatched() ? 2 : (controls.killActive() ? 1 : 0);
                        pkt.flags = 0xA5;
                    } else {
                        pkt.batMv = 0;
                        pkt.note = -1;
                        pkt.cents = 0;
                        pkt.ks = 0xFF;
                        pkt.flags = 0;
                    }
                    if (esp_now_send(e->peer_, (const uint8_t*)&pkt, sizeof(pkt)) == ESP_OK)
                        e->sent_.fetch_add(1);
                    else
                        e->fails_.fetch_add(1);
                }
                if (!e->enabled_.load()) break;
            }
            vTaskDelete(nullptr);
        }, "espnow-tx", 8192, this, 5, &s_txTask, 1) != pdPASS) {
        dsp.begin();
        return false;
    }

    /* 32 kHz sampler: 80 MHz / 1 / 2500 = 32.000 kHz exactly */
    sampleTimer_ = timerBegin(1, 1, true);
    timerAttachInterrupt(sampleTimer_, &sampleIsr, true);
    timerAlarmWrite(sampleTimer_, 2500, true);
    timerAlarmEnable(sampleTimer_);

    enabled_.store(true);
    storage.log("espnow audio TX enabled");
    return true;
}

void EspnowAudio::disable() {
    if (!enabled_.exchange(false)) return;
    if (sampleTimer_) {
        timerAlarmDisable(sampleTimer_);
        timerDetachInterrupt(sampleTimer_);
        timerEnd(sampleTimer_);
        sampleTimer_ = nullptr;
    }
    /* sampler task exits on the next notification cycle */
    uint32_t t0 = millis();
    while (s_txTask && millis() - t0 < 100) delay(2);
    s_txTask = nullptr;
    dsp.begin();   /* resume the analyzer */
    storage.log("espnow audio TX disabled");
}
