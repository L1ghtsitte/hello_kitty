/**
 * 18650 battery monitor: GPIO1 with 1:1 divider (2x100k), calibrated
 * percent estimation and low/critical protection flags.
 */
#pragma once
#include <Arduino.h>

#define BAT_DIV_RATIO 2.0f

class BatteryMonitor {
public:
    void begin() {}
    void update();                       /* call ~1 Hz from the UI task */

    int percent() const { return pct_; }
    float volts() const { return mv_ / 1000.0f; }
    bool low() const { return low_; }
    bool critical() const { return crit_; }
    /* ECO mode: below 3.35 V (hysteresis 3.45 V). Caps the WS2812B strip
       at 30 % and the screen at 50 % so the MT3608 boost does not brown
       out during LED flashes. */
    bool eco() const { return eco_; }
    uint32_t lastUpdateMs() const { return lastMs_; }

private:
    float mv_ = 0;
    int pct_ = 0;
    bool low_ = false;
    bool crit_ = false;
    bool eco_ = false;
    uint32_t lastMs_ = 0;
    uint16_t samples_ = 0;
};

extern BatteryMonitor battery;

static inline int batteryPercentFromMv(float mv, float calEmpty, float calFull) {
    static const float pts[][2] = {
        {3300, 0}, {3500, 8}, {3600, 20}, {3700, 40}, {3800, 60},
        {3900, 75}, {4000, 88}, {4100, 96}, {4200, 100}
    };
    if (mv <= calEmpty) return 0;
    if (mv >= calFull) return 100;
    /* custom calibration points move the whole curve linearly */
    if (calEmpty != 3300.0f || calFull != 4200.0f) {
        float f = (mv - calEmpty) / (calFull - calEmpty);
        if (f < 0) f = 0;
        if (f > 1) f = 1;
        return (int)(f * 100);
    }
    for (int i = 1; i < 9; i++) {
        if (mv <= pts[i][0]) {
            float t = (mv - pts[i - 1][0]) / (pts[i][0] - pts[i - 1][0]);
            return (int)(pts[i - 1][1] + t * (pts[i][1] - pts[i - 1][1]));
        }
    }
    return 100;
}
