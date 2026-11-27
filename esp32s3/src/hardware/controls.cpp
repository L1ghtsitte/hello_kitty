#include "controls.h"
#include "config.h"

Controls controls;

/* Quadrature decode table: full 4-state Gray cycle, x4 resolution */
static const int8_t ENC_TBL[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

void IRAM_ATTR Controls::encISR() {
    static uint32_t state = 0;
    uint8_t a = (uint8_t)gpio_get_level((gpio_num_t)PIN_ENC_A);
    uint8_t b = (uint8_t)gpio_get_level((gpio_num_t)PIN_ENC_B);
    state = ((state << 2) | (a << 1) | b) & 0xF;
    int8_t d = ENC_TBL[state];
    if (d) controls.steps_.fetch_add(d);
}

void Controls::killTimerCb(void* arg) {
    /* periodic strobe pulse expiry: back to latched state */
    controls.setKill(controls.killLatched_.load());
}

void Controls::killTimerOnce(void* arg) {
    controls.setKill(controls.killLatched_.load());
}

bool Controls::begin() {
    pinMode(PIN_ENC_A, INPUT_PULLUP);
    pinMode(PIN_ENC_B, INPUT_PULLUP);
    pinMode(PIN_ENC_BTN, INPUT_PULLUP);
    pinMode(PIN_EXT_BTN, INPUT_PULLUP);

    attachInterrupt(digitalPinToInterrupt(PIN_ENC_A), encISR, CHANGE);
    attachInterrupt(digitalPinToInterrupt(PIN_ENC_B), encISR, CHANGE);

    /* killswitch opto defaults to pass-through (guitar plays) */
    pinMode(PIN_KILLSWITCH_OPTO, OUTPUT);
    digitalWrite(PIN_KILLSWITCH_OPTO, LOW);
    killActive_.store(false);
    killLatched_.store(false);

    esp_timer_create_args_t args = {};
    args.callback = &killTimerOnce;
    args.name = "killpulse";
    esp_timer_create(&args, &killTimer_);

    if (xTaskCreatePinnedToCore(taskControls, "ctl", TASK_STACK_CONTROLS, this,
                                2, &task_, 0) != pdPASS) return false;
    return true;
}

void Controls::setKill(bool on) {
    killActive_.store(on);
    digitalWrite(PIN_KILLSWITCH_OPTO, on ? HIGH : LOW);
}

void Controls::pulseKill(uint32_t ms) {
    setKill(true);
    esp_timer_stop(killTimer_);
    esp_timer_start_once(killTimer_, (uint64_t)ms * 1000);
}

void Controls::setLatch(bool on) {
    killLatched_.store(on);
    setKill(on);
}

void Controls::toggleLatch() {
    setLatch(!killLatched_.load());
}

int32_t Controls::takeEncoderSteps() {
    return steps_.exchange(0);
}

bool Controls::encoderClick() {
    int c = encClicks_.load();
    if (c != encClicksSeen_) {
        encClicksSeen_ = c;
        return true;
    }
    return false;
}

bool Controls::extClick() {
    int c = extClicks_.load();
    if (c != extClicksSeen_) {
        extClicksSeen_ = c;
        return true;
    }
    return false;
}

void taskControls(void* arg) {
    Controls* c = (Controls*)arg;

    bool encPrev = false;
    uint32_t encDownMs = 0;
    uint32_t encDebMs = 0;
    bool extPrev = false;
    uint32_t extDebMs = 0;

    for (;;) {
        uint32_t now = millis();

        /* encoder button with 30 ms debounce, click/hold split at 400 ms */
        bool raw = digitalRead(PIN_ENC_BTN) == LOW;
        if (raw != encPrev && (now - encDebMs) > 30) {
            encDebMs = now;
            encPrev = raw;
            if (raw) {
                encDownMs = now;
                c->encBtnState_.store(true);
            } else {
                c->encBtnState_.store(false);
                if (now - encDownMs < 400) c->encClicks_.fetch_add(1);
            }
        }
        if (c->encBtnState_.load()) {
            c->encBtnHold_.store(now - encDownMs);
        } else {
            c->encBtnHold_.store(0);
        }

        /* external footswitch: latch toggle, or a plain game action while
           an Arcade mode runs (games read extClick() themselves) */
        bool ext = digitalRead(PIN_EXT_BTN) == LOW;
        if (ext != extPrev && (now - extDebMs) > 30) {
            extDebMs = now;
            extPrev = ext;
            if (ext) {
                c->extClicks_.fetch_add(1);
                if (!c->extGame_.load()) {
                    c->toggleLatch();
                    if (c->extHandler_) c->extHandler_(c->killLatched_.load());
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
