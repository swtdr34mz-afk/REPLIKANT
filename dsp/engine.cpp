/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (REPLIKANT) */
#include "replikant.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace rpl
{
#define P(e, id, name, mn, mx, def, kind) {id, name, mn, mx, def, kind},
const ParamDef PARAMS[NPARAMS] = {
#include "params.inc"
};
#undef P

namespace
{
const char *const EDIT_N[] = {"SYNC", "L", "R"};
const char *const DIV_N[] = {"1/4", "1/8.", "1/8"};
const char *const PATH_N[] = {"PARALLEL", "PING-PONG", "SERIES"};
const char *const WAVE_N[] = {"SINE", "SQUARE", "RANDOM"};
const char *const PHASE_N[] = {"0", "90", "180"};
}

int numChoices(int i) { return i >= 0 && i < NPARAMS && PARAMS[i].kind == K ? (int)PARAMS[i].max + 1 : 0; }
const char *choiceName(int i, int k)
{
    const char *const *t = i == EDIT ? EDIT_N : i == DIVL || i == DIVR ? DIV_N : i == PATH ? PATH_N : i == WAVE || i == WAVER ? WAVE_N
                         : i == PHASE ? PHASE_N : nullptr;
    const int n = numChoices(i);
    return t && n > 0 ? t[std::max(0, std::min(n - 1, k))] : "";
}

int paramIndex(const char *id)
{
    for (int i = 0; i < NPARAMS; ++i)
        if (!std::strcmp(PARAMS[i].id, id))
            return i;
    return -1;
}

void paramText(int i, float v, char *out, int n)
{
    if (i < 0 || i >= NPARAMS) {
        std::snprintf(out, (size_t)n, "?");
        return;
    }
    if (PARAMS[i].kind == S) {
        std::snprintf(out, (size_t)n, "%s", v >= 0.5f ? "ON" : "OFF");
        return;
    }
    if (PARAMS[i].kind == K) {
        std::snprintf(out, (size_t)n, "%s", choiceName(i, (int)std::lround(v)));
        return;
    }
    if (i == TIMEL || i == TIMER) {
        std::snprintf(out, (size_t)n, "%.0f ms", v);
        return;
    }
    if (i == RATE || i == RATER) {
        const float hz = 0.05f * std::pow(160.0f, std::max(0.0f, std::min(1.0f, v)));
        std::snprintf(out, (size_t)n, hz < 1.0f ? "%.2f Hz" : "%.1f Hz", hz);
        return;
    }
    if (i == TONE) {
        std::snprintf(out, (size_t)n, v < 0.47f ? "DARK %.0f" : v > 0.53f ? "BRIGHT %.0f" : "FLAT", std::fabs(v - 0.5f) * 200.0f);
        return;
    }
    std::snprintf(out, (size_t)n, "%.0f %%", v * 100.0f);
}

/* the note values TIME picks with SYNC (in quarters), the knob's range split evenly */
static const float NOTES[] = {0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 4.0f};
static const char *const NOTE_N[] = {"1/16", "1/8T", "1/8", "1/8.", "1/4", "1/4.", "1/2", "1/1"};
constexpr int NNOTES = 8;
int syncNote(float ms) { return std::max(0, std::min(NNOTES - 1, (int)std::lround((ms - 80.0f) / 1120.0f * (NNOTES - 1)))); }
const char *syncNoteName(float ms) { return NOTE_N[syncNote(ms)]; }

namespace
{
constexpr float PI = 3.14159265358979f, TWO_PI = 6.28318530717959f;
constexpr int CR = 16;                        /* control rate */
constexpr float CEIL = 0.97f, KNEE = 0.9f;    /* -0.3 dBFS: only a safety net */
constexpr float STAGES = 16384.0f;            /* four 4096-stage chips per line */
constexpr float SILENT = 1.0e-5f;
constexpr float CREF = 0.25f;               /* the compander's unity level */             /* -100 dB */
constexpr int NAP = 4;                        /* SMOG's diffusers per line */
const float AP_MS[2][NAP] = {{3.1f, 4.7f, 7.3f, 9.9f}, {3.7f, 5.3f, 6.9f, 10.3f}};

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
inline float ftanh(float x)
{
    x = clampf(x, -4.5f, 4.5f);
    const float x2 = x * x;
    return clampf(x * (27.0f + x2) / (27.0f + 9.0f * x2), -1.0f, 1.0f);
}
inline float logmap(float x, float lo, float hi) { return lo * std::pow(hi / lo, clampf(x, 0.0f, 1.0f)); }
inline float db(float d) { return std::pow(10.0f, d / 20.0f); }
inline float coef(float ms, float sr) { return 1.0f - std::exp(-1000.0f / (std::max(0.01f, ms) * sr)); }

struct Rng {
    uint32_t s = 0x9e3779b9u;
    float next()   /* -1..1 */
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return (float)(int32_t)s * (1.0f / 2147483648.0f);
    }
};

struct Svf {   /* topology-preserving state-variable low-pass */
    float a1 = 0, a2 = 0, a3 = 0, s1 = 0, s2 = 0;
    void set(float fc, float q, float sr)
    {
        const float g = std::tan(PI * clampf(fc, 5.0f, 0.45f * sr) / sr), k = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    float lp(float x)
    {
        const float v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0f * v1 - s1;
        s2 = 2.0f * v2 - s2;
        return v2;
    }
    void clear() { s1 = s2 = 0; }
};

struct OnePole {
    float a = 1, z = 0;
    void set(float fc, float sr) { a = 1.0f - std::exp(-TWO_PI * fc / sr); }
    float lp(float x) { return z += a * (x - z); }
    float hp(float x) { return x - lp(x); }
    void clear() { z = 0; }
};

struct Allpass {   /* Schroeder: with g = 0 a plain delay, so SMOG off changes nothing but the time it takes */
    std::vector<float> b;
    int w = 0;
    void init(int len) { b.assign((size_t)std::max(1, len), 0.0f), w = 0; }
    float run(float x, float g)
    {
        const float d = b[(size_t)w];
        const float v = x + g * d;
        b[(size_t)w] = v;
        if (++w >= (int)b.size())
            w = 0;
        return d - g * v;
    }
    int len() const { return (int)b.size(); }
    void clear() { std::fill(b.begin(), b.end(), 0.0f); }
};

/* one bucket-brigade line: the buffer, the clock's filters, the compander, the aging and the diffusers */
struct Line {
    std::vector<float> b, g;   /* the signal, and the compressor's gain that went in with it */
    int w = 0, mask = 0;
    Svf aa, recon;              /* before and after the chips: the lower the clock, the darker */
    OnePole tilt, hp, age;      /* TONE, the low cut (LIFESPAN raises it), LIFESPAN's own darkening */
    Allpass ap[NAP];
    int apSum = 0;
    float D = 0;                /* the read point now, samples (glides like a BBD clock) */
    float y = 0;                /* the last output (into the paths) */
    float yRaw = 0;             /* the same before the read side's filters (for FREEZE) */
    float wander = 0, wanderT = 0, flick = 1, flickT = 1;
    float pk = 0;
    /* the analog flavour: the tape stage on the way out (pre-/de-emphasis round a saturation with a memory, the
       head's bass bump), wow and flutter, the chips' sample-and-hold at their clock */
    OnePole emph, deemph, bump1, bump2;
    float hyst = 0, wowPh = 0, flPh = 0, shPh = 0, shVal = 0;
    void init(int n, float sr, int side)
    {
        int s = 1;
        while (s < n)
            s <<= 1;
        b.assign((size_t)s, 0.0f);
        g.assign((size_t)s, 1.0f);
        mask = s - 1;
        apSum = 0;
        for (int k = 0; k < NAP; ++k) {
            ap[k].init((int)std::lround(AP_MS[side][k] * 0.001f * sr));
            apSum += ap[k].len();
        }
        clear();
    }
    void clear()
    {
        std::fill(b.begin(), b.end(), 0.0f);
        std::fill(g.begin(), g.end(), 1.0f);
        w = 0;
        aa.clear(), recon.clear(), tilt.clear(), hp.clear(), age.clear();
        emph.clear(), deemph.clear(), bump1.clear(), bump2.clear();
        hyst = shVal = 0;
        for (auto &a : ap)
            a.clear();
        y = yRaw = 0;
        pk = 0;
    }
    float read(float delay) const   /* cubic (Hermite), delay >= 2 */
    {
        const float rp = (float)w - delay;
        const int i = (int)std::floor(rp);
        const float f = rp - (float)i;
        const float y0 = b[(size_t)((i - 1) & mask)], y1 = b[(size_t)(i & mask)], y2 = b[(size_t)((i + 1) & mask)],
                    y3 = b[(size_t)((i + 2) & mask)];
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
    float gainAt(float delay) const { return g[(size_t)(((int)std::lround((float)w - delay)) & mask)]; }
    void write(float x, float gain)
    {
        b[(size_t)w] = x;
        g[(size_t)w] = gain;
        w = (w + 1) & mask;
    }
};
}

/* a drop of RAIN: a short, windowed piece read out of a line, now and then an octave up, placed somewhere in the field */
struct Drop {
    bool on = false;
    int line = 0;
    float d = 0, rate = 1, t = 0, len = 1, gl = 0, gr = 0;
};
constexpr int NDROPS = 24;

struct Engine::Impl {
    float sr = 48000.0f;
    float p[NPARAMS];
    double bpm = 0.0;
    Line ln[2];
    Rng rng;
    int cc = 0;
    Drop drops[NDROPS];
    float dropAcc = 0, rainOut[2] = {}, rainSm = 0;

    /* control-rate values */
    float targetD[2] = {}, lineT[2] = {420, 420};
    float fbk[2] = {}, depthS = 0, rateHz[2] = {1, 1}, ap_g = 0, gl = 1, gh = 1, lifeDrive = 1, lifeMix = 0, noiseAmt = 0;
    float flickAmt = 0, wanderAmt[2] = {};
    float clockInc[2] = {1, 1}, tapeDrive = 1.6f, hystA = 1, wowA = 0, flA = 0;
    float glideA = 0, wanderA = 0, flickA = 0;

    /* smoothed */
    float onSm = 1, frzSm = 0, oscSm = 0, mixSm = 0.35f, depthSm[2] = {0.2f, 0.2f};
    float cEnv[2] = {}, eEnv[2] = {}, cA = 1, cR = 1;   /* the compander (NE570 style): squeeze in, stretch out */
    float env = 0, duckG = 1;
    float lfoPh[2] = {}, rnd[2] = {}, rndT[2] = {}, lfoOut[2] = {};
    float inPk = 0, outPk = 0, loopNow = 0;
    int quiet = 0;
    bool asleep = false, cleared = false;

    Impl()
    {
        for (int i = 0; i < NPARAMS; ++i)
            p[i] = PARAMS[i].def;
    }

    void prepare(double rate)
    {
        sr = (float)rate;
        for (int s = 0; s < 2; ++s)
            ln[s].init((int)(MAX_SECONDS * sr) + 64, sr, s);
        glideA = coef(110.0f, sr);
        cA = coef(1.5f, sr), cR = coef(35.0f, sr);
        hystA = coef(0.09f, sr);
        wowA = 0.0011f * sr / (TWO_PI * 0.55f);   /* (wow: 0.11 % pitch at about half a hertz) */
        flA = 0.00035f * sr / (TWO_PI * 6.3f);    /* (flutter: 0.035 % at 6 Hz) */
        wanderA = coef(900.0f, sr);
        flickA = coef(60.0f, sr);
        reset();
    }

    void reset()
    {
        for (auto &l : ln) {
            l.clear();
            l.wander = l.wanderT = 0;
            l.flick = l.flickT = 1;
        }
        onSm = p[ON] >= 0.5f ? 1.0f : 0.0f;
        frzSm = oscSm = 0;
        mixSm = p[MIX];
        env = 0, duckG = 1;
        lfoPh[0] = lfoPh[1] = 0;
        cEnv[0] = cEnv[1] = eEnv[0] = eEnv[1] = 0;
        depthSm[0] = p[MOD], depthSm[1] = p[MODR];
        inPk = outPk = 0;
        quiet = 0;
        asleep = false;
        cc = 0;
        for (auto &dr : drops)
            dr.on = false;
        dropAcc = 0, rainSm = p[RAIN];
        control();
        for (int s = 0; s < 2; ++s)
            ln[s].D = targetD[s];
    }

    float lineMsFor(int s) const
    {
        const float knob = p[s == 0 ? TIMEL : TIMER];
        const int div = (int)std::lround(p[s == 0 ? DIVL : DIVR]);
        const float dm = div == 0 ? 1.0f : div == 1 ? 0.75f : 0.5f;
        float q = knob;
        if (p[SYNC] >= 0.5f && bpm > 1.0)
            q = (float)(60000.0 / bpm) * NOTES[syncNote(knob)];
        return clampf(q * dm, 30.0f, MAX_SECONDS * 1000.0f - 60.0f);
    }

    void control()
    {
        const float life = p[LIFESPAN], smog = p[SMOG];
        for (int s = 0; s < 2; ++s) {
            Line &l = ln[s];
            if (frzSm < 0.5f)   /* (frozen, the loop keeps its length) */
                lineT[s] = lineMsFor(s);
            const float Ts = lineT[s] * 0.001f;
            targetD[s] = std::max(8.0f, Ts * sr - (float)l.apSum);
            /* the clock: the chips pass half of it, the filters round them sit a little under that */
            const float fclk = STAGES / (2.0f * Ts);
            const float fc = clampf(0.5f * fclk, 5200.0f, 11500.0f);   /* (never duller than a warm digital delay) */
            l.aa.set(fc, 0.62f, sr);
            l.recon.set(fc * 1.08f, 0.54f, sr);
            l.hp.set(38.0f + 260.0f * life * life, sr);
            l.age.set(logmap(1.0f - life, 1400.0f, 16000.0f), sr);
            l.tilt.set(850.0f, sr);
            l.emph.set(2800.0f, sr);
            l.deemph.set(2800.0f, sr);
            l.bump1.set(95.0f, sr);
            l.bump2.set(42.0f, sr);
            clockInc[s] = fclk / sr;
            fbk[s] = 1.1f * std::pow(p[s == 0 ? FBL : FBR], 0.85f);   /* (all the way up: it runs into oscillation, as the original does) */
            wanderAmt[s] = life * (0.0008f * sr + 0.004f * Ts * sr);
        }
        const float t = (p[TONE] - 0.5f) * 2.0f;
        gl = db(-4.5f * t), gh = db(4.5f * t);
        rateHz[0] = 0.05f * std::pow(160.0f, clampf(p[RATE], 0.0f, 1.0f));
        rateHz[1] = 0.05f * std::pow(160.0f, clampf(p[RATER], 0.0f, 1.0f));
        ap_g = 0.72f * std::pow(smog, 0.8f);
        lifeDrive = 1.0f + 0.9f * life;
        lifeMix = std::min(1.0f, life * 3.0f);
        flickAmt = 0.22f * life;
        noiseAmt = 1.6e-4f * (0.5f + life);
        tapeDrive = 1.7f + 1.6f * life;
    }

    float preamp(float x) const
    {
        constexpr float B = 0.08f;
        return (ftanh(1.3f * x + B) - ftanh(B)) / 1.3f;
    }
    /* the tape: highs lifted into a saturation that remembers a little (hysteresis), then lowered again; the head's
       bump round 70 Hz. Every repeat goes through it once more: warmer, rounder, more glue */
    float tape(Line &l, float x)
    {
        const float pre = x + 0.7f * (x - l.emph.lp(x));
        l.hyst += (pre - l.hyst) * hystA;
        const float v = 0.75f * pre + 0.25f * l.hyst;
        const float sat = ftanh(tapeDrive * v) / tapeDrive;
        const float de = sat - 0.41f * (sat - l.deemph.lp(sat));
        return de + 0.22f * (l.bump1.lp(de) - l.bump2.lp(de));
    }

    float lfoValue(float ph, int s)
    {
        const int wv = (int)std::lround(p[s ? WAVER : WAVE]);
        if (wv == 0)
            return std::sin(TWO_PI * ph);
        if (wv == 1)
            return ftanh(5.0f * std::sin(TWO_PI * ph));
        return rnd[s];
    }

    void process(const float *inL, const float *inR, float *outL, float *outR, int n)
    {
        const float a20 = coef(20.0f, sr), aMix = coef(30.0f, sr), aDepth = coef(40.0f, sr);
        const float oscUp = coef(700.0f, sr), oscDn = coef(150.0f, sr);
        const float envA = coef(3.0f, sr), envR = coef(220.0f, sr), duckA = coef(8.0f, sr), duckR = coef(260.0f, sr);
        const float pkDecay = std::exp(-1.0f / (0.25f * sr));
        const bool on = p[ON] >= 0.5f, trails = p[TRAILS] >= 0.5f, frz = p[FREEZE] >= 0.5f, osc = p[OSC] >= 0.5f;
        const int path = (int)std::lround(p[PATH]), ph = (int)std::lround(p[PHASE]);
        const float phOff = ph == 0 ? 0.0f : ph == 1 ? 0.25f : 0.5f;

        /* asleep: silence in, nothing ringing, nothing held - the dry signal only */
        float blockPk = 0;
        for (int i = 0; i < n; ++i)
            blockPk = std::max(blockPk, std::max(std::fabs(inL[i]), std::fabs(inR[i])));
        if (asleep) {
            if (blockPk < SILENT && !frz && !osc) {
                for (int i = 0; i < n; ++i)
                    outL[i] = inL[i], outR[i] = inR[i];
                inPk *= std::pow(pkDecay, (float)n), outPk *= std::pow(pkDecay, (float)n);
                for (auto &l : ln)
                    l.pk = 0;
                return;
            }
            asleep = false;
        }

        float linePk = 0;
        for (int i = 0; i < n; ++i) {
            if (cc == 0)
                control();
            cc = (cc + 1) % CR;

            const float xl = inL[i], xr = inR[i];
            onSm += ((on ? 1.0f : 0.0f) - onSm) * a20;
            if (onSm < 1e-3f && !on)
                onSm = 0;
            if (onSm > 1.0f - 1e-3f && on)
                onSm = 1;
            frzSm += ((frz ? 1.0f : 0.0f) - frzSm) * a20;
            oscSm += ((osc ? 1.0f : 0.0f) - oscSm) * (osc ? oscUp : oscDn);
            mixSm += (p[MIX] - mixSm) * aMix;
            depthSm[0] += (p[MOD] - depthSm[0]) * aDepth;
            depthSm[1] += (p[MODR] - depthSm[1]) * aDepth;

            /* the LFOs, one per line; at the same rate the right one keeps PHASE to the left one */
            const bool locked = std::fabs(rateHz[0] - rateHz[1]) < 1e-4f;
            for (int s = 0; s < 2; ++s) {
                const float prev = lfoPh[s];
                if (s == 1 && locked) {
                    lfoPh[1] = lfoPh[0] + phOff;
                    lfoPh[1] -= std::floor(lfoPh[1]);
                } else {
                    lfoPh[s] += rateHz[s] / sr;
                    if (lfoPh[s] >= 1.0f)
                        lfoPh[s] -= 1.0f;
                }
                if (lfoPh[s] < prev)   /* a new cycle: a new random target */
                    rndT[s] = rng.next();
                rnd[s] += (rndT[s] - rnd[s]) * std::min(1.0f, rateHz[s] * 12.0f / sr);
                lfoOut[s] = lfoValue(lfoPh[s], s);
            }

            /* input: the input envelope for DUCK, and how much reaches the lines (FREEZE, the bypass) */
            const float ain = std::max(std::fabs(xl), std::fabs(xr));
            env += (ain - env) * (ain > env ? envA : envR);
            const float feed = (1.0f - frzSm) * onSm;

            /* read both lines */
            for (int s = 0; s < 2; ++s) {
                Line &l = ln[s];
                l.D += (targetD[s] - l.D) * glideA;
                if (rng.next() > 0.9995f)
                    l.wanderT = rng.next();
                l.wander += (l.wanderT - l.wander) * wanderA;
                l.wowPh += (s ? 0.61f : 0.55f) / sr;
                l.flPh += (s ? 6.7f : 6.3f) / sr;
                if (l.wowPh >= 1.0f) l.wowPh -= 1.0f;
                if (l.flPh >= 1.0f) l.flPh -= 1.0f;
                const float wf = wowA * (std::sin(TWO_PI * l.wowPh) + 0.35f * l.wander) + flA * std::sin(TWO_PI * l.flPh);
                const float depth = depthSm[s] * depthSm[s] * (1.0f - frzSm);
                const float modS = depth * (0.0025f * sr + 0.006f * l.D) * lfoOut[s] + wanderAmt[s] * l.wander * (1.0f - frzSm)
                                 + wf * (1.0f - frzSm);
                const float rd = std::max(4.0f, l.D + modS);
                const float r = l.read(rd);
                l.yRaw = r;
                float rc = l.recon.lp(r);
                {   /* the compander's expander: the chips' signal stretched back (and their hiss pushed down in the gaps) */
                    const float a = std::fabs(rc);
                    eEnv[s] += (a - eEnv[s]) * (a > eEnv[s] ? cA : cR);
                    const float gWas = l.gainAt(rd);   /* (the gain the signal went in with: the expander undoes exactly that) */
                    const float track = std::sqrt(clampf(eEnv[s] / CREF, 0.25f, 4.0f) * gWas);   /* (a real NE570 follows a little late: a hint of breathing) */
                    rc *= clampf(track, 0.85f, 1.15f) / gWas;
                }
                rc = tape(l, rc);
                const float lo = l.tilt.lp(rc);
                l.y = gl * lo + gh * (rc - lo);
            }

            /* RAIN: drops spawned from the lines, more with more RAIN; their sum, and how much of it goes back in */
            rainSm += (p[RAIN] - rainSm) * aMix;
            rainOut[0] = rainOut[1] = 0;
            if (rainSm > 1e-4f) {
                dropAcc += (3.0f + 34.0f * rainSm * rainSm) / sr;
                while (dropAcc >= 1.0f) {
                    dropAcc -= 1.0f;
                    for (auto &dr : drops)
                        if (!dr.on) {
                            dr.on = true;
                            dr.line = rng.next() > 0.0f ? 1 : 0;
                            dr.d = ln[dr.line].D * (0.85f + 0.3f * (0.5f + 0.5f * rng.next())) + 0.004f * sr;
                            dr.rate = rng.next() > 0.6f ? 2.0f : 1.0f + 0.004f * rng.next();   /* (some drops an octave up: they glitter) */
                            dr.len = (0.012f + 0.05f * (0.5f + 0.5f * rng.next())) * sr;
                            dr.t = 0;
                            const float pr = rng.next(), pan = (pr < 0.0f ? -1.0f : 1.0f) * (0.45f + 0.55f * std::fabs(pr));   /* (out to the sides) */
                            dr.gl = std::sqrt(0.5f * (1.0f - pan)), dr.gr = std::sqrt(0.5f * (1.0f + pan));
                            break;
                        }
                }
                for (auto &dr : drops) {
                    if (!dr.on)
                        continue;
                    const float ph = dr.t / dr.len;
                    const float win = 0.5f - 0.5f * std::cos(TWO_PI * ph);
                    const float v = ln[dr.line].read(std::max(4.0f, dr.d)) * win;
                    rainOut[0] += v * dr.gl, rainOut[1] += v * dr.gr;
                    dr.d -= dr.rate - 1.0f;   /* (faster than the tape: it reads ahead) */
                    dr.t += 1.0f;
                    if (dr.t >= dr.len || dr.d < 4.0f)
                        dr.on = false;
                }
                const float norm = 2.6f / std::sqrt(1.0f + 0.06f * (3.0f + 34.0f * rainSm * rainSm));
                rainOut[0] *= norm, rainOut[1] *= norm;
            }

            /* the paths */
            const float fbBase[2] = {fbk[0] + (1.12f - fbk[0]) * oscSm, fbk[1] + (1.12f - fbk[1]) * oscSm};
            float fb[2];
            for (int s = 0; s < 2; ++s)
                fb[s] = fbBase[s] + (1.0f - fbBase[s]) * frzSm;
            loopNow = std::max(fb[0], fb[1]);
            float loopY[2];
            for (int s = 0; s < 2; ++s) {   /* frozen, the loop takes the line's raw output: nothing lost per pass */
                loopY[s] = ln[s].y + (ln[s].yRaw - ln[s].y) * frzSm;
                loopY[s] += (rainOut[s] - loopY[s]) * 0.45f * rainSm * (1.0f - frzSm);   /* (every pass breaks up a little more) */
            }
            /* the input stage: a preamp that leans a little (even harmonics), only on the way into the lines */
            const float pl = preamp(xl), pr = preamp(xr), mono = 0.5f * (pl + pr);
            float w[2];
            if (path == 1) {          /* PING-PONG */
                w[0] = feed * mono + fb[1] * loopY[1];
                w[1] = fb[0] * loopY[0];
            } else if (path == 2) {   /* SERIES */
                w[0] = feed * mono + fb[0] * loopY[0];
                w[1] = feed * loopY[0] + fb[1] * loopY[1];
            } else {                  /* PARALLEL */
                w[0] = feed * pl + fb[0] * loopY[0];
                w[1] = feed * pr + fb[1] * loopY[1];
            }

            /* into the chips: the compander's ceiling, LIFESPAN, the clock's filter, SMOG */
            for (int s = 0; s < 2; ++s) {
                Line &l = ln[s];
                /* the compander's compressor (2:1) in front of the chips, then the chips' own ceiling and hiss */
                const float aw = std::fabs(w[s]);
                cEnv[s] += (aw - cEnv[s]) * (aw > cEnv[s] ? cA : cR);
                const float gc = std::sqrt(CREF / clampf(cEnv[s], CREF / 16.0f, CREF * 16.0f));   /* (2:1 between -24 and +24 dB round CREF) */
                const float gIn = gc + (1.0f - gc) * frzSm;
                float v = w[s] * gIn + noiseAmt * rng.next() * std::min(1.0f, (env + l.pk) * 30.0f);   /* (hiss only while something plays: silence sleeps) */
                const float sat = ftanh(0.85f * lifeDrive * v) / (0.85f * lifeDrive);
                v = l.aa.lp(sat);
                if (clockInc[s] < 0.9f) {   /* the chips take a sample at their clock: a little grit at long times */
                    l.shPh += clockInc[s];
                    if (l.shPh >= 1.0f) {
                        l.shPh -= 1.0f;
                        l.shVal = v;
                    }
                    v = l.shVal;
                }
                const float aged = l.age.lp(v);
                v += (aged - v) * lifeMix;
                v = l.hp.hp(v);
                if (rng.next() > 0.998f)
                    l.flickT = 1.0f - flickAmt * std::fabs(rng.next());
                l.flick += (l.flickT - l.flick) * flickA;
                v *= l.flick;
                v = w[s] + (v - w[s]) * (1.0f - frzSm);   /* frozen: the loop passes unchanged */
                for (int k = 0; k < NAP; ++k)
                    v = l.ap[k].run(v, ap_g);
                l.write(v, gIn);
            }

            /* DUCK, MIX, the bypass */
            const float lvl = clampf((20.0f * std::log10(env + 1e-9f) + 42.0f) / 30.0f, 0.0f, 1.0f);
            const float dt = 1.0f - p[DUCK] * lvl;
            duckG += (dt - duckG) * (dt < duckG ? duckA : duckR);
            /* (as on the original: 50/50 at about two o'clock; all the way up only the repeats) */
            const float dryMix = std::min(1.0f, (1.0f - mixSm) / 0.33f), wetMix = std::min(1.0f, mixSm / 0.67f);
            const float dryG = 1.0f + (dryMix - 1.0f) * onSm;
            const float wetG = 1.18f * wetMix * duckG * (trails ? 1.0f : onSm);
            const float keep = 1.0f - 0.65f * rainSm;
            float ol = dryG * xl + wetG * (ln[0].y * keep + rainOut[0] * rainSm), orr = dryG * xr + wetG * (ln[1].y * keep + rainOut[1] * rainSm);
            for (float *o : {&ol, &orr}) {
                const float a = std::fabs(*o);
                if (a > KNEE)
                    *o = std::copysign(KNEE + (CEIL - KNEE) * ftanh((a - KNEE) / (CEIL - KNEE)), *o);
            }
            if (!std::isfinite(ol) || !std::isfinite(orr)) {   /* never: but if, silence and a clean start */
                for (auto &l : ln)
                    l.clear();
                ol = orr = 0;
            }
            outL[i] = ol, outR[i] = orr;
            for (int s = 0; s < 2; ++s) {
                ln[s].pk = std::max(ln[s].pk * pkDecay, std::fabs(ln[s].y));
                linePk = std::max(linePk, ln[s].pk);
            }
            inPk = std::max(inPk * pkDecay, ain);
            outPk = std::max(outPk * pkDecay, std::max(std::fabs(ol), std::fabs(orr)));
        }

        /* the bypass without trails: once silent, the lines are emptied (nothing left to come back) */
        if (!trails && onSm == 0.0f) {
            if (!cleared)
                for (auto &l : ln)
                    l.clear();
            cleared = true;
        } else
            cleared = false;

        /* sleep after half a second of silence in and out (not frozen, not singing) */
        if (blockPk < SILENT && linePk < SILENT && !frz && !osc && oscSm < 1e-3f)
            quiet += n;
        else
            quiet = 0;
        if (quiet > (int)(0.5f * sr)) {
            for (auto &l : ln)
                l.clear();
            asleep = true;
        }
    }
};

Engine::Engine() : d(new Impl) {}
Engine::~Engine() = default;
void Engine::prepare(double sampleRate, int) { d->prepare(sampleRate); }
void Engine::reset() { d->reset(); }
void Engine::setParam(int i, float v)
{
    if (i >= 0 && i < NPARAMS)
        d->p[i] = clampf(v, PARAMS[i].min, PARAMS[i].max);
}
float Engine::param(int i) const { return i >= 0 && i < NPARAMS ? d->p[i] : 0.0f; }
void Engine::setTempo(double bpm) { d->bpm = bpm > 1.0 && bpm < 999.0 ? bpm : 0.0; }
void Engine::process(const float *inL, const float *inR, float *outL, float *outR, int n) { d->process(inL, inR, outL, outR, n); }
bool Engine::sleeping() const { return d->asleep; }
float Engine::lineMs(int s) const { return d->lineT[s & 1]; }
float Engine::lineLevel(int s) const { return d->ln[s & 1].pk; }
float Engine::lfo(int s) const { return d->lfoOut[s & 1]; }
float Engine::duckGain() const { return d->duckG; }
float Engine::loopGain() const { return d->loopNow; }
float Engine::inLevel() const { return d->inPk; }
float Engine::outLevel() const { return d->outPk; }
}
