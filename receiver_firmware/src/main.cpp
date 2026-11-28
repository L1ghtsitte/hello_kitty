/**
 * GuitarOS Chrome - belt-pack receiver firmware.
 * ESP32-S3 + PCM5102A: receives 32 kHz / 16-bit mono guitar audio over
 * ESP-NOW (64-sample packets every 2 ms) and plays it to headphones.
 * Telemetry (battery, killswitch) is printed to the serial console.
 *
 * Pairing: the receiver broadcasts a PAIR beacon on all channels 1..13
 * until the guitar (Settings -> PAIR RECEIVER) ACKs and saves our MAC.
 */
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <driver/i2s.h>

#define SAMPLE_RATE 32000
#define PACKET_SAMPLES 64

struct __attribute__((packed)) AudioPacket {
    uint8_t magic[4];        /* "GAX1" */
    uint16_t seq;
    int16_t samples[PACKET_SAMPLES];
    uint16_t batMv;
    int8_t note;
    int8_t cents;
    uint8_t ks;
    uint8_t flags;
};

static volatile bool gotAudio = false;
static uint8_t peerMac[6] = {0};
static uint32_t lastSeq = 0;
static uint32_t dropped = 0;
static int16_t i2sBuf[PACKET_SAMPLES * 2];

/* ---------------- I2S out (PCM5102A) ---------------- */
static bool i2sInit() {
    i2s_config_t cfg = {};
    cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
    cfg.sample_rate = SAMPLE_RATE;
    cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    cfg.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    cfg.dma_buf_count = 8;
    cfg.dma_buf_len = 256;
    cfg.tx_desc_auto_clear = true;
    if (i2s_driver_install(I2S_NUM_0, &cfg, 0, nullptr) != ESP_OK) return false;
    i2s_pin_config_t pins = {};
    pins.mck_io_num = I2S_PIN_NO_CHANGE;
    pins.bck_io_num = REC_I2S_BCK;
    pins.ws_io_num = REC_I2S_WS;
    pins.data_out_num = REC_I2S_DOUT;
    pins.data_in_num = I2S_PIN_NO_CHANGE;
    if (i2s_set_pin(I2S_NUM_0, &pins) != ESP_OK) return false;
    i2s_zero_dma_buffer(I2S_NUM_0);
    return true;
}

/* ---------------- ESP-NOW ---------------- */
static void rxCb(const uint8_t* mac, const uint8_t* data, int len) {
    if (len >= 4 && memcmp(data, "PAIR", 4) == 0) {
        /* guitar is looking for us: reply with our beacon so its RX cb
           captures our MAC, then it sends the ACK */
        uint8_t beacon[4] = {'P', 'A', 'I', 'R'};
        esp_now_send(mac, beacon, 4);
        return;
    }
    if (len >= 4 && memcmp(data, "ACK!", 4) == 0) {
        return;   /* guitar confirmed */
    }
    if (len == sizeof(AudioPacket) && memcmp(data, "GAX1", 4) == 0) {
        const AudioPacket* p = (const AudioPacket*)data;
        if (lastSeq && p->seq > lastSeq + 1) dropped += p->seq - lastSeq - 1;
        lastSeq = p->seq;
        gotAudio = true;
        for (int i = 0; i < PACKET_SAMPLES; i++) {
            i2sBuf[i * 2] = p->samples[i];
            i2sBuf[i * 2 + 1] = p->samples[i];
        }
        size_t written;
        i2s_write(I2S_NUM_0, i2sBuf, sizeof(i2sBuf), &written, portMAX_DELAY);
        if (p->flags == 0xA5) {
            Serial.printf("[rx] bat=%u mV ks=%u seq=%u dropped=%u\n",
                          p->batMv, p->ks, p->seq, dropped);
            digitalWrite(REC_LED, !digitalRead(REC_LED));
        }
    }
}

/* channel scan until the audio stream or a pairing request appears */
static int scanAndLock() {
    for (int ch = 1; ch <= 13; ch++) {
        esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
        uint32_t t0 = millis();
        while (millis() - t0 < 700) {
            if (gotAudio) return ch;
            delay(10);
        }
        Serial.printf("[rx] ch %d: no signal\n", ch);
    }
    return -1;
}

void setup() {
    Serial.begin(115200);
    pinMode(REC_LED, OUTPUT);
    digitalWrite(REC_LED, LOW);
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    if (esp_now_init() != ESP_OK) {
        Serial.println("[rx] esp_now init failed");
        while (true) delay(1000);
    }
    esp_now_register_recv_cb(reinterpret_cast<esp_now_recv_cb_t>(&rxCb));
    esp_wifi_set_ps(WIFI_PS_NONE);

    /* broadcast peer so we can answer PAIR before the guitar knows us */
    esp_now_peer_info_t peer = {};
    memset(peer.peer_addr, 0xFF, 6);
    peer.channel = 0;
    peer.ifidx = WIFI_IF_STA;
    peer.encrypt = false;
    esp_now_add_peer(&peer);

    i2sInit();
    Serial.println("[rx] belt-pack receiver boot, scanning channels...");

    int ch = scanAndLock();
    if (ch < 0) {
        Serial.println("[rx] no guitar signal found, rescanning...");
    } else {
        Serial.printf("[rx] locked on channel %d\n", ch);
        digitalWrite(REC_LED, HIGH);
    }
}

void loop() {
    /* re-scan if the audio stream disappears for a long time */
    static uint32_t lastAudioMs = 0;
    if (gotAudio) {
        lastAudioMs = millis();
        gotAudio = false;
    }
    if (lastSeq && millis() - lastAudioMs > 5000) {
        Serial.println("[rx] signal lost, rescanning");
        lastSeq = 0;
        int ch = scanAndLock();
        if (ch > 0) Serial.printf("[rx] relocked on channel %d\n", ch);
        lastAudioMs = millis();
    }
    delay(50);
}
