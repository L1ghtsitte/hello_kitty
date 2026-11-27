#include "battery_monitor.h"
#include "storage_manager.h"
#include "led_fx.h"

BatteryMonitor battery;

void BatteryMonitor::update() {
    SysConfig c = storage.getConfig();

    uint32_t now = millis();
    if (now - lastMs_ < 1000) return;
    lastMs_ = now;

    /* calibrated millivolts at the ADC pin; divider 1:1 -> x2 to the cell */
    float raw = analogReadMilliVolts(PIN_BAT_ADC) * BAT_DIV_RATIO;
    if (mv_ <= 0) mv_ = raw;
    mv_ += (raw - mv_) * 0.15f;   /* EMA smoothing */

    pct_ = batteryPercentFromMv(mv_, c.batCalEmpty, c.batCalFull);

    bool wasLow = low_;
    bool wasCrit = crit_;
    low_ = mv_ < 3400.0f && mv_ > 100.0f;       /* >100 mV filters out USB-only bench tests */
    crit_ = mv_ < 3150.0f && mv_ > 100.0f;
    if (crit_ != wasCrit || low_ != wasLow) {
        storage.log(String("battery ") + (int)mv_ + " mV, " + pct_ + "%, low=" + low_ + " crit=" + crit_);
    }
    if (crit_) {
        led.setEmotion(LED_EMO_NONE);
        led.setMode(LED_MODE_OFF);
    }
}
