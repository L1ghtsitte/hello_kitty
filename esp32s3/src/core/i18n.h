#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <vector>

struct LocaleEntry {
    String code;
    String name;
    String file;
};

class I18n {
public:
    bool begin();
    bool setLocale(const char* code);
    bool setLocaleFile(const String& file);
    const char* currentCode() const { return currentCode_.c_str(); }
    String tr(const char* key) const;
    String trf(const char* key, ... ) const;
    void scanLocales(std::vector<LocaleEntry>& out) const;
    String languageDropdownOptions() const;

private:
    String currentCode_ = "en";
    JsonDocument localeDoc_;
    bool loadFile(const String& path);
};

extern I18n i18n;
