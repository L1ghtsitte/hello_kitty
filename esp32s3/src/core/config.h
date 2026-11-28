/**
 * GuitarOS Chrome Edition - unified hardware config, constants and
 * runtime settings struct. Baritone 27" custom guitar, Hello Kitty /
 * Liquid Chrome & Obsidian monochrome edition.
 */
#pragma once
#include <stdint.h>
#include <string.h>

#define GUITAROS_VERSION "2.0.0"
#define GUITAROS_HOSTNAME "gutaria"

/* ---------------- Pins (ESP32-S3-DevKitC-1 N16R8) ---------------- */
/* 2.8" IPS display, SPI (handled by TFT_eSPI via build_flags) */
#define PIN_TFT_MOSI        11
#define PIN_TFT_SCLK        12
#define PIN_TFT_CS          10
#define PIN_TFT_DC          9
#define PIN_TFT_RST         14
#define PIN_TFT_BL          21      /* PWM backlight */
#define TFT_BL_PWM_CH       1

/* Capacitive touch controller (FT6236/CST816, I2C) */
#define PIN_TOUCH_SDA       8
#define PIN_TOUCH_SCL       18
#define PIN_TOUCH_INT       17
#define PIN_TOUCH_RST       16

/* MicroSD on its own SPI bus */
#define PIN_SD_CS           39
#define PIN_SD_MOSI         38
#define PIN_SD_MISO         40
#define PIN_SD_SCK          41
#define SD_SPI_FREQ         20000000

/* PCM5102A DAC, I2S */
#define PIN_I2S_BCK         4
#define PIN_I2S_WS          5
#define PIN_I2S_DOUT        6
#define I2S_PORT_NUM        I2S_NUM_0

/* Live guitar signal input (biased at 1.65 V, AC coupled) */
#define PIN_GUITAR_ADC      3       /* ADC1_CH2 */
/* 18650 battery divider 1:1 (2x100k), measured vs 3.3V */
#define PIN_BAT_ADC         1       /* ADC1_CH0 */

/* Rotary encoder EC11 */
#define PIN_ENC_A           15
#define PIN_ENC_B           7
#define PIN_ENC_BTN         13

/* External footswitch (to GND, pullup) and PC817 killswitch opto driver */
#define PIN_EXT_BTN         2
#define PIN_KILLSWITCH_OPTO 42      /* HIGH = opto LED on = guitar signal muted */

/* WS2812B strip */
#define PIN_LED_DATA        47

/* GPIO that must stay untouched: 35..37 (octal PSRAM), 19/20 (USB), 0/45/46 (strapping) */

/* ---------------- Audio ---------------- */
#define AUDIO_SAMPLE_RATE   44100
#define AUDIO_MIX_FRAMES    256     /* frames per mixer block */
#define AUDIO_I2S_DMA_BUF   4       /* dma_buf_count (latency) */
#define AUDIO_I2S_DMA_LEN   128     /* dma_buf_len (frames) */
#define SFX_MAX_VOICES      3
#define SFX_MAX_BYTES       (2U * 1024U * 1024U)   /* per sample, PSRAM */
#define SYNTH_MAX_VOICES    4

/* ---------------- Guitar DSP ---------------- */
#define GUITAR_SAMPLE_RATE  8000    /* Hz, hardware timer driven */
#define GUITAR_TIMER_DIV    80      /* 80 MHz / 80 = 1 MHz tick */
#define GUITAR_TIMER_ALARM  125     /* 1 MHz / 125 = 8 kHz */
#define GUITAR_ADC_RING     2048    /* raw sample ring */
#define DSP_YIN_WINDOW      1024
#define DSP_YIN_TMIN        24      /* 333 Hz */
#define DSP_YIN_TMAX        400     /* 20 Hz: baritone Drop F#/F#0 */
#define DSP_FFT_SAMPLES     256
#define BAND_COUNT          8

/* Log-spaced band edges (Hz) for guitar input, 8 kHz sample rate */
#define BAND_EDGES_GUITAR   {40, 90, 150, 250, 400, 650, 1050, 1800, 4000}
/* Band edges for 44.1 kHz output spectrum */
#define BAND_EDGES_AUDIO    {50, 120, 250, 500, 1000, 2000, 4000, 8000, 22050}

/* ---------------- Display / UI ---------------- */
#define TFT_HOR_RES         240
#define TFT_VER_RES         320
#define LVGL_BUF_LINES      40      /* LVGL partial draw buffer height (x2 buffers) */
#define UI_TICK_MS          6

/* ---------------- LEDs ---------------- */
#define LED_MAX_COUNT       64
#define LED_DEFAULT_COUNT   30
#define LED_TASK_FPS        30

/* ---------------- Filesystem mounts ---------------- */
#define SD_MOUNT            "/sd"
#define FS_MOUNT            "/fs"
#define DIR_MUSIC           "/music"
#define DIR_SAMPLES         "/samples"
#define DIR_DRUMS           "/drums"
#define DIR_AVATARS         "/avatars"
#define DIR_SYSTEM          "/system"
#define DIR_WWW             "/system/www"
#define FILE_CONFIG         "/system/config.json"
#define FILE_SCORE          "/system/score.json"
#define FILE_RECORDS        "/system/records.json"
#define FILE_LOGS           "/system/logs.txt"
#define FILE_INDEX          "/system/www/index.html"

/* BLE UUIDs */
#define BLE_UUID_MIDI_SVC   "03B80E5A-EDE8-4B33-A751-6CE34EC4C700"
#define BLE_UUID_MIDI_CH    "7772E5DB-386F-41E9-A56A-6CE34EC4C700"
#define BLE_UUID_APP_SVC    "7A230001-5C9B-4E3F-9A11-0F1E2D3C4B5A"
#define BLE_UUID_APP_CH     "7A230002-5C9B-4E3F-9A11-0F1E2D3C4B5A"

/* ---------------- Runtime settings (persisted in config.json) ---------------- */
struct SysConfig {
    /* Wi-Fi */
    uint8_t wifiMode;           /* 0 = AP, 1 = STA, 2 = OFF */
    char    staSsid[33];
    char    staPass[65];
    char    apSsid[33];
    char    apPass[65];
    /* Bluetooth */
    bool    btEnabled;
    uint8_t bleRole;            /* 0 = BLE MIDI, 1 = BLE HID (tab reader) */
    char    btName[33];
    /* Wireless monitor (ESP-NOW audio TX to the belt-pack receiver) */
    bool    espnowEnabled;
    uint8_t espnowChan;         /* 1..13, receiver auto-scans anyway */
    char    espnowPeer[18];     /* "AA:BB:CC:DD:EE:FF" or empty */
    /* Amp & FX processor */
    bool    fxOn;               /* FX chain owns the ADC */
    bool    fxBypass;           /* dry bypass: analog path only */
    float   fxGain;             /* 0..1 drive */
    float   fxTone;             /* 0..1 post-clip LPF */
    float   fxTime;             /* delay ms 0..800 */
    float   fxFb;               /* delay feedback 0..0.85 */
    float   fxMix;              /* delay mix 0..1 */
    float   fxMaster;           /* 0..1 output level */
    uint8_t fxPreset;           /* 0..3 */
    /* Screen */
    uint8_t brightness;         /* 10..255 */
    uint8_t rotation;           /* 0..3 */
    uint8_t sleepTimeoutSec;    /* 0 = never, else seconds of inactivity before screen off */
    char    language[16];       /* BCP 47 locale code: en, ru, etc. */
    char    themeProfile[48];   /* /themes/<profile>/theme.json */
    char    wallpaperPath[96];
    uint8_t displayOrientation; /* 0 portrait, 1 landscape */
    bool    touchInvX;
    bool    touchInvY;
    /* Guitar DSP */
    float   guitarGain;         /* 0.2..4.0 */
    float   gate;               /* noise gate 0..0.5 */
    bool    agcEnabled;         /* auto gain control */
    float   rageThresh;         /* share of low-band energy for RAGE state */
    float   soloHz;             /* pitch above this counts as lead/solo */
    /* LED strip */
    uint16_t ledCount;
    uint8_t  ledBrightness;
    uint8_t  ledMode;           /* 0..6, see led_fx.h */
    /* Audio volumes */
    float   masterVol;
    float   musicVol;
    float   sfxVol;
    float   synthVol;
    /* Avatar */
    char    avatarProfile[64];
    uint8_t avatarFps;          /* 10..60 */
    /* Killswitch / strobe */
    uint16_t strobeBpm;         /* 40..240 */
    uint8_t  strobePattern;     /* index into pattern table */
    /* Battery calibration */
    float   batCalFull;         /* mV at 100% */
    float   batCalEmpty;        /* mV at 0% */
    float   batScale;           /* divider correction: measured / displayed */
    bool    calibrated;         /* first-boot wizard completed */

    SysConfig() {
        wifiMode = 0;
        memset(staSsid, 0, sizeof(staSsid));
        memset(staPass, 0, sizeof(staPass));
        memset(apSsid, 0, sizeof(apSsid));
        memset(apPass, 0, sizeof(apPass));
        btEnabled = true;
        memset(btName, 0, sizeof(btName));
        espnowEnabled = false;
        espnowChan = 1;
        memset(espnowPeer, 0, sizeof(espnowPeer));
        fxOn = false;
        fxBypass = false;
        fxGain = 0.45f;
        fxTone = 0.55f;
        fxTime = 220.0f;
        fxFb = 0.25f;
        fxMix = 0.15f;
        fxMaster = 0.8f;
        fxPreset = 1;
        brightness = 200;
        memset(language, 0, sizeof(language));
        memset(themeProfile, 0, sizeof(themeProfile));
        strncpy(language, "en", sizeof(language) - 1);
        strncpy(themeProfile, "liquid_chrome", sizeof(themeProfile) - 1);
        rotation = 0;
        sleepTimeoutSec = 0;
        touchInvX = false;
        touchInvY = false;
        guitarGain = 1.0f;
        gate = 0.02f;
        agcEnabled = true;
        rageThresh = 0.45f;
        soloHz = 350.0f;
        ledCount = LED_DEFAULT_COUNT;
        ledBrightness = 80;
        ledMode = 1;
        masterVol = 0.9f;
        musicVol = 0.85f;
        sfxVol = 1.0f;
        synthVol = 0.6f;
        memset(avatarProfile, 0, sizeof(avatarProfile));
        strncpy(avatarProfile, "chrome_kitty", sizeof(avatarProfile) - 1);
        avatarFps = 24;
        strobeBpm = 140;
        strobePattern = 1;
        batCalFull = 4200.0f;
        batCalEmpty = 3300.0f;
        batScale = 1.0f;
        calibrated = false;
        memset(wallpaperPath, 0, sizeof(wallpaperPath));
        strncpy(wallpaperPath, "/themes/liquid_chrome/wallpaper.bin", sizeof(wallpaperPath) - 1);
        displayOrientation = 0;
    }
};

/* Baritone tunings, 6 strings low -> high (used by the tuner app) */
struct TuningDef {
    const char* name;
    const char* notes[6];       /* display names, low string first */
    float freqs[6];             /* Hz, low string first */
};

static const TuningDef TUNINGS[] = {
    { "B STD",       { "B1", "E2", "A2", "D3", "F#3", "B3" },
      { 61.74f, 82.41f, 110.00f, 146.83f, 185.00f, 246.94f } },
    { "DROP A",      { "A1", "E2", "A2", "D3", "F#3", "B3" },
      { 55.00f, 82.41f, 110.00f, 146.83f, 185.00f, 246.94f } },
    { "DROP G",      { "G1", "C2", "F2", "B2", "D3", "G3" },
      { 49.00f, 65.41f, 87.31f, 123.47f, 146.83f, 196.00f } },
    { "DROP F#",     { "F#1", "B1", "E2", "A2", "C#3", "F#3" },
      { 46.25f, 61.74f, 82.41f, 110.00f, 138.59f, 185.00f } },
    { "CHROM",       { "-", "-", "-", "-", "-", "-" },
      { 0, 0, 0, 0, 0, 0 } },
};
#define TUNING_COUNT (sizeof(TUNINGS) / sizeof(TUNINGS[0]))

/* Strobe patterns: 8 sixteenth slots per bar, 1 = killswitch mutes the signal */
#define STROBE_PATTERN_COUNT 5
static const uint8_t STROBE_PATTERNS[STROBE_PATTERN_COUNT][8] = {
    { 1, 0, 0, 0, 1, 0, 0, 0 },   /* 1/4 */
    { 1, 1, 1, 1, 1, 1, 1, 1 },   /* 1/8 */
    { 1, 0, 1, 0, 1, 0, 1, 0 },   /* 1/8 dotted feel */
    { 1, 1, 1, 1, 1, 1, 1, 1, },  /* 1/16 (same visual as 1/8 here, half slot) */
    { 1, 0, 0, 1, 1, 0, 0, 1 },   /* syncopated */
};

/* FreeRTOS task parameters */
#define TASK_STACK_UI       24576
#define TASK_STACK_NET      16384
#define TASK_STACK_LED      6144
#define TASK_STACK_CONTROLS 4096
#define TASK_STACK_DSP      14336
#define TASK_STACK_MIXER    8192
#define TASK_STACK_PLAYER   18432
#define TASK_STACK_SFX      12288
#define TASK_STACK_LOADER   10240
