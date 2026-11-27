#pragma once
#include "FS.h"
class LittleFSClass : public fs::SDFS {
public:
    bool begin(bool fmt, const char* mount) { (void)fmt; (void)mount; return false; }
    void end() {}
};
extern LittleFSClass LittleFS;
