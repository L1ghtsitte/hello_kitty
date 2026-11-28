/**
 * Injection points used by the SDL2 simulator loop to emulate hardware:
 * guitar strums/palm-mutes, the EC11 knob, the footswitch and the
 * battery level.
 */
#pragma once
#include "guitar_dsp.h"

namespace sim {

/* guitar signal */
void strum(float pitchHz, float power, GuitarTone tone);   /* onset + decay */
void gate(bool held);                                      /* sustain while held */
void silence();

/* EC11 encoder */
void encoderSteps(int n);
void encoderClick();
void encoderHold(bool down);

/* footswitch */
void extClick();

/* battery */
void setBattery(int pct);
void batteryDelta(int pct);

/* wireless quick toggles */
void bleToggle();

/* ESP-NOW monitor stub (sim: state only, no radio) */
void espnowToggle(bool on);

/* GuitarFx stub (sim: state only, no DSP) */
void fxSetBypass(bool b);

}  // namespace sim
