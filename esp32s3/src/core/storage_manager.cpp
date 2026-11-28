#include "storage_manager.h"
#include "www_index.h"
#include "english_locale.h"
#include "localization_pack.h"
#include <algorithm>

StorageManager storage;

bool StorageManager::begin() {
    sdMutex_ = xSemaphoreCreateMutex();
    cfgMutex_ = xSemaphoreCreateMutex();

    /* Try SD card first, fall back to LittleFS */
    sdSPI_.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
    sdOK_ = SD.begin(PIN_SD_CS, sdSPI_, SD_SPI_FREQ, SD_MOUNT, 5, false);
    if (sdOK_) {
        mountPoint_ = SD_MOUNT;
    } else {
        fsOK_ = LittleFS.begin(true, FS_MOUNT);
        mountPoint_ = FS_MOUNT;
    }

    ensureTree();
    loadConfigNow();
    deployWWW();
    log(String("boot Gutaria v") + GUITAROS_VERSION + " storage=" + (sdOK_ ? "SD" : "LittleFS"));
    return true;
}

bool StorageManager::remount() {
    bool ok = withSD([this]() -> bool {
        SD.end();
        sdSPI_.end();
        delay(20);
        sdSPI_.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
        return SD.begin(PIN_SD_CS, sdSPI_, SD_SPI_FREQ, SD_MOUNT, 5, false);
    });
    if (ok) {
        sdOK_ = true;
        mountPoint_ = SD_MOUNT;
        ensureTree();
        deployWWW();
        /* keep the RAM config authoritative: persist it back to SD */
        saveConfigFile();
        log("SD remounted manually");
        if (sdChangeCb_) sdChangeCb_(true);
    }
    return ok;
}

/* ------------------------------------------------------------------ */
/* Hot-swap: SD yanked by vibration -> instant LittleFS fallback       */
/* ------------------------------------------------------------------ */
void StorageManager::doSdLost() {
    log("SD removed at runtime -> switching to LittleFS");
    withSD([this]() -> bool { SD.end(); return true; });
    sdOK_ = false;
    mountPoint_ = FS_MOUNT;
    if (!fsOK_) {
        fsOK_ = LittleFS.begin(true, FS_MOUNT);
    }
    /* seed the fallback tree so logs/records/web keep working; the RAM
       copy of the config stays authoritative and is written through on
       the next update */
    ensureTree();
    deployWWW();
    saveConfigFile();
    if (sdChangeCb_) sdChangeCb_(false);
}

void StorageManager::trySdRecovery() {
    bool ok = withSD([this]() -> bool {
        sdSPI_.end();
        delay(10);
        sdSPI_.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
        return SD.begin(PIN_SD_CS, sdSPI_, SD_SPI_FREQ, SD_MOUNT, 5, false);
    });
    if (ok) {
        sdOK_ = true;
        mountPoint_ = SD_MOUNT;
        ensureTree();
        deployWWW();
        saveConfigFile();   /* RAM config is authoritative */
        log("SD re-inserted and mounted");
        if (sdChangeCb_) sdChangeCb_(true);
    }
}

bool StorageManager::removeFromFallback(const String& rel) {
    if (!fsOK_) return false;
    String p = String(FS_MOUNT) + (rel.startsWith("/") ? rel : "/" + rel);
    lock();
    bool r = LittleFS.remove(p);
    unlock();
    return r;
}

void StorageManager::healthCheck() {
    uint32_t now = millis();
    if (sdOK_) {
        /* probe cadence 2 s: SD.cardType() is cached in the Arduino core
           and does not see a yanked card, so touch the bus with a tiny
           read instead; two consecutive failures = card gone */
        if (now - lastHealthMs_ < 2000) return;
        bool ok = exists(path(FILE_LOGS));
        if (!ok && SD.cardType() == CARD_NONE) ok = false;  /* cached hint */
        if (!ok) probeFails_++;
        else probeFails_ = 0;
        if (probeFails_ >= 2) {
            probeFails_ = 0;
            doSdLost();
        }
        lastRecoveryMs_ = now;
    } else if (fsOK_ && now - lastRecoveryMs_ > 10000) {
        lastRecoveryMs_ = now;
        trySdRecovery();
    }
    lastHealthMs_ = now;
}

bool StorageManager::ensureTree() {
    static const char* dirs[] = {
        DIR_MUSIC, DIR_SAMPLES, DIR_DRUMS,
        DIR_AVATARS "/h_kitty", DIR_AVATARS "/cyber_skull", DIR_AVATARS "/cat_bongo",
        DIR_SYSTEM, DIR_WWW, DIR_SYSTEM "/locales", DIR_SYSTEM "/plugins",
        "/themes", "/plugins"
    };
    bool ok = true;
    for (const char* d : dirs) ok &= mkdirs(path(d));

    if (!exists(path(FILE_CONFIG))) {
        /* First boot: AP SSID gets a stable suffix from the MAC */
        SysConfig def;
        uint64_t mac = ESP.getEfuseMac();
        char ssid[33];
        snprintf(ssid, sizeof(ssid), "Gutaria-%04X", (uint16_t)(mac >> 24) & 0xFFFF);
        strncpy(def.apSsid, ssid, sizeof(def.apSsid) - 1);
        updateConfig(def);
    }
    if (!exists(path(FILE_SCORE))) {
        saveScore(0);
    }
    if (!exists(path("/system/setlist.json"))) {
        writeStringToFile(path("/system/setlist.json"),
            "{\"songs\":["
            "{\"name\":\"MACHINE HEAD\",\"tuning\":1,\"bpm\":124,\"ledMode\":3,\"ledBright\":110,\"track\":\"\"},"
            "{\"name\":\"CITY OF BLINDING LIGHTS\",\"tuning\":0,\"bpm\":132,\"ledMode\":4,\"ledBright\":90,\"track\":\"\"},"
            "{\"name\":\"ACOUSTIC BREAK\",\"tuning\":4,\"bpm\":90,\"ledMode\":6,\"ledBright\":60,\"track\":\"\"}]}");
    }
    if (!exists(path(FILE_RECORDS))) {
        writeStringToFile(path(FILE_RECORDS), "{\"avatar_best\":0,\"runner_easy\":0,\"runner_normal\":0,\"runner_brutal\":0,\"rhythm_best\":0}");
    }
    if (!exists(path(FILE_LOGS))) {
        writeStringToFile(path(FILE_LOGS), "");
    }
    if (!exists(path("/system/locales/en.json"))) {
        writeStringToFile(path("/system/locales/en.json"), String(ENGLISH_LOCALE_JSON));
    }
    if (!exists(path("/themes/liquid_chrome/theme.json"))) {
        mkdirs(path("/themes/liquid_chrome"));
        writeStringToFile(path("/themes/liquid_chrome/theme.json"),
            "{\"name\":\"Liquid Chrome\",\"colors\":{\"background\":\"#000000\",\"card\":\"#1a1a1a\",\"text\":\"#ffffff\",\"dim\":\"#a0a0a0\",\"accent\":\"#c0c0c0\",\"accent2\":\"#e0e0e0\",\"warning\":\"#ffffff\"}}");
    }
    if (!exists(path("/themes/cyber_kawaii/theme.json"))) {
        mkdirs(path("/themes/cyber_kawaii"));
        writeStringToFile(path("/themes/cyber_kawaii/theme.json"),
            "{\"name\":\"Cyber-Kawaii\",\"colors\":{\"background\":\"#0b0b14\",\"card\":\"#171724\",\"text\":\"#f4f4f8\",\"dim\":\"#8a8aa0\",\"accent\":\"#ff5fa2\",\"accent2\":\"#37e6ff\",\"warning\":\"#ff4d4d\"}}");
    }
    if (!exists(path("/plugins/example/plugin.json"))) {
        mkdirs(path("/plugins/example"));
        writeStringToFile(path("/plugins/example/plugin.json"),
            "{\"name\":\"Example Visualizer\",\"id\":\"example\",\"version\":\"1.0.0\",\"author\":\"GuitarOS\",\"enabled\":false,\"visualizer\":\"spectrum\",\"tileAccent\":\"#37e6ff\"}");
    }
    for (size_t i = 0; i < LOCALE_PACK_COUNT; i++) {
        String localePath = path("/system/locales/") + LOCALE_PACK[i].code + ".json";
        if (!exists(localePath)) writeStringToFile(localePath, LOCALE_PACK[i].json);
    }
    return ok;
}

bool StorageManager::deployWWW() {
    if (exists(path(FILE_INDEX))) return true;
    return writeStringToFile(path(FILE_INDEX), String(INDEX_HTML));
}

bool StorageManager::mkdirs(const String& absPath) {
    String p = absPath;
    if (p.length() == 0) return false;
    if (p.endsWith("/")) p.remove(p.length() - 1);
    if (fs().exists(p)) return true;
    bool ok = false;
    lock();
    ok = fs().mkdir(p);
    if (!ok) {
        /* create parents one by one */
        String acc;
        int start = 0;
        if (p[0] == '/') { acc = "/"; start = 1; }
        int idx = start;
        while (idx <= (int)p.length()) {
            int next = p.indexOf('/', idx);
            if (next < 0) next = p.length();
            acc += p.substring(idx, next);
            if (acc.length() > 1 && !fs().exists(acc)) fs().mkdir(acc);
            acc += "/";
            idx = next + 1;
        }
        ok = fs().exists(p);
    }
    unlock();
    return ok;
}

bool StorageManager::exists(const String& absPath) {
    lock();
    bool r = fs().exists(absPath);
    unlock();
    return r;
}

bool StorageManager::listDir(const String& absPath, std::vector<DirEntry>& out) {
    out.clear();
    lock();
    File dir = fs().open(absPath, "r");
    if (!dir || !dir.isDirectory()) { dir.close(); unlock(); return false; }
    File entry;
    while ((entry = dir.openNextFile())) {
        DirEntry e;
        e.name = entry.name();
        /* some cores return full path in name(); strip the mount prefix */
        if (e.name.startsWith(absPath)) {
            int s = absPath.length();
            if (e.name.length() > s && e.name[s] == '/') s++;
            e.name = e.name.substring(s);
        }
        e.isDir = entry.isDirectory();
        e.size = entry.size();
        out.push_back(e);
        entry.close();
    }
    dir.close();
    unlock();
    std::sort(out.begin(), out.end(), [](const DirEntry& a, const DirEntry& b) {
        if (a.isDir != b.isDir) return a.isDir;
        return a.name < b.name;
    });
    return true;
}

bool StorageManager::readFileToString(const String& absPath, String& out) {
    lock();
    File f = fs().open(absPath, "r");
    if (!f) { unlock(); return false; }
    out = f.readString();
    f.close();
    unlock();
    return true;
}

bool StorageManager::writeStringToFile(const String& absPath, const String& data) {
    lock();
    File f = fs().open(absPath, "w");
    if (!f) { unlock(); return false; }
    size_t w = f.print(data);
    f.close();
    unlock();
    return w == data.length();
}

/* ------------------------- config ------------------------- */

void StorageManager::configToJson(JsonDocument& doc) {
    doc["wifi"]["mode"] = cfg_.wifiMode;
    doc["wifi"]["staSsid"] = cfg_.staSsid;
    doc["wifi"]["staPass"] = cfg_.staPass;
    doc["wifi"]["apSsid"] = cfg_.apSsid;
    doc["wifi"]["apPass"] = cfg_.apPass;
    doc["bt"]["enabled"] = cfg_.btEnabled;
    doc["bt"]["role"] = cfg_.bleRole;
    doc["bt"]["name"] = cfg_.btName;
    doc["espnow"]["enabled"] = cfg_.espnowEnabled;
    doc["espnow"]["chan"] = cfg_.espnowChan;
    doc["espnow"]["peer"] = cfg_.espnowPeer;
    doc["fx"]["on"] = cfg_.fxOn;
    doc["fx"]["bypass"] = cfg_.fxBypass;
    doc["fx"]["gain"] = cfg_.fxGain;
    doc["fx"]["tone"] = cfg_.fxTone;
    doc["fx"]["time"] = cfg_.fxTime;
    doc["fx"]["fb"] = cfg_.fxFb;
    doc["fx"]["mix"] = cfg_.fxMix;
    doc["fx"]["master"] = cfg_.fxMaster;
    doc["fx"]["preset"] = cfg_.fxPreset;
    doc["screen"]["brightness"] = cfg_.brightness;
    doc["screen"]["rotation"] = cfg_.rotation;
    doc["screen"]["sleepSec"] = cfg_.sleepTimeoutSec;
    doc["screen"]["language"] = cfg_.language;
    doc["screen"]["theme"] = cfg_.themeProfile;
    doc["screen"]["wallpaper"] = cfg_.wallpaperPath;
    doc["screen"]["orientation"] = cfg_.displayOrientation;
    doc["guitar"]["gain"] = cfg_.guitarGain;
    doc["guitar"]["gate"] = cfg_.gate;
    doc["guitar"]["agc"] = cfg_.agcEnabled;
    doc["guitar"]["rageThresh"] = cfg_.rageThresh;
    doc["guitar"]["soloHz"] = cfg_.soloHz;
    doc["led"]["count"] = cfg_.ledCount;
    doc["led"]["brightness"] = cfg_.ledBrightness;
    doc["led"]["mode"] = cfg_.ledMode;
    doc["audio"]["master"] = cfg_.masterVol;
    doc["audio"]["music"] = cfg_.musicVol;
    doc["audio"]["sfx"] = cfg_.sfxVol;
    doc["audio"]["synth"] = cfg_.synthVol;
    doc["avatar"]["profile"] = cfg_.avatarProfile;
    doc["avatar"]["fps"] = cfg_.avatarFps;
    doc["strobe"]["bpm"] = cfg_.strobeBpm;
    doc["strobe"]["pattern"] = cfg_.strobePattern;
    doc["battery"]["calFull"] = cfg_.batCalFull;
    doc["battery"]["calEmpty"] = cfg_.batCalEmpty;
    doc["battery"]["scale"] = cfg_.batScale;
    doc["system"]["calibrated"] = cfg_.calibrated;
}

void StorageManager::configFromJson(JsonDocument& doc) {
    cfg_.wifiMode = doc["wifi"]["mode"] | 0;
    strlcpy(cfg_.staSsid, doc["wifi"]["staSsid"] | "", sizeof(cfg_.staSsid));
    strlcpy(cfg_.staPass, doc["wifi"]["staPass"] | "", sizeof(cfg_.staPass));
    strlcpy(cfg_.apSsid, doc["wifi"]["apSsid"] | "GuitarOS", sizeof(cfg_.apSsid));
    strlcpy(cfg_.apPass, doc["wifi"]["apPass"] | "kittymetal", sizeof(cfg_.apPass));
    cfg_.btEnabled = doc["bt"]["enabled"] | true;
    cfg_.bleRole = doc["bt"]["role"] | 0;
    strlcpy(cfg_.btName, doc["bt"]["name"] | "GuitarOS MIDI", sizeof(cfg_.btName));
    cfg_.espnowEnabled = doc["espnow"]["enabled"] | false;
    cfg_.espnowChan = doc["espnow"]["chan"] | 1;
    strlcpy(cfg_.espnowPeer, doc["espnow"]["peer"] | "", sizeof(cfg_.espnowPeer));
    cfg_.fxOn = doc["fx"]["on"] | false;
    cfg_.fxBypass = doc["fx"]["bypass"] | false;
    cfg_.fxGain = doc["fx"]["gain"] | 0.45f;
    cfg_.fxTone = doc["fx"]["tone"] | 0.55f;
    cfg_.fxTime = doc["fx"]["time"] | 220.0f;
    cfg_.fxFb = doc["fx"]["fb"] | 0.25f;
    cfg_.fxMix = doc["fx"]["mix"] | 0.15f;
    cfg_.fxMaster = doc["fx"]["master"] | 0.8f;
    cfg_.fxPreset = doc["fx"]["preset"] | 1;
    cfg_.brightness = doc["screen"]["brightness"] | 200;
    cfg_.rotation = doc["screen"]["rotation"] | 0;
    strlcpy(cfg_.language, doc["screen"]["language"] | "en", sizeof(cfg_.language));
    strlcpy(cfg_.themeProfile, doc["screen"]["theme"] | "liquid_chrome", sizeof(cfg_.themeProfile));
    strlcpy(cfg_.wallpaperPath, doc["screen"]["wallpaper"] | "/themes/liquid_chrome/wallpaper.bin", sizeof(cfg_.wallpaperPath));
    cfg_.displayOrientation = doc["screen"]["orientation"] | 0;
    cfg_.sleepTimeoutSec = doc["screen"]["sleepSec"] | 0;
    cfg_.guitarGain = doc["guitar"]["gain"] | 1.0f;
    cfg_.gate = doc["guitar"]["gate"] | 0.02f;
    cfg_.agcEnabled = doc["guitar"]["agc"] | true;
    cfg_.rageThresh = doc["guitar"]["rageThresh"] | 0.45f;
    cfg_.soloHz = doc["guitar"]["soloHz"] | 350.0f;
    cfg_.ledCount = doc["led"]["count"] | LED_DEFAULT_COUNT;
    cfg_.ledBrightness = doc["led"]["brightness"] | 80;
    cfg_.ledMode = doc["led"]["mode"] | 1;
    cfg_.masterVol = doc["audio"]["master"] | 0.9f;
    cfg_.musicVol = doc["audio"]["music"] | 0.85f;
    cfg_.sfxVol = doc["audio"]["sfx"] | 1.0f;
    cfg_.synthVol = doc["audio"]["synth"] | 0.6f;
    strlcpy(cfg_.avatarProfile, doc["avatar"]["profile"] | "h_kitty", sizeof(cfg_.avatarProfile));
    cfg_.avatarFps = doc["avatar"]["fps"] | 24;
    cfg_.strobeBpm = doc["strobe"]["bpm"] | 140;
    cfg_.strobePattern = doc["strobe"]["pattern"] | 1;
    cfg_.batCalFull = doc["battery"]["calFull"] | 4200.0f;
    cfg_.batCalEmpty = doc["battery"]["calEmpty"] | 3300.0f;
    cfg_.batScale = doc["battery"]["scale"] | 1.0f;
    cfg_.calibrated = doc["system"]["calibrated"] | false;
}

SysConfig StorageManager::getConfig() {
    if (cfgMutex_) xSemaphoreTake(cfgMutex_, portMAX_DELAY);
    SysConfig c = cfg_;
    if (cfgMutex_) xSemaphoreGive(cfgMutex_);
    return c;
}

bool StorageManager::updateConfig(const SysConfig& cfg) {
    if (cfgMutex_) xSemaphoreTake(cfgMutex_, portMAX_DELAY);
    cfg_ = cfg;
    if (cfgMutex_) xSemaphoreGive(cfgMutex_);
    return saveConfigFile();
}

bool StorageManager::loadConfigNow() {
    String data;
    if (!readFileToString(path(FILE_CONFIG), data)) return false;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, data);
    if (err) return false;
    if (cfgMutex_) xSemaphoreTake(cfgMutex_, portMAX_DELAY);
    configFromJson(doc);
    if (cfgMutex_) xSemaphoreGive(cfgMutex_);
    return true;
}

bool StorageManager::saveConfigFile() {
    JsonDocument doc;
    if (cfgMutex_) xSemaphoreTake(cfgMutex_, portMAX_DELAY);
    configToJson(doc);
    if (cfgMutex_) xSemaphoreGive(cfgMutex_);
    String data;
    serializeJson(doc, data);
    return writeStringToFile(path(FILE_CONFIG), data);
}

/* ------------------------- score / log / info ------------------------- */

int StorageManager::loadScore(int def) {
    String data;
    if (!readFileToString(path(FILE_SCORE), data)) return def;
    JsonDocument doc;
    if (deserializeJson(doc, data)) return def;
    return doc["best"] | def;
}

bool StorageManager::saveScore(int best) {
    JsonDocument doc;
    doc["best"] = best;
    String data;
    serializeJson(doc, data);
    return writeStringToFile(path(FILE_SCORE), data);
}

void StorageManager::log(const String& line) {
    lock();
    File f = fs().open(path(FILE_LOGS), "a");
    if (f) {
        f.print(String(millis()) + " " + line + "\n");
        f.close();
    }
    /* keep the log bounded */
    File c = fs().open(path(FILE_LOGS), "r");
    if (c) {
        size_t sz = c.size();
        c.close();
        if (sz > 65536) {
            fs().remove(path(FILE_LOGS));
            File n = fs().open(path(FILE_LOGS), "w");
            if (n) n.close();
        }
    }
    unlock();
}

void StorageManager::info(uint64_t* total, uint64_t* used, bool* sd) {
    lock();
    if (sdOK_) {
        if (total) *total = SD.totalBytes();
        if (used) *used = SD.usedBytes();
    } else {
        if (total) *total = LittleFS.totalBytes();
        if (used) *used = LittleFS.usedBytes();
    }
    if (sd) *sd = sdOK_;
    unlock();
}

String StorageManager::randomSample() {
    std::vector<DirEntry> files;
    listDir(path(DIR_SAMPLES), files);
    std::vector<String> ok;
    for (auto& e : files) {
        if (e.isDir) continue;
        String lo = e.name; lo.toLowerCase();
        if (lo.endsWith(".wav") || lo.endsWith(".mp3")) ok.push_back(e.name);
    }
    if (ok.empty()) return "";
    int i = esp_random() % ok.size();
    return path(DIR_SAMPLES) + "/" + ok[i];
}
