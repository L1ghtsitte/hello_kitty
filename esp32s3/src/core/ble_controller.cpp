#include "ble_controller.h"
#include "config.h"
#include "storage_manager.h"
#include "controls.h"
#include "ui_desktop.h"
#include <NimBLEDevice.h>

BleController bleCtrl;

/* ---------------- MIDI ---------------- */
void BleController::midiSend(const uint8_t* msg, int len) {
    if (!on_.load() || role_.load() != 0 || !midiChar_) return;
    uint32_t ts = millis();
    uint8_t pkt[3 + 3 * 4];
    int n = 0;
    pkt[n++] = 0x80 | ((ts >> 7) & 0x3F);          /* header: hi timestamp */
    for (int i = 0; i < len; i++) {
        pkt[n++] = 0x80 | (ts & 0x7F);             /* per-msg lo timestamp */
        pkt[n++] = msg[i];
    }
    ((NimBLECharacteristic*)midiChar_)->setValue(pkt, n);
    ((NimBLECharacteristic*)midiChar_)->notify();
}

void BleController::sendCC(uint8_t cc, uint8_t val, uint8_t ch) {
    uint8_t m[3] = {(uint8_t)(0xB0 | ch), cc, val};
    midiSend(m, 3);
}

void BleController::sendPC(uint8_t prog, uint8_t ch) {
    uint8_t m[2] = {(uint8_t)(0xC0 | ch), prog};
    midiSend(m, 2);
}

void BleController::sendNoteOn(uint8_t note, uint8_t vel, uint8_t ch) {
    uint8_t m[3] = {(uint8_t)(0x90 | ch), note, vel};
    midiSend(m, 3);
}

void BleController::sendNoteOff(uint8_t note, uint8_t ch) {
    uint8_t m[3] = {(uint8_t)(0x80 | ch), note, 0};
    midiSend(m, 3);
}

/* ---------------- HID ---------------- */
/* keyboard report: modifiers, reserved, k1..k6 */
static const uint8_t HID_REPORT_MAP[] = {
    0x05, 0x01,       /* Usage Page: Generic Desktop */
    0x09, 0x06,       /* Usage: Keyboard */
    0xA1, 0x01,       /* Collection: Application */
    0x05, 0x07,       /*   Usage Page: Key Codes */
    0x19, 0xE0, 0x29, 0xE7,
    0x15, 0x00, 0x25, 0x01,
    0x75, 0x01, 0x95, 0x08,
    0x81, 0x02,       /*   Input: modifiers bitmap */
    0x95, 0x01, 0x75, 0x08, 0x81, 0x01,   /*   Input: reserved byte */
    0x95, 0x06, 0x75, 0x08,
    0x15, 0x00, 0x25, 0x65,
    0x05, 0x07, 0x19, 0x00, 0x29, 0x65,
    0x81, 0x00,       /*   Input: key array */
    0x05, 0x08,       /*   Usage Page: LEDs */
    0x09, 0x01, 0x95, 0x01, 0x75, 0x01, 0x91, 0x02,   /* Output: LED bit */
    0x95, 0x07, 0x75, 0x01, 0x91, 0x01,               /* Output: LED padding */
    0xC0
};

void BleController::hidSend(uint8_t mod, uint8_t key) {
    if (!on_.load() || role_.load() != 1 || !hidReport_) return;
    uint8_t rpt[8] = {mod, 0, key, 0, 0, 0, 0, 0};
    ((NimBLECharacteristic*)hidReport_)->setValue(rpt, 8);
    ((NimBLECharacteristic*)hidReport_)->notify();
}

void BleController::hidKey(uint8_t keycode) {
    hidSend(0, keycode);
    hidPending_ = keycode;
    hidReleaseAt_ = millis() + 60;
}

void BleController::hidPageUp() { hidKey(0x4B); }
void BleController::hidPageDown() { hidKey(0x4E); }
void BleController::hidSpace() { hidKey(0x2C); }
void BleController::hidArrowRight() { hidKey(0x4F); }

/* ---------------- stack lifecycle ---------------- */
void BleController::stackStart() {
    uint8_t r = role_.load();
    SysConfig c = storage.getConfig();
    NimBLEDevice::init(c.btName[0] ? c.btName : "GuitarOS MIDI");

    NimBLEServer* server = NimBLEDevice::createServer();
    server_ = server;

    if (r == 0) {
        /* standard MIDI-over-BLE transport */
        NimBLEService* midi = server->createService(NimBLEUUID("03B80E5A-EDE8-4B33-A751-6CE34EC4C700"));
        midiChar_ = midi->createCharacteristic(
            NimBLEUUID("7772E5DB-386F-41E9-A56A-6CE34EC4C700"),
            NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE_NR | NIMBLE_PROPERTY::NOTIFY);
        midi->start();
        NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
        adv->reset();
        adv->addServiceUUID(NimBLEUUID("03B80E5A-EDE8-4B33-A751-6CE34EC4C700"));
        adv->setName(c.btName[0] ? c.btName : "GuitarOS MIDI");
        adv->start();
        storage.log("BLE MIDI stack up");
    } else {
        /* HID keyboard: media remote / tab page flipper */
        NimBLEService* hid = server->createService(NimBLEUUID((uint16_t)0x1812));
        NimBLECharacteristic* info = hid->createCharacteristic(
            NimBLEUUID((uint16_t)0x2A4A), NIMBLE_PROPERTY::READ);
        uint8_t hidInfo[4] = {0x01, 0x01, 0x00, 0x02};   /* bcd 1.1, no country, normally connectable */
        info->setValue(hidInfo, 4);

        NimBLECharacteristic* map = hid->createCharacteristic(
            NimBLEUUID((uint16_t)0x2A58), NIMBLE_PROPERTY::READ);
        map->setValue(HID_REPORT_MAP, sizeof(HID_REPORT_MAP));

        hid->createCharacteristic(NimBLEUUID((uint16_t)0x2A4C),
                                  NIMBLE_PROPERTY::WRITE_NR);   /* control point */

        NimBLECharacteristic* report = hid->createCharacteristic(
            NimBLEUUID((uint16_t)0x2A4D),
            NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
        NimBLEDescriptor* ref = report->createDescriptor(NimBLEUUID((uint16_t)0x2908),
                                                         NIMBLE_PROPERTY::READ);
        uint8_t reportRef[2] = {0x01, 0x01};   /* report id 1, input */
        ref->setValue(reportRef, 2);
        hidReport_ = report;

        NimBLECharacteristic* proto = hid->createCharacteristic(
            NimBLEUUID((uint16_t)0x2A4E),
            NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE_NR);
        uint8_t protoMode[1] = {0x01};         /* report protocol */
        proto->setValue(protoMode, 1);

        hid->start();
        NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
        adv->reset();
        adv->addServiceUUID(NimBLEUUID((uint16_t)0x1812));
        adv->setAppearance(961);               /* HID keyboard */
        adv->setName("GuitarOS HID");
        adv->start();
        NimBLEDevice::setSecurityAuth(true, true, true);
        NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
        storage.log("BLE HID stack up");
    }
}

void BleController::stackStop() {
    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    if (adv) adv->stop();
    NimBLEDevice::deinit(true);
    server_ = midiChar_ = hidReport_ = nullptr;
    on_.store(false);
}

bool BleController::setBLE(bool on) {
    if (on == on_.load()) return true;
    if (on) {
        stackStart();
        on_.store(true);
    } else {
        stackStop();
    }
    SysConfig c = storage.getConfig();
    c.btEnabled = on_.load();
    storage.updateConfig(c);
    return true;
}

bool BleController::begin() {
    SysConfig c = storage.getConfig();
    role_.store(c.bleRole > 1 ? 1 : c.bleRole);
    if (c.btEnabled) {
        stackStart();
        on_.store(true);
    }
    return true;
}

/* ---------------- control-surface translation ---------------- */
void BleController::poll() {
    if (!on_.load()) return;
    uint8_t r = role_.load();
    uint32_t now = millis();

    if (r == 0) {
        /* MIDI control surface */
        int32_t steps = controls.takeEncoderSteps();
        if (steps) {
            encAccum_ += steps;
            int32_t v = encAccum_;
            if (v > 127) { v = 127; encAccum_ = 127; }
            if (v < 0) { v = 0; encAccum_ = 0; }
            sendCC(20, (uint8_t)v);
        }
        if (controls.encoderClick()) sendCC(21, 127);
        if (controls.extClick()) sendCC(22, 127);

        uint8_t latch = controls.killLatched() ? 127 : 0;
        if (latch != latchSeen_) {
            latchSeen_ = latch;
            sendCC(23, latch);
        }
        uint8_t st = ui::strobeRunning() ? 127 : 0;
        if (st != strobeSeen_) {
            strobeSeen_ = st;
            sendCC(24, st);
        }
    } else {
        /* HID: tab reader */
        int32_t steps = controls.takeEncoderSteps();
        encAccum_ += steps;
        while (encAccum_ >= 4) { hidPageUp(); encAccum_ -= 4; }
        while (encAccum_ <= -4) { hidPageDown(); encAccum_ += 4; }
        if (controls.extClick()) hidSpace();
        if (controls.encoderClick()) hidArrowRight();
    }

    /* release a pending HID key after ~60 ms so hosts register the tap */
    if (hidPending_ && now >= hidReleaseAt_) {
        hidSend(0, 0);
        hidPending_ = 0;
    }
}
