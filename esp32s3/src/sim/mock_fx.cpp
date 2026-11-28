/** Simulator mock of the GuitarFx processor: state only. */
#include "guitar_fx.h"
#include "storage_manager.h"
#include <atomic>

GuitarFx fx;

bool GuitarFx::begin() { return true; }
bool GuitarFx::enable() {
    enabled_.store(true);
    bypass_.store(false);
    return true;
}
void GuitarFx::disable() { enabled_.store(false); }
void GuitarFx::teardownTask() { enabled_.store(false); }

void GuitarFx::setBypass(bool b) {
    bypass_.store(b);
    if (b) enabled_.store(false);
    SysConfig c = storage.getConfig();
    c.fxBypass = b;
    storage.updateConfig(c);
}

void GuitarFx::setGain(float v) {
    SysConfig c = storage.getConfig(); c.fxGain = v; storage.updateConfig(c);
}
void GuitarFx::setTone(float v) {
    SysConfig c = storage.getConfig(); c.fxTone = v; storage.updateConfig(c);
}
void GuitarFx::setDelayTimeMs(float v) {
    SysConfig c = storage.getConfig(); c.fxTime = v; storage.updateConfig(c);
}
void GuitarFx::setDelayFeedback(float v) {
    SysConfig c = storage.getConfig(); c.fxFb = v; storage.updateConfig(c);
}
void GuitarFx::setDelayMix(float v) {
    SysConfig c = storage.getConfig(); c.fxMix = v; storage.updateConfig(c);
}
void GuitarFx::setMaster(float v) {
    SysConfig c = storage.getConfig(); c.fxMaster = v; storage.updateConfig(c);
}

void GuitarFx::applyPreset(uint8_t idx) {
    if (idx > 3) idx = 3;
    setGain(idx == 0 ? 0.15f : idx == 1 ? 0.45f : idx == 2 ? 0.80f : 0.70f);
    setTone(idx == 0 ? 0.70f : idx == 1 ? 0.55f : idx == 2 ? 0.35f : 0.85f);
    setDelayMix(idx == 0 ? 0.25f : idx == 1 ? 0.15f : idx == 2 ? 0.08f : 0.40f);
    setDelayTimeMs(idx == 0 ? 350 : idx == 1 ? 220 : idx == 2 ? 180 : 450);
    setDelayFeedback(idx == 0 ? 0.30f : idx == 1 ? 0.25f : idx == 2 ? 0.20f : 0.45f);
    SysConfig c = storage.getConfig();
    c.fxPreset = idx;
    storage.updateConfig(c);
}

const char* GuitarFx::presetName(uint8_t idx) {
    static const char* N[4] = {"CLEAN", "CRUNCH", "CHUG", "LEAD"};
    return idx > 3 ? "?" : N[idx];
}

bool GuitarFx::tapRead(int16_t&) { return false; }

namespace sim {
void fxSetBypass(bool b) { fx.setBypass(b); }
}  // namespace sim
