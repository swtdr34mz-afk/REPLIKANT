/* the tooltips' words, from the REPLIKANT manual (swtdr34mz-afk.github.io/manuals/replikant/). */
#pragma once
#include "SwtdHelp.h"

static const swtd::TipText kTips[] = {
    { "FEEDBACK L", u8"How often the left line comes back. All the way up it nearly sings." },
    { "FEEDBACK R", u8"How often the right line comes back. In PING-PONG: how much returns to the left." },
    { "MIX", u8"How loud the repeats are: about two o'clock is 50/50, all the way up only the repeats (for a send)." },
    { "MOD", u8"How deep the lines wobble: chorus at a little, warble at a lot. MOD // TIME picks which line." },
    { "TIME", u8"The quarter note, 80 to 1200 ms. MOD // TIME picks which line it sets." },
    { "TONE", u8"A tilt on the repeats: darker to the left, brighter to the right, flat at noon." },
    { "DIV L", u8"The left line: a quarter, a dotted eighth or an eighth of TIME." },
    { "DIV R", u8"The right line: a quarter, a dotted eighth or an eighth of TIME." },
    { "FEEDBACK PATH", u8"P: parallel. PP: ping-pong, left to right and back. S: series, left into right." },
    { "MOD // TIME", u8"What TIME, MOD, MOD RATE, WAVE and the taps set: both lines (SYNC), only L or only R." },
    { "SMOG", u8"Smears the repeats into a cloud, more with every pass." },
    { "LIFESPAN", u8"Every repeat ages: darker, thinner, a slow wander, a little grit." },
    { "RAIN", u8"The repeats break into drops that fall across the stereo field, more with every pass - like tears in rain." },
    { "DUCK", u8"The repeats step aside while you play and come back in the gaps." },
    { "MOD RATE", u8"How fast the lines wobble, 0.05 to 8 Hz. MOD // TIME picks which line." },
    { "WAVE", u8"The wobble's shape: sine, square or random steps. MOD // TIME picks which line." },
    { "PHASE", u8"The right line's wobble against the left one: 0, 90 or 180 degrees (wider)." },
    { "SYNC", u8"FREE: TIME in ms. HOST: TIME picks note values from the host's tempo." },
    { "TRAILS", u8"ON: the repeats ring out after BYPASS. OFF: they stop with it." },
    { "BYPASS", u8"In or out. With TRAILS on, the repeats ring out." },
    { "FREEZE", u8"Holds the loop as it is, forever. Nothing new gets in." },
    { "TAP / OSC", u8"Tap twice for the time. Hold it: the feedback runs away and the lines sing." },
    { "PROGRAM", u8"Turn: the next sound. Click: all sounds, save your own." },
    { "DISPLAY", u8"Where each line's repeats fall and how loud. Click: the sounds." },
};
