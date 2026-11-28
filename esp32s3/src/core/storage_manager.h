/**
 * GuitarOS storage manager: SD card with automatic LittleFS fallback,
 * first-boot auto-deploy of the directory tree, config persistence,
 * logging and a global SD mutex.
 */
#pragma once
#include <Arduino.h>
#include <FS.h>
#include <SD.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <vector>
#include <functional>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "config.h"

struct DirEntry {
    String name;
    bool isDir;
    uint32_t size;
};

class StorageManager {
public:
    bool begin();
    bool isSD() const { return sdOK_; }
    const char* base() const { return mountPoint_; }
    fs::FS& fs() { return sdOK_ ? (fs::FS&)SD : (fs::FS&)LittleFS; }

    /* Full path for a project-relative path, e.g. "/music" -> "/sd/music" */
    String path(const char* rel) const { return String(mountPoint_) + rel; }
    String path(const String& rel) const { return String(mountPoint_) + rel; }

    /* Global SD/VFS mutex: wrap every non-trivial file access */
    void lock() { if (sdMutex_) xSemaphoreTake(sdMutex_, portMAX_DELAY); }
    void unlock() { if (sdMutex_) xSemaphoreGive(sdMutex_); }
    bool withSD(const std::function<bool()>& fn) { lock(); bool r = fn(); unlock(); return r; }

    bool listDir(const String& absPath, std::vector<DirEntry>& out);
    bool mkdirs(const String& absPath);
    bool exists(const String& absPath);
    bool readFileToString(const String& absPath, String& out);
    bool writeStringToFile(const String& absPath, const String& data);

    /* Runtime config (mutex protected) */
    SysConfig getConfig();
    bool updateConfig(const SysConfig& cfg);   /* writes config.json */
    bool loadConfigNow();                       /* re-read from disk */

    /* High score for the riff game */
    int loadScore(int def = 0);
    bool saveScore(int best);

    /* Boot/error log (rotated at 64 KB) */
    void log(const String& line);

    /* Storage info for settings/web */
    void info(uint64_t* total, uint64_t* used, bool* sd);
    bool remount();                              /* re-detect SD at runtime */

    /* Hot-swap: detects a card yanked by vibration and falls back to
       LittleFS without crashing; retries insertion every 10 s. Call
       from a safe task (main loop). */
    void healthCheck();
    /* notification fired on any SD presence change (true = SD mounted) */
    void setOnSdChange(void (*fn)(bool present)) { sdChangeCb_ = fn; }
    bool removeFromFallback(const String& rel);   /* delete a file from the LittleFS fallback */

    String randomSample();                       /* random file from /samples */

private:
    bool sdOK_ = false;
    bool fsOK_ = false;
    const char* mountPoint_ = FS_MOUNT;
    SPIClass sdSPI_{HSPI};
    SemaphoreHandle_t sdMutex_ = nullptr;
    SemaphoreHandle_t cfgMutex_ = nullptr;
    SysConfig cfg_;

    void doSdLost();
    void trySdRecovery();
    void (*sdChangeCb_)(bool present) = nullptr;
    uint32_t lastHealthMs_ = 0;
    uint32_t lastRecoveryMs_ = 0;
    uint8_t probeFails_ = 0;

    bool ensureTree();
    bool deployWWW();
    bool saveConfigFile();
    void configToJson(JsonDocument& doc);
    void configFromJson(JsonDocument& doc);
};

extern StorageManager storage;
