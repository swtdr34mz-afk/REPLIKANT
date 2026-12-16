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
    l.k = 0.07f + 1.0f * t + 2.1f * edge;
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
            if (!inside(ux, uy)) {
                R[i] = nr, G[i] = ng, B[i] = nb;
                continue;
            }
            const auto l = light(lum[i], edgeAt(lum, W, H, x, y, unitsPerPx));
            const float k = l.k * scan(uy);
            R[i] = nr + l.r * k * 0.7f, G[i] = ng + l.g * k * 0.7f, B[i] = nb + l.b * k * 0.7f;
            const float hot = clamp01(k - 0.55f);
            const size_t q = (size_t)(y / 4) * (size_t)qw + (size_t)(x / 4);
            qr[q] += l.r * hot / 16.0f, qg[q] += l.g * hot / 16.0f, qb[q] += l.b * hot / 16.0f;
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
inline juce::Image part(const juce::Image &src, float unitsPerPx, float y0Units)
{
    const int W = src.getWidth(), H = src.getHeight();
    juce::Image out(juce::Image::ARGB, W, H, true);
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
            const float k = juce::jmin(1.0f, l.k * 0.72f * scan(y0Units + (float)y * unitsPerPx)) * solid;
            const float aa = clamp01(k * 0.9f + 0.1f * solid);
            bd.setPixelColour(x, y, juce::Colour::fromFloatRGBA(juce::jmin(1.0f, l.r * k / juce::jmax(0.01f, aa) * 1.1f),
                                                                 juce::jmin(1.0f, l.g * k / juce::jmax(0.01f, aa) * 1.1f),
                                                                 juce::jmin(1.0f, l.b * k / juce::jmax(0.01f, aa) * 1.1f), aa));
        }
    return out;
}
} // namespace holo
