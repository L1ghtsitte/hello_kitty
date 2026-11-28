/** Simulator mock of StorageManager: the /fs tree lives in a host folder
    ("simfs" next to the project, override with GUITAROS_SIM_FS). Config,
    records and logs are real files on disk, so the settings persist. */
#include "storage_manager.h"
#include "www_index.h"
#include "Arduino.h"
#include <ArduinoJson.h>
#include <filesystem>
#include <algorithm>
#include <fstream>
#include <sstream>


StorageManager storage;

namespace fs2 = std::filesystem;

static fs2::path simRoot_;

static fs2::path hostPath(const String& rel) {
    /* normalize: "/fs/system/x" (mount-prefixed) and "/system/x"
       (project-relative) both land in <simRoot>/system/x */
    String r = rel;
    if (r.startsWith("/fs/")) r = r.substring(3);
    return simRoot_ / (r.length() ? r.c_str() + 1 : "");
}

static void simDefaultConfig(SysConfig& c) {
    c = SysConfig();
    strlcpy(c.apSsid, "GuitarOS-Sim", sizeof(c.apSsid));
    strlcpy(c.apPass, "chromemetal", sizeof(c.apPass));
    c.wifiMode = 2;
    c.sleepTimeoutSec = 0;
    c.calibrated = true;   /* sim: skip the wizard by default */
}

static String cfgToJson(const SysConfig& c) {
    JsonDocument doc;
    doc["wifi"]["mode"] = c.wifiMode;
    doc["wifi"]["staSsid"] = c.staSsid;
    doc["wifi"]["staPass"] = c.staPass;
    doc["wifi"]["apSsid"] = c.apSsid;
    doc["wifi"]["apPass"] = c.apPass;
    doc["bt"]["enabled"] = c.btEnabled;
    doc["bt"]["name"] = c.btName;
    doc["screen"]["brightness"] = c.brightness;
    doc["screen"]["rotation"] = c.rotation;
    doc["screen"]["sleepSec"] = c.sleepTimeoutSec;
    doc["screen"]["language"] = c.language;
    doc["screen"]["theme"] = c.themeProfile;
    doc["screen"]["wallpaper"] = c.wallpaperPath;
    doc["screen"]["orientation"] = c.displayOrientation;
    doc["guitar"]["gain"] = c.guitarGain;
    doc["guitar"]["gate"] = c.gate;
    doc["guitar"]["rageThresh"] = c.rageThresh;
    doc["guitar"]["soloHz"] = c.soloHz;
    doc["led"]["count"] = c.ledCount;
    doc["led"]["brightness"] = c.ledBrightness;
    doc["led"]["mode"] = c.ledMode;
    doc["audio"]["master"] = c.masterVol;
    doc["audio"]["music"] = c.musicVol;
    doc["audio"]["sfx"] = c.sfxVol;
    doc["audio"]["synth"] = c.synthVol;
    doc["avatar"]["profile"] = c.avatarProfile;
    doc["avatar"]["fps"] = c.avatarFps;
    doc["strobe"]["bpm"] = c.strobeBpm;
    doc["strobe"]["pattern"] = c.strobePattern;
    doc["battery"]["calFull"] = c.batCalFull;
    doc["battery"]["calEmpty"] = c.batCalEmpty;
    doc["battery"]["scale"] = c.batScale;
    doc["system"]["calibrated"] = c.calibrated;
    String out;
    serializeJson(doc, out);
    return out;
}

static void cfgFromJson(const JsonDocument& doc, SysConfig& c) {
    c.wifiMode = doc["wifi"]["mode"] | 0;
    strlcpy(c.staSsid, doc["wifi"]["staSsid"] | "", sizeof(c.staSsid));
    strlcpy(c.staPass, doc["wifi"]["staPass"] | "", sizeof(c.staPass));
    strlcpy(c.apSsid, doc["wifi"]["apSsid"] | "GuitarOS-Sim", sizeof(c.apSsid));
    strlcpy(c.apPass, doc["wifi"]["apPass"] | "chromemetal", sizeof(c.apPass));
    c.btEnabled = doc["bt"]["enabled"] | true;
    strlcpy(c.btName, doc["bt"]["name"] | "GuitarOS MIDI", sizeof(c.btName));
    c.brightness = doc["screen"]["brightness"] | 200;
    c.rotation = doc["screen"]["rotation"] | 0;
    c.sleepTimeoutSec = doc["screen"]["sleepSec"] | 0;
    strlcpy(c.language, doc["screen"]["language"] | "en", sizeof(c.language));
    strlcpy(c.themeProfile, doc["screen"]["theme"] | "liquid_chrome", sizeof(c.themeProfile));
    strlcpy(c.wallpaperPath, doc["screen"]["wallpaper"] | "", sizeof(c.wallpaperPath));
    c.displayOrientation = doc["screen"]["orientation"] | 0;
    c.guitarGain = doc["guitar"]["gain"] | 1.0f;
    c.gate = doc["guitar"]["gate"] | 0.02f;
    c.rageThresh = doc["guitar"]["rageThresh"] | 0.45f;
    c.soloHz = doc["guitar"]["soloHz"] | 350.0f;
    c.ledCount = doc["led"]["count"] | LED_DEFAULT_COUNT;
    c.ledBrightness = doc["led"]["brightness"] | 80;
    c.ledMode = doc["led"]["mode"] | 1;
    c.masterVol = doc["audio"]["master"] | 0.9f;
    c.musicVol = doc["audio"]["music"] | 0.85f;
    c.sfxVol = doc["audio"]["sfx"] | 1.0f;
    c.synthVol = doc["audio"]["synth"] | 0.6f;
    strlcpy(c.avatarProfile, doc["avatar"]["profile"] | "h_kitty", sizeof(c.avatarProfile));
    c.avatarFps = doc["avatar"]["fps"] | 24;
    c.strobeBpm = doc["strobe"]["bpm"] | 140;
    c.strobePattern = doc["strobe"]["pattern"] | 1;
    c.batCalFull = doc["battery"]["calFull"] | 4200.0f;
    c.batCalEmpty = doc["battery"]["calEmpty"] | 3300.0f;
    c.batScale = doc["battery"]["scale"] | 1.0f;
    c.calibrated = doc["system"]["calibrated"] | false;
}

bool StorageManager::begin() {
    const char* env = getenv("GUITAROS_SIM_FS");
    simRoot_ = env && env[0] ? fs2::path(env) : fs2::path("simfs");
    g_simFsRoot = simRoot_.string();
    mountPoint_ = "/fs";
    sdOK_ = false;
    std::error_code ec;
    fs2::create_directories(simRoot_, ec);

    static const char* dirs[] = {
        DIR_MUSIC, DIR_SAMPLES, DIR_DRUMS, DIR_AVATARS "/h_kitty",
        DIR_SYSTEM, DIR_WWW, "/themes/liquid_chrome"
    };
    for (const char* d : dirs) {
        std::error_code e2;
        fs2::create_directories(hostPath(d), e2);
    }

    if (!exists(path(FILE_CONFIG))) {
        SysConfig def;
        simDefaultConfig(def);
        cfg_ = def;
        writeStringToFile(path(FILE_CONFIG), cfgToJson(def));
    }
    if (!exists(path("/system/setlist.json"))) {
        writeStringToFile(path("/system/setlist.json"),
            "{\"songs\":["
            "{\"name\":\"SIM DEMO SONG\",\"tuning\":1,\"bpm\":140,\"ledMode\":2,\"ledBright\":100,\"track\":\"\"}]}");
    }
    if (!exists(path(FILE_RECORDS))) {
        writeStringToFile(path(FILE_RECORDS),
            "{\"avatar_best\":0,\"runner_best\":0,\"rhythm_best\":0,\"difficulty\":1}");
    }
    if (!exists(path(FILE_LOGS))) writeStringToFile(path(FILE_LOGS), "");
    if (!exists(path("/themes/liquid_chrome/theme.json"))) {
        writeStringToFile(path("/themes/liquid_chrome/theme.json"),
            "{\"name\":\"Liquid Chrome\",\"colors\":{\"background\":\"#000000\",\"card\":\"#1a1a1a\","
            "\"text\":\"#ffffff\",\"dim\":\"#a0a0a0\",\"accent\":\"#c0c0c0\",\"accent2\":\"#e0e0e0\","
            "\"warning\":\"#ffffff\"}}");
    }
    if (!exists(path(FILE_INDEX))) {
        writeStringToFile(path(FILE_INDEX), String(INDEX_HTML));
    }

    loadConfigNow();
    log(String("sim boot GuitarOS Chrome v") + GUITAROS_VERSION);
    return true;
}

bool StorageManager::remount() { return true; }

void StorageManager::healthCheck() {}   /* setOnSdChange is inline in the header */
bool StorageManager::removeFromFallback(const String&) { return false; }

bool StorageManager::listDir(const String& absPath, std::vector<DirEntry>& out) {
    out.clear();
    fs2::path dir = hostPath(absPath);
    std::error_code ec;
    if (!fs2::exists(dir, ec)) return false;
    for (auto& e : fs2::directory_iterator(dir, ec)) {
        DirEntry d;
        d.name = e.path().filename().string();
        d.isDir = e.is_directory(ec);
        d.size = d.isDir ? 0 : (uint32_t)e.file_size(ec);
        out.push_back(d);
    }
    std::sort(out.begin(), out.end(), [](const DirEntry& a, const DirEntry& b) {
        if (a.isDir != b.isDir) return a.isDir;
        return a.name < b.name;
    });
    return true;
}

bool StorageManager::mkdirs(const String& absPath) {
    std::error_code ec;
    fs2::create_directories(hostPath(absPath), ec);
    return !ec;
}

bool StorageManager::exists(const String& absPath) {
    std::error_code ec;
    return fs2::exists(hostPath(absPath), ec);
}

bool StorageManager::readFileToString(const String& absPath, String& out) {
    std::ifstream f(hostPath(absPath), std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = String(ss.str());
    return true;
}

bool StorageManager::writeStringToFile(const String& absPath, const String& data) {
    std::ofstream f(hostPath(absPath), std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << data.std();
    return (bool)f;
}

SysConfig StorageManager::getConfig() { return cfg_; }

bool StorageManager::updateConfig(const SysConfig& cfg) {
    cfg_ = cfg;
    return writeStringToFile(path(FILE_CONFIG), cfgToJson(cfg));
}

bool StorageManager::loadConfigNow() {
    String data;
    if (!readFileToString(path(FILE_CONFIG), data)) return false;
    JsonDocument doc;
    if (deserializeJson(doc, data)) return false;
    SysConfig c;
    cfgFromJson(doc, c);
    cfg_ = c;
    return true;
}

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
    String out;
    serializeJson(doc, out);
    return writeStringToFile(path(FILE_SCORE), out);
}

void StorageManager::log(const String& line) {
    String p = path(FILE_LOGS);
    std::ofstream f(hostPath(p), std::ios::app);
    if (f) f << millis() << " " << line.std() << "\n";
}

void StorageManager::info(uint64_t* total, uint64_t* used, bool* sd) {
    std::error_code ec;
    auto sp = fs2::space(simRoot_, ec);
    if (total) *total = ec ? 64ull * 1024 * 1024 : sp.capacity;
    if (used) *used = ec ? 0 : (sp.capacity - sp.available);
    if (sd) *sd = false;
}

String StorageManager::randomSample() {
    std::vector<DirEntry> files;
    listDir(path(DIR_SAMPLES), files);
    std::vector<String> ok;
    for (auto& e : files) {
        if (e.isDir) continue;
        String lo = e.name;
        lo.toLowerCase();
        if (lo.endsWith(".wav") || lo.endsWith(".mp3")) ok.push_back(e.name);
    }
    if (ok.empty()) return "";
    int i = esp_random() % ok.size();
    return path(DIR_SAMPLES) + "/" + ok[i];
}
