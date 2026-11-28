/**
 * First Boot & Calibration Wizard.
 * Runs after the boot splash when /system/config.json has
 * "system.calibrated": false. Steps: touch check -> encoder check ->
 * guitar noise-floor calibration -> killswitch opto + WS2812B flash
 * test -> battery voltage input (multimeter). Sets calibrated: true.
 */
#pragma once

namespace wizard {

bool needed();
void start();        /* loads the wizard screen */
bool active();

}  // namespace wizard
