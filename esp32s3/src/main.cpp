/**
 * GuitarOS Chrome Edition - entry point.
 * Boot order drives the Liquid Chrome splash with its init progress
 * bar. Task pinning: Core 1 owns audio (I2S DMA + guitar DSP),
 * Core 0 owns LVGL/UI, games, LEDs, wireless and controls.
 */
#include <Arduino.h>
#include <esp_heap_caps.h>
#include "config.h"
#include "storage_manager.h"
#include "guitar_dsp.h"
#include "audio_engine.h"
#include "ui_desktop.h"
#include "controls.h"
#include "led_fx.h"
#include "battery_monitor.h"
#include "wireless_manager.h"
#include "espnow_audio.h"
#include "guitar_fx.h"
#include "ble_controller.h"
#include "ota_updater.h"
#include "records.h"
#include "i18n.h"
#include "plugin_manager.h"

void setup() {
    Serial.begin(115200);
    delay(150);

    /* storage first: the shell needs the persisted config */
    storage.begin();
    records.begin();
    i18n.begin();
    plugins.begin();

    /* shell + boot splash (display, LVGL, drivers, top chrome) */
    ui::begin();

    if (!psramFound()) {
        Serial.println("FATAL: OPI PSRAM not detected");
        ui::bootStage("PSRAM FAIL", 10, 900);
    } else {
        Serial.printf("PSRAM: %u bytes free, total=%u\n",
                      heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                      heap_caps_get_total_size(MALLOC_CAP_SPIRAM));
        ui::bootStage("PSRAM OK", 20, 550);
    }

    /* controls + battery */
    controls.begin();
    controls.setExtHandler([](bool latched) {
        storage.log(latched ? "footswitch latch ON" : "footswitch latch OFF");
    });
    battery.begin();
    battery.update();
    ui::bootStage("CONTROLS", 40, 450);

    /* guitar DSP on Core 1 */
    SysConfig cfg = storage.getConfig();
    dsp.setGain(cfg.guitarGain);
    dsp.setRageThresh(cfg.rageThresh);
    dsp.setSoloHz(cfg.soloHz);
    dsp.begin();
    ui::bootStage("DSP 8K", 58, 450);

    /* audio engine on Core 1 (I2S -> PCM5102A) */
    audio.begin();
    audio.setVolumes(cfg.masterVol, cfg.musicVol, cfg.sfxVol, cfg.synthVol);
    ui::bootStage("AUDIO I2S", 76, 500);

    /* LEDs + wireless on Core 0 */
    led.begin();
    led.applyConfig();
    ui::bootStage("LED FX", 86, 350);

    wireless.begin();
    ui::bootStage("WIRELESS", 96, 400);

    /* restore the wireless monitor if it was active before reboot */
    if (cfg.espnowEnabled) {
        espnow.begin();
        if (!espnow.enable()) {
            storage.log("espnow auto-enable: receiver not paired, pairing started");
        }
    }

    /* Amp & FX processor */
    fx.begin();
    if (cfg.fxOn && !cfg.fxBypass) {
        fx.enable();
    }

    /* orbital ring spins up, then the desktop slides in; the LVGL loop
       must not be pumped from two tasks at once, so the UI task starts
       only after the boot animation hands over */
    ui::bootFinish();

    /* the setup survived: validate the OTA image (rollback guard) */
    ota::markValid();

    if (xTaskCreatePinnedToCore(taskUI, "lvgl-ui", TASK_STACK_UI, nullptr,
                                3, nullptr, 0) != pdPASS) {
        Serial.println("FATAL: LVGL task allocation failed");
    }
    storage.log(String("boot complete GuitarOS Chrome v") + GUITAROS_VERSION);
}

void loop() {
    wireless.loop();
    bleCtrl.poll();          /* BLE MIDI/HID control surface */
    storage.healthCheck();   /* SD hot-swap watchdog */
    vTaskDelay(pdMS_TO_TICKS(20));
}
