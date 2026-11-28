#include "icon_manager.h"
#include "icons_svg.h"
#include "storage_manager.h"
#define NANOSVG_IMPLEMENTATION
#define NANOSVGRAST_IMPLEMENTATION
#include <nanosvg.h>
#include <nanosvgrast.h>
#include <esp_heap_caps.h>
#include <string.h>

#define ICON_DIR   "/themes/liquid_chrome/icons"
#define CACHE_DIR  "/themes/liquid_chrome/cache"

namespace icon_manager {

using chrome::ICON_COUNT;

static const IconSvgEntry* findSvg(const char* file) {
    for (size_t i = 0; i < ICON_SVG_COUNT; i++) {
        if (!strcmp(ICON_SVG_TABLE[i].file, file)) return &ICON_SVG_TABLE[i];
    }
    return nullptr;
}

struct RasterIcon {
    lv_img_dsc_t dsc = {};
    uint16_t* buf = nullptr;      /* RGB565A8: w*h*2 color + w*h alpha */
    bool ok = false;
};

static RasterIcon apps_[ICON_COUNT];
static RasterIcon sys_[SYS_COUNT];
static bool deployedToLittleFS_ = false;
static bool migrated_ = false;
static bool inited_ = false;

bool svgDeployed() { return storage.exists(storage.path(String(ICON_DIR) + "/app_arcade.svg")); }
bool migratedToSd() { return migrated_; }

/* ---------------- filesystem plumbing ---------------- */
static bool fsReadBin(const String& abs, uint8_t* dst, size_t n) {
    storage.lock();
    File f = storage.fs().open(abs, "r");
    storage.unlock();
    if (!f) return false;
    size_t rd = f.read(dst, n);
    f.close();
    return rd == n;
}

static bool fsWriteBin(const String& abs, const uint8_t* src, size_t n) {
    storage.lock();
    File f = storage.fs().open(abs, "w");
    storage.unlock();
    if (!f) return false;
    size_t w = f.write(src, n);
    f.close();
    return w == n;
}

static bool fsReadText(const String& abs, String& out) {
    return storage.readFileToString(abs, out);
}

static bool fsWriteText(const String& abs, const String& data) {
    return storage.writeStringToFile(abs, data);
}

/* ---------------- deploy ---------------- */
static void deploySvgs() {
    storage.mkdirs(storage.path(ICON_DIR));
    bool toLittleFS = !storage.isSD();
    for (size_t i = 0; i < ICON_SVG_COUNT; i++) {
        String abs = storage.path(String(ICON_DIR) + "/" + ICON_SVG_TABLE[i].file);
        if (storage.exists(abs)) continue;
        if (fsWriteText(abs, ICON_SVG_TABLE[i].svg)) {
            if (toLittleFS) deployedToLittleFS_ = true;
        }
    }
}

/* ---------------- rasterize ---------------- */
static bool rasterizeSvgTo(const char* svgText, int w, int h, uint16_t* colorBuf,
                           uint8_t* alphaBuf) {
    /* nsvgParse modifies the string: work on a heap copy */
    char* text = (char*)malloc(strlen(svgText) + 1);
    if (!text) return false;
    strcpy(text, svgText);

    NSVGimage* img = nsvgParse(text, "px", 96.0f);
    if (!img || img->width <= 0) {
        if (img) nsvgDelete(img);
        free(text);
        return false;
    }
    float scale = (float)w / img->width;

    NSVGrasterizer* rast = nsvgCreateRasterizer();
    bool ok = false;
    if (rast) {
        uint8_t* rgba = (uint8_t*)malloc((size_t)w * h * 4);   /* short-lived, internal */
        if (rgba) {
            nsvgRasterize(rast, img, 0, 0, scale, rgba, w, h, w * 4);
            for (int i = 0; i < w * h; i++) {
                const uint8_t* px = rgba + i * 4;
                /* RGB888 -> RGB565 */
                uint16_t c = (uint16_t)(((px[0] & 0xF8) << 8) | ((px[1] & 0xFC) << 3) | (px[2] >> 3));
                colorBuf[i] = c;
                alphaBuf[i] = px[3];
            }
            ok = true;
            free(rgba);
        }
        nsvgDeleteRasterizer(rast);
    }
    nsvgDelete(img);
    free(text);
    return ok;
}

/* pack RGB565A8: color planes first, alpha plane after (LVGL 8 format) */
static bool packA8(const uint16_t* color, const uint8_t* alpha, int w, int h,
                   uint8_t** out, size_t* outSize) {
    size_t colorBytes = (size_t)w * h * 2;
    size_t alphaBytes = (size_t)w * h;
    size_t total = colorBytes + alphaBytes;
    uint8_t* buf = (uint8_t*)heap_caps_malloc(total, MALLOC_CAP_SPIRAM);
    if (!buf) buf = (uint8_t*)malloc(total);
    if (!buf) return false;
    memcpy(buf, color, colorBytes);
    memcpy(buf + colorBytes, alpha, alphaBytes);
    *out = buf;
    *outSize = total;
    return true;
}

static bool loadCached(const String& cacheAbs, int w, int h, RasterIcon& out) {
    size_t need = (size_t)w * h * 3;
    uint8_t* buf = (uint8_t*)heap_caps_malloc(need, MALLOC_CAP_SPIRAM);
    if (!buf) buf = (uint8_t*)malloc(need);
    if (!buf) return false;
    if (!fsReadBin(cacheAbs, buf, need)) {
        heap_caps_free(buf);
        return false;
    }
    out.buf = (uint16_t*)buf;
    out.dsc.header.always_zero = 0;
    out.dsc.header.reserved = 0;
    out.dsc.header.w = w;
    out.dsc.header.h = h;
    out.dsc.header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
    out.dsc.data_size = need;
    out.dsc.data = (const uint8_t*)buf;
    out.ok = true;
    return true;
}

static bool rasterizeAndCache(const char* svgText, const String& cacheAbs,
                              int w, int h, RasterIcon& out) {
    uint16_t* color = (uint16_t*)heap_caps_malloc((size_t)w * h * 2, MALLOC_CAP_SPIRAM);
    uint8_t* alpha = (uint8_t*)heap_caps_malloc((size_t)w * h, MALLOC_CAP_SPIRAM);
    if (!color || !alpha) {
        if (color) heap_caps_free(color);
        if (alpha) heap_caps_free(alpha);
        return false;
    }
    bool ok = rasterizeSvgTo(svgText, w, h, color, alpha);
    if (ok) {
        uint8_t* packed = nullptr;
        size_t packedSize = 0;
        if (packA8(color, alpha, w, h, &packed, &packedSize)) {
            fsWriteBin(cacheAbs, packed, packedSize);   /* cache best-effort */
            out.buf = (uint16_t*)packed;
            out.dsc.header.always_zero = 0;
            out.dsc.header.reserved = 0;
            out.dsc.header.w = w;
            out.dsc.header.h = h;
            out.dsc.header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
            out.dsc.data_size = packedSize;
            out.dsc.data = (const uint8_t*)packed;
            out.ok = true;
        }
    }
    heap_caps_free(color);
    heap_caps_free(alpha);
    return out.ok;
}

static void loadIcon(const char* file, const char* svgText, int w, int h, RasterIcon& out) {
    String cacheAbs = storage.path(String(CACHE_DIR) + "/" + file + ".bin");
    storage.mkdirs(storage.path(CACHE_DIR));
    if (loadCached(cacheAbs, w, h, out)) return;
    String svg;
    if (!fsReadText(storage.path(String(ICON_DIR) + "/" + file), svg)) return;
    if (svg.length() < 40) return;
    rasterizeAndCache(svg.c_str(), cacheAbs, w, h, out);
}

/* ---------------- migration LittleFS -> SD ---------------- */
static void copyFallbackFile(const String& rel) {
    /* read via explicit /fs path (the file may only exist in LittleFS) */
    String data;
    if (!storage.readFileToString(storage.path(String("/fs") + rel), data)) return;
    fsWriteText(storage.path(rel), data);   /* active fs is SD now */
    storage.removeFromFallback(rel);
}

void onSdChanged(bool present) {
    if (!inited_) return;
    if (present && deployedToLittleFS_ && !migrated_) {
        /* copy icons + cache to the card, then free the fallback copy */
        deploySvgs();
        for (size_t i = 0; i < ICON_SVG_COUNT; i++)
            copyFallbackFile(String(ICON_DIR) + "/" + ICON_SVG_TABLE[i].file);
        rasterizeAllIfNeeded();   /* re-render any missing cache into SD */
        storage.log("icons migrated LittleFS -> SD");
        migrated_ = true;
    }
}

/* ---------------- init ---------------- */
bool init() {
    if (inited_) return true;
    deploySvgs();

    /* app icons 64x64, keyed by file order = IconId order */
    static const char* APP_FILES[ICON_COUNT] = {
        "app_arcade.svg", "app_player.svg", "app_killswitch.svg", "app_led.svg",
        "app_tuner.svg", "app_settings.svg", "app_arcade.svg", "app_arcade.svg",
        "app_arcade.svg", "app_fx.svg", "app_setlist.svg",
    };
    static const char* SYS_FILES[SYS_COUNT] = {
        "sys_wifi.svg", "sys_bt.svg", "sys_midi.svg", "sys_espnow.svg",
        "sys_sd.svg", "sys_battery.svg", "sys_brightness.svg", "sys_volume.svg",
        "sys_scene.svg", "sys_reboot.svg", "sys_cache.svg", "sys_led.svg",
        "sys_radio.svg", "sys_pair.svg",
    };

    for (int i = 0; i < ICON_COUNT; i++) {
        const char* key = APP_FILES[i];
        const IconSvgEntry* e = findSvg(key);
        if (e) loadIcon(key, e->svg, 64, 64, apps_[i]);
    }
    for (int i = 0; i < SYS_COUNT; i++) {
        const IconSvgEntry* e = findSvg(SYS_FILES[i]);
        if (e) loadIcon(SYS_FILES[i], e->svg, 24, 24, sys_[i]);
    }
    inited_ = true;
    return true;
}

/* rasterize anything still missing (used after the SD migration) */
void rasterizeAllIfNeeded() {
    if (!inited_) return;
    static const char* APP_FILES[ICON_COUNT] = {
        "app_arcade.svg", "app_player.svg", "app_killswitch.svg", "app_led.svg",
        "app_tuner.svg", "app_settings.svg", "app_arcade.svg", "app_player.svg",
        "app_killswitch.svg", "app_fx.svg", "app_setlist.svg",
    };
    static const char* SYS_FILES[SYS_COUNT] = {
        "sys_wifi.svg", "sys_bt.svg", "sys_midi.svg", "sys_espnow.svg",
        "sys_sd.svg", "sys_battery.svg", "sys_brightness.svg", "sys_volume.svg",
        "sys_scene.svg", "sys_reboot.svg", "sys_cache.svg", "sys_led.svg",
        "sys_radio.svg", "sys_pair.svg",
    };
    for (int i = 0; i < ICON_COUNT; i++) {
        if (apps_[i].ok) continue;
        const IconSvgEntry* e = findSvg(APP_FILES[i]);
        if (e) loadIcon(APP_FILES[i], e->svg, 64, 64, apps_[i]);
    }
    for (int i = 0; i < SYS_COUNT; i++) {
        if (sys_[i].ok) continue;
        const IconSvgEntry* e = findSvg(SYS_FILES[i]);
        if (e) loadIcon(SYS_FILES[i], e->svg, 24, 24, sys_[i]);
    }
}

const lv_img_dsc_t* appIcon(uint8_t appId) {
    if (appId >= ICON_COUNT || !apps_[appId].ok) return nullptr;
    return &apps_[appId].dsc;
}

const lv_img_dsc_t* sysIcon(uint8_t sysId) {
    if (sysId >= SYS_COUNT || !sys_[sysId].ok) return nullptr;
    return &sys_[sysId].dsc;
}

}  // namespace icon_manager
