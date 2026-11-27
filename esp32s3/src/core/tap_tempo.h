/**
 * Shared tap-tempo estimator. Feed press timestamps, receive a BPM
 * estimate. Used by the Killswitch FX app and the launcher's quick BPM
 * widget.
 */
#pragma once
#include <Arduino.h>

struct TapTempo {
    uint32_t times[4] = {0, 0, 0, 0};
    int count = 0;

    void reset() { count = 0; }

    /* returns BPM (clamped) after 2+ taps, 0 after the first tap */
    int tap(uint32_t now, int minBpm = 40, int maxBpm = 240) {
        if (count > 0 && now - times[(count - 1) & 3] > 2000) {
            count = 0;   /* stale phrase: start over */
        }
        times[count & 3] = now;
        count++;
        if (count < 2) return 0;
        int n = count > 4 ? 4 : count;
        uint32_t t[4];
        for (int i = 0; i < n; i++) t[i] = times[(count - n + i) & 3];
        float sum = 0;
        for (int i = 1; i < n; i++) sum += (float)(t[i] - t[i - 1]);
        float avg = sum / (n - 1);
        if (avg < 1) avg = 1;
        int bpm = (int)(60000.0f / avg + 0.5f);
        if (bpm < minBpm) bpm = minBpm;
        if (bpm > maxBpm) bpm = maxBpm;
        return bpm;
    }
};
