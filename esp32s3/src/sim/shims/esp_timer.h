#pragma once
#include <stdint.h>
typedef struct esp_timer_impl* esp_timer_handle_t;
typedef void (*esp_timer_cb_t)(void*);
typedef struct {
    esp_timer_cb_t callback;
    void* arg;
    const char* name;
} esp_timer_create_args_t;
inline int esp_timer_create(const esp_timer_create_args_t*, esp_timer_handle_t* h) {
    if (h) *h = nullptr;
    return 0;
}
inline int esp_timer_start_periodic(esp_timer_handle_t, uint64_t) { return 0; }
inline int esp_timer_start_once(esp_timer_handle_t, uint64_t) { return 0; }
inline int esp_timer_stop(esp_timer_handle_t) { return 0; }
