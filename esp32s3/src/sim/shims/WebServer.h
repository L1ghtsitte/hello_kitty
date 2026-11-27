#pragma once
#include "Arduino.h"
#define HTTP_GET 0
#define HTTP_POST 1
#define UPLOAD_FILE_START 0
#define UPLOAD_FILE_WRITE 1
#define UPLOAD_FILE_END 2
struct HTTPUpload {
    String filename;
    int status = 0;
};
class WebServer {
public:
    typedef void (*THandlerFunction)();
    explicit WebServer(int port) { (void)port; }
    void on(const char* uri, int method, THandlerFunction fn) { (void)uri; (void)method; (void)fn; }
    void on(const char* uri, int method, THandlerFunction fn, THandlerFunction up) {
        (void)uri; (void)method; (void)fn; (void)up;
    }
    void onNotFound(THandlerFunction fn) { (void)fn; }
    void begin() {}
    void close() {}
    void handleClient() {}
    void send(int code, const char* type, const String& body) { (void)code; (void)type; (void)body; }
    String arg(const char* name) { (void)name; return String(); }
    HTTPUpload upload;
};
