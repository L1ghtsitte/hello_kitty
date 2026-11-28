/** Simulator shim implementations (host side of Arduino.h / esp_heap_caps.h). */
#include "Arduino.h"
#include "esp_heap_caps.h"
#include "Wire.h"
#include "SD.h"
#include "LittleFS.h"
#include "WiFi.h"
#include "FS.h"
#include <chrono>
#include <thread>
#include <random>
#include <filesystem>
#include <execinfo.h>

static auto t0_ = std::chrono::steady_clock::now();

uint32_t millis() {
    auto d = std::chrono::steady_clock::now() - t0_;
    return (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(d).count();
}
uint32_t micros() {
    auto d = std::chrono::steady_clock::now() - t0_;
    return (uint32_t)std::chrono::duration_cast<std::chrono::microseconds>(d).count();
}
void delay(uint32_t ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}
void delayMicroseconds(uint32_t us) {
    std::this_thread::sleep_for(std::chrono::microseconds(us));
}

void pinMode(int, int) {}
int digitalRead(int) { return HIGH; }
void digitalWrite(int, int) {}
int analogRead(int) { return 2048; }
int analogReadMilliVolts(int) { return 1650; }
void analogReadResolution(int) {}
void analogSetAttenuation(int) {}
void analogSetPinAttenuation(int, int) {}
void ledcSetup(int, int, int) {}
void ledcAttachPin(int, int) {}
void ledcWrite(int, int) {}

uint32_t esp_random() {
    static std::mt19937 rng((unsigned)micros());
    return rng();
}

void* heap_caps_malloc(size_t size, uint32_t) { return malloc(size); }
void* heap_caps_calloc(size_t n, size_t size, uint32_t) { return calloc(n, size); }
void* heap_caps_realloc(void* p, size_t size, uint32_t) { return realloc(p, size); }
void heap_caps_free(void* p) { free(p); }
size_t heap_caps_get_free_size(uint32_t caps) {
    return caps & MALLOC_CAP_SPIRAM ? 8u * 1024u * 1024u : 2u * 1024u * 1024u;
}
size_t heap_caps_get_total_size(uint32_t caps) {
    return caps & MALLOC_CAP_SPIRAM ? 8u * 1024u * 1024u : 2u * 1024u * 1024u;
}

uint32_t EspClass::getFreeHeap() { return 180 * 1024; }
uint64_t EspClass::getEfuseMac() { return 0xA1B2C3D4ULL; }
void EspClass::restart() {
    printf("[sim] ESP.restart() -> exiting\n");
    exit(0);
}

std::string g_simFsRoot = "simfs";

/* ---------------- host-backed fs::File / fs::FS ---------------- */
namespace fs {

File::File(const std::string& host, const char* mode, bool dir)
    : hostPath_(host), dir_(dir) {
    size_t slash = hostPath_.find_last_of('/');
    name_ = slash == std::string::npos ? hostPath_ : hostPath_.substr(slash + 1);
    if (dir) {
        ok_ = false;
        return;
    }
    f_ = std::make_shared<std::fstream>();
    std::ios::openmode m = std::ios::binary;
    if (mode && mode[0] == 'w') m |= std::ios::out | std::ios::trunc;
    else m |= std::ios::in;
    f_->open(hostPath_, m);
    ok_ = (bool)*f_;
}

size_t File::read(void* buf, size_t len) {
    if (!f_ || !f_->is_open()) return 0;
    f_->read((char*)buf, len);
    return (size_t)f_->gcount();
}

size_t File::write(const void* buf, size_t len) {
    if (!f_ || !f_->is_open()) return 0;
    f_->write((const char*)buf, len);
    return f_->good() ? len : 0;
}

bool File::seek(uint32_t pos, int mode) {
    if (!f_ || !f_->is_open()) return false;
    if (mode == SeekSet) f_->seekg(pos, std::ios::beg), f_->seekp(pos, std::ios::beg);
    else if (mode == SeekCur) f_->seekg(0, std::ios::cur), f_->seekp(0, std::ios::cur);
    else f_->seekg(0, std::ios::end), f_->seekp(0, std::ios::end);
    return true;
}

uint32_t File::position() {
    if (!f_ || !f_->is_open()) return 0;
    return (uint32_t)f_->tellg();
}

uint32_t File::size() {
    if (!f_ || !f_->is_open()) return 0;
    auto cur = f_->tellg();
    f_->seekg(0, std::ios::end);
    uint32_t sz = (uint32_t)f_->tellg();
    f_->seekg(cur, std::ios::beg);
    return sz;
}

int File::available() {
    if (!f_ || !f_->is_open()) return 0;
    return (int)(size() - position());
}

void File::close() {
    if (f_ && f_->is_open()) f_->close();
    ok_ = false;
}

File FS::open(const String& path, const char* mode) {
    std::string p = simNormalize(path.std());
    std::string host = g_simFsRoot + (p.empty() || p[0] != '/' ? "/" : "") + p;
    return File(host, mode);
}

File FS::open(const char* path, const char* mode) {
    std::string p = path ? simNormalize(path) : "";
    std::string host = g_simFsRoot + (p.empty() || p[0] != '/' ? "/" : "") + p;
    return File(host, mode);
}

bool FS::exists(const String& path) const {
    std::error_code ec;
    return std::filesystem::exists(g_simFsRoot + simNormalize(path.std()), ec);
}

}  // namespace fs

EspClass ESP;
SerialClass Serial;
TwoWire Wire;
SDFS SD;
LittleFSClass LittleFS;
WiFiClass WiFi;
