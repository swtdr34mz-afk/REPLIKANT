/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (REPLIKANT) */
/* The hologram: every picture of the pedal (the traced parts, the printed face) turned into projected light, as
 * D4WN's assistant is drawn - one light colour (D4WN's cyan), the dark parts a deep, see-through blue, the bright ones
 * cyan running into white, edges lit, fine scanlines, a soft bloom round what shines. The night shows through. */
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <cmath>
#include <vector>

namespace holo
{
const juce::Colour GLOW{0xff00d4ff};      /* D4WN's one light colour */
const juce::Colour NIGHT{0xff05080c};     /* D4WN's room */

inline float clamp01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
inline float smooth(float a, float b, float x)
{
    const float t = clamp01((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

/* ---- the projection's faults: dropouts, torn rows, dust (all in panel units, the same at any window size) ---- */
inline float hash(int x, int y, int s)
{
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffffff) / 16777215.0f;
}
inline float vnoise(float x, float y, int s)
{
    const int ix = (int)std::floor(x), iy = (int)std::floor(y);
    float fx = x - (float)ix, fy = y - (float)iy;
    fx = fx * fx * (3 - 2 * fx), fy = fy * fy * (3 - 2 * fy);
    const float a = hash(ix, iy, s), b = hash(ix + 1, iy, s), c = hash(ix, iy + 1, s), d = hash(ix + 1, iy + 1, s);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
/* a torn row: now and then a band of rows slips sideways (units) */
inline float tear(float uy)
{
    const float band = vnoise(uy * 0.045f, 3.0f, 11), thin = hash((int)std::floor(uy / 1.5f), 5, 13);
    float d = band > 0.8f ? (vnoise(uy * 0.5f, 7.0f, 12) - 0.5f) * 5.0f * smooth(0.8f, 0.88f, band) : 0.0f;
    if (thin > 0.965f)   /* (single thin rows slipped, as a glitching projection does) */
        d += (hash((int)std::floor(uy / 1.5f), 6, 14) - 0.5f) * 9.0f;
    return d;
}
/* how much of the light gets through here: the projection drops out in patches, so no line runs through whole */
inline float gaps(float ux, float uy)
{
    const float big = vnoise(ux * 0.07f, uy * 0.07f, 21), fine = vnoise(ux * 0.22f, uy * 1.6f, 22);
    const float row = vnoise(uy * 0.7f, 1.0f, 23);   /* (interference: thin rows weaker) */
    return (0.5f + 0.5f * smooth(0.1f, 0.22f, big)) * (0.62f + 0.38f * smooth(0.12f, 0.3f, fine)) * (0.8f + 0.2f * row);
}
/* dust in the air: a grain per cell (some bright, lit in the sun; a few dark ones in front of the light) */
inline float dust(float ux, float uy, float &dark)
{
    const float cell = 9.0f;
    const int cx = (int)std::floor(ux / cell), cy = (int)std::floor(uy / cell);
    const float h = hash(cx, cy, 41);
    dark = 0.0f;
    if (h > 0.55f)
        return 0.0f;
    const float px = ((float)cx + 0.15f + 0.7f * hash(cx, cy, 42)) * cell, py = ((float)cy + 0.15f + 0.7f * hash(cx, cy, 43)) * cell;
    const float r = 0.35f + 1.1f * hash(cx, cy, 44) * hash(cx, cy, 45);
    const float d2 = ((ux - px) * (ux - px) + (uy - py) * (uy - py)) / (r * r);
    if (d2 > 4.0f)
        return 0.0f;
    const float v = std::exp(-d2 * 1.6f);
    if (h < 0.06f) {
        dark = v * 0.6f;
        return 0.0f;
    }
    return v * (0.25f + 0.75f * hash(cx, cy, 46));
}

/* luminance -> light: deep blue .. cyan .. white, and how strongly it shines */
struct Light { float r, g, b, k; };
inline Light light(float lum, float edge)
{
    const float t = clamp01(lum * 1.55f);
    const float c = smooth(0.0f, 0.55f, t), w = smooth(0.55f, 1.0f, t);
    Light l;
    l.r = 0.02f + (0.0f - 0.02f) * c + 0.86f * w;
    l.g = 0.20f + (0.83f - 0.20f) * c + (0.98f - 0.83f) * w;
    l.b = 0.46f + (1.0f - 0.46f) * c;
    l.k = 1.05f * smooth(0.06f, 0.5f, t) + 2.1f * edge;   /* (dark is nothing: see-through, only light shows) */
    return l;
}

/* scanlines in panel units (the same at any size): every other 1.5-unit row a little darker */
inline float scan(float yUnits) { return std::fmod(yUnits, 3.0f) < 1.5f ? 1.0f : 0.7f; }

/* the edge strength at (x, y): the luminance's slope (lum: one value per pixel) */
inline float edgeAt(const std::vector<float> &lum, int W, int H, int x, int y, float unitsPerPx)
{
    auto L = [&](int xx, int yy) { return lum[(size_t)juce::jlimit(0, H - 1, yy) * (size_t)W + (size_t)juce::jlimit(0, W - 1, xx)]; };
    const float gx = L(x + 1, y - 1) + 2 * L(x + 1, y) + L(x + 1, y + 1) - L(x - 1, y - 1) - 2 * L(x - 1, y) - L(x - 1, y + 1);
    const float gy = L(x - 1, y + 1) + 2 * L(x, y + 1) + L(x + 1, y + 1) - L(x - 1, y - 1) - 2 * L(x, y - 1) - L(x + 1, y - 1);
    /* (a slope per unit, not per pixel: the same edges at any scale) */
    return clamp01(std::sqrt(gx * gx + gy * gy) * 0.18f / juce::jmax(0.25f, unitsPerPx * 2.0f) - 0.04f);
}

/* the face, in place (an opaque picture): light added to the night; outside `inside` only the night. A soft bloom
   round the bright parts. y0Units: the picture's top in panel units (for the scanlines) */
template <class INSIDE> void face(juce::Image &img, float unitsPerPx, INSIDE inside)
{
    jassert(dynamic_cast<juce::SoftwareImageType *>(img.getPixelData()->createType().get()) != nullptr);   /* (a GPU picture would not take the pass) */
    const int W = img.getWidth(), H = img.getHeight();
    std::vector<float> lum((size_t)W * (size_t)H);
    {
        juce::Image::BitmapData bd(img, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                const auto c = bd.getPixelColour(x, y);
                lum[(size_t)y * (size_t)W + (size_t)x] = 0.3f * c.getFloatRed() + 0.59f * c.getFloatGreen() + 0.11f * c.getFloatBlue();
            }
    }
    /* the light, and a quarter-size copy of what shines for the bloom */
    std::vector<float> R((size_t)W * H), G((size_t)W * H), B((size_t)W * H);
    const int qw = W / 4 + 1, qh = H / 4 + 1;
    std::vector<float> qr((size_t)qw * qh, 0.0f), qg(qr), qb(qr);
    const float nr = NIGHT.getFloatRed(), ng = NIGHT.getFloatGreen(), nb = NIGHT.getFloatBlue();
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const size_t i = (size_t)y * (size_t)W + (size_t)x;
            const float ux = (float)x * unitsPerPx, uy = (float)y * unitsPerPx;
            /* dust in the projector's light, over everything (the night too) */
            float dk = 0.0f;
            const float grain = dust(ux, uy, dk) * 0.35f;
            const float air = 0.0f;
            const float sx = ux + tear(uy);   /* (a torn row shows the picture shifted) */
            if (!inside(sx, uy)) {
                R[i] = nr + air * 0.55f + grain * 0.5f, G[i] = ng + air * 0.8f + grain * 0.75f, B[i] = nb + air + grain * 0.85f;
                continue;
            }
            const int xs = juce::jlimit(0, W - 1, (int)std::lround(sx / unitsPerPx));
            const size_t is = (size_t)y * (size_t)W + (size_t)xs;
            const auto l = light(lum[is], edgeAt(lum, W, H, xs, y, unitsPerPx));
            const float k = l.k * scan(uy) * gaps(sx, uy) * (1.0f - dk);
            R[i] = nr + l.r * k * 0.7f + air * 0.55f + grain * 0.5f, G[i] = ng + l.g * k * 0.7f + air * 0.8f + grain * 0.75f,
            B[i] = nb + l.b * k * 0.7f + air + grain * 0.85f;
            const float hot = clamp01(k - 0.55f);
            const size_t q = (size_t)(y / 4) * (size_t)qw + (size_t)(x / 4);
            qr[q] += l.r * hot / 16.0f, qg[q] += l.g * hot / 16.0f, qb[q] += l.b * hot / 16.0f;
        }
    /* the glitch: light smeared sideways out of the bright parts, in some rows (a streak per row, fading) */
    for (int y = 0; y < H; y++) {
        const float uy = (float)y * unitsPerPx;
        const float rowS = smooth(0.62f, 0.82f, vnoise(uy * 0.22f, 17.0f, 51)) * (0.4f + 0.6f * hash((int)(uy / 1.5f), 9, 52));
        if (rowS < 0.02f)
            continue;
        const float decR = std::exp(-unitsPerPx / 30.0f), decL = std::exp(-unitsPerPx / 12.0f);
        std::vector<float> br((size_t)W), tr((size_t)W);
        for (int x = 0; x < W; x++) {
            const size_t i = (size_t)y * W + x;
            br[(size_t)x] = juce::jmax(0.0f, (R[i] + G[i] + B[i]) / 3.0f - 0.25f);
        }
        float t = 0;
        for (int x = 0; x < W; x++)
            tr[(size_t)x] = t = juce::jmax(br[(size_t)x], t * decR);
        t = 0;
        for (int x = W - 1; x >= 0; x--) {
            t = juce::jmax(br[(size_t)x], t * decL);
            const float add = (juce::jmax(t, tr[(size_t)x]) - br[(size_t)x]) * rowS * 0.75f;
            const size_t i = (size_t)y * W + x;
            R[i] += add * 0.55f, G[i] += add * 0.95f, B[i] += add;
        }
    }
    /* the colour split: a faint magenta image a few units to the right, and a grain of noise here and there */
    {
        const int off = juce::jmax(1, (int)std::lround(4.0f / unitsPerPx));
        std::vector<float> mag((size_t)W * H);
        for (size_t i = 0; i < mag.size(); i++)
            mag[i] = juce::jmax(0.0f, (R[i] + G[i] + B[i]) / 3.0f - 0.12f);
        for (int y = 0; y < H; y++)
            for (int x = W - 1; x >= off; x--) {
                const size_t i = (size_t)y * W + x;
                const float m = mag[i - (size_t)off] * 0.22f;
                R[i] += m * 0.75f, B[i] += m * 0.55f, G[i] -= m * 0.15f;
                const float n = hash(x, y, 61);
                if (n > 0.9975f) {
                    const float sp = 0.25f * (n - 0.9975f) / 0.0025f;
                    R[i] += sp * 0.6f, G[i] += sp, B[i] += sp;
                }
            }
    }
    /* the bloom: the quarter-size copy blurred (three box passes each way), added */
    auto blur = [&](std::vector<float> &v) {
        const int rad = juce::jmax(1, (int)std::lround(5.0f / juce::jmax(0.25f, unitsPerPx * 4.0f)));
        std::vector<float> t(v.size());
        for (int pass = 0; pass < 3; pass++) {
            for (int y = 0; y < qh; y++) {
                float acc = 0;
                for (int x = -rad; x <= rad; x++)
                    acc += v[(size_t)y * qw + (size_t)juce::jlimit(0, qw - 1, x)];
                for (int x = 0; x < qw; x++) {
                    t[(size_t)y * qw + x] = acc / (float)(2 * rad + 1);
                    acc += v[(size_t)y * qw + (size_t)juce::jmin(qw - 1, x + rad + 1)] - v[(size_t)y * qw + (size_t)juce::jmax(0, x - rad)];
                }
            }
            for (int x = 0; x < qw; x++) {
                float acc = 0;
                for (int y = -rad; y <= rad; y++)
                    acc += t[(size_t)juce::jlimit(0, qh - 1, y) * qw + x];
                for (int y = 0; y < qh; y++) {
                    v[(size_t)y * qw + x] = acc / (float)(2 * rad + 1);
                    acc += t[(size_t)juce::jmin(qh - 1, y + rad + 1) * qw + x] - t[(size_t)juce::jmax(0, y - rad) * qw + x];
                }
            }
        }
    };
    blur(qr), blur(qg), blur(qb);
    const int ghost = juce::jmax(1, (int)std::lround(2.5f / unitsPerPx));
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const size_t i = (size_t)y * (size_t)W + (size_t)x, q = (size_t)(y / 4) * (size_t)qw + (size_t)(x / 4);
            /* the projection never quite lines up: a faint second image a hair to the side */
            const size_t j = (size_t)y * (size_t)W + (size_t)juce::jmax(0, x - ghost);
            const float r = R[i] + 0.2f * (R[j] - nr) + 0.9f * qr[q], g = G[i] + 0.2f * (G[j] - ng) + 0.9f * qg[q], b = B[i] + 0.2f * (B[j] - nb) + 0.9f * qb[q];
            auto c8 = [](float v) { return (juce::uint8)juce::jlimit(0, 255, (int)std::lround(v / (1.0f + 0.25f * v) * 1.25f * 255.0f)); };
            bd.setPixelColour(x, y, juce::Colour(c8(r), c8(g), c8(b)));
        }
}

/* a part (a picture with alpha: a knob, a toggle, a footswitch): the same light, see-through where it is dark.
   y0Units: where the picture's top sits on the panel (so its scanlines run on with the face's) */
inline juce::Image part(const juce::Image &src, float unitsPerPx, float y0Units, float x0Units = 0.0f)
{
    const int W = src.getWidth(), H = src.getHeight();
    juce::Image out(juce::Image::ARGB, W, H, true, juce::SoftwareImageType());
    std::vector<float> lum((size_t)W * (size_t)H), alpha(lum.size());
    {
        juce::Image::BitmapData bd(src, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                const auto c = bd.getPixelColour(x, y);   /* (un-premultiplied) */
                const float a = c.getFloatAlpha();
                alpha[(size_t)y * W + x] = a;
                lum[(size_t)y * W + x] = a * (0.3f * c.getFloatRed() + 0.59f * c.getFloatGreen() + 0.11f * c.getFloatBlue());
            }
    }
    juce::Image::BitmapData bd(out, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const size_t i = (size_t)y * (size_t)W + (size_t)x;
            const float a = alpha[i];
            if (a <= 0.003f)
                continue;
            /* (the cast shadow, dark and soft, is no light: it stays away) */
            const float l0 = lum[i] / juce::jmax(0.05f, a);
            const auto l = light(l0, edgeAt(lum, W, H, x, y, unitsPerPx));
            const float solid = smooth(0.55f, 0.95f, a);   /* the part itself, not its shadow */
            const float ux = x0Units + (float)x * unitsPerPx, uy = y0Units + (float)y * unitsPerPx;
            const float k = juce::jmin(1.0f, l.k * 0.72f * scan(uy) * gaps(ux, uy)) * solid;
            const float aa = clamp01(k * 0.9f + 0.1f * solid);
            bd.setPixelColour(x, y, juce::Colour::fromFloatRGBA(juce::jmin(1.0f, l.r * k / juce::jmax(0.01f, aa) * 1.1f),
                                                                 juce::jmin(1.0f, l.g * k / juce::jmax(0.01f, aa) * 1.1f),
                                                                 juce::jmin(1.0f, l.b * k / juce::jmax(0.01f, aa) * 1.1f), aa));
        }
    return out;
}
} // namespace holo
