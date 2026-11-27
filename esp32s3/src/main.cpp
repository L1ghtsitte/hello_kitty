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
#include "i18n.h"
#include "plugin_manager.h"

static void logBoot(const char* stage) {
    storage.log(String("boot stage: ") + stage);
}

void setup() {
    Serial.begin(115200);
    delay(150);

    if (!psramFound()) {
        Serial.println("FATAL: OPI PSRAM not detected");
    } else {
        Serial.printf("PSRAM: %u bytes free, found=%u\n",
                      heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                      heap_caps_get_total_size(MALLOC_CAP_SPIRAM));
    }

    analogReadResolution(12);
    analogSetAttenuation(ADC_11db);

    storage.begin();
    i18n.begin();
    plugins.begin();
    logBoot("storage+i18n+plugins");

    SysConfig cfg = storage.getConfig();
    dsp.setGain(cfg.guitarGain);
    dsp.setRageThresh(cfg.rageThresh);
    dsp.setSoloHz(cfg.soloHz);

    controls.begin();
    controls.setExtHandler([](bool latched) {
        storage.log(latched ? "footswitch latch ON" : "footswitch latch OFF");
    });
    logBoot("controls");

    battery.begin();
    battery.update();
    logBoot("battery");

    dsp.begin();
    logBoot("guitar-dsp/core1");

    audio.begin();
    logBoot("audio/core1");

    led.begin();
    led.applyConfig();
    logBoot("led/core0");

    wireless.begin();
    logBoot("wireless/core0");

    ui::begin();
    logBoot("lvgl/core0");

    if (xTaskCreatePinnedToCore(taskUI, "lvgl-ui", TASK_STACK_UI, nullptr,
                                3, nullptr, 0) != pdPASS) {
        Serial.println("FATAL: LVGL task allocation failed");
    }
}

void loop() {
    wireless.loop();
    vTaskDelay(pdMS_TO_TICKS(20));
}
