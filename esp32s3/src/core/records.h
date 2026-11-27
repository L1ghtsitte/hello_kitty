/**
 * Game records store: /system/records.json shared by all Arcade modes.
 * Simple key -> int map, cached in RAM and flushed on update.
 */
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

class Records {
public:
    bool begin();
    int  get(const char* key, int def = 0);
    bool put(const char* key, int value);      /* only writes when changed */

private:
    bool load();
    bool save();
    JsonDocument doc_;
    bool dirty_ = false;
};

extern Records records;
