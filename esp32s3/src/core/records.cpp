#include "records.h"
#include "storage_manager.h"
#include <ArduinoJson.h>

Records records;

bool Records::begin() {
    load();
    return true;
}

bool Records::load() {
    doc_.clear();
    String data;
    if (storage.readFileToString(storage.path(FILE_RECORDS), data)) {
        if (!deserializeJson(doc_, data)) return true;
    }
    doc_.clear();
    return false;
}

bool Records::save() {
    String out;
    serializeJson(doc_, out);
    return storage.writeStringToFile(storage.path(FILE_RECORDS), out);
}

int Records::get(const char* key, int def) {
    JsonVariant v = doc_[key];
    if (v.is<int>()) return v.as<int>();
    return def;
}

bool Records::put(const char* key, int value) {
    int old = get(key, -1);
    if (old == value) return true;
    doc_[key] = value;
    dirty_ = true;
    return save();
}
