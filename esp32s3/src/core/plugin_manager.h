#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <lvgl.h>
#include <vector>

struct PluginInfo {
    String id;
    String name;
    String version;
    String author;
    String dir;
    bool enabled;
    bool valid;
};

struct ThemeInfo {
    String id;
    String name;
    lv_color_t bg;
    lv_color_t card;
    lv_color_t text;
    lv_color_t dim;
    lv_color_t accent;
    lv_color_t accent2;
    lv_color_t warning;
};

class PluginManager {
public:
    bool begin();
    void scanPlugins(std::vector<PluginInfo>& out) const;
    void scanThemes(std::vector<ThemeInfo>& out) const;
    bool setEnabled(const String& id, bool enabled);
    bool applyTheme(const char* themeId);
    ThemeInfo theme() const { return theme_; }

private:
    ThemeInfo theme_;
};

extern PluginManager plugins;
