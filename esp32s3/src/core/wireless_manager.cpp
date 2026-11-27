#include "wireless_manager.h"
#include "storage_manager.h"
#include "config.h"
#include <ArduinoOTA.h>
#include <Update.h>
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

void WirelessManager::startBLE() {
    if (bleEnabled_) return;
    NimBLEDevice::init("Gutaria MIDI");
    NimBLEServer* bleServer = NimBLEDevice::createServer();
    bleServer->setCallbacks(nullptr);
    NimBLEService* svc = bleServer->createService(BLE_UUID_APP_SVC);
    appChar_ = svc->createCharacteristic(BLE_UUID_APP_CH,
        NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::NOTIFY);
    NimBLEService* midi = bleServer->createService(BLE_UUID_MIDI_SVC);
    midiChar_ = midi->createCharacteristic(BLE_UUID_MIDI_CH,
        NIMBLE_PROPERTY::NOTIFY | NIMBLE_PROPERTY::READ);
    svc->start(); midi->start();
    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    adv->addServiceUUID(BLE_UUID_APP_SVC);
    adv->addServiceUUID(BLE_UUID_MIDI_SVC);
    adv->setName("Gutaria");
    adv->start();
    bleEnabled_ = true;
}

void WirelessManager::stopBLE() {
    if (!bleEnabled_) return;
    NimBLEDevice::deinit(true);
    midiChar_ = nullptr; appChar_ = nullptr;
    bleEnabled_ = false;
}

void WirelessManager::setBLE(bool enabled) {
    enabled ? startBLE() : stopBLE();
}

void WirelessManager::sendBleMidi(uint8_t status, uint8_t data1, uint8_t data2) {
    if (!bleEnabled_ || !midiChar_) return;
    uint8_t packet[5] = {0x80, 0x80, status, data1, data2};
    midiChar_->setValue(packet, sizeof(packet));
    midiChar_->notify();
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
    HTTPUpload& up = wmInstance->server_.upload();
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

void WirelessManager::setupRoutes() {
    server_.on("/", HTTP_GET, handleRoot);
    server_.on("/api/status", HTTP_GET, handleStatus);
    server_.on("/api/files", HTTP_GET, handleFiles);
    server_.on("/api/delete", HTTP_POST, handleDelete);
    server_.on("/upload", HTTP_POST, []() {}, uploadHandler);
    server_.onNotFound(handleNotFound);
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
    if (c.btEnabled) startBLE();
    return true;
}

void WirelessManager::loop() {
    if (mode_ == 1 && !connected_ && WiFi.status() == WL_CONNECTED) connected_ = true;
    if (mode_ == 1 && connected_ && WiFi.status() != WL_CONNECTED) connected_ = false;
    if (mode_ != 2) server_.handleClient();
    ArduinoOTA.handle();
}
