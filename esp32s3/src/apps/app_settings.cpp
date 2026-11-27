#include "app_settings.h"
#include "ui_desktop.h"
#include "storage_manager.h"
#include "wireless_manager.h"
#include "led_fx.h"
#include "battery_monitor.h"
#include "i18n.h"
#include "plugin_manager.h"
#include <lvgl.h>

static lv_obj_t* scr_ = nullptr;
static lv_obj_t* lblInfo_ = nullptr;
static lv_obj_t* swBt_ = nullptr;
static lv_obj_t* ddWifi_ = nullptr;
static lv_obj_t* slBright_ = nullptr;
static lv_obj_t* ddLanguage_ = nullptr;
static lv_obj_t* ddTheme_ = nullptr;
static lv_obj_t* ddPlugin_ = nullptr;
static lv_obj_t* swPlugin_ = nullptr;
static lv_obj_t* ddOrientation_ = nullptr;
static lv_obj_t* ddWallpaper_ = nullptr;
static lv_timer_t* tick_ = nullptr;

static void bright_cb(lv_event_t* e) {
    int v = lv_slider_get_value(lv_event_get_target(e));
    ui::setBrightness((uint8_t)v);
    SysConfig c = storage.getConfig(); c.brightness = (uint8_t)v;
    storage.updateConfig(c);
}

static void wifi_cb(lv_event_t* e) {
    char buf[16]; lv_dropdown_get_selected_str(ddWifi_, buf, sizeof(buf));
    uint8_t mode = strstr(buf, "STA") ? 1 : (strstr(buf, "OFF") ? 2 : 0);
    wireless.setWiFiMode(mode);
    SysConfig c = storage.getConfig(); c.wifiMode = mode; storage.updateConfig(c);
    ui::toast(mode == 2 ? "Wi-Fi OFF" : (mode == 1 ? "STA connecting" : "AP started"));
}

static void bt_cb(lv_event_t* e) {
    bool on = lv_obj_has_state(swBt_, LV_STATE_CHECKED);
    wireless.setBLE(on);
    SysConfig c = storage.getConfig(); c.btEnabled = on; storage.updateConfig(c);
}

static void remount_cb(lv_event_t* e) {
    bool ok = storage.remount();
    ui::toast(ok ? "SD remounted" : "SD not detected", 2600);
}

static void tick_cb(lv_timer_t*) {
    battery.update();
    if (!lblInfo_) return;
    uint64_t total = 0, used = 0; bool sd = false;
    storage.info(&total, &used, &sd);
    lv_label_set_text_fmt(lblInfo_,
        "Storage: %s\nUsed: %llu KB / %llu KB\nIP: %s\nBattery: %.2f V (%d%%)",
        sd ? "SD card" : "LittleFS fallback", (unsigned long long)(used/1024),
        (unsigned long long)(total/1024), wireless.ipString().c_str(),
        battery.volts(), battery.percent());
}

static void language_cb(lv_event_t* e) {
    char code[16];
    lv_dropdown_get_selected_str(ddLanguage_, code, sizeof(code));
    SysConfig c = storage.getConfig();
    strlcpy(c.language, code, sizeof(c.language));
    storage.updateConfig(c);
    i18n.setLocale(code);
    ui::toast(i18n.tr("settings.language").c_str(), 1800);
}

static void theme_cb(lv_event_t* e) {
    char id[48]; lv_dropdown_get_selected_str(ddTheme_, id, sizeof(id));
    if (plugins.applyTheme(id)) {
        SysConfig c = storage.getConfig(); strlcpy(c.themeProfile, id, sizeof(c.themeProfile));
        storage.updateConfig(c); ui::toast(i18n.tr("settings.theme").c_str(), 1800);
    }
}

static void plugin_cb(lv_event_t* e) {
    char id[48]; lv_dropdown_get_selected_str(ddPlugin_, id, sizeof(id));
    bool on = lv_obj_has_state(swPlugin_, LV_STATE_CHECKED);
    plugins.setEnabled(id, on);
}

static void orientation_cb(lv_event_t* e) {
    uint8_t o = (uint8_t)lv_dropdown_get_selected(ddOrientation_);
    SysConfig c = storage.getConfig(); c.displayOrientation = o; c.rotation = o ? 1 : 0;
    storage.updateConfig(c); ui::applyRotation(); ui::toast(o ? "Landscape display" : "Portrait display", 1800);
}

static void wallpaper_cb(lv_event_t* e) {
    char id[96]; lv_dropdown_get_selected_str(ddWallpaper_, id, sizeof(id));
    SysConfig c = storage.getConfig(); strlcpy(c.wallpaperPath, id, sizeof(c.wallpaperPath));
    storage.updateConfig(c); ui::toast("Wallpaper applied", 1800);
}

void app_settings_open() {
    scr_ = ui::newScreenWithBar("System Settings");
    lv_obj_t* col = lv_obj_create(scr_);
    lv_obj_remove_style_all(col);
    lv_obj_set_size(col, 220, 270);
    lv_obj_align(col, LV_ALIGN_BOTTOM_MID, 0, -6);

    lv_obj_t* lblWifi = lv_label_create(col); lv_label_set_text(lblWifi, "Wi-Fi mode");
    ddWifi_ = lv_dropdown_create(col);
    lv_dropdown_set_options(ddWifi_, "AP\nSTA\nOFF");
    lv_obj_set_width(ddWifi_, 150); lv_obj_align(ddWifi_, LV_ALIGN_TOP_RIGHT, 0, 18);
    lv_obj_add_event_cb(ddWifi_, wifi_cb, LV_EVENT_VALUE_CHANGED, nullptr);

    lv_obj_t* lblBt = lv_label_create(col); lv_label_set_text(lblBt, "BLE MIDI / App");
    lv_obj_align(lblBt, LV_ALIGN_TOP_LEFT, 0, 58);
    swBt_ = lv_switch_create(col); lv_obj_align(swBt_, LV_ALIGN_TOP_RIGHT, 0, 54);
    if (wireless.bleEnabled()) lv_obj_add_state(swBt_, LV_STATE_CHECKED);
    lv_obj_add_event_cb(swBt_, bt_cb, LV_EVENT_VALUE_CHANGED, nullptr);

    lv_obj_t* lblBright = lv_label_create(col); lv_label_set_text(lblBright, "Brightness");
    lv_obj_align(lblBright, LV_ALIGN_TOP_LEFT, 0, 94);
    slBright_ = lv_slider_create(col); lv_obj_set_width(slBright_, 150);
    lv_obj_align(slBright_, LV_ALIGN_TOP_RIGHT, 0, 92);
    SysConfig c = storage.getConfig(); lv_slider_set_range(slBright_, 10, 255);
    lv_slider_set_value(slBright_, c.brightness, LV_ANIM_OFF);
    lv_obj_add_event_cb(slBright_, bright_cb, LV_EVENT_VALUE_CHANGED, nullptr);

    lv_obj_t* btn = lv_btn_create(col); lv_obj_set_size(btn, 150, 34);
    lv_obj_align(btn, LV_ALIGN_TOP_MID, 0, 132);
    lv_obj_t* l = lv_label_create(btn); lv_label_set_text(l, "Re-mount SD"); lv_obj_center(l);
    lv_obj_add_event_cb(btn, remount_cb, LV_EVENT_CLICKED, nullptr);

    lblInfo_ = lv_label_create(col);
    lv_obj_set_width(lblInfo_, 210);
    lv_obj_align(lblInfo_, LV_ALIGN_TOP_MID, 0, 174);
    lv_obj_set_style_text_font(lblInfo_, &lv_font_montserrat_14, 0);

    ddLanguage_ = lv_dropdown_create(col);
    lv_dropdown_set_options(ddLanguage_, i18n.languageDropdownOptions().c_str());
    lv_obj_set_width(ddLanguage_, 150); lv_obj_align(ddLanguage_, LV_ALIGN_TOP_LEFT, 0, 18);
    lv_obj_add_event_cb(ddLanguage_, language_cb, LV_EVENT_VALUE_CHANGED, nullptr);

    lv_obj_t* lblTheme = lv_label_create(col); lv_label_set_text(lblTheme, i18n.tr("settings.theme").c_str());
    lv_obj_align(lblTheme, LV_ALIGN_TOP_LEFT, 0, 134);

    std::vector<ThemeInfo> themes; plugins.scanThemes(themes);
    String themeOptions;
    int themeSelected = 0;
    SysConfig themeConfig = storage.getConfig();
    for (size_t i = 0; i < themes.size(); i++) {
        if (i) themeOptions += '\n';
        themeOptions += themes[i].id;
        if (themes[i].id == themeConfig.themeProfile) themeSelected = (int)i;
    }
    ddTheme_ = lv_dropdown_create(col);
    lv_dropdown_set_options(ddTheme_, themeOptions.length() ? themeOptions.c_str() : "cyber_kawaii");
    lv_dropdown_set_selected(ddTheme_, themeSelected);
    lv_obj_set_width(ddTheme_, 150); lv_obj_align(ddTheme_, LV_ALIGN_TOP_RIGHT, 0, 130);
    lv_obj_add_event_cb(ddTheme_, theme_cb, LV_EVENT_VALUE_CHANGED, nullptr);

    lv_obj_t* lblPlugin = lv_label_create(col); lv_label_set_text(lblPlugin, "Plugins");
    lv_obj_align(lblPlugin, LV_ALIGN_TOP_LEFT, 0, 174);

    std::vector<PluginInfo> pluginList; plugins.scanPlugins(pluginList);
    String pluginOptions;
    for (size_t i = 0; i < pluginList.size(); i++) {
        if (i) pluginOptions += '\n';
        pluginOptions += pluginList[i].id;
    }
    ddPlugin_ = lv_dropdown_create(col);
    lv_dropdown_set_options(ddPlugin_, pluginOptions.length() ? pluginOptions.c_str() : "example");
    lv_obj_set_width(ddPlugin_, 150); lv_obj_align(ddPlugin_, LV_ALIGN_TOP_RIGHT, 0, 170);
    lv_obj_add_event_cb(ddPlugin_, plugin_cb, LV_EVENT_VALUE_CHANGED, nullptr);

    swPlugin_ = lv_switch_create(col);
    lv_obj_align(swPlugin_, LV_ALIGN_TOP_RIGHT, 0, 206);
    lv_obj_add_event_cb(swPlugin_, plugin_cb, LV_EVENT_VALUE_CHANGED, nullptr);

    lv_obj_t* lblOrientation = lv_label_create(col); lv_label_set_text(lblOrientation, i18n.tr("settings.orientation") .c_str()); lv_obj_align(lblOrientation, LV_ALIGN_TOP_LEFT, 0, 218);
    ddOrientation_ = lv_dropdown_create(col); lv_dropdown_set_options(ddOrientation_, "Portrait\nLandscape"); lv_obj_set_width(ddOrientation_, 150); lv_obj_align(ddOrientation_, LV_ALIGN_TOP_RIGHT, 0, 214); lv_dropdown_set_selected(ddOrientation_, storage.getConfig().displayOrientation); lv_obj_add_event_cb(ddOrientation_, orientation_cb, LV_EVENT_VALUE_CHANGED, nullptr);

    lv_obj_t* lblWallpaper = lv_label_create(col); lv_label_set_text(lblWallpaper, i18n.tr("settings.wallpaper") .c_str()); lv_obj_align(lblWallpaper, LV_ALIGN_TOP_LEFT, 0, 258);
    ddWallpaper_ = lv_dropdown_create(col); lv_dropdown_set_options(ddWallpaper_, "/themes/cyber_kawaii/wallpaper.bin\n/avatars/h_kitty/hello_kitty.bin\nCustom theme wallpaper"); lv_obj_set_width(ddWallpaper_, 150); lv_obj_align(ddWallpaper_, LV_ALIGN_TOP_RIGHT, 0, 254); lv_obj_add_event_cb(ddWallpaper_, wallpaper_cb, LV_EVENT_VALUE_CHANGED, nullptr);

    tick_ = lv_timer_create(tick_cb, 1000, nullptr);
    lv_scr_load(scr_);
}

void app_settings_close() {
    if (tick_) lv_timer_del(tick_); tick_ = nullptr;
    if (scr_) lv_obj_del(scr_); scr_ = nullptr;
    lblInfo_ = swBt_ = ddWifi_ = slBright_ = nullptr;
}
