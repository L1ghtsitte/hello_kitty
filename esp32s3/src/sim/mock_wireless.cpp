/** Simulator mock of WirelessManager: state-only, no real radios. */
#include "wireless_manager.h"
#include "sim_hooks.h"
#include "storage_manager.h"
#include "Arduino.h"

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

namespace sim {
void bleToggle() { wireless.setBLE(!wireless.bleEnabled()); }
}  // namespace sim
