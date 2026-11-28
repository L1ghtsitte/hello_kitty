#include "ota_updater.h"
#include "storage_manager.h"
#include <Update.h>
#include <esp_ota_ops.h>
#include <Preferences.h>

namespace ota {

static std::atomic<size_t> written_{0};
static std::atomic<bool> readyReboot_{false};
static std::atomic<bool> failed_{false};

bool beginChunk() {
    written_.store(0);
    failed_.store(false);
    /* UPDATE_SIZE_UNKNOWN: Update fills the whole inactive ota_x slot */
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
        storage.log(String("OTA begin failed: ") + Update.errorString());
        return false;
    }
    storage.log("OTA upload started");
    return true;
}

size_t writeChunk(uint8_t* data, size_t n) {
    size_t w = Update.write(data, n);
    written_.fetch_add(w);
    return w;
}

bool endUpload() {
    bool ok = Update.end(true);   /* verify image + set boot partition */
    if (ok) {
        Preferences prefs;
        prefs.begin("ota", false);
        prefs.putBool("pending", true);
        prefs.end();
        readyReboot_.store(true);
        storage.log("OTA flash complete, rebooting");
    } else {
        failed_.store(true);
        storage.log(String("OTA end failed: ") + Update.errorString());
        Update.abort();
    }
    return ok;
}

void abortUpload() {
    if (Update.isRunning()) Update.abort();
    failed_.store(true);
}

bool inProgress() { return Update.isRunning(); }
bool readyToReboot() { return readyReboot_.load(); }
uint32_t writtenBytes() { return written_.load(); }

int progressPct() {
    /* fraction of the OTA slot (6.25 MB); honest 0..99 until verified */
    const uint32_t slot = 6 * 1024 * 1024 + 512 * 1024;
    uint32_t pct = (uint32_t)((uint64_t)written_.load() * 100 / slot);
    if (pct > 99) pct = 99;
    return (int)pct;
}

void markValid() {
    Preferences prefs;
    prefs.begin("ota", true);
    bool pending = prefs.getBool("pending", false);
    prefs.end();
    if (pending) {
        /* setup() survived: bless the new image so the bootloader keeps it */
        const esp_partition_t* running = esp_ota_get_running_partition();
        esp_ota_mark_app_valid_cancel_rollback();
        prefs.begin("ota", false);
        prefs.putBool("pending", false);
        prefs.end();
        storage.log(String("OTA image validated on slot ") + running->label);
    }
}

}  // namespace ota
