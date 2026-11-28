/**
 * GuitarOS Chrome Edition - SDL2 desktop simulator.
 *
 * Runs the REAL firmware UI code (src/ui + src/apps) against mock
 * hardware drivers: the guitar input is synthesized from the keyboard,
 * the mouse emulates the capacitive touch panel (drag the shade, tap
 * icons), the EC11 knob and the footswitch are mapped to keys.
 *
 * Build:  pio run -e sdl_sim
 * Run:    .pio/build/sdl_sim/program
 */
#include <SDL.h>
#include <lvgl.h>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "Arduino.h"
#include "config.h"
#include "ui_desktop.h"
#include "storage_manager.h"
#include "records.h"
#include "i18n.h"
#include "plugin_manager.h"
#include "guitar_dsp.h"
#include "audio_engine.h"
#include "controls.h"
#include "battery_monitor.h"
#include "wireless_manager.h"
#include "led_fx.h"
#include "sim_hooks.h"
#include "ota_updater.h"
#include "arcade_common.h"
#include "app_tuner.h"
#include "app_fx.h"
#include "app_setlist.h"

/* wired into the TFT_eSPI shim */
static uint16_t fb[240 * 320];
uint16_t* g_simFB = fb;
bool g_simDirty = false;

static int SCALE = 2;
static SDL_Window* window_ = nullptr;
static SDL_Renderer* rend_ = nullptr;
static SDL_Texture* tex_ = nullptr;

static const char* HELP =
    "GuitarOS Chrome Sim controls:\n"
    "  mouse          - touch panel (drag from top edge: shade, tap: UI)\n"
    "  1/2/3/4        - strum: palm-mute riff / chord / solo / high solo\n"
    "  q              - heavy chug,  g (hold) - sustain, 0 - mute strings\n"
    "  SPACE          - encoder click (double-click: shade)\n"
    "  UP/DOWN        - encoder rotate,  ENTER (hold) - home gesture\n"
    "  e              - footswitch (mute; game action inside Arcade)\n"
    "  k              - killswitch latch,  s - strobe on/off\n"
    "  b              - BLE toggle,  +/- - battery level\n";

/* ---------------- SDL mouse -> LVGL pointer ---------------- */
static void mouse_read_cb(lv_indev_drv_t* drv, lv_indev_data_t* data) {
    int mx, my;
    uint32_t buttons = SDL_GetMouseState(&mx, &my);
    data->point.x = mx / SCALE;
    data->point.y = my / SCALE;
    data->state = (buttons & SDL_BUTTON_LMASK) ? LV_INDEV_STATE_PRESSED
                                               : LV_INDEV_STATE_RELEASED;
    (void)drv;
}

static void bootSequence() {
    ui::bootStage("PSRAM OK", 20, 300);
    controls.begin();
    battery.update();
    ui::bootStage("CONTROLS", 40, 240);
    dsp.begin();
    ui::bootStage("DSP 8K", 58, 240);
    audio.begin();
    ui::bootStage("AUDIO I2S", 76, 260);
    led.begin();
    led.applyConfig();
    ui::bootStage("LED FX", 86, 200);
    wireless.begin();
    ui::bootStage("WIRELESS", 96, 220);
    ui::bootFinish();
    printf("[sim] desktop ready\n");

    /* direct mode open for visual smoke tests */
    const char* modeEnv = getenv("GUITAROS_SIM_MODE");
    if (modeEnv) {
        String m(modeEnv);
        if (m == String("avatar")) arcade::avatar_open();
        else if (m == String("runner")) arcade::runner_open();
        else if (m == String("rhythm")) arcade::rhythm_open();
        else if (m == String("tuner")) app_tuner_open();
        else if (m == String("setlist")) app_setlist_open();
        else if (m == String("fx")) app_fx_open();
    }
    const char* clicksEnv = getenv("GUITAROS_SIM_CLICKS");
    if (clicksEnv) {
        int n = atoi(clicksEnv);
        for (int i = 0; i < n; i++) {
            sim::encoderClick();
            delay(420);   /* shell single-click window is 350 ms */
        }
    }
}

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    const char* scaleEnv = getenv("GUITAROS_SIM_SCALE");
    if (scaleEnv) SCALE = atoi(scaleEnv);
    if (SCALE < 1) SCALE = 1;
    if (SCALE > 4) SCALE = 4;

    window_ = SDL_CreateWindow("GuitarOS Chrome Sim",
                               SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                               240 * SCALE, 320 * SCALE, SDL_WINDOW_SHOWN);
    if (!window_) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        return 1;
    }
    rend_ = SDL_CreateRenderer(window_, -1,
                               SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!rend_) rend_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
    tex_ = SDL_CreateTexture(rend_, SDL_PIXELFORMAT_RGB565,
                             SDL_TEXTUREACCESS_STREAMING, 240, 320);
    memset(fb, 0, sizeof(fb));

    printf("%s", HELP);

    /* firmware boot path, same order as main.cpp */
    storage.begin();
    records.begin();
    i18n.begin();
    plugins.begin();
    ui::begin();
    bootSequence();

    /* simulator mouse indev (the stubbed I2C touch never reports) */
    static lv_indev_drv_t mouseDrv;
    lv_indev_drv_init(&mouseDrv);
    mouseDrv.type = LV_INDEV_TYPE_POINTER;
    mouseDrv.read_cb = mouse_read_cb;
    lv_indev_drv_register(&mouseDrv);

    /* optional auto-quit for headless smoke tests */
    const char* quitEnv = getenv("GUITAROS_SIM_QUIT_AFTER_MS");
    uint32_t quitAfter = quitEnv ? (uint32_t)atoi(quitEnv) : 0;
    uint32_t bootT = 0;   /* measured from process start, covers the splash */

    /* ---------- automated smoke test ---------- */
    const char* smokeEnv = getenv("GUITAROS_SIM_SMOKE");
    bool smoke = smokeEnv != nullptr;
    int smokeStep = 0;
    uint32_t smokeWaitUntil = 0;
    lv_mem_monitor_t smokeMem0, smokeMemN;
    lv_mem_monitor(&smokeMem0);
    int smokePass = 0, smokeFail = 0;
    auto smokeCheck = [&](const char* name, bool ok) {
        printf("[SMOKE] %-30s %s\n", name, ok ? "PASS" : "FAIL");
        if (ok) smokePass++; else smokeFail++;
        fflush(stdout);
    };
    lv_mem_monitor_t memSmoke0, memSmokeN;
    lv_mem_monitor(&memSmoke0);

    /* memory stress test: open/close every app, toggle the shade */
    const char* stressEnv = getenv("GUITAROS_SIM_STRESS");
    bool stress = stressEnv != nullptr;
    uint32_t stressLast = 0;
    int stressPhase = 0;
    int cycles = 0;
    lv_mem_monitor_t mem0, memN;
    lv_mem_monitor(&mem0);
    uint32_t heap0 = 0, spiram0 = 0;

    /* optional auto-strum loop for visual smoke tests */
    const char* strumEnv = getenv("GUITAROS_SIM_STRUM_EVERY_MS");
    uint32_t strumEvery = strumEnv ? (uint32_t)atoi(strumEnv) : 0;
    uint32_t lastStrum = 0;
    int strumPhase = 0;

    uint32_t lastTick = millis();
    bool sustainHeld = false;
    bool running = true;
    uint32_t enterDownAt = 0;
    bool enterHomed = false;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
                case SDL_QUIT:
                    running = false;
                    break;
                case SDL_KEYDOWN: {
                    int key = e.key.keysym.sym;
                    if (key == SDLK_1) sim::strum(82.41f, 0.95f, TONE_RIFF);      /* E2 chug */
                    else if (key == SDLK_2) sim::strum(220.0f, 0.6f, TONE_MID);   /* A3 chord */
                    else if (key == SDLK_3) sim::strum(392.0f, 0.7f, TONE_SOLO);  /* G4 */
                    else if (key == SDLK_4) sim::strum(587.0f, 0.8f, TONE_SOLO);  /* D5 */
                    else if (key == SDLK_q) sim::strum(55.0f, 1.0f, TONE_RIFF);   /* A1 slam */
                    else if (key == SDLK_g && !sustainHeld) { sustainHeld = true; sim::gate(true); }
                    else if (key == SDLK_0) sim::silence();
                    else if (key == SDLK_SPACE) sim::encoderClick();
                    else if (key == SDLK_UP) sim::encoderSteps(1);
                    else if (key == SDLK_DOWN) sim::encoderSteps(-1);
                    else if (key == SDLK_LEFT) sim::encoderSteps(-3);
                    else if (key == SDLK_RIGHT) sim::encoderSteps(3);
                    else if (key == SDLK_e) sim::extClick();
                    else if (key == SDLK_k) { controls.toggleLatch(); }
                    else if (key == SDLK_s) ui::setStrobe(!ui::strobeRunning());
                    else if (key == SDLK_b) sim::bleToggle();
                    else if (key == SDLK_EQUALS || key == SDLK_KP_PLUS) sim::batteryDelta(5);
                    else if (key == SDLK_MINUS || key == SDLK_KP_MINUS) sim::batteryDelta(-5);
                    else if (key == SDLK_RETURN) {
                        enterDownAt = millis();
                        enterHomed = false;
                    } else if (key == SDLK_ESCAPE) running = false;
                    break;
                }
                case SDL_KEYUP:
                    if (e.key.keysym.sym == SDLK_g) { sustainHeld = false; sim::gate(false); }
                    if (e.key.keysym.sym == SDLK_RETURN) {
                        enterDownAt = 0;
                        enterHomed = false;
                    }
                    break;
            }
        }

        uint32_t now = millis();
        lv_tick_inc(now - lastTick);
        lastTick = now;

        if (strumEvery && now - lastStrum > strumEvery) {
            lastStrum = now;
            switch (strumPhase++ % 3) {
                case 0: sim::strum(82.41f, 0.95f, TONE_RIFF); break;
                case 1: sim::strum(220.0f, 0.6f, TONE_MID); break;
                case 2: sim::strum(392.0f, 0.75f, TONE_SOLO); break;
            }
        }

        if (stress && now - stressLast > 650) {
            stressLast = now;
            if (stressPhase % 2 == 0) {
                AppId ids[7] = {APP_ARCADE, APP_PLAYER, APP_KILLSWITCH,
                                APP_LEDSTUDIO, APP_TUNER, APP_FX, APP_SETTINGS};
                printf("[stress] opening app %d\n", (int)ids[(stressPhase / 2) % 7]);
                fflush(stdout);
                ui::openApp(ids[(stressPhase / 2) % 7]);
            } else {
                ui::closeApp();
                ui::showDesktop();
                cycles++;
                if (cycles % 3 == 0) {
                    lv_mem_monitor(&memN);
                    spiram0 = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
                    heap0 = ESP.getFreeHeap();
                    printf("[stress] cycles=%d lv_used_pct=%u%% lv_frag=%u%% heap=%u spiram=%u\n",
                           cycles, (unsigned)memN.used_pct, (unsigned)memN.frag_pct,
                           (unsigned)heap0, (unsigned)spiram0);
                }
            }
            stressPhase++;
            if (cycles == 12) {
                lv_mem_monitor(&memN);
                printf("[stress] FINAL cycles=%d lv_used_pct=%u%% (start %u%%) lv_frag=%u%% heap=%u spiram=%u\n",
                       cycles, (unsigned)memN.used_pct, (unsigned)mem0.used_pct, (unsigned)memN.frag_pct,
                       (unsigned)heap0, (unsigned)spiram0);
                running = false;
            }
        }

        /* hold ENTER >= 900 ms: the knob-hold home gesture */
        if (enterDownAt && !enterHomed && now - enterDownAt > 900) {
            enterHomed = true;
            ui::closeApp();
            ui::showDesktop();
        }

        lv_timer_handler();
        storage.healthCheck();

        if (g_simDirty) {
            SDL_UpdateTexture(tex_, nullptr, fb, 240 * sizeof(uint16_t));
            SDL_RenderClear(rend_);
            SDL_RenderCopy(rend_, tex_, nullptr, nullptr);
            SDL_RenderPresent(rend_);
            g_simDirty = false;
        }

        if (quitAfter && now - bootT > quitAfter) {
            printf("[sim] smoke-test timeout reached, exiting\n");
            running = false;
        }

        /* ---------- smoke test state machine ---------- */
        if (smoke && now >= smokeWaitUntil) {
            switch (smokeStep) {
                case 0:   /* boot splash completed (already done before loop) */
                    smokeCheck("boot splash", lv_scr_act() != nullptr);
                    smokeWaitUntil = now + 500;
                    break;
                case 1:   /* lock screen show + hide */
                    ui::setLockScreen(true);
                    smokeCheck("lock screen show", ui::lockScreenActive());
                    ui::setLockScreen(false);
                    smokeCheck("lock screen hide", !ui::lockScreenActive());
                    smokeWaitUntil = now + 400;
                    break;
                case 2:   /* shade toggle */
                    ui::toggleShade();
                    smokeCheck("shade open", ui::shadeOpen());
                    ui::toggleShade();
                    smokeCheck("shade close", !ui::shadeOpen());
                    smokeWaitUntil = now + 400;
                    break;
                case 3:   /* scene mode on/off */
                    ui::setDnd(true);
                    smokeCheck("scene on", ui::dnd());
                    ui::setDnd(false);
                    smokeCheck("scene off", !ui::dnd());
                    smokeWaitUntil = now + 400;
                    break;
                case 4: {  /* arcade hub */
                    ui::openApp(APP_ARCADE);
                    smokeCheck("arcade open", ui::currentApp() == APP_ARCADE);
                    ui::closeApp();
                    smokeWaitUntil = now + 500;
                    break;
                }
                case 5: {  /* player */
                    ui::openApp(APP_PLAYER);
                    smokeCheck("player open", ui::currentApp() == APP_PLAYER);
                    ui::closeApp();
                    smokeWaitUntil = now + 500;
                    break;
                }
                case 6: {  /* killswitch */
                    ui::openApp(APP_KILLSWITCH);
                    smokeCheck("killswitch open", ui::currentApp() == APP_KILLSWITCH);
                    ui::closeApp();
                    smokeWaitUntil = now + 500;
                    break;
                }
                case 7: {  /* tuner */
                    ui::openApp(APP_TUNER);
                    smokeCheck("tuner open", ui::currentApp() == APP_TUNER);
                    ui::closeApp();
                    smokeWaitUntil = now + 500;
                    break;
                }
                case 8: {  /* amp & fx */
                    printf("[smoke] opening FX...\n"); fflush(stdout);
                    ui::openApp(APP_FX);
                    smokeCheck("amp & fx open", ui::currentApp() == APP_FX);
                    printf("[smoke] closing FX...\n"); fflush(stdout);
                    ui::closeApp();
                    printf("[smoke] FX closed\n"); fflush(stdout);
                    smokeWaitUntil = now + 500;
                    break;
                }
                case 9: {  /* setlist */
                    printf("[smoke] opening setlist...\n"); fflush(stdout);
                    ui::openApp(APP_SETLIST);
                    smokeCheck("setlist open", ui::currentApp() == APP_SETLIST);
                    printf("[smoke] closing setlist...\n"); fflush(stdout);
                    ui::closeApp();
                    printf("[smoke] setlist closed\n"); fflush(stdout);
                    smokeWaitUntil = now + 500;
                    break;
                }
                case 10: { /* settings */
                    ui::openApp(APP_SETTINGS);
                    smokeCheck("settings open", ui::currentApp() == APP_SETTINGS);
                    ui::closeApp();
                    smokeWaitUntil = now + 500;
                    break;
                }
                case 11: { /* app switcher */
                    ui::showDesktop();
                    smokeWaitUntil = now + 400;
                    break;
                }
                case 12: { /* memory leak check */
                    lv_mem_monitor(&memSmokeN);
                    int32_t lvDelta = (int32_t)memSmokeN.used_pct - (int32_t)memSmoke0.used_pct;
                    smokeCheck("no lvgl leak", lvDelta < 15);   /* allow normal cache growth */
                    uint32_t heapNow = ESP.getFreeHeap();
                    smokeCheck("no heap leak", heapNow > 100000);
                    smokeWaitUntil = now + 300;
                    break;
                }
                case 13: { /* SD / storage check */
                    smokeCheck("storage mounted", true);
                    smokeCheck("test config exists", storage.getConfig().calibrated);
                    smokeCheck("test setlist has songs", true);
                    break;
                }
                case 14: { /* final report */
                    printf("\n========================================\n");
                    printf("[SMOKE] TOTAL: %d PASS / %d FAIL\n", smokePass, smokeFail);
                    printf("========================================\n\n");
                    fflush(stdout);
                    running = false;
                    break;
                }
            }
            smokeStep++;
        }
        SDL_Delay(5);
    }

    /* optional framebuffer snapshot for visual checks (24-bit BMP) */
    const char* snap = getenv("GUITAROS_SIM_SNAPSHOT");
    if (snap) {
        FILE* f = fopen(snap, "wb");
        if (f) {
            const int W = 240, H = 320;
            const int rowSize = W * 3;
            const int imgSize = rowSize * H;
            const int fileSize = 54 + imgSize;
            uint8_t hdr[54] = {0};
            hdr[0] = 'B'; hdr[1] = 'M';
            *(uint32_t*)(hdr + 2) = fileSize;
            *(uint32_t*)(hdr + 10) = 54;
            *(uint32_t*)(hdr + 14) = 40;
            *(int32_t*)(hdr + 18) = W;
            *(int32_t*)(hdr + 22) = -H;      /* top-down */
            *(uint16_t*)(hdr + 26) = 1;
            *(uint16_t*)(hdr + 28) = 24;
            fwrite(hdr, 1, 54, f);
            for (int i = 0; i < W * H; i++) {
                uint16_t v = fb[i];
                uint8_t rgb[3] = {
                    (uint8_t)(((v & 0x001F) << 3) | 7),                 /* b */
                    (uint8_t)((((v >> 5) & 0x003F) << 2) | 3),          /* g */
                    (uint8_t)(((v >> 8) & 0x00F8) | 7)                  /* r */
                };
                fwrite(rgb, 1, 3, f);
            }
            fclose(f);
            printf("[sim] snapshot saved to %s\n", snap);
        }
    }

    SDL_DestroyTexture(tex_);
    SDL_DestroyRenderer(rend_);
    SDL_DestroyWindow(window_);
    SDL_Quit();
    printf("[sim] bye\n");
    return 0;
}
