/**
 * Hardware controls: EC11 encoder (quadrature ISR), encoder button,
 * external footswitch (GPIO2) and the PC817 killswitch opto (GPIO42)
 * with precise esp_timer pulses for the strobe effect.
 */
#pragma once
#include <Arduino.h>
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <esp_timer.h>

class Controls {
public:
    bool begin();

    /* encoder */
    int32_t takeEncoderSteps();          /* delta since last call */
    bool encoderPressed() const { return encBtnState_.load(); }
    bool encoderClick();                 /* consume a short click */
    uint32_t encoderHoldMs() const { return encBtnHold_.load(); }

    /* killswitch opto: true = guitar signal muted */
    void setKill(bool on);
    void pulseKill(uint32_t ms);         /* precise pulse, extends current one */
    bool killActive() const { return killActive_.load(); }
    bool killLatched() const { return killLatched_.load(); }
    void toggleLatch();
    void setLatch(bool on);

    /* external footswitch */
    bool extClick();                     /* consume a footswitch click */
    void setExtHandler(void (*fn)(bool latched)) { extHandler_ = fn; }
    /* game mode: the footswitch becomes a game action instead of
       toggling the killswitch latch (Arcade modes set this while open) */
    void setExtGameMode(bool g) { extGame_.store(g); }
    bool extGameMode() const { return extGame_.load(); }

private:
    static void IRAM_ATTR encISR();
    static void killTimerCb(void* arg);
    static void killTimerOnce(void* arg);

    TaskHandle_t task_ = nullptr;
    esp_timer_handle_t killTimer_ = nullptr;

    std::atomic<int32_t> steps_{0};
    std::atomic<bool> encBtnState_{false};
    std::atomic<uint32_t> encBtnHold_{0};
    std::atomic<int> encClicks_{0};
    int encClicksSeen_ = 0;

    std::atomic<bool> killActive_{false};
    std::atomic<bool> killLatched_{false};
    std::atomic<bool> extGame_{false};

    std::atomic<int> extClicks_{0};
    int extClicksSeen_ = 0;
    void (*extHandler_)(bool latched) = nullptr;

    friend void taskControls(void* arg);
};

extern Controls controls;

/* FreeRTOS task entry (created from main) */
void taskControls(void* arg);
