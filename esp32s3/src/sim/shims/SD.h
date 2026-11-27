#pragma once
#include "FS.h"
#include "SPI.h"
class SDFS : public fs::SDFS {
public:
    bool begin(int cs, SPIClass& bus, uint32_t freq, const char* mount, int max, bool fmt) {
        (void)cs; (void)bus; (void)freq; (void)mount; (void)max; (void)fmt;
        return false;
    }
    void end() {}
};
extern SDFS SD;
