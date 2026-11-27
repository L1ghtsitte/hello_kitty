#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <NimBLEDevice.h>
#include <FS.h>

class WirelessManager {
public:
    bool begin();
    void loop();
    uint8_t wifiMode() const { return mode_; }
    bool wifiConnected() const { return connected_; }
    bool bleEnabled() const { return bleEnabled_; }
    IPAddress apIP() const { return WiFi.softAPIP(); }
    String ipString() const;
    void setWiFiMode(uint8_t mode);
    void setBLE(bool enabled);
    void sendBleMidi(uint8_t status, uint8_t data1, uint8_t data2);

private:
    static void uploadHandler();
    static void handleRoot();
    static void handleStatus();
    static void handleFiles();
    static void handleDelete();
    static void handleNotFound();

    WebServer server_{80};
    File uploadFile_;
    uint8_t mode_ = 0;
    bool connected_ = false;
    bool bleEnabled_ = false;
    NimBLECharacteristic* midiChar_ = nullptr;
    NimBLECharacteristic* appChar_ = nullptr;

    void startAP();
    void startSTA();
    void startBLE();
    void stopBLE();
    void setupRoutes();
};

extern WirelessManager wireless;
