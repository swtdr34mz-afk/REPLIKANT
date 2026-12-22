/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (REPLIKANT) */
/* REPLIKANT's engine tests (no JUCE):  cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests */
#include "replikant.h"
#include "testloop.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace rpl;

static int fails = 0;
#define CHECK(c, ...)                                                                                                     \
    do {                                                                                                                  \
        if (!(c)) {                                                                                                       \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                              \
            std::printf(__VA_ARGS__);                                                                                     \
            std::printf("\n");                                                                                            \
            ++fails;                                                                                                      \
        }                                                                                                                 \
    } while (0)

struct Out {
    std::vector<float> L, R;
    float peak = 0;
    bool finite = true;
};

static void setAll(Engine &e, const float *v)
{
    for (int i = 0; i < NPARAMS; ++i)
        e.setParam(i, v[i]);
}

static Out run(Engine &e, const std::vector<float> &L, const std::vector<float> &R, int block = 256)
{
    Out o;
    o.L.resize(L.size());
    o.R.resize(R.size());
    for (size_t i = 0; i < L.size(); i += (size_t)block) {
        const int n = (int)std::min((size_t)block, L.size() - i);
        e.process(L.data() + i, R.data() + i, o.L.data() + i, o.R.data() + i, n);
    }
    for (size_t i = 0; i < L.size(); ++i) {
        if (!std::isfinite(o.L[i]) || !std::isfinite(o.R[i]))
            o.finite = false;
        o.peak = std::max(o.peak, std::max(std::fabs(o.L[i]), std::fabs(o.R[i])));
    }
    return o;
}

static float rms(const std::vector<float> &x, size_t from)
{
    double s = 0;
    for (size_t i = from; i < x.size(); ++i)
        s += (double)x[i] * x[i];
    return (float)std::sqrt(s / (double)std::max<size_t>(1, x.size() - from));
}

static const float SR = 48000.0f;

/* a fresh engine at INIT, dry off, SMOG and LIFESPAN off, no wobble: a clean delay to measure */
static void clean(Engine &e, float sr = SR)
{
    e.prepare(sr, 512);
    float v[NPARAMS];
    presetValues(0, v);
    setAll(e, v);
    e.setParam(MIX, 1.0f);
    e.setParam(SMOG, 0.0f);
    e.setParam(LIFESPAN, 0.0f);
    e.setParam(MOD, 0.0f);
    e.setParam(FBL, 0.0f);
    e.setParam(FBR, 0.0f);
    e.setParam(DIVL, 0.0f);
    e.setParam(DIVR, 0.0f);
    e.reset();
}

static std::vector<float> impulse(float sr, float seconds, float at = 0.01f)
{
    std::vector<float> x((size_t)(sr * seconds), 0.0f);
    x[(size_t)(sr * at)] = 0.8f;
    return x;
}

/* where the biggest peak is, after `from` (ms after the impulse) */
static float peakMs(const std::vector<float> &y, float sr, float fromMs, float toMs, float at = 0.01f)
{
    size_t best = 0;
    float bv = 0;
    for (size_t i = (size_t)(sr * (at + fromMs * 0.001f)); i < std::min(y.size(), (size_t)(sr * (at + toMs * 0.001f))); ++i)
        if (std::fabs(y[i]) > bv)
            bv = std::fabs(y[i]), best = i;
    return ((float)best / sr - at) * 1000.0f;
}

static float energy(const std::vector<float> &y, float sr, float fromMs, float toMs, float at = 0.01f)
{
    double s = 0;
    for (size_t i = (size_t)(sr * (at + fromMs * 0.001f)); i < std::min(y.size(), (size_t)(sr * (at + toMs * 0.001f))); ++i)
        s += (double)y[i] * y[i];
    return (float)s;
}

/* high-frequency share of a stretch: the energy of the first difference over the energy */
static float brightness(const std::vector<float> &y, float sr, float fromMs, float toMs, float at = 0.01f)
{
    double e = 0, d = 0;
    for (size_t i = (size_t)(sr * (at + fromMs * 0.001f)) + 1; i < std::min(y.size(), (size_t)(sr * (at + toMs * 0.001f))); ++i)
        e += (double)y[i] * y[i], d += (double)(y[i] - y[i - 1]) * (y[i] - y[i - 1]);
    return (float)(d / std::max(1e-12, e));
}

static std::vector<float> noiseBurst(float sr, float seconds, float len)
{
    std::vector<float> x((size_t)(sr * seconds), 0.0f);
    sig::Rng r;
    for (size_t i = (size_t)(sr * 0.01f); i < (size_t)(sr * (0.01f + len)); ++i)
        x[i] = 0.4f * r.next();
    return x;
}

int main()
{
    const auto t0 = std::chrono::steady_clock::now();

    /* 1. the time is the time, on both sides, at every rate */
    for (float sr : {44100.0f, 48000.0f, 96000.0f, 192000.0f}) {
        Engine e;
        clean(e, sr);
        e.setParam(TIMEL, 300.0f);
        e.setParam(TIMER, 300.0f);
        e.reset();
        auto x = impulse(sr, 0.6f);
        Out o = run(e, x, x);
        const float tl = peakMs(o.L, sr, 50, 500), tr = peakMs(o.R, sr, 50, 500);
        CHECK(o.finite, "finite at %.0f", sr);
        CHECK(std::fabs(tl - 300.0f) < 1.5f && std::fabs(tr - 300.0f) < 1.5f, "300 ms at %.0f Hz: L %.2f R %.2f", sr, tl, tr);
    }

    /* 2. DIV: a dotted eighth and an eighth of the quarter */
    {
        Engine e;
        clean(e);
        e.setParam(TIMEL, 400.0f), e.setParam(TIMER, 400.0f);
        e.setParam(DIVL, 1.0f), e.setParam(DIVR, 2.0f);
        e.reset();
        auto x = impulse(SR, 0.6f);
        Out o = run(e, x, x);
        CHECK(std::fabs(peakMs(o.L, SR, 50, 500) - 300.0f) < 1.5f, "DIV L 1/8. of 400: %.2f", peakMs(o.L, SR, 50, 500));
        CHECK(std::fabs(peakMs(o.R, SR, 50, 500) - 200.0f) < 1.5f, "DIV R 1/8 of 400: %.2f", peakMs(o.R, SR, 50, 500));
    }

    /* 3. PING-PONG: left first, then the right one a line later; SERIES: the right after both lines */
    {
        Engine e;
        clean(e);
        e.setParam(TIMEL, 250.0f), e.setParam(TIMER, 250.0f);
        e.setParam(PATH, 1.0f);
        e.setParam(FBL, 0.6f), e.setParam(FBR, 0.6f);
        e.reset();
        auto x = impulse(SR, 1.2f);
        std::vector<float> z(x.size(), 0.0f);
        Out o = run(e, x, z);
        CHECK(std::fabs(peakMs(o.L, SR, 50, 400) - 250.0f) < 1.5f, "ping-pong: left first at 250: %.2f", peakMs(o.L, SR, 50, 400));
        CHECK(energy(o.R, SR, 50, 400) < 1e-4f * energy(o.L, SR, 50, 400) + 1e-9f, "ping-pong: nothing on the right first");
        CHECK(std::fabs(peakMs(o.R, SR, 400, 600) - 500.0f) < 2.0f, "ping-pong: right at 500: %.2f", peakMs(o.R, SR, 400, 600));
        Engine s;
        clean(s);
        s.setParam(TIMEL, 200.0f), s.setParam(TIMER, 300.0f);
        s.setParam(PATH, 2.0f);
        s.reset();
        Out q = run(s, x, x);
        CHECK(std::fabs(peakMs(q.R, SR, 50, 700) - 500.0f) < 2.0f, "series: right after both lines (500): %.2f", peakMs(q.R, SR, 50, 700));
    }

    /* 4. the bucket brigade: a long time is darker than a short one */
    {
        float br[2];
        for (int k = 0; k < 2; ++k) {
            Engine e;
            clean(e);
            const float t = k ? 1150.0f : 200.0f;
            e.setParam(TIMEL, t), e.setParam(TIMER, t);
            e.reset();
            auto x = noiseBurst(SR, 1.5f, 0.1f);
            Out o = run(e, x, x);
            br[k] = brightness(o.L, SR, t, t + 100);
        }
        CHECK(br[1] < 0.5f * br[0], "1150 ms darker than 200 ms: %.4f vs %.4f", br[1], br[0]);
    }

    /* 5. TONE: a tilt, flat at noon (as bright as the line itself), darker left, brighter right */
    {
        float br[3];
        for (int k = 0; k < 3; ++k) {
            Engine e;
            clean(e);
            e.setParam(TONE, k * 0.5f);
            e.setParam(TIMEL, 200.0f), e.setParam(TIMER, 200.0f);
            e.reset();
            auto x = noiseBurst(SR, 0.5f, 0.1f);
            br[k] = brightness(run(e, x, x).L, SR, 200, 300);
        }
        CHECK(br[0] < br[1] && br[1] < br[2], "TONE dark < flat < bright: %.4f %.4f %.4f", br[0], br[1], br[2]);
    }

    /* 6. FREEZE: the loop holds, no new input gets in, nothing lost */
    {
        Engine e;
        clean(e);
        e.setParam(TIMEL, 300.0f), e.setParam(TIMER, 300.0f);
        e.setParam(FBL, 0.5f), e.setParam(FBR, 0.5f);
        e.reset();
        auto x = noiseBurst(SR, 6.0f, 0.25f);
        Out o;
        o.L.resize(x.size()), o.R.resize(x.size());
        for (size_t i = 0; i < x.size(); i += 256) {
            if (i > (size_t)(SR * 0.3f))
                e.setParam(FREEZE, 1.0f);
            if (i > (size_t)(SR * 2.0f) && i < (size_t)(SR * 2.2f))   /* a new burst while frozen: must not get in */
                x[i] = 0.9f;
            e.process(x.data() + i, x.data() + i, o.L.data() + i, o.R.data() + i, (int)std::min<size_t>(256, x.size() - i));
        }
        const float a = energy(o.L, SR, 1000, 2000), b = energy(o.L, SR, 4500, 5500);
        CHECK(b > 0.85f * a && b < 1.2f * a, "FREEZE holds: %.4f -> %.4f", a, b);
        CHECK(!e.sleeping(), "frozen: not asleep");
    }

    /* 7. OSC: held, it sings and stays under the ceiling; let go, it falls back and dies away */
    {
        float sing[2] = {}, late = 0, pk = 0;
        bool fin = true;
        for (int k = 0; k < 2; ++k) {
            Engine e;
            clean(e);
            e.setParam(TIMEL, 180.0f), e.setParam(TIMER, 240.0f);
            e.setParam(FBL, 0.5f), e.setParam(FBR, 0.5f);
            e.setParam(MIX, 0.5f);
            e.reset();
            auto x = noiseBurst(SR, 12.0f, 0.05f);
            Out o;
            o.L.resize(x.size()), o.R.resize(x.size());
            for (size_t i = 0; i < x.size(); i += 256) {
                e.setParam(OSC, k && i > (size_t)(SR * 0.3f) && i < (size_t)(SR * 4.0f) ? 1.0f : 0.0f);
                e.process(x.data() + i, x.data() + i, o.L.data() + i, o.R.data() + i, (int)std::min<size_t>(256, x.size() - i));
            }
            for (size_t i = 0; i < x.size(); ++i)
                pk = std::max(pk, std::max(std::fabs(o.L[i]), std::fabs(o.R[i]))), fin = fin && std::isfinite(o.L[i]);
            sing[k] = energy(o.L, SR, 3000, 3900);
            if (k)
                late = energy(o.L, SR, 10500, 11500);
        }
        CHECK(fin && pk <= 0.971f, "OSC bounded: peak %.3f", pk);
        CHECK(sing[1] > 100.0f * sing[0] + 1e-3f, "OSC sings: %.6f -> %.4f", sing[0], sing[1]);
        CHECK(late < 0.01f * sing[1], "after OSC it dies away: %.4f -> %.6f", sing[1], late);
    }

    /* 8. the bypass: without trails exactly the input; with trails the repeats ring on, nothing new gets in */
    {
        for (int tr = 0; tr < 2; ++tr) {
            Engine e;
            clean(e);
            e.setParam(MIX, 0.5f);
            e.setParam(TRAILS, (float)tr);
            e.setParam(FBL, 0.6f), e.setParam(FBR, 0.6f);
            e.setParam(TIMEL, 200.0f), e.setParam(TIMER, 200.0f);
            e.reset();
            std::vector<float> L, R;
            sig::plucks(L, R, SR, 4.0f);
            Out o;
            o.L.resize(L.size()), o.R.resize(L.size());
            const size_t off = (size_t)(SR * 1.05f);
            for (size_t i = 0; i < L.size(); i += 256) {
                e.setParam(ON, i >= off ? 0.0f : 1.0f);
                e.process(L.data() + i, R.data() + i, o.L.data() + i, o.R.data() + i, (int)std::min<size_t>(256, L.size() - i));
            }
            if (tr == 0) {
                float diff = 0;
                for (size_t i = off + (size_t)(SR * 0.3f); i < L.size(); ++i)
                    diff = std::max(diff, std::fabs(o.L[i] - L[i]));
                CHECK(diff == 0.0f, "bypass without trails is exact: %g", diff);
            } else {
                double rest = 0;
                for (size_t i = off + (size_t)(SR * 0.05f); i < off + (size_t)(SR * 0.6f); ++i)
                    rest += std::fabs(o.L[i] - L[i]);
                CHECK(rest > 1.0, "trails ring on after the bypass: %.3f", rest);
                /* a note while bypassed must not come back: the same run without it, the difference is only the dry note */
                Engine f;
                clean(f);
                f.setParam(MIX, 0.5f), f.setParam(TRAILS, 1.0f), f.setParam(FBL, 0.6f), f.setParam(FBR, 0.6f);
                f.setParam(TIMEL, 200.0f), f.setParam(TIMER, 200.0f);
                f.reset();
                std::vector<float> L2 = L, R2 = R;
                std::fill(L2.begin() + (size_t)(SR * 1.9f), L2.end(), 0.0f);
                std::fill(R2.begin() + (size_t)(SR * 1.9f), R2.end(), 0.0f);
                Out q;
                q.L.resize(L.size()), q.R.resize(L.size());
                for (size_t i = 0; i < L.size(); i += 256) {
                    f.setParam(ON, i >= off ? 0.0f : 1.0f);
                    f.process(L2.data() + i, R2.data() + i, q.L.data() + i, q.R.data() + i, (int)std::min<size_t>(256, L.size() - i));
                }
                double late = 0;
                for (size_t i = (size_t)(SR * 2.0f); i < (size_t)(SR * 2.6f); ++i)
                    late += std::fabs((o.L[i] - q.L[i]) - (L[i] - L2[i]));
                CHECK(late < 1e-3, "bypassed: no new repeats: %.5f", late);
            }
        }
    }

    /* 9. DUCK: the repeats step aside while the input plays */
    {
        float w[2];
        for (int k = 0; k < 2; ++k) {
            Engine e;
            clean(e);
            e.setParam(DUCK, k ? 1.0f : 0.0f);
            e.setParam(FBL, 0.7f), e.setParam(FBR, 0.7f);
            e.setParam(TIMEL, 150.0f), e.setParam(TIMER, 150.0f);
            e.reset();
            std::vector<float> L, R;
            sig::loop(L, R, SR, 3.0f);
            Out o = run(e, L, R);
            w[k] = rms(o.L, (size_t)SR);
        }
        CHECK(w[1] < 0.5f * w[0], "DUCK under a busy loop: %.4f -> %.4f", w[0], w[1]);
    }

    /* 10. SMOG: the echo is smeared (less peaky); LIFESPAN: later repeats darker than without */
    {
        float crest[2];
        for (int k = 0; k < 2; ++k) {
            Engine e;
            clean(e);
            e.setParam(SMOG, k ? 0.9f : 0.0f);
            e.setParam(TIMEL, 300.0f), e.setParam(TIMER, 300.0f);
            e.reset();
            auto x = impulse(SR, 0.8f);
            Out o = run(e, x, x);
            float pk = 0;
            for (size_t i = (size_t)(SR * 0.2f); i < (size_t)(SR * 0.5f); ++i)
                pk = std::max(pk, std::fabs(o.L[i]));
            crest[k] = pk / std::sqrt(energy(o.L, SR, 200, 500) + 1e-12f);
        }
        CHECK(crest[1] < 0.5f * crest[0], "SMOG smears: crest %.2f -> %.2f", crest[0], crest[1]);
        float br[2];
        for (int k = 0; k < 2; ++k) {
            Engine e;
            clean(e);
            e.setParam(LIFESPAN, k ? 1.0f : 0.0f);
            e.setParam(FBL, 0.8f), e.setParam(FBR, 0.8f);
            e.setParam(TIMEL, 200.0f), e.setParam(TIMER, 200.0f);
            e.reset();
            auto x = noiseBurst(SR, 1.2f, 0.08f);
            br[k] = brightness(run(e, x, x).L, SR, 800, 880);
        }
        CHECK(br[1] < 0.6f * br[0], "LIFESPAN: the 4th repeat darker: %.4f -> %.4f", br[0], br[1]);
    }

    /* 11. SYNC: 120 BPM, TIME on the 1/4 -> 500 ms; DIV still applies */
    {
        Engine e;
        clean(e);
        e.setParam(SYNC, 1.0f);
        e.setTempo(120.0);
        e.setParam(TIMEL, 80.0f + 1120.0f * 4.0f / 7.0f);
        e.setParam(TIMER, 80.0f + 1120.0f * 4.0f / 7.0f);
        e.setParam(DIVR, 1.0f);
        e.reset();
        CHECK(std::string(syncNoteName(80.0f + 1120.0f * 4.0f / 7.0f)) == "1/4", "the knob's note");
        CHECK(std::fabs(e.lineMs(0) - 500.0f) < 0.5f && std::fabs(e.lineMs(1) - 375.0f) < 0.5f, "SYNC 120: %.1f / %.1f", e.lineMs(0), e.lineMs(1));
    }

    /* 12. every program, a hot input, the feedback all the way: finite, under the safety net */
    for (int pi = 0; pi < numPresets(); ++pi)
        for (float fb : {-1.0f, 1.0f}) {
            Engine e;
            e.prepare(SR, 512);
            float v[NPARAMS];
            presetValues(pi, v);
            setAll(e, v);
            if (fb > 0)
                e.setParam(FBL, 1.0f), e.setParam(FBR, 1.0f), e.setParam(SMOG, 1.0f), e.setParam(MOD, 1.0f), e.setParam(MIX, 1.0f);
            e.reset();
            std::vector<float> L, R;
            sig::loop(L, R, SR, 6.0f, true, 1.4f);
            Out o = run(e, L, R);
            CHECK(o.finite && o.peak <= 0.971f, "%s%s: peak %.3f", presetName(pi), fb > 0 ? " (all up)" : "", o.peak);
        }

    /* 13. the block size changes nothing */
    {
        std::vector<float> L, R;
        sig::plucks(L, R, SR, 3.0f);
        Out o[2];
        for (int k = 0; k < 2; ++k) {
            Engine e;
            e.prepare(SR, 512);
            float v[NPARAMS];
            presetValues(1, v);
            setAll(e, v);
            e.reset();
            o[k] = run(e, L, R, k ? 512 : 37);
        }
        float diff = 0;
        for (size_t i = 0; i < L.size(); ++i)
            diff = std::max(diff, std::fabs(o[0].L[i] - o[1].L[i]));
        CHECK(diff < 1e-6f, "block sizes: %g", diff);
    }

    /* 14. sleep: after the repeats die out it stops computing; it wakes on the next note */
    {
        Engine e;
        clean(e);
        e.setParam(FBL, 0.3f), e.setParam(FBR, 0.3f);
        e.reset();
        std::vector<float> L, R;
        sig::plucks(L, R, SR, 9.0f);
        std::fill(L.begin() + (size_t)(SR * 0.5f), L.end(), 0.0f);
        std::fill(R.begin() + (size_t)(SR * 0.5f), R.end(), 0.0f);
        run(e, L, R);
        CHECK(e.sleeping(), "asleep after silence");
        auto x = impulse(SR, 0.5f);
        Out o = run(e, x, x);
        CHECK(!e.sleeping() && energy(o.L, SR, 400, 440) > 1e-6f, "wakes and repeats");
    }

    /* 15. TIME turned fast: the pitch sweeps (like the chips' clock), it never jumps */
    {
        Engine e;
        clean(e);
        e.setParam(FBL, 0.5f), e.setParam(FBR, 0.5f);
        e.reset();
        std::vector<float> x((size_t)(SR * 3.0f));
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = 0.4f * std::sin(6.2831853f * 220.0f * (float)i / SR);
        Out o;
        o.L.resize(x.size()), o.R.resize(x.size());
        float jump = 0;
        for (size_t i = 0; i < x.size(); i += 256) {
            e.setParam(TIMEL, i > (size_t)SR ? 1200.0f : 80.0f);
            e.process(x.data() + i, x.data() + i, o.L.data() + i, o.R.data() + i, (int)std::min<size_t>(256, x.size() - i));
        }
        for (size_t i = (size_t)SR; i < x.size(); ++i)
            jump = std::max(jump, std::fabs(o.L[i] - o.L[i - 1]));
        CHECK(jump < 0.155f, "no clicks when TIME jumps: %.3f", jump);
    }

    /* 16b. as on the original: the lines' wobbles apart (MOD R, RATE R), MIX at two o'clock 50/50, FEEDBACK up oscillates */
    {
        Engine e;
        clean(e);
        e.setParam(MOD, 0.5f), e.setParam(MODR, 0.5f);
        e.setParam(RATE, 0.2f), e.setParam(RATER, 0.8f);
        e.reset();
        std::vector<float> z((size_t)SR, 0.0f);
        std::vector<float> l1, l2;
        float diff = 0;
        for (size_t i = 0; i < z.size(); i += 256) {
            run(e, std::vector<float>(z.begin(), z.begin() + 256), std::vector<float>(z.begin(), z.begin() + 256));
            diff = std::max(diff, std::fabs(e.lfo(0) - e.lfo(1)));
        }
        CHECK(diff > 0.5f, "MOD RATE L and R apart: the wobbles differ (%.2f)", diff);
        Engine m;
        clean(m);
        m.setParam(MIX, 0.67f);
        m.setParam(TIMEL, 200.0f), m.setParam(TIMER, 200.0f);
        m.reset();
        auto x = impulse(SR, 0.5f);
        Out o = run(m, x, x);
        CHECK(std::fabs(o.L[(size_t)(SR * 0.01f)] - 0.8f) < 0.02f, "MIX two o'clock: dry full (%.3f)", o.L[(size_t)(SR * 0.01f)]);
        Engine f;
        clean(f);
        f.setParam(FBL, 1.0f), f.setParam(FBR, 1.0f), f.setParam(TIMEL, 150.0f), f.setParam(TIMER, 150.0f);
        f.reset();
        auto b = noiseBurst(SR, 6.0f, 0.05f);
        Out q = run(f, b, b);
        CHECK(energy(q.L, SR, 5000, 5900) > 0.5f * energy(q.L, SR, 300, 1200), "FEEDBACK all the way: it keeps going (%.4f vs %.4f)",
              energy(q.L, SR, 5000, 5900), energy(q.L, SR, 300, 1200));
    }

    /* 16c. RAIN: the echo breaks into drops - light lands before and after where the plain echo would; nothing runs away */
    {
        float spill[2];
        for (int k = 0; k < 2; ++k) {
            Engine e;
            clean(e);
            e.setParam(RAIN, k ? 1.0f : 0.0f);
            e.setParam(TIMEL, 300.0f), e.setParam(TIMER, 300.0f);
            e.reset();
            auto x = noiseBurst(SR, 1.0f, 0.03f);
            Out o = run(e, x, x);
            CHECK(o.finite && o.peak <= 0.971f, "RAIN %d: finite, under the net (%.3f)", k, o.peak);
            spill[k] = energy(o.L, SR, 200, 270) + energy(o.L, SR, 360, 500) + energy(o.R, SR, 200, 270) + energy(o.R, SR, 360, 500);
        }
        CHECK(spill[1] > 10.0f * spill[0] + 1e-6f, "RAIN scatters the echo in time: %.6f -> %.6f", spill[0], spill[1]);
        Engine e;
        e.prepare(SR, 512);
        float v[NPARAMS];
        presetValues(1, v);
        setAll(e, v);
        e.setParam(RAIN, 1.0f), e.setParam(FBL, 1.0f), e.setParam(FBR, 1.0f);
        e.reset();
        std::vector<float> L, R;
        sig::stabs(L, R, SR, 8.0f, 1.2f);
        Out o = run(e, L, R);
        CHECK(o.finite && o.peak <= 0.971f, "RAIN all up with full feedback: %.3f", o.peak);
    }

    /* 16d. the repeats are as loud as what went in (MIX up), quiet or loud playing alike: a delay, not a dimmer */
    {
        float echo[2];
        const float amp[2] = {0.05f, 0.4f};
        for (int k = 0; k < 2; ++k) {
            Engine e;
            clean(e);
            e.setParam(MIX, 1.0f);
            e.reset();
            std::vector<float> x((size_t)(SR * 1.0f), 0.0f);
            for (int i = 0; i < (int)(SR * 0.05f); ++i)
                x[(size_t)i] = amp[k] * std::sin(6.2831853f * 330.0f * (float)i / SR) * std::exp(-(float)i / (0.02f * SR));
            Out o = run(e, x, x);
            float pk = 0;
            for (int i = (int)(SR * 0.38f); i < (int)(SR * 0.5f); ++i)   /* (INIT: 420 ms)*/
                pk = std::max(pk, std::fabs(o.L[(size_t)i]));
            echo[k] = 20.0f * std::log10(pk / amp[k] + 1e-9f);
        }
        CHECK(echo[0] > -2.5f && echo[0] < 2.5f, "first repeat quiet in, as loud out: %.1f dB", echo[0]);
        CHECK(echo[1] > -3.0f && echo[1] < 1.5f, "first repeat loud in, as loud out: %.1f dB", echo[1]);
        CHECK(std::fabs(echo[0] - echo[1]) < 2.0f, "the compander tracks: %.1f dB apart", echo[0] - echo[1]);
    }

    /* 16e. long times stay clean: a high tone in comes out as that tone, nothing folded down into the lows */
    {
        Engine e;
        clean(e);
        e.setParam(TIMEL, 1100.0f), e.setParam(TIMER, 1100.0f);
        e.reset();
        std::vector<float> x((size_t)(SR * 3.0f));
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = 0.3f * std::sin(6.2831853f * 7000.0f * (float)i / SR);
        Out o = run(e, x, x);
        double lo = 0, all = 0, lp[4] = {};
        const double a = 1.0 - std::exp(-6.2831853 * 1000.0 / SR);   /* (four poles at 1 kHz: the tone itself is gone) */
        for (size_t i = (size_t)(SR * 1.5f); i < x.size(); ++i) {
            double y = o.L[i];
            for (double &s : lp)
                y = (s += (y - s) * a);
            lo += y * y, all += (double)o.L[i] * o.L[i];
        }
        CHECK(lo < 0.03 * all + 1e-9, "no aliasing at long times: %.1f dB of lows", 10.0 * std::log10(lo / (all + 1e-20)));
    }

    /* 16f. OSC held: the lines sing up within seconds (as on the original), and stay bounded */
    {
        Engine e;
        e.prepare(SR, 512);
        float v[NPARAMS];
        presetValues(0, v);
        setAll(e, v);
        e.reset();
        std::vector<float> x((size_t)(SR * 4.0f), 0.0f), L(x.size()), R(x.size());
        for (int i = 0; i < (int)(SR * 0.15f); ++i)
            x[(size_t)i] = 0.2f * std::sin(6.2831853f * 330.0f * (float)i / SR) * std::exp(-(float)i / (0.05f * SR));
        for (size_t i = 0; i < x.size(); i += 256) {
            e.setParam(OSC, i > (size_t)(SR * 0.3f) ? 1.0f : 0.0f);
            e.process(x.data() + i, x.data() + i, L.data() + i, R.data() + i, (int)std::min<size_t>(256, x.size() - i));
        }
        const float r = rms(L, (size_t)(SR * 3.0f));
        float pk = 0;
        for (float s : L) pk = std::max(pk, std::fabs(s));
        CHECK(r > 0.06f && pk < 0.98f, "OSC sings up: %.1f dBFS after 3 s, peak %.2f", 20.0f * std::log10(r), pk);
    }

    /* 16. CPU: a minute of audio */
    {
        Engine e;
        e.prepare(SR, 512);
        float v[NPARAMS];
        presetValues(1, v);
        setAll(e, v);
        e.reset();
        std::vector<float> L, R;
        sig::loop(L, R, SR, 10.0f);
        const auto a = std::chrono::steady_clock::now();
        for (int k = 0; k < 6; ++k)
            run(e, L, R);
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count();
        std::printf("CPU: %.2f %% of one core\n", s / 60.0 * 100.0);
    }

    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("%s (%d failed, %.1f s)\n", fails ? "FAILED" : "all tests passed", fails, secs);
    return fails ? 1 : 0;
}
