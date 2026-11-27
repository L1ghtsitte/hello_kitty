/**
 * Simulator shim: minimal Arduino core API for the SDL2 desktop build.
 * The real firmware env never sees this directory.
 */
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <chrono>
#include <functional>
#include <thread>
#include <vector>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h" 

#define IRAM_ATTR
#define PROGMEM

typedef uint8_t byte;
typedef bool boolean;
typedef void hw_timer_t;

/* ---------------- time ---------------- */
uint32_t millis();
uint32_t micros();
void delay(uint32_t ms);
void delayMicroseconds(uint32_t us);

/* ---------------- pins / pwm (no-ops) ---------------- */
#define INPUT 0x01
#define OUTPUT 0x03
#define INPUT_PULLUP 0x05
#define LOW 0
#define HIGH 1
void pinMode(int pin, int mode);
int digitalRead(int pin);
void digitalWrite(int pin, int val);
int analogRead(int pin);
int analogReadMilliVolts(int pin);
void analogReadResolution(int bits);
void analogSetAttenuation(int att);
void analogSetPinAttenuation(int pin, int att);
#define ADC_11db 3
void ledcSetup(int ch, int freq, int bits);
void ledcAttachPin(int pin, int ch);
void ledcWrite(int ch, int duty);

uint32_t esp_random();

/* ---------------- heap ---------------- */
#define MALLOC_CAP_SPIRAM (1 << 2)
#define MALLOC_CAP_8BIT (1 << 0)
#define MALLOC_CAP_INTERNAL (1 << 1)
void* heap_caps_malloc(size_t size, uint32_t caps);
void* heap_caps_calloc(size_t n, size_t size, uint32_t caps);
void* heap_caps_realloc(void* p, size_t size, uint32_t caps);
void heap_caps_free(void* p);
size_t heap_caps_get_free_size(uint32_t caps);
size_t heap_caps_get_total_size(uint32_t caps);

/* ---------------- ESP object ---------------- */
class EspClass {
public:
    uint32_t getFreeHeap();
    uint64_t getEfuseMac();
    void restart();   /* ends the simulator process */
};
extern EspClass ESP;

/* ---------------- Serial ---------------- */
class SerialClass {
public:
    void begin(unsigned long) {}
    void print(const char* s) { ::fputs(s ? s : "", stdout); }
    void print(const std::string& s) { ::fputs(s.c_str(), stdout); }
    void println(const char* s = "") { ::printf("%s\n", s ? s : ""); }
    void println(const std::string& s) { ::printf("%s\n", s.c_str()); }
    void println(int v) { ::printf("%d\n", v); }
    template <typename... A>
    void printf(const char* f, A... a) { ::printf(f, a...); }
};
extern SerialClass Serial;

/* ---------------- Arduino String ---------------- */
class String {
public:
    String() {}
    String(const char* c) : s_(c ? c : "") {}
    String(const std::string& v) : s_(v) {}
    String(const String& o) = default;
    String(char c) : s_(1, c) {}
    explicit String(int v) { char b[24]; snprintf(b, sizeof(b), "%d", v); s_ = b; }
    explicit String(unsigned v) { char b[24]; snprintf(b, sizeof(b), "%u", v); s_ = b; }
    explicit String(long v) { char b[32]; snprintf(b, sizeof(b), "%ld", v); s_ = b; }
    explicit String(unsigned long v) { char b[32]; snprintf(b, sizeof(b), "%lu", v); s_ = b; }

    const char* c_str() const { return s_.c_str(); }
    unsigned length() const { return (unsigned)s_.size(); }
    bool isEmpty() const { return s_.empty(); }
    char operator[](int i) const { return (i >= 0 && i < (int)s_.size()) ? s_[i] : 0; }

    int indexOf(const String& sub) const { return (int)s_.find(sub.s_); }
    int indexOf(const String& sub, int from) const { return (int)s_.find(sub.s_, from); }
    int indexOf(char c) const { return (int)s_.find(c); }
    int lastIndexOf(const String& sub) const { return (int)s_.rfind(sub.s_); }
    int lastIndexOf(char c) const { return (int)s_.rfind(c); }

    String substring(int from) const { return String(s_.substr(from >= 0 ? from : 0)); }
    String substring(int from, int to) const {
        if (from < 0) from = 0;
        if (to < from) to = from;
        return String(s_.substr(from, to - from));
    }

    String& toLowerCase() {
        for (auto& c : s_) c = (char)tolower((unsigned char)c);
        return *this;
    }
    String& toUpperCase() {
        for (auto& c : s_) c = (char)toupper((unsigned char)c);
        return *this;
    }
    String& trim() {
        while (!s_.empty() && isspace((unsigned char)s_.front())) s_.erase(s_.begin());
        while (!s_.empty() && isspace((unsigned char)s_.back())) s_.pop_back();
        return *this;
    }
    void replace(const String& a, const String& b) {
        size_t pos = 0;
        while ((pos = s_.find(a.s_, pos)) != std::string::npos) {
            s_.replace(pos, a.s_.size(), b.s_);
            pos += b.s_.size();
        }
    }
    void remove(int idx, int count) { if (idx >= 0 && idx + count <= (int)s_.size()) s_.erase(idx, count); }

    bool startsWith(const String& p) const {
        return s_.size() >= p.s_.size() && s_.compare(0, p.s_.size(), p.s_) == 0;
    }
    bool endsWith(const String& p) const {
        return s_.size() >= p.s_.size() &&
               s_.compare(s_.size() - p.s_.size(), p.s_.size(), p.s_) == 0;
    }

    int toInt() const { return atoi(s_.c_str()); }
    float toFloat() const { return (float)atof(s_.c_str()); }

    String& operator=(const char* c) { s_ = c ? c : ""; return *this; }
    String& operator=(const String& o) { s_ = o.s_; return *this; }
    bool concat(const char* c) { s_ += (c ? c : ""); return true; }
    bool concat(const String& o) { s_ += o.s_; return true; }
    String& operator+=(const String& o) { s_ += o.s_; return *this; }
    String& operator+=(const char* c) { s_ += (c ? c : ""); return *this; }
    String& operator+=(char c) { s_ += c; return *this; }
    friend String operator+(const String& a, const String& b) { String r = a; r += b; return r; }
    friend String operator+(const String& a, const char* b) { String r = a; r += b; return r; }
    friend String operator+(const char* a, const String& b) { String r(a); r += b; return r; }
    friend String operator+(const String& a, char b) { String r = a; r += b; return r; }

    bool operator==(const String& o) const { return s_ == o.s_; }
    bool operator==(const char* c) const { return s_ == (c ? c : ""); }
    bool operator!=(const String& o) const { return s_ != o.s_; }
    bool operator!=(const char* c) const { return s_ != (c ? c : ""); }
    bool operator<(const String& o) const { return s_ < o.s_; }

    const std::string& std() const { return s_; }

private:
    std::string s_;
};
