#pragma once
#include <stdint.h>
#include <stddef.h>
class TwoWire {
public:
    void begin(int sda, int scl, uint32_t freq) { (void)sda; (void)scl; (void)freq; }
    void beginTransmission(uint8_t addr) { (void)addr; }
    uint8_t endTransmission(bool stop = true) { (void)stop; return 2; }   /* no device */
    uint8_t requestFrom(int addr, int n) { (void)addr; (void)n; return 0; }
    size_t write(uint8_t v) { (void)v; return 1; }
    int read() { return -1; }
};
extern TwoWire Wire;
