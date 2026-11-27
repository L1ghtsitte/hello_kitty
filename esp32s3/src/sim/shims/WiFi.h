#pragma once
#include "Arduino.h"
#define WIFI_MODE_NULL 0
#define WIFI_AP 1
#define WIFI_STA 2
#define WIFI_OFF 3
#define WL_CONNECTED 3
#define WL_IDLE_STATUS 0
class IPAddress {
public:
    IPAddress() {}
    String toString() const { return String("192.168.4.1"); }
};
class WiFiClass {
public:
    void mode(int m) { (void)m; }
    bool softAP(const char* ssid, const char* pass) { (void)ssid; (void)pass; return true; }
    void begin(const char* ssid, const char* pass) { (void)ssid; (void)pass; }
    int status() { return WL_CONNECTED; }
    IPAddress localIP() { return IPAddress(); }
    IPAddress softAPIP() { return IPAddress(); }
    bool disconnect(bool w) { (void)w; return true; }
};
extern WiFiClass WiFi;
