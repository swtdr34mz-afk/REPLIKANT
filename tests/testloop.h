/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (REPLIKANT) */
/* Test material, made here: a 120 BPM loop (kick, snare, hats, a saw bass, a chord), mono or a little stereo. */
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

namespace sig
{
struct Rng {
    uint32_t s = 12345u;
    float next()
    {
        s = s * 1664525u + 1013904223u;
        return (float)((s >> 8) & 0xffff) / 32768.0f - 1.0f;
    }
};

/* the loop: seconds long, at rate sr; stereo spreads the chord a little */
inline void loop(std::vector<float> &L, std::vector<float> &R, float sr, float seconds, bool stereo = true, float level = 0.5f)
{
    const int n = (int)(sr * seconds);
    L.assign((size_t)n, 0.0f);
    R.assign((size_t)n, 0.0f);
    const float step = sr * 0.125f;   /* sixteenths at 120 BPM */
    const float PI2 = 6.2831853f;
    Rng rng;
    static const int bass[16] = {36, 36, 48, 36, 36, 39, 36, 43, 36, 36, 48, 36, 41, 39, 36, 34};
    float bph = 0, lp = 0, cph[3] = {}, hp = 0, hz = 0;
    for (int i = 0; i < n; ++i) {
        const int st = (int)(i / step) % 16;
        const float t = (float)(i - (int)((int)(i / step) * step)) / sr;   /* time in this sixteenth */
        float k = 0, s = 0, h = 0;
        if (st % 4 == 0) {   /* kick */
            const float f = 45.0f + 120.0f * std::exp(-t * 35.0f);
            k = std::sin(PI2 * f * t) * std::exp(-t * 9.0f);
        }
        if (st == 4 || st == 12)   /* snare */
            s = (0.6f * rng.next() + 0.4f * std::sin(PI2 * 190.0f * t)) * std::exp(-t * 18.0f);
        float nz = rng.next();
        hp = 0.7f * hp + 0.3f * nz;
        hz = nz - hp;
        if (st % 2 == 1)   /* hats */
            h = hz * std::exp(-t * 60.0f) * 0.5f;
        /* the bass: a saw through a soft low-pass */
        const float bf = 440.0f * std::pow(2.0f, (bass[st] - 69) / 12.0f);
        bph += bf / sr;
        if (bph >= 1.0f) bph -= 1.0f;
        lp += 0.08f * ((2.0f * bph - 1.0f) - lp);
        const float b = lp * 0.55f * std::exp(-t * 3.0f);
        /* the chord: three saws, a minor seventh, held */
        static const float ch[3] = {261.63f, 311.13f, 392.0f};
        float cl = 0, cr = 0;
        for (int v = 0; v < 3; ++v) {
            cph[v] += ch[v] * (1.0f + 0.002f * v) / sr;
            if (cph[v] >= 1.0f) cph[v] -= 1.0f;
            const float o = (2.0f * cph[v] - 1.0f) * 0.07f;
            cl += o * (stereo ? (v == 0 ? 1.0f : v == 1 ? 0.6f : 0.3f) : 0.6f);
            cr += o * (stereo ? (v == 0 ? 0.3f : v == 1 ? 0.6f : 1.0f) : 0.6f);
        }
        const float m = level * (0.9f * k + 0.45f * s + 0.25f * h + b);
        L[(size_t)i] = m + level * cl;
        R[(size_t)i] = m + level * cr;
    }
}

/* sparse plucks (what a delay is for): a saw blip every half bar at 120 BPM, then two seconds of nothing at the end */
inline void plucks(std::vector<float> &L, std::vector<float> &R, float sr, float seconds, float level = 0.5f)
{
    const int n = (int)(sr * seconds);
    L.assign((size_t)n, 0.0f);
    R.assign((size_t)n, 0.0f);
    static const float f[4] = {440.0f, 523.25f, 659.26f, 392.0f};
    float ph = 0, lp = 0;
    const int every = (int)(sr), stop = n - (int)(2.0f * sr);
    for (int i = 0; i < stop; ++i) {
        const int k = i / every;
        const float t = (float)(i - k * every) / sr;
        ph += f[k % 4] / sr;
        if (ph >= 1.0f) ph -= 1.0f;
        lp += 0.25f * ((2.0f * ph - 1.0f) - lp);
        const float v = level * lp * std::exp(-t * 14.0f);
        L[(size_t)i] = v;
        R[(size_t)i] = v;
    }
}

/* synth stabs: a saw chord (minor ninth) through a closing low-pass, off-beat, a lead blip between - then silence */
inline void stabs(std::vector<float> &L, std::vector<float> &R, float sr, float seconds, float level = 0.45f)
{
    const int n = (int)(sr * seconds);
    L.assign((size_t)n, 0.0f);
    R.assign((size_t)n, 0.0f);
    static const float ch[2][4] = {{220.0f, 261.63f, 329.63f, 493.88f}, {196.0f, 246.94f, 293.66f, 440.0f}};
    float ph[4] = {}, lp = 0, lp2 = 0, lph = 0;
    const int beat = (int)(sr * 0.5f), stop = n - (int)(3.0f * sr);
    for (int i = 0; i < stop; ++i) {
        const int b = i / beat;
        const float t = (float)(i - b * beat) / sr;
        const int c = (b / 4) % 2;
        float v = 0;
        if (b % 2 == 1 || b % 4 == 0) {
            for (int k = 0; k < 4; ++k) {
                ph[k] += ch[c][k] * (1.0f + 0.003f * (float)k) / sr;
                if (ph[k] >= 1.0f) ph[k] -= 1.0f;
                v += 2.0f * ph[k] - 1.0f;
            }
            const float fc = 0.04f + 0.35f * std::exp(-t * 9.0f);
            lp += fc * (v * 0.25f - lp);
            lp2 += fc * (lp - lp2);
            v = lp2 * std::exp(-t * 4.0f);
        }
        if (b % 4 == 2) {   /* the lead blip */
            lph += ch[c][3] * 2.0f / sr;
            if (lph >= 1.0f) lph -= 1.0f;
            v += (lph < 0.5f ? 0.35f : -0.35f) * std::exp(-t * 10.0f);
        }
        L[(size_t)i] = level * v;
        R[(size_t)i] = level * v;
    }
}
}
