/** Simulator mock of LedFx: state kept through the header inline
    getters, mode changes reported on the console. */
#include "led_fx.h"
#include "storage_manager.h"
#include "Arduino.h"
#include <cstdio>

LedFx led;

bool LedFx::begin() {
    bandMutex_ = xSemaphoreCreateMutex();
    for (int i = 0; i < BAND_COUNT; i++) bands_[i] = 0;
    return true;
}

void LedFx::applyConfig() {
    SysConfig c = storage.getConfig();
    count_ = c.ledCount;
    brightness_ = c.ledBrightness;
    modeReq_.store(c.ledMode % 7);
    printf("[sim] LED config: mode=%u count=%u bright=%u\n",
           (unsigned)modeReq_.load(), count_, brightness_);
}

void LedFx::setLevels(const float b[BAND_COUNT], float rms) {
    (void)b;
    (void)rms;
}

void LedFx::blackout() { printf("[sim] LED blackout\n"); }
