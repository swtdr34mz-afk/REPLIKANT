/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (REPLIKANT) */
/* The factory programs: Init and three SIGNATURE sounds to learn from - the rest is yours. */
#include "replikant.h"

namespace rpl
{
namespace
{
struct Preset {
    const char *name;
    float v[NPARAMS];
};
/*                  TIME_L TIME_R EDIT FB_L  FB_R  MIX   MOD   TONE  DIVL DIVR PATH RATE  WAVE PHASE SMOG  LIFE  DUCK SYNC TRAILS ON FRZ OSC  MOD_R RATE_R WAVE_R RAIN */
const Preset PRESETS[] = {
    {"INIT",       {420,  420,   0,   0.42f, 0.42f, 0.35f, 0.2f, 0.5f, 0,   1,   0,   0.3f, 0,   1,    0.2f, 0.3f, 0.0f, 0,   1,     1, 0,  0, 0.2f, 0.3f, 0, 0.0f}},
    /* the pad: long and wide, smeared into a slow cloud, the two lines drifting against each other */
    {"NEONREGEN",  {760,  760,   0,   0.68f, 0.72f, 0.45f, 0.38f, 0.42f, 0,  1,   0,   0.22f, 0,  2,    0.75f, 0.35f, 0.15f, 0, 1,     1, 0,  0, 0.38f, 0.22f, 0, 0.3f}},
    /* the poly lead: dotted eighths thrown from side to side, they step aside while you play */
    {"SPINNER",    {500,  500,   0,   0.5f, 0.5f,  0.3f,  0.15f, 0.55f, 1,  1,   1,   0.35f, 0,  1,    0.15f, 0.2f, 0.35f, 0,  1,     1, 0,  0, 0.15f, 0.35f, 0, 0.0f}},
    /* the bass: a short slap that gets older every time it comes back */
    {"VERFALL",    {140,  180,   0,   0.55f, 0.5f,  0.28f, 0.1f, 0.4f,  0,  0,   0,   0.5f,  2,  1,    0.05f, 0.85f, 0.25f, 0, 1,     1, 0,  0, 0.1f, 0.5f, 2, 0.15f}},
};
constexpr int N = (int)(sizeof PRESETS / sizeof PRESETS[0]);
static_assert(NPARAMS == 26, "the preset table follows params.inc");
}

int numPresets() { return N; }
const char *presetName(int i) { return i >= 0 && i < N ? PRESETS[i].name : ""; }
void presetValues(int i, float *v)
{
    for (int k = 0; k < NPARAMS; ++k)
        v[k] = i >= 0 && i < N ? PRESETS[i].v[k] : PARAMS[k].def;
}
}
