#pragma once
#define FSPI 0
#define HSPI 1
class SPIClass {
public:
    explicit SPIClass(int bus = 0) { (void)bus; }
    void begin(int sck, int miso, int mosi, int cs) { (void)sck; (void)miso; (void)mosi; (void)cs; }
    void end() {}
};
