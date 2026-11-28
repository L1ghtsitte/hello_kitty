#include "battery_monitor.h"
#include "storage_manager.h"
#include "led_fx.h"

BatteryMonitor battery;

void BatteryMonitor::update() {
    SysConfig c = storage.getConfig();

    uint32_t now = millis();
    if (now - lastMs_ < 1000) return;
    lastMs_ = now;

    /* calibrated millivolts at the ADC pin; divider 1:1 -> x2 to the cell.
       EMA over ~32 measurements (alpha = 1/32): WS2812B flash sag (tens of
       millivolts) no longer jolts the percentage in the status bar. */
    float raw = analogReadMilliVolts(PIN_BAT_ADC) * BAT_DIV_RATIO * c.batScale;
    if (mv_ <= 0) mv_ = raw;
    mv_ += (raw - mv_) * (1.0f / 32.0f);
    samples_++;

    pct_ = batteryPercentFromMv(mv_, c.batCalEmpty, c.batCalFull);

    bool wasLow = low_;
    bool wasCrit = crit_;
    bool wasEco = eco_;
    low_ = mv_ < 3400.0f && mv_ > 100.0f;       /* >100 mV filters out USB-only bench tests */
    crit_ = mv_ < 3150.0f && mv_ > 100.0f;
    /* ECO with hysteresis: enter below 3.35 V, leave above 3.45 V */
    if (mv_ > 100.0f) {
        if (!eco_ && mv_ < 3350.0f) eco_ = true;
        else if (eco_ && mv_ > 3450.0f) eco_ = false;
    }
    if (crit_ != wasCrit || low_ != wasLow || eco_ != wasEco) {
        storage.log(String("battery ") + (int)mv_ + " mV, " + pct_ + "%, low=" + low_ +
                    " crit=" + crit_ + " eco=" + eco_);
    }
    if (crit_) {
        led.setEmotion(LED_EMO_NONE);
        led.setMode(LED_MODE_OFF);
    }
}
