#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#ifndef SIM_BUILD
#include <WebSocketsServer.h>
#endif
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
    void setBLE(bool enabled);   /* delegates to BleController */
    void sendBleMidi(uint8_t status, uint8_t data1, uint8_t data2);

    /* Live web studio: WebSocket control + state broadcast (port 81) */
#ifndef SIM_BUILD
    void wsBroadcastState();
    void wsEvent(uint8_t num, int type, uint8_t* payload, size_t len);
#endif
    String stateJson() const;
    WebServer& httpServer() { return server_; }

private:
    static void uploadHandler();
    static void handleRoot();
    static void handleStatus();
    static void handleFiles();
    static void handleDelete();
    static void handleNotFound();

    WebServer server_{80};
#ifndef SIM_BUILD
    WebSocketsServer ws_{81};
    uint32_t lastWsBroadcast_ = 0;
#endif
    File uploadFile_;
    uint8_t mode_ = 0;
    bool connected_ = false;
    bool bleEnabled_ = false;
    void startAP();
    void startSTA();
    void setupRoutes();
    static void wsEventStatic(uint8_t num, int type, uint8_t* payload, size_t len);
};

extern WirelessManager wireless;
