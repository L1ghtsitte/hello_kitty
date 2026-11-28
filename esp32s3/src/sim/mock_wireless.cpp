/** Simulator mock of WirelessManager: state-only, no real radios. */
#include "wireless_manager.h"
#include "sim_hooks.h"
#include "storage_manager.h"
#include "Arduino.h"
#include <atomic>
#include "ble_controller.h"

WirelessManager wireless;

bool WirelessManager::begin() {
    SysConfig c = storage.getConfig();
    mode_ = c.wifiMode > 2 ? 2 : c.wifiMode;
    connected_ = mode_ != 2;
    bleEnabled_ = c.btEnabled;
    return true;
}

void WirelessManager::loop() {}

String WirelessManager::ipString() const {
    return mode_ == 2 ? String("-") : String("192.168.4.1");
}

void WirelessManager::setWiFiMode(uint8_t m) {
    mode_ = m > 2 ? 2 : m;
    connected_ = mode_ != 2;
}

void WirelessManager::setBLE(bool enabled) { bleEnabled_ = enabled; }
void WirelessManager::sendBleMidi(uint8_t, uint8_t, uint8_t) {}

/* ---- ESP-NOW sim stub: state + config only ---- */
#include "espnow_audio.h"

EspnowAudio espnow;

static std::atomic<bool> simEspnowOn{false};
static std::atomic<bool> simEspnowPair{false};

bool EspnowAudio::begin() { return true; }
bool EspnowAudio::enable() {
    if (!paired()) { startPairing(); return false; }
    simEspnowOn.store(true);
    return true;
}
void EspnowAudio::disable() { simEspnowOn.store(false); }
bool EspnowAudio::startPairing() {
    simEspnowPair.store(true);
    /* receiver "appears" after a moment */
    SysConfig c = storage.getConfig();
    strlcpy(c.espnowPeer, "SIM:UL:AT:OR:00:01", sizeof(c.espnowPeer));
    c.espnowEnabled = true;
    storage.updateConfig(c);
    return true;
}
bool EspnowAudio::paired() const {
    SysConfig c = storage.getConfig();
    return strlen(c.espnowPeer) == 17;
}

/* ---- OTA stub: never in progress on the desktop ---- */
#include "ota_updater.h"

namespace ota {
bool beginChunk() { return true; }
size_t writeChunk(uint8_t* d, size_t n) { return n; }
bool endUpload() { return true; }
void abortUpload() {}
bool inProgress() { return false; }
bool readyToReboot() { return false; }
uint32_t writtenBytes() { return 0; }
int progressPct() { return 0; }
void markValid() {}
}  // namespace ota

/* ---- BLE controller stub: state only ---- */
BleController bleCtrl;

bool BleController::begin() { return true; }
bool BleController::setBLE(bool on) { on_.store(on); return true; }
void BleController::sendCC(uint8_t, uint8_t, uint8_t) {}
void BleController::sendPC(uint8_t, uint8_t) {}
void BleController::sendNoteOn(uint8_t, uint8_t, uint8_t) {}
void BleController::sendNoteOff(uint8_t, uint8_t) {}
void BleController::hidKey(uint8_t) {}
void BleController::hidPageUp() {}
void BleController::hidPageDown() {}
void BleController::hidSpace() {}
void BleController::hidArrowRight() {}
void BleController::poll() {}

namespace sim {
void bleToggle() { wireless.setBLE(!wireless.bleEnabled()); }
void espnowToggle(bool on) { espnow.toggle(on); }
}  // namespace sim
