/**
 * OTA updater: streams firmware.bin from the web studio into the second
 * OTA partition (partitions.csv: ota_0/ota_1), with a device-side
 * progress overlay. After flashing the device reboots; the new firmware
 * marks itself valid once setup() completes (rollback guard: if the new
 * image crashes before marking, power-cycle three times and the
 * bootloader falls back to the previous slot).
 */
#pragma once
#include <Arduino.h>
#include <atomic>

namespace ota {

bool beginChunk();                          /* Update.begin on ota_x */
size_t writeChunk(uint8_t* data, size_t n); /* streaming chunks */
bool endUpload();                           /* finalize + request reboot */
void abortUpload();

bool inProgress();
bool readyToReboot();
uint32_t writtenBytes();
int progressPct();                          /* vs OTA partition size, 0..99 */

void markValid();                           /* next-boot self-validation */

}  // namespace ota
