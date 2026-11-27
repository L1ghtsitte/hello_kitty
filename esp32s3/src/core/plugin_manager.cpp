#include "plugin_manager.h"
#include "storage_manager.h"
#include "config.h"

PluginManager plugins;

static lv_color_t jsonColor(JsonVariant v, uint32_t fallback) {
    const char* s = v | "";
    if (!s[0]) return lv_color_hex(fallback);
    if (s[0] == '#') s++;
    char* end = nullptr;
    unsigned long hex = strtoul(s, &end, 16);
    if (end == s) return lv_color_hex(fallback);
    return lv_color_hex((uint32_t)hex);
}

bool PluginManager::begin() {
    theme_.id = "liquid_chrome";
    theme_.name = "Liquid Chrome";
    theme_.bg = lv_color_hex(0x000000);
    theme_.card = lv_color_hex(0x1A1A1A);
    theme_.text = lv_color_hex(0xFFFFFF);
    theme_.dim = lv_color_hex(0xA0A0A0);
    theme_.accent = lv_color_hex(0xC0C0C0);
    theme_.accent2 = lv_color_hex(0xE0E0E0);
    theme_.warning = lv_color_hex(0xFFFFFF);

    SysConfig c = storage.getConfig();
    applyTheme(c.themeProfile);
    return true;
}

bool PluginManager::applyTheme(const char* themeId) {
    if (!themeId || !themeId[0]) themeId = "liquid_chrome";
    String path = storage.path("/themes/") + themeId + "/theme.json";
    String data;
    if (storage.readFileToString(path, data)) {
        JsonDocument doc;
        if (!deserializeJson(doc, data)) {
            theme_.id = themeId;
            theme_.name = doc["name"] | themeId;
            theme_.bg = jsonColor(doc["colors"]["background"], 0x000000);
            theme_.card = jsonColor(doc["colors"]["card"], 0x1A1A1A);
            theme_.text = jsonColor(doc["colors"]["text"], 0xFFFFFF);
            theme_.dim = jsonColor(doc["colors"]["dim"], 0xA0A0A0);
            theme_.accent = jsonColor(doc["colors"]["accent"], 0xC0C0C0);
            theme_.accent2 = jsonColor(doc["colors"]["accent2"], 0xE0E0E0);
            theme_.warning = jsonColor(doc["colors"]["warning"], 0xFFFFFF);
            return true;
        }
    }
    if (!strcmp(themeId, "liquid_chrome") || theme_.id.isEmpty()) {
        theme_.id = "liquid_chrome";
        theme_.name = "Liquid Chrome";
        theme_.bg = lv_color_hex(0x000000);
        theme_.card = lv_color_hex(0x1A1A1A);
        theme_.text = lv_color_hex(0xFFFFFF);
        theme_.dim = lv_color_hex(0xA0A0A0);
        theme_.accent = lv_color_hex(0xC0C0C0);
        theme_.accent2 = lv_color_hex(0xE0E0E0);
        theme_.warning = lv_color_hex(0xFFFFFF);
        return true;
    }
    return false;
}

void PluginManager::scanPlugins(std::vector<PluginInfo>& out) const {
    out.clear();
    std::vector<DirEntry> entries;
    storage.listDir(storage.path("/plugins"), entries);
    for (const auto& e : entries) {
        if (!e.isDir) continue;
        String dir = storage.path("/plugins/") + e.name;
        String data;
        PluginInfo p;
        p.id = e.name;
        p.dir = dir;
        p.enabled = false;
        p.valid = false;
        if (storage.readFileToString(dir + "/plugin.json", data)) {
            JsonDocument doc;
            if (!deserializeJson(doc, data)) {
                p.valid = true;
                p.name = doc["name"] | e.name;
                p.version = doc["version"] | "1.0";
                p.author = doc["author"] | "Unknown";
                p.enabled = doc["enabled"] | false;
            }
        }
        out.push_back(p);
    }
}

bool PluginManager::setEnabled(const String& id, bool enabled) {
    std::vector<PluginInfo> all;
    scanPlugins(all);
    for (auto& p : all) {
        if (p.id == id && p.valid) {
            String path = p.dir + "/plugin.json";
            String data;
            if (!storage.readFileToString(path, data)) return false;
            JsonDocument doc;
            if (deserializeJson(doc, data)) return false;
            doc["enabled"] = enabled;
            String out; serializeJson(doc, out);
            return storage.writeStringToFile(path, out);
        }
    }
    return false;
}

void PluginManager::scanThemes(std::vector<ThemeInfo>& out) const {
    out.clear();
    std::vector<DirEntry> entries;
    storage.listDir(storage.path("/themes"), entries);
    for (const auto& e : entries) {
        if (!e.isDir) continue;
        String dir = storage.path("/themes/") + e.name;
        String data;
        ThemeInfo t;
        t.id = e.name;
        t.name = e.name;
        t.bg = lv_color_hex(0x0b0b14); t.card = lv_color_hex(0x171724);
        t.text = lv_color_hex(0xf4f4f8); t.dim = lv_color_hex(0x8a8aa0);
        t.accent = lv_color_hex(0xff5fa2); t.accent2 = lv_color_hex(0x37e6ff);
        t.warning = lv_color_hex(0xff4d4d);
        if (storage.readFileToString(dir + "/theme.json", data)) {
            JsonDocument doc;
            if (!deserializeJson(doc, data)) {
                t.name = doc["name"] | e.name;
            }
        }
        out.push_back(t);
    }
}
