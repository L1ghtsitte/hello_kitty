/** Simulator mock of Controls: knob and footswitch driven by the sim keys.
    Inline getters from controls.h keep working through their private
    atomics, which the out-of-line methods below update. */
#include "controls.h"
#include "sim_hooks.h"
#include "Arduino.h"
#include <atomic>
#include <thread>
#include <chrono>

Controls controls;

static std::atomic<int32_t> simSteps_{0};
static std::atomic<int> simClicks_{0};
static int clicksSeen_ = 0;
static std::atomic<int> extClicks_{0};
static int extSeen_ = 0;

bool Controls::begin() { return true; }

int32_t Controls::takeEncoderSteps() { return simSteps_.exchange(0); }

bool Controls::encoderClick() {
    int c = simClicks_.load();
    if (c != clicksSeen_) {
        clicksSeen_ = c;
        return true;
    }
    return false;
}

void Controls::setKill(bool on) {
    killActive_.store(on || killLatched_.load());
}

void Controls::pulseKill(uint32_t ms) {
    killActive_.store(true);
    uint32_t end = millis() + ms;
    std::thread([end]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        while (millis() < end) delay(2);
        controls.killActive_.store(false);
    }).detach();
}

void Controls::setLatch(bool on) {
    killLatched_.store(on);
    killActive_.store(on);
}

void Controls::toggleLatch() { setLatch(!killLatched_.load()); }

bool Controls::extClick() {
    int c = extClicks_.load();
    if (c != extSeen_) {
        extSeen_ = c;
        return true;
    }
    return false;
}

namespace sim {
void encoderSteps(int n) { simSteps_.fetch_add(n); }
void encoderClick() { simClicks_.fetch_add(1); }
void extClick() { extClicks_.fetch_add(1); }
}  // namespace sim
