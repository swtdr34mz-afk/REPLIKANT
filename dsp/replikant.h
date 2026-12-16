/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (REPLIKANT) */
/* REPLIKANT: a stereo analog delay pedal, two bucket-brigade lines (left and right), with a replicant's extras.
 *
 *   in -> the two lines, arranged by PATH:
 *           PARALLEL   left into left, right into right, each feeding itself back
 *           PING-PONG  the input into the left line; the left line throws into the right (FEEDBACK L), the right
 *                      back into the left (FEEDBACK R)
 *           SERIES     the input into the left line, the left line into the right one; each feeds itself back
 *         each line: a bucket-brigade delay (the longer the time, the lower its clock: darker, a little grainier),
 *         the compander's soft ceiling, TONE (a tilt), wobbled by the LFO (MOD, RATE, WAVE, PHASE between the lines)
 *         in the loop: SMOG (diffusers: every pass smears it further into a cloud), LIFESPAN (every pass ages:
 *         darker, thinner, a slow wander, a little grit)
 *      -> DUCK (the repeats step aside while the input plays) -> MIX -> safety net -> out
 *
 *   TIME     each line's quarter note in ms (80 .. 1200), or with SYNC the host's tempo in note values; DIV L/R take
 *            a quarter, a dotted eighth or an eighth of it.
 *   FREEZE   the loop is held as it is: no new input, no loss.
 *   OSC      held, the feedback climbs past one and the lines sing; let go, it falls back to the knobs.
 *
 * No JUCE in here. All calls from the audio thread except prepare(). In place is fine (in == out). */
#pragma once
#include <cstdint>
#include <memory>

namespace rpl
{
enum Kind { C, S, K };

#define P(e, id, name, mn, mx, def, kind) e,
enum ParamId {
#include "params.inc"
    NPARAMS
};
#undef P

struct ParamDef {
    const char *id, *name;
    float min, max, def;
    int kind;
};
extern const ParamDef PARAMS[NPARAMS];
int paramIndex(const char *id);
void paramText(int i, float v, char *out, int n);
int numChoices(int i);                      /* a K parameter's number of positions */
const char *choiceName(int i, int k);       /* its names */

int syncNote(float ms);                    /* with SYNC: the note value TIME picks (0 .. 7) */
const char *syncNoteName(float ms);        /* 1/16 .. 1/1 */
constexpr float MAX_SECONDS = 2.5f;         /* the longest a line gets (with SYNC at slow tempos) */

/* the presets: Init and the SIGNATURE sounds */
int numPresets();
const char *presetName(int i);
void presetValues(int i, float *v);   /* fills all NPARAMS */

class Engine
{
  public:
    Engine();
    ~Engine();
    void prepare(double sampleRate, int maxBlock);
    void reset();
    void setParam(int i, float v);    /* in the parameter's own units */
    float param(int i) const;
    void setTempo(double bpm);        /* the host's tempo (0: none) */

    void process(const float *inL, const float *inR, float *outL, float *outR, int n);
    int latency() const { return 0; }
    bool sleeping() const;            /* silence in, nothing ringing: nothing computed */

    /* for the panel */
    float lineMs(int side) const;     /* each line's time now (after DIV and SYNC), ms */
    float lineLevel(int side) const;  /* each line's output peak, linear */
    float lfo(int side) const;        /* -1..1 */
    float duckGain() const;           /* 0..1 */
    float loopGain() const;           /* the feedback as it is now (OSC, FREEZE): 0..~1.2 */
    float inLevel() const, outLevel() const;

    struct Impl;

  private:
    std::unique_ptr<Impl> d;
};
}
