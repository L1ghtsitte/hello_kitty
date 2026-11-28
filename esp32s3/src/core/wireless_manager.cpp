#include "wireless_manager.h"
#include "storage_manager.h"
#include "config.h"
#include "ble_controller.h"
#include "ota_updater.h"
#include "audio_engine.h"
#include "controls.h"
#include "led_fx.h"
#include "battery_monitor.h"
#include "espnow_audio.h"
#include "ui_desktop.h"
#include <ArduinoOTA.h>
#include <Update.h>
#include <ArduinoJson.h>
#include <vector>

WirelessManager wireless;
static WirelessManager* wmInstance = nullptr;

String WirelessManager::ipString() const {
    if (mode_ == 1 && connected_) return WiFi.localIP().toString();
    if (mode_ == 0) return WiFi.softAPIP().toString();
    return "-";
}

void WirelessManager::startAP() {
    mode_ = 0;
    SysConfig c = storage.getConfig();
    WiFi.mode(WIFI_AP);
    WiFi.softAP(c.apSsid[0] ? c.apSsid : "Gutaria", c.apPass[0] ? c.apPass : "kittymetal");
    connected_ = true;
}

void WirelessManager::startSTA() {
    mode_ = 1;
    SysConfig c = storage.getConfig();
    WiFi.mode(WIFI_STA);
    WiFi.begin(c.staSsid, c.staPass);
    connected_ = false;
}

void WirelessManager::setWiFiMode(uint8_t mode) {
    if (mode > 2) mode = 2;
    server_.close();
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    mode_ = mode;
    if (mode == 0) startAP();
    if (mode == 1) startSTA();
    if (mode != 2) {
        setupRoutes();
        server_.begin();
    }
}

void WirelessManager::setBLE(bool enabled) {
    bleCtrl.setBLE(enabled);
    bleEnabled_ = bleCtrl.bleEnabled();
}

void WirelessManager::sendBleMidi(uint8_t status, uint8_t data1, uint8_t data2) {
    if (status == 0x90) bleCtrl.sendNoteOn(data1, data2);
    else if (status == 0x80) bleCtrl.sendNoteOff(data1);
    else bleCtrl.sendCC(data1, data2);
}

void WirelessManager::handleRoot() {
    if (!wmInstance) return;
    String path = storage.path(FILE_INDEX);
    if (storage.exists(path)) {
        String html;
        storage.readFileToString(path, html);
        wmInstance->server_.send(200, "text/html", html);
    } else {
        wmInstance->server_.send(200, "text/html", "GuitarOS web manager");
    }
}

void WirelessManager::handleStatus() {
    if (!wmInstance) return;
    SysConfig c = storage.getConfig();
    String json;
    json.reserve(512);
    json = "{\"host\":\"guitaros.local\",\"sd\":";
    json += storage.isSD() ? "true" : "false";
    json += ",\"wifiMode\":" + String(wmInstance->mode_);
    json += ",\"ip\":\"" + wmInstance->ipString() + "\"";
    json += ",\"ble\":" + String(wmInstance->bleEnabled_ ? "true" : "false");
    json += ",\"avatar\":\"" + String(c.avatarProfile) + "\"}";
    wmInstance->server_.send(200, "application/json", json);
}

void WirelessManager::handleFiles() {
    if (!wmInstance) return;
    String dir = wmInstance->server_.arg("dir");
    if (dir.length() == 0) dir = String(SD_MOUNT);
    std::vector<DirEntry> entries;
    storage.listDir(dir, entries);
    String json = "[";
    for (size_t i = 0; i < entries.size(); i++) {
        if (i) json += ',';
        json += "{\"name\":\"" + entries[i].name + "\",\"dir\":";
        json += entries[i].isDir ? "true" : "false";
        json += ",\"size\":" + String(entries[i].size) + "}";
    }
    json += ']';
    wmInstance->server_.send(200, "application/json", json);
}

void WirelessManager::handleDelete() {
    if (!wmInstance) return;
    String rel = wmInstance->server_.arg("path");
    if (rel.length() == 0) { wmInstance->server_.send(400, "text/plain", "missing path"); return; }
    String p = rel.startsWith("/") ? storage.path(rel.c_str()) : storage.path(("/" + rel).c_str());
    bool ok = false;
    storage.lock();
    ok = storage.fs().remove(p);
    storage.unlock();
    wmInstance->server_.send(ok ? 200 : 404, "text/plain", ok ? "deleted" : "not found");
}

void WirelessManager::handleNotFound() {
    if (!wmInstance) return;
    wmInstance->server_.send(404, "text/plain", "GuitarOS: not found");
}

void WirelessManager::uploadHandler() {
    if (!wmInstance) return;
    HTTPUpload& up = wmInstance->httpServer().upload();
    if (up.status == UPLOAD_FILE_START) {
        String dir = wmInstance->server_.arg("dir");
        if (dir.length() == 0) dir = String(DIR_MUSIC);
        if (!dir.startsWith("/sd") && !dir.startsWith("/fs")) dir = storage.path(dir);
        storage.mkdirs(dir);
        String path = dir + "/" + up.filename;
        storage.lock();
        wmInstance->uploadFile_ = storage.fs().open(path, "w");
        storage.unlock();
        storage.log("web upload: " + path);
    } else if (up.status == UPLOAD_FILE_WRITE) {
        if (wmInstance->uploadFile_) {
            storage.lock();
            wmInstance->uploadFile_.write(up.buf, up.currentSize);
            storage.unlock();
        }
    } else if (up.status == UPLOAD_FILE_END) {
        if (wmInstance->uploadFile_) {
            storage.lock();
            wmInstance->uploadFile_.close();
            storage.unlock();
        }
        wmInstance->server_.send(200, "text/plain", "uploaded");
    }
}

String WirelessManager::stateJson() const {
    SysConfig c = storage.getConfig();
    String j;
    j.reserve(384);
    j = "{\"bat\":" + String(battery.percent()) +
        ",\"mv\":" + String((int)(battery.volts() * 1000)) +
        ",\"eco\":" + String(battery.eco() ? 1 : 0) +
        ",\"playing\":" + String(audio.musicPlaying() ? 1 : 0) +
        ",\"pos\":" + String(audio.musicPosMs()) +
        ",\"len\":" + String(audio.musicLenMs()) +
        ",\"master\":" + String(c.masterVol, 2) +
        ",\"bright\":" + String(c.brightness) +
        ",\"bpm\":" + String(c.strobeBpm) +
        ",\"ledMode\":" + String(c.ledMode) +
        ",\"ledBright\":" + String(c.ledBrightness) +
        ",\"latch\":" + String(controls.killLatched() ? 1 : 0) +
        ",\"strobe\":" + String(ui::strobeRunning() ? 1 : 0) +
        ",\"espnow\":" + String(espnow.enabled() ? 1 : 0) +
        ",\"sd\":" + String(storage.isSD() ? 1 : 0) +
        ",\"title\":\"" + audio.musicTitle() + "\"}";
    return j;
}

void WirelessManager::wsEvent(uint8_t num, int type, uint8_t* payload, size_t len) {
    if (type != WStype_TEXT) return;
    JsonDocument doc;
    if (deserializeJson(doc, payload, len)) return;

    if (!doc["vol"].isNull()) {
        float m = doc["vol"];
        if (m < 0) m = 0;
        if (m > 1) m = 1;
        SysConfig c = storage.getConfig();
        c.masterVol = m;
        audio.setVolumes(m, c.musicVol, c.sfxVol, c.synthVol);
        storage.updateConfig(c);
    }
    if (!doc["bright"].isNull()) {
        ui::requestBrightness(doc["bright"] | 200);
    }
    if (!doc["bpm"].isNull()) {
        SysConfig c = storage.getConfig();
        c.strobeBpm = doc["bpm"] | 140;
        storage.updateConfig(c);
    }
    if (!doc["ks"].isNull()) {
        const char* ks = doc["ks"] | "";
        if (!strcmp(ks, "mute")) controls.setLatch(true);
        else if (!strcmp(ks, "live")) { controls.setLatch(false); ui::requestStrobe(false); }
        else if (!strcmp(ks, "strobe")) { controls.setLatch(false); ui::requestStrobe(true); }
    }
    if (!doc["strobe"].isNull()) {
        ui::requestStrobe(doc["strobe"] | 0);
    }
    if (!doc["ledMode"].isNull()) {
        SysConfig c = storage.getConfig();
        c.ledMode = doc["ledMode"] | 1;
        led.setMode(c.ledMode % 7);
        storage.updateConfig(c);
    }
    if (!doc["ledBright"].isNull()) {
        SysConfig c = storage.getConfig();
        c.ledBrightness = doc["ledBright"] | 80;
        led.applyConfig();
        storage.updateConfig(c);
    }
    if (!doc["espnow"].isNull()) {
        espnow.toggle(doc["espnow"] | 0);
        SysConfig c = storage.getConfig();
        c.espnowEnabled = espnow.enabled();
        storage.updateConfig(c);
    }
}

void WirelessManager::wsEventStatic(uint8_t num, int type, uint8_t* payload, size_t len) {
    if (wmInstance) wmInstance->wsEvent(num, type, payload, len);
}

void WirelessManager::wsBroadcastState() {
    String st = stateJson();
    ws_.broadcastTXT(st);
}

/* REST fallback for clients without WebSocket: same command pipeline */
static void handleCmd() {
    if (!wmInstance) return;
    if (!wmInstance->httpServer().hasArg("plain")) {
        wmInstance->httpServer().send(400, "application/json", "{}");
        return;
    }
    String body = wmInstance->httpServer().arg("plain");
    wmInstance->wsEvent(0, WStype_TEXT, (uint8_t*)body.c_str(), body.length());
    String st = wmInstance->stateJson();
    wmInstance->httpServer().send(200, "application/json", st);
}

static void handleSetlistGet() {
    if (!wmInstance) return;
    String data;
    if (!storage.readFileToString(storage.path("/system/setlist.json"), data))
        data = "{\"songs\":[]}";
    wmInstance->httpServer().send(200, "application/json", data);
}

static void handleSetlistPost() {
    if (!wmInstance) return;
    if (!wmInstance->httpServer().hasArg("plain")) {
        wmInstance->httpServer().send(400, "text/plain", "missing body");
        return;
    }
    String body = wmInstance->httpServer().arg("plain");
    JsonDocument doc;
    if (deserializeJson(doc, body) || !doc["songs"].is<JsonArray>()) {
        wmInstance->httpServer().send(400, "text/plain", "bad json");
        return;
    }
    storage.writeStringToFile(storage.path("/system/setlist.json"), body);
    storage.log("setlist updated via web");
    wmInstance->httpServer().send(200, "text/plain", "saved");
}

/* firmware.bin streaming into the second OTA partition */
static void fwUploadHandler() {
    HTTPUpload& up = wmInstance->httpServer().upload();
    if (up.status == UPLOAD_FILE_START) {
        storage.log(String("OTA upload: ") + up.filename);
        ota::beginChunk();
    } else if (up.status == UPLOAD_FILE_WRITE) {
        ota::writeChunk(up.buf, up.currentSize);
    } else if (up.status == UPLOAD_FILE_END) {
        ota::endUpload();
    }
}

static void handleFirmwarePost() {
    if (ota::readyToReboot()) {
        String r = "{\"ok\":true,\"bytes\":" + String(ota::writtenBytes()) + "}";
        wmInstance->httpServer().send(200, "application/json", r);
        storage.log("OTA reboot");
        delay(600);
        ESP.restart();
    } else {
        String r = "{\"ok\":false,\"err\":\"flash failed\"}";
        wmInstance->httpServer().send(500, "application/json", r);
    }
}

static void handleState() {
    if (!wmInstance) return;
    String st = wmInstance->stateJson();
    wmInstance->httpServer().send(200, "application/json", st);
}

void WirelessManager::setupRoutes() {
    server_.on("/", HTTP_GET, handleRoot);
    server_.on("/api/status", HTTP_GET, handleStatus);
    server_.on("/api/state", HTTP_GET, handleState);
    server_.on("/api/cmd", HTTP_POST, handleCmd);
    httpServer().on("/api/firmware", HTTP_POST, handleFirmwarePost, fwUploadHandler);
    server_.on("/api/setlist", HTTP_GET, handleSetlistGet);
    server_.on("/api/setlist", HTTP_POST, handleSetlistPost);
    server_.on("/api/files", HTTP_GET, handleFiles);
    server_.on("/api/delete", HTTP_POST, handleDelete);
    server_.on("/upload", HTTP_POST, []() {}, uploadHandler);
    server_.onNotFound(handleNotFound);
    ws_.begin();
    ws_.onEvent(wsEventStatic);
}

bool WirelessManager::begin() {
    wmInstance = this;
    SysConfig c = storage.getConfig();
    if (c.wifiMode == 0) startAP();
    else if (c.wifiMode == 1) startSTA();
    else { mode_ = 2; WiFi.mode(WIFI_OFF); }

    if (mode_ != 2) {
        setupRoutes();
        server_.begin();
    }

    ArduinoOTA.setHostname("gutaria");
    ArduinoOTA.setPassword("gutaria");
    ArduinoOTA.begin();
    bleCtrl.begin();                 /* starts NimBLE per config role */
    bleEnabled_ = c.btEnabled;
    return true;
}

void WirelessManager::loop() {
    if (mode_ == 1 && !connected_ && WiFi.status() == WL_CONNECTED) connected_ = true;
    if (mode_ == 1 && connected_ && WiFi.status() != WL_CONNECTED) connected_ = false;
    if (mode_ != 2) {
        server_.handleClient();
        ws_.loop();
        if (millis() - lastWsBroadcast_ > 500) {
            lastWsBroadcast_ = millis();
            wsBroadcastState();
        }
    }
    ArduinoOTA.handle();
}
