#pragma once
#include "FreeRTOS.h"
inline void vTaskDelay(TickType_t) {}
inline BaseType_t xTaskCreatePinnedToCore(void (*fn)(void*), const char* name, int stack,
                                          void* arg, int prio, TaskHandle_t* out, int core) {
    (void)fn; (void)name; (void)stack; (void)arg; (void)prio; (void)core;
    if (out) *out = nullptr;
    return pdPASS;   /* no real tasks on the desktop: pools stay procedural */
}
inline void vTaskDelete(TaskHandle_t) {}
inline void vTaskSuspend(TaskHandle_t) {}
