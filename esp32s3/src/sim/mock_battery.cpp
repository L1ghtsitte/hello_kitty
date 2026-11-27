/** Simulator mock of BatteryMonitor, adjustable with +/- keys. */
#include "battery_monitor.h"
#include "sim_hooks.h"
#include "Arduino.h"
#include <atomic>

BatteryMonitor battery;

static std::atomic<int> simPct_{87};

void BatteryMonitor::update() {
    pct_ = simPct_.load();
    mv_ = 3300.0f + 9.0f * pct_;
    low_ = pct_ < 15 && pct_ > 0;
    crit_ = pct_ < 5;
}

namespace sim {
void setBattery(int pct) { simPct_.store(pct < 0 ? 0 : (pct > 100 ? 100 : pct)); }
void batteryDelta(int d) {
    int p = simPct_.load() + d;
    simPct_.store(p < 0 ? 0 : (p > 100 ? 100 : p));
}
}  // namespace sim
