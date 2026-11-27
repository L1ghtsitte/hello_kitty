#include "i18n.h"
#include "storage_manager.h"
#include <stdarg.h>
#include <cstdio>

I18n i18n;

static const char* builtIn(const char* key) {
    struct Entry { const char* k; const char* v; };
    static const Entry e[] = {
        {"app.avatar", "Live Avatar"}, {"app.player", "Music & Samples"},
        {"app.killswitch", "Killswitch & Strobe"}, {"app.led", "LED Studio"},
        {"app.tuner", "Tuner & Metronome"}, {"app.arcade", "Guitar Arcade"},
        {"app.settings", "System Settings"},
        {"settings.language", "Language"}, {"settings.plugins", "Plugins & Interface"},
        {"settings.brightness", "Brightness"}, {"settings.remount", "Re-mount SD"},
        {"settings.orientation", "Display orientation"}, {"settings.wallpaper", "Wallpaper"},
        {"settings.theme_pack", "Theme package (.zip)"},
        {"common.start", "Start"}, {"common.stop", "Stop"}, {"common.reset", "Reset"},
        {"common.back", "Back"}, {"common.on", "ON"}, {"common.off", "OFF"},
        {"avatar.score", "SCORE"}, {"avatar.combo", "COMBO"}, {"avatar.best", "BEST"},
        {"player.no_track", "no track"}, {"tuner.metro", "Metro"},
        {"battery.low", "Battery low"}, {"storage.sd_missing", "SD card missing: LittleFS fallback"}
    };
    for (const auto& x : e) if (!strcmp(x.k, key)) return x.v;
    return key;
}

bool I18n::begin() {
    localeDoc_.clear();
    SysConfig c = storage.getConfig();
    if (setLocale("en")) {
        if (c.language[0] && !setLocale(c.language)) setLocale("en");
        return true;
    }
    return false;
}

bool I18n::loadFile(const String& path) {
    String data;
    if (!storage.readFileToString(path, data)) return false;
    JsonDocument doc;
    if (deserializeJson(doc, data)) return false;
    localeDoc_.clear();
    localeDoc_.set(doc);
    return true;
}

bool I18n::setLocale(const char* code) {
    if (!code || !code[0]) code = "en";
    if (!strcmp(code, "en")) {
        localeDoc_.clear();
        currentCode_ = "en";
        return true;
    }
    String p = storage.path("/system/locales/") + code + ".json";
    if (loadFile(p)) { currentCode_ = code; return true; }
    localeDoc_.clear();
    currentCode_ = "en";
    return false;
}

bool I18n::setLocaleFile(const String& file) {
    if (loadFile(file)) {
        currentCode_ = localeDoc_["locale"] | "custom";
        return true;
    }
    return false;
}

String I18n::tr(const char* key) const {
    if (localeDoc_.isNull()) return builtIn(key);
    const char* v = localeDoc_[key];
    if (v) return String(v);
    return builtIn(key);
}

String I18n::trf(const char* key, ... ) const {
    String base = tr(key);
    char buf[192];
    va_list ap; va_start(ap, key); vsnprintf(buf, sizeof(buf), base.c_str(), ap); va_end(ap);
    return String(buf);
}

void I18n::scanLocales(std::vector<LocaleEntry>& out) const {
    out.clear();
    out.push_back({"en", "English", ""});
    std::vector<DirEntry> entries;
    storage.listDir(storage.path("/system/locales"), entries);
    for (const auto& e : entries) {
        if (e.isDir) continue;
        String lo = e.name; lo.toLowerCase();
        if (!lo.endsWith(".json")) continue;
        String code = e.name.substring(0, e.name.length() - 5);
        String name = code;
        String path = storage.path("/system/locales/") + e.name;
        String data;
        if (storage.readFileToString(path, data)) {
            JsonDocument doc;
            if (!deserializeJson(doc, data)) name = doc["name"] | code;
        }
        out.push_back({code, name, path});
    }
}

String I18n::languageDropdownOptions() const {
    std::vector<LocaleEntry> locales;
    scanLocales(locales);
    String out;
    for (size_t i = 0; i < locales.size(); i++) {
        if (i) out += '\n';
        out += locales[i].code;
    }
    return out;
}
