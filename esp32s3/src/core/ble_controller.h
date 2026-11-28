/**
 * BleController: turns the guitar into a wireless controller.
 *
 * Role 0 - BLE MIDI (MIDI over BLE, Apple/Android/Windows compatible):
 *   encoder rotation, knob click, footswitch and killswitch edges are
 *   published as Control Change, songs/presets as Program Change into a
 *   DAW (Neural DSP, AmpliTube, Bias FX...).
 *
 * Role 1 - BLE HID keyboard (media remote / tab reader):
 *   encoder rotation = Page Up / Page Down (flip tab pages),
 *   footswitch = Space (play/pause), knob click = Right arrow.
 *
 * Owns the NimBLE stack (the old wireless MIDI service moved here).
 */
#pragma once
#include <Arduino.h>
#include <atomic>

class BleController {
public:
    bool begin();                    /* start per config (role-aware) */
    bool setBLE(bool on);            /* bring the stack up / down */
    bool bleEnabled() const { return on_.load(); }

    void setRole(uint8_t r) { role_.store(r > 1 ? 1 : r); }
    uint8_t role() const { return role_.load(); }

    /* MIDI (role 0) */
    void sendCC(uint8_t cc, uint8_t val, uint8_t ch = 0);
    void sendPC(uint8_t prog, uint8_t ch = 0);
    void sendNoteOn(uint8_t note, uint8_t vel, uint8_t ch = 0);
    void sendNoteOff(uint8_t note, uint8_t ch = 0);

    /* HID (role 1) */
    void hidKey(uint8_t keycode);    /* tap: down, released next poll */
    void hidPageUp();
    void hidPageDown();
    void hidSpace();
    void hidArrowRight();

    /* control-surface translation, call from the main loop */
    void poll();

private:
    void stackStart();               /* init NimBLE per role */
    void stackStop();
    void midiSend(const uint8_t* msg, int len);
    void hidSend(uint8_t mod, uint8_t key);

    std::atomic<bool> on_{false};
    std::atomic<uint8_t> role_{0};

    void* server_ = nullptr;         /* NimBLEServer* */
    void* midiChar_ = nullptr;       /* MIDI-BLE data char */
    void* hidReport_ = nullptr;      /* HID input report char */

    /* control-surface edge state */
    int32_t encAccum_ = 0;
    int32_t encSeen_ = 0;
    int extSeen_ = 0;
    uint8_t latchSeen_ = 255;
    uint8_t strobeSeen_ = 255;
    uint8_t hidPending_ = 0;         /* key awaiting release */
    uint32_t hidReleaseAt_ = 0;
};

extern BleController bleCtrl;
