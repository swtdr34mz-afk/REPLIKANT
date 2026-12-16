/* REPLIKANT's offline manual (short; the homepage manual says more) */
#pragma once
#include "SwtdHelp.h"

static const swtd::ManLine kManual[] = {
    { 'P', "A stereo analog delay pedal: two bucket-brigade lines, left and right, warm and a little grainy. Plus a replicant's extras: SMOG, LIFESPAN, RAIN, DUCK and FREEZE.", "" },
    { 'H', "Echoes in 10 seconds", "" },
    { 'R', "STEP 1", "Put REPLIKANT on a track, or on a send with MIX all the way up (maker swtdr34mz)." },
    { 'R', "STEP 2", "Tap TAP / OSC in time, or set TIME. FEEDBACK L and R: how long it rings." },
    { 'R', "STEP 3", "Turn SMOG for a cloud, LIFESPAN to let every repeat age, RAIN to let it fall apart in drops. Hold TAP / OSC on the drop." },
    { 'H', "How it works", "" },
    { 'P', "TIME is a quarter note (80 to 1200 ms); DIV L and DIV R take a quarter, a dotted eighth or an eighth of it for each line. MOD // TIME picks what TIME, MOD, MOD RATE, WAVE and the taps set: both lines (SYNC), only L or only R. FEEDBACK PATH: P parallel, PP ping-pong (left throws to right and back), S series (left into right). The longer the time, the darker the repeats - like the chips' clock. TONE tilts the repeats, flat at noon. MIX: about two o'clock is 50/50; all the way up only the repeats, for a send. FEEDBACK all the way up runs into oscillation. SYNC on HOST: TIME picks note values from the host's tempo.", "" },
    { 'H', "The footswitches", "" },
    { 'P', "BYPASS (with TRAILS on the repeats ring out). FREEZE holds the loop forever, no new input. TAP / OSC: tap it twice for the time; hold it and the lines sing until you let go. All can be learned to a pad: right-click, MIDI Learn.", "" },
    { 0, nullptr, nullptr },
};
