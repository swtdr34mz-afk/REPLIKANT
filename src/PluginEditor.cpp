/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (REPLIKANT) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include "SwtdPresets.h"
#include "WindowMath.h"
#include "WindowSize.h"
#include "ui/Art.h"
#include "ui/Metal.h"
#include "ui/Holo.h"
#include "BinaryData.h"
#include <array>
#include <map>
#include "SwtdPicture.h"

using namespace rpl;
using Panel = ReplPanel;

namespace
{
constexpr float PI = 3.14159265f;
constexpr double SHOW_FOR = 1.6;
/* the pedal's colours as built (matte black powder coat, the print in old gold, the plate lacquered) - then all of it
   projected as a hologram (ui/Holo.h) in D4WN's one light colour */
const juce::Colour FACE{0xff161617}, GOLD{0xffd9b25a}, GOLD_DIM{0xff9c8148}, AMBER = holo::GLOW, OLED{0xff7fe8ff};
#ifndef RPL_PLATE
#define RPL_PLATE 0xff6e1420
#endif
const juce::Colour PLATE{(juce::uint32)RPL_PLATE};

/* the box: its die-cast edge and the face inside; the printed frame line round the face */
const juce::Rectangle<float> ENC(18, 14, 1364, 872), FACEAREA(32, 28, 1336, 844), FRAME(58, 52, 1284, 808);
/* the two sections (their titles sit in gaps of the frame's top line) */
struct Sec { const char *title; float x0, y0, x1, y1; };
const Sec SECS[] = {{"THE LINES", 70, 60, 780, 572}, {"REPLICANT", 800, 60, 1332, 572}};
inline juce::Rectangle<float> secBox(const Sec &s) { return {s.x0, s.y0, s.x1 - s.x0, s.y1 - s.y0}; }

/* the knobs: the original's six big ones, the replicant's four smaller ones */
constexpr float KD = 112.0f, KD_S = 76.0f;
constexpr float LX[3] = {175, 410, 645}, RX[5] = {872, 977.5f, 1083, 1188.5f, 1294};   /* (the replicant's five; RAIN in the middle) */
constexpr float ROW1 = 162.0f, ROW2 = 342.0f, TROW = 482.0f;
struct KnobAt { int param; float x, y; const char *name; float d; };
const KnobAt KNOBS[] = {
    {FBL, LX[0], ROW1, "FEEDBACK L", KD}, {MIX, LX[1], ROW1, "MIX", KD},     {FBR, LX[2], ROW1, "FEEDBACK R", KD},
    {MOD, LX[0], ROW2, "MOD", KD},        {TIMEL, LX[1], ROW2, "TIME", KD},     {TONE, LX[2], ROW2, "TONE", KD},
    {SMOG, RX[0], ROW2, "SMOG", KD_S},    {LIFESPAN, RX[1], ROW2, "LIFESPAN", KD_S}, {RAIN, RX[2], ROW2, "RAIN", KD_S},
    {DUCK, RX[3], ROW2, "DUCK", KD_S},    {RATE, RX[4], ROW2, "MOD RATE", KD_S},
};
/* the toggles: positions top to bottom = the printed names left to right */
struct ToggleAt { int param; float x; const char *name; const char *pos; int symbols; };   /* symbols: 1 notes, 2 waves */
const ToggleAt TOGGLES[] = {
    {DIVL, LX[0], "DIV L", "", 1},              {PATH, 332, "FEEDBACK PATH", "P / PP / S", 0},
    {EDIT, 489, "MOD // TIME", "SYNC - L - R", 0}, {DIVR, LX[2], "DIV R", "", 1},
    {WAVE, RX[0], "WAVE", "", 2},               {PHASE, RX[1], "PHASE", "0 - 90 - 180", 0},   /* (none under RAIN) */
    {SYNC, RX[3], "SYNC", "FREE / HOST", 0},    {TRAILS, RX[4], "TRAILS", "OFF / ON", 0},
};
constexpr float TG_K = 1.75f;   /* the toggles' size (their picture: 40 x 54 units) */
/* the display and its encoder */
const juce::Rectangle<float> OLED_R(846, 96, 362, 128);
const juce::Point<float> ENC_AT(RX[4], 160);
/* the plate and the footswitches (their axis), their LEDs */
const juce::Rectangle<float> PLATE_R(76, 600, 1248, 246);
constexpr float SEP_Y = 584.0f;
constexpr float FS_K = 1.4f, FS_Y = 766.0f, LED_Y = 646.0f;
constexpr float FS_X[3] = {200.0f, 1010.0f, 1200.0f};   /* BYPASS, FREEZE, TAP / OSC */
constexpr float LOGO_X = 700.0f;   /* (the plate's middle, under the eye in the line above) */

/* the controls that MOD // TIME splits: at SYNC they set both lines, at L or R only that one (as on the original) */
int rightOf(int p) { return p == TIMEL ? TIMER : p == MOD ? MODR : p == RATE ? RATER : p == WAVE ? WAVER : -1; }

bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu())
        return false;
    if (p)
        swtd::MidiLearn::showMenuFor(c, p);   /* MIDI Learn / Forget MIDI, then the host's menu */
    return true;
}
float pixelScale(juce::Graphics &g)
{
    float s = g.getInternalContext().getPhysicalPixelScaleFactor();
    return juce::jlimit(0.25f, 4.0f, std::round(s * 4.0f) / 4.0f);
}
inline juce::uint32 hashU(juce::uint32 a, juce::uint32 b)
{
    juce::uint32 h = a * 374761393u + b * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

/* the note values and the wave shapes, drawn (as printed on the original under its toggles) */
void noteSymbol(juce::Graphics &g, juce::Point<float> c, float h, int kind)   /* 0 quarter, 1 dotted eighth, 2 eighth */
{
    juce::Path p;
    const float hw = h * 0.24f, hh = h * 0.17f;
    const juce::Point<float> head(c.x - h * 0.08f, c.y + h * 0.36f);
    p.addEllipse(-hw, -hh, 2 * hw, 2 * hh);
    p.applyTransform(juce::AffineTransform::rotation(-0.42f).translated(head));
    const float sx = head.x + hw * 0.86f;
    p.addRectangle(sx - h * 0.045f, c.y - h * 0.5f, h * 0.09f, h * 0.84f);
    if (kind > 0) {   /* the flag */
        juce::Path f;
        f.startNewSubPath(sx, c.y - h * 0.5f);
        f.cubicTo(sx + h * 0.05f, c.y - h * 0.25f, sx + h * 0.42f, c.y - h * 0.22f, sx + h * 0.28f, c.y + h * 0.12f);
        f.cubicTo(sx + h * 0.3f, c.y - h * 0.1f, sx + h * 0.12f, c.y - h * 0.18f, sx, c.y - h * 0.26f);
        f.closeSubPath();
        p.addPath(f);
    }
    if (kind == 1)
        p.addEllipse(head.x + hw * 1.6f, head.y - h * 0.06f, h * 0.12f, h * 0.12f);
    g.fillPath(p);
}
void waveSymbol(juce::Graphics &g, juce::Point<float> c, float w, int kind)   /* 0 sine, 1 square, 2 random steps */
{
    juce::Path p;
    const float h = w * 0.42f, x0 = c.x - w * 0.5f;
    if (kind == 0) {
        p.startNewSubPath(x0, c.y);
        for (int i = 1; i <= 24; i++)
            p.lineTo(x0 + w * (float)i / 24.0f, c.y - h * 0.5f * std::sin(2.0f * PI * (float)i / 24.0f));
    } else if (kind == 1) {
        p.startNewSubPath(x0, c.y + h * 0.5f);
        p.lineTo(x0 + w * 0.2f, c.y + h * 0.5f), p.lineTo(x0 + w * 0.2f, c.y - h * 0.5f), p.lineTo(x0 + w * 0.7f, c.y - h * 0.5f);
        p.lineTo(x0 + w * 0.7f, c.y + h * 0.5f), p.lineTo(x0 + w, c.y + h * 0.5f);
    } else {
        const float lv[5] = {0.1f, -0.5f, 0.35f, -0.15f, 0.5f};
        p.startNewSubPath(x0, c.y - h * lv[0]);
        for (int i = 0; i < 5; i++) {
            p.lineTo(x0 + w * (float)(i + 1) / 5.0f, c.y - h * lv[i]);
            if (i < 4)
                p.lineTo(x0 + w * (float)(i + 1) / 5.0f, c.y - h * lv[i + 1]);
        }
    }
    g.strokePath(p, juce::PathStrokeType(1.4f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
}

/* a lens LED as on the original: a chrome bezel, a fresnel lens with rings, lit from inside (centre brightest) */
void lensLed(juce::Graphics &g, juce::Point<float> c, float r, float lit, juce::Colour on)
{
    lit = juce::jlimit(0.0f, 1.0f, lit);
    /* the bezel: dark ring, a thin bright lip catching the lamp at the top left */
    g.setColour(juce::Colour(0xff04121a));
    g.fillEllipse(juce::Rectangle<float>(2 * r + 6, 2 * r + 6).withCentre(c));
    juce::ColourGradient lip(juce::Colour(0xffbff4ff), c.x + r, c.y - r, juce::Colour(0xff0a4a5c), c.x - r, c.y + r, false);
    g.setGradientFill(lip);
    g.drawEllipse(juce::Rectangle<float>(2 * r + 3, 2 * r + 3).withCentre(c), 1.4f);
    /* the glow on the lens' own surroundings (inside the bezel's box only) */
    const auto off = on.withMultipliedBrightness(0.3f).withMultipliedSaturation(0.7f);
    juce::ColourGradient body(off.interpolatedWith(juce::Colours::white, 0.85f * lit).interpolatedWith(on, 0.2f * lit), c.x, c.y,
                              off.interpolatedWith(on.darker(0.3f), lit), c.x + r, c.y, true);
    g.setGradientFill(body);
    g.fillEllipse(juce::Rectangle<float>(2 * r, 2 * r).withCentre(c));
    /* the fresnel rings */
    for (int i = 1; i <= 4; i++) {
        const float rr = r * (float)i / 4.6f;
        g.setColour((lit > 0.1f ? juce::Colours::white : juce::Colour(0xffd0d0d0)).withAlpha(0.10f + 0.10f * lit));
        g.drawEllipse(juce::Rectangle<float>(2 * rr, 2 * rr).withCentre(c.translated(0.0f, -0.3f)), 0.7f);
    }
    /* the window's reflection: a soft streak at the top left */
    g.setColour(juce::Colour(0x40ffffff));
    g.fillEllipse(c.x - r * 0.62f, c.y - r * 0.7f, r * 0.62f, r * 0.34f);
}

/* ---- the cyberpunk parts: drawn as light (no chrome) - chamfered shapes, a glow round each line, a white-hot core ---- */
juce::Path chamfer(juce::Rectangle<float> r, float c)
{
    juce::Path p;
    p.startNewSubPath(r.getX() + c, r.getY());
    p.lineTo(r.getRight() - c, r.getY()), p.lineTo(r.getRight(), r.getY() + c), p.lineTo(r.getRight(), r.getBottom() - c);
    p.lineTo(r.getRight() - c, r.getBottom()), p.lineTo(r.getX() + c, r.getBottom()), p.lineTo(r.getX(), r.getBottom() - c);
    p.lineTo(r.getX(), r.getY() + c);
    p.closeSubPath();
    return p;
}
void glowStroke(juce::Graphics &g, const juce::Path &p, float w, float bright)
{
    for (auto [k, a] : {std::pair{5.0f, 0.06f}, {3.0f, 0.12f}, {1.8f, 0.25f}})
        g.setColour(holo::GLOW.withAlpha(a * bright)), g.strokePath(p, juce::PathStrokeType(w * k));
    g.setColour(juce::Colour(0xffbff4ff).withAlpha(juce::jmin(1.0f, 0.55f + 0.45f * bright)));
    g.strokePath(p, juce::PathStrokeType(w));
}
void glowFill(juce::Graphics &g, const juce::Path &p, float bright)
{
    for (auto [k, a] : {std::pair{9.0f, 0.06f}, {5.0f, 0.12f}, {2.5f, 0.22f}})
        g.setColour(holo::GLOW.withAlpha(a * bright)), g.strokePath(p, juce::PathStrokeType(k));
    auto b = p.getBounds();
    juce::ColourGradient cg(holo::GLOW.withAlpha(0.9f * bright), b.getX(), b.getY(), holo::GLOW.withAlpha(0.9f * bright), b.getX(), b.getBottom(), false);
    cg.addColour(0.5, juce::Colour(0xffe8fcff).withAlpha(bright));
    g.setGradientFill(cg);
    g.fillPath(p);
}
void scanOver(juce::Graphics &g, juce::Rectangle<float> r, float y0)   /* (the projection's lines run through the parts too) */
{
    g.setColour(juce::Colours::black.withAlpha(0.35f));
    for (float y = r.getY() + (3.0f - std::fmod(y0 + r.getY(), 3.0f)); y < r.getBottom(); y += 3.0f)
        g.fillRect(r.getX(), y + 1.5f, r.getWidth(), 1.0f);
}

/* cyberpunk glass over a screen: a neon sign's smear in it (magenta and cyan, soft), two sharp diagonal glares, the
   bezel's shadow at the bottom - all inside the screen, nothing spills */
void neonGlass(juce::Graphics &g, const juce::Path &shape)
{
    juce::Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(shape);
    const auto r = shape.getBounds();
    const juce::Colour MAG{0xffff2bd6};
    /* the sign far behind: two blurred bands, magenta upper right, cyan lower left */
    g.setGradientFill(juce::ColourGradient(MAG.withAlpha(0.16f), r.getRight() - r.getWidth() * 0.22f, r.getY() + r.getHeight() * 0.12f,
                                           MAG.withAlpha(0.0f), r.getRight() - r.getWidth() * 0.22f + r.getWidth() * 0.45f, r.getY(), true));
    g.fillRect(r);
    g.setGradientFill(juce::ColourGradient(holo::GLOW.withAlpha(0.14f), r.getX() + r.getWidth() * 0.18f, r.getBottom() - r.getHeight() * 0.1f,
                                           holo::GLOW.withAlpha(0.0f), r.getX() + r.getWidth() * 0.18f + r.getWidth() * 0.3f, r.getBottom(), true));
    g.fillRect(r);
    /* the glare: soft bands across the glass, slanting, no edges anywhere (a gradient across the band's own direction);
       brighter towards the top, as a window behind you lies in a screen */
    auto band = [&](float cx, float w, float a, juce::Colour c) {
        const juce::Point<float> mid(cx, r.getCentreY());
        const juce::Point<float> n(0.88f, 0.47f);   /* (across the slant) */
        juce::ColourGradient cg(c.withAlpha(0.0f), mid.x - n.x * w, mid.y - n.y * w, c.withAlpha(0.0f), mid.x + n.x * w, mid.y + n.y * w, false);
        cg.addColour(0.5, c.withAlpha(a));
        g.setGradientFill(cg);
        g.fillRect(r);
    };
    band(r.getX() + r.getWidth() * 0.62f, r.getWidth() * 0.16f, 0.075f, juce::Colours::white);
    band(r.getX() + r.getWidth() * 0.79f, r.getWidth() * 0.035f, 0.09f, juce::Colour(0xffd8f8ff));
    band(r.getX() + r.getWidth() * 0.84f, r.getWidth() * 0.03f, 0.05f, MAG.brighter(0.4f));
    /* (the glare fades as it runs down the glass) */
    g.setGradientFill(juce::ColourGradient(juce::Colour(0x00000000), 0, r.getY() + r.getHeight() * 0.35f, juce::Colour(0x30000000), 0, r.getBottom(), false));
    g.fillRect(r);
    /* the top a touch brighter, the bezel's shadow below */
    g.setGradientFill(juce::ColourGradient(juce::Colour(0x0cffffff), 0, r.getY(), juce::Colour(0x00ffffff), 0, r.getY() + r.getHeight() * 0.3f, false));
    g.fillRect(r);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0x00000000), 0, r.getBottom() - r.getHeight() * 0.22f, juce::Colour(0x55000000), 0, r.getBottom(), false));
    g.fillRect(r);
}

/* display lettering, cyberpunk: Chakra Petch (D4WN's), a glow, the colours split a hair (magenta right, cyan left) */
void cyberText(juce::Graphics &g, const juce::Font &f, const juce::String &t, juce::Rectangle<float> r, juce::Justification j, float alpha = 1.0f)
{
    const juce::Colour MAG{0xffff2bd6};
    g.setFont(f);
    g.setColour(holo::GLOW.withAlpha(0.18f * alpha));
    for (auto o : {juce::Point<float>(-1.2f, 0), {1.2f, 0}, {0, -1.2f}, {0, 1.2f}})
        g.drawText(t, r.translated(o.x, o.y), j, false);
    g.setColour(MAG.withAlpha(0.45f * alpha));
    g.drawText(t, r.translated(1.3f, 0.0f), j, false);
    g.setColour(holo::GLOW.withAlpha(0.6f * alpha));
    g.drawText(t, r.translated(-1.0f, 0.0f), j, false);
    g.setColour(juce::Colour(0xffd8f8ff).withAlpha(alpha));
    g.drawText(t, r, j, false);
}

/* a knob in PROBLEM 6's glass skin, in light: segments round it, a bar, the hub */
void glassKnob(juce::Graphics &g, juce::Point<float> c, float R, float pos, float wear)
{
    const float a0 = -0.75f * PI, a1 = 0.75f * PI, th = juce::jmax(3.0f, R * 0.24f);
    const int n = juce::jlimit(11, 21, (int)(R * 0.36f));
    for (int i = 0; i < n; i++) {
        const float t0 = a0 + (a1 - a0) * (float)i / (float)n + 0.045f, t1 = a0 + (a1 - a0) * (float)(i + 1) / (float)n - 0.045f;
        juce::Path p;
        p.addCentredArc(c.x, c.y, R, R, 0.0f, t0, t1, true);
        p.lineTo(c.getPointOnCircumference(R - th, t1));
        p.addCentredArc(c.x, c.y, R - th, R - th, 0.0f, t1, t0, false);
        p.closeSubPath();
        const bool on = ((float)i + 0.5f) / (float)n <= pos + 0.25f / (float)n;
        if (on)
            glowFill(g, p, 0.95f);
        else {
            g.setColour(holo::GLOW.withAlpha(0.09f));
            g.fillPath(p);
        }
    }
    const float ang = a0 + pos * (a1 - a0);
    juce::Path bar, hub;
    bar.addLineSegment(juce::Line<float>(c.getPointOnCircumference(R * 0.22f, ang), c.getPointOnCircumference(R - th - juce::jmax(2.0f, R * 0.12f), ang)),
                       juce::jmax(1.8f, R * 0.13f));
    hub.addEllipse(juce::Rectangle<float>(R * 0.26f, R * 0.26f).withCentre(c));
    glowFill(g, bar, 1.0f - 0.15f * wear);
    glowFill(g, hub, 0.9f);
}

/* ---------------------------------------------------------------------------------- the knob --- */
/* traced (the body is round: drawn once per size and scale), the pointer printed on the top as it turns */
class Knob : public juce::Component, public Panel::Live
{
public:
    Knob(Panel &p, int prm, float diameter, juce::String nm) : panel(p), index(prm), d(diameter), name(std::move(nm))
    {
        setRepaintsOnMouseActivity(false);
        variant = (int)(hashU((juce::uint32)(diameter * 13.0f), (juce::uint32)name.hashCode()) % 200u);
        wear = 0.15f + 0.55f * (float)(hashU((juce::uint32)variant, 7u) % 1000u) / 1000.0f;
        twist = ((float)(hashU((juce::uint32)variant, 11u) % 1000u) / 1000.0f - 0.5f) * 0.05f;
    }
    float R() const { return d * 0.5f; }
    /* the component's box round the knob's axis (the traced picture's area) */
    static juce::Rectangle<float> boxFor(float x, float y, float dd)
    {
        const float r = dd * 0.5f;
        return {x - r - 14.0f, y - r - 0.31f * r - 6.0f, 2.0f * r + 34.0f, 2.0f * r + 0.31f * r + 26.0f};
    }
    int edit() const { return (int)std::lround(panel.proc.apvts.getRawParameterValue("time_edit")->load()); }
    juce::RangedAudioParameter *current() const
    {
        return panel.param(edit() == 2 && rightOf(index) >= 0 ? rightOf(index) : index);
    }
    void paint(juce::Graphics &g) override
    {
        /* PROBLEM 6's glass skin: a ring of light segments, lit up to the value, the rest faintly there; a bar from the
           hub to the ring (the top of the knob sits where the traced cap was: R + 6 down from the box's top) */
        glassKnob(g, {R() + 14.0f, R() + 6.0f + R() * 0.31f}, R(), shown, wear);
        scanOver(g, getLocalBounds().toFloat(), (float)getY());
    }
    void poll() override
    {
        auto *p = current();
        const float v = p ? p->getValue() : 0.0f;
        if (v != shown || p != lastP) {
            shown = v;
            lastP = p;
            repaint();
        }
    }
    bool hitTest(int x, int y) override { return juce::Point<float>(R() + 14.0f, R() + 6.0f).getDistanceFrom({(float)x, (float)y}) < d * 0.6f; }
    int touchIndex() const { return edit() == 2 && rightOf(index) >= 0 ? rightOf(index) : index; }
    /* a split control at SYNC sets both lines to the same value */
    bool both() const { return rightOf(index) >= 0 && edit() == 0; }
    void set(float v01)
    {
        auto *p = current();
        if (!p)
            return;
        p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, v01));
        if (both())
            if (auto *r = panel.param(rightOf(index)))
                r->setValueNotifyingHost(p->getValue());
        panel.touch(touchIndex());
    }
    void begin()
    {
        if (auto *p = current())
            swtd::gestureBegin(p);
        if (both())
            if (auto *r = panel.param(rightOf(index)))
                swtd::gestureBegin(r);
    }
    void end()
    {
        if (auto *p = current())
            swtd::gestureEnd(p);
        if (both())
            if (auto *r = panel.param(rightOf(index)))
                swtd::gestureEnd(r);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        right = hostMenu(*this, e, current());
        if (right || !current())
            return;
        startY = e.position.y;
        startV = current()->getValue();
        begin();
        panel.touch(touchIndex());
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (right || !current())
            return;
        set(startV + (startY - e.position.y) / (e.mods.isShiftDown() ? 900.0f : 220.0f));
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (right) {
            right = false;
            return;
        }
        end();
    }
    void mouseDoubleClick(const juce::MouseEvent &) override
    {
        if (auto *p = current()) {
            begin();
            set(p->getDefaultValue());
            end();
        }
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (auto *p = current()) {
            begin();
            set(p->getValue() + w.deltaY * 0.05f);
            end();
        }
    }
    swtd::Found tip() const { return {current(), name}; }

private:
    Panel &panel;
    int index;   /* (TIME, MOD, MOD RATE follow MOD // TIME: rightOf) */
    float d, shown = -1.0f, startY = 0.0f, startV = 0.0f, wear = 0.3f, twist = 0.0f, imgSc = 0.0f;
    int variant = 0;
    bool right = false;
    juce::String name;
    juce::Image img;
    juce::RangedAudioParameter *lastP = nullptr;
};

/* ------------------------------------------------------------------------------------ toggle --- */
/* a traced toggle: two or three positions, up = the first printed name. Click the upper half: up a step; the lower:
   down; or drag, or scroll */
class Toggle : public juce::Component, public Panel::Live
{
public:
    Toggle(Panel &p, int prm, juce::String nm) : panel(p), index(prm), prmp(p.param(prm)), name(std::move(nm))
    {
        positions = PARAMS[prm].kind == S ? 2 : numChoices(prm);
        variant = (int)(hashU((juce::uint32)prm, 99u) % 7u);
    }
    int edit() const { return (int)std::lround(panel.proc.apvts.getRawParameterValue("time_edit")->load()); }
    juce::RangedAudioParameter *target() const { return rightOf(index) >= 0 && edit() == 2 ? panel.param(rightOf(index)) : prmp; }
    int current() const
    {
        auto *p = target();
        if (!p)
            return 0;
        return juce::jlimit(0, positions - 1, (int)std::lround(p->convertFrom0to1(p->getValue())));
    }
    void paint(juce::Graphics &g) override
    {
        /* a slot of light with a mark per position; the lever: a glowing block in its position */
        auto r = getLocalBounds().toFloat();
        const juce::Point<float> c = r.getCentre();
        const auto slot = juce::Rectangle<float>(22.0f, 46.0f).withCentre(c.translated(0.0f, -8.0f));   /* (clear of its name below) */
        glowStroke(g, chamfer(slot, 6.0f), 1.0f, 0.55f);
        const int n = positions;
        for (int k = 0; k < n; k++) {
            const float y = slot.getY() + 10.0f + (slot.getHeight() - 20.0f) * (n == 1 ? 0.5f : (float)k / (float)(n - 1));
            g.setColour(holo::GLOW.withAlpha(0.45f));
            g.fillRect(slot.getX() - 8.0f, y - 0.6f, 5.0f, 1.2f);
            g.fillRect(slot.getRight() + 3.0f, y - 0.6f, 5.0f, 1.2f);
            if (k == shown)
                glowFill(g, chamfer(juce::Rectangle<float>(14.0f, 14.0f).withCentre({c.x, y}), 3.5f), 1.0f);
        }
        scanOver(g, r, (float)getY());
    }
    void poll() override
    {
        const int c = current();
        if (c != shown) {
            shown = c;
            repaint();
        }
    }
    void set(int k)
    {
        if (!prmp)
            return;
        k = juce::jlimit(0, positions - 1, k);
        for (auto *p : {target(), rightOf(index) >= 0 && edit() == 0 ? panel.param(rightOf(index)) : nullptr})
            if (p) {
                swtd::gestureBegin(p);
                p->setValueNotifyingHost(p->convertTo0to1((float)k));
                swtd::gestureEnd(p);
            }
        panel.touch(rightOf(index) >= 0 && edit() == 2 ? rightOf(index) : index);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        right = hostMenu(*this, e, prmp);
        y0 = e.position.y;
        moved = false;
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (right || std::abs(e.position.y - y0) < 14.0f)
            return;
        set(current() + (e.position.y > y0 ? 1 : -1));
        y0 = e.position.y;
        moved = true;
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (right || moved || !e.mouseWasClicked())
            return;
        const int c = current();
        if (positions == 2)
            set(1 - c);
        else
            set(e.position.y < (float)getHeight() * 0.5f ? (c == 0 ? 2 : c - 1) : (c == 2 ? 0 : c + 1));
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override { set(current() + ((-swtd::wheelSteps(this, w)))); }
    swtd::Found tip() const { return {target(), name}; }

private:
    Panel &panel;
    int index;
    juce::RangedAudioParameter *prmp;
    juce::String name;
    int positions = 3, variant = 0, shown = -1;
    float y0 = 0.0f, imgSc = 0.0f;
    std::array<juce::Image, 3> imgs;
    bool moved = false, right = false;
};

/* --------------------------------------------------------------------------------- footswitch --- */
/* a traced 3PDT footswitch. BYPASS and FREEZE latch; TAP / OSC: a press taps the time, held it makes the lines sing */
class FootSwitch : public juce::Component, public Panel::Live, private juce::Timer
{
public:
    enum Kind { bypass, freeze, tapOsc };
    FootSwitch(Panel &p, Kind k) : panel(p), kind(k), prmp(p.param(k == bypass ? ON : k == freeze ? FREEZE : OSC)) {}
    void paint(juce::Graphics &g) override
    {
        /* a pad of light: an octagon (two rings), its sign in the middle; pressed, it sinks a hair and burns brighter */
        const juce::Point<float> c(40.0f * FS_K, 60.0f * FS_K + (down ? 2.0f : 0.0f));
        const float R = 31.0f * FS_K;
        auto oct = [&](float rr) {
            juce::Path p;
            for (int k = 0; k < 8; k++) {
                const float a = PI / 8.0f + (float)k * PI / 4.0f;
                const juce::Point<float> q(c.x + std::cos(a) * rr, c.y + std::sin(a) * rr);
                k == 0 ? p.startNewSubPath(q) : p.lineTo(q);
            }
            p.closeSubPath();
            return p;
        };
        const float b = down ? 1.0f : 0.6f;
        g.setColour(holo::GLOW.withAlpha(down ? 0.14f : 0.05f));
        g.fillPath(oct(R * 0.8f));
        glowStroke(g, oct(R), 1.6f, b);
        glowStroke(g, oct(R * 0.8f), 1.0f, b * 0.8f);
        /* (ticks round it, as on a dial) */
        for (int k = 0; k < 16; k++) {
            const float a = (float)k * PI / 8.0f;
            g.setColour(holo::GLOW.withAlpha(0.4f * b));
            g.drawLine(c.x + std::cos(a) * R * 1.08f, c.y + std::sin(a) * R * 1.08f, c.x + std::cos(a) * R * 1.16f, c.y + std::sin(a) * R * 1.16f, 1.2f);
        }
        juce::Path sign;
        const float s = R * 0.32f;
        if (kind == bypass) {   /* the power sign */
            sign.addCentredArc(c.x, c.y, s, s, 0.0f, 0.55f, 2.0f * PI - 0.55f, true);
            sign.startNewSubPath(c.x, c.y - s * 1.25f), sign.lineTo(c.x, c.y - s * 0.2f);
        } else if (kind == freeze) {   /* a crystal: three crossing lines */
            for (int k = 0; k < 3; k++) {
                const float a = (float)k * PI / 3.0f;
                sign.startNewSubPath(c.x - std::cos(a) * s * 1.2f, c.y - std::sin(a) * s * 1.2f);
                sign.lineTo(c.x + std::cos(a) * s * 1.2f, c.y + std::sin(a) * s * 1.2f);
            }
        } else {   /* tap: a beat, and the wave it starts */
            sign.addEllipse(c.x - s * 1.1f, c.y - s * 0.25f, s * 0.5f, s * 0.5f);
            sign.startNewSubPath(c.x - s * 0.3f, c.y);
            for (int k = 0; k <= 12; k++)
                sign.lineTo(c.x - s * 0.3f + s * 1.5f * (float)k / 12.0f, c.y - s * 0.55f * std::sin((float)k / 12.0f * 2.0f * PI));
        }
        glowStroke(g, sign, 1.6f, b + 0.2f);
        scanOver(g, getLocalBounds().toFloat(), (float)getY());
    }
    void poll() override {}
    bool hitTest(int x, int y) override
    {
        return juce::Point<float>(40.0f * FS_K, 60.0f * FS_K).getDistanceFrom({(float)x, (float)y}) < 34.0f * FS_K;
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, prmp) || !prmp)
            return;
        down = true;
        if (kind == tapOsc) {
            panel.proc.tap();
            panel.touch(TIMEL);
            startTimer(450);   /* (held longer: OSC) */
        } else {
            swtd::gestureBegin(prmp);
            prmp->setValueNotifyingHost(prmp->getValue() > 0.5f ? 0.0f : 1.0f);
            swtd::gestureEnd(prmp);
            panel.touch(kind == bypass ? ON : FREEZE);
        }
        repaint();
    }
    void timerCallback() override
    {
        stopTimer();
        if (down && prmp) {
            swtd::gestureBegin(prmp);
            prmp->setValueNotifyingHost(1.0f);
            swtd::gestureEnd(prmp);
            panel.touch(OSC);
        }
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu() || !down)
            return;
        down = false;
        stopTimer();
        if (kind == tapOsc && prmp && prmp->getValue() > 0.5f) {
            swtd::gestureBegin(prmp);
            prmp->setValueNotifyingHost(0.0f);
            swtd::gestureEnd(prmp);
        }
        repaint();
    }
    swtd::Found tip() const { return {prmp, kind == bypass ? "BYPASS" : kind == freeze ? "FREEZE" : "TAP / OSC"}; }

private:
    Panel &panel;
    Kind kind;
    juce::RangedAudioParameter *prmp;
    bool down = false;
    float imgSc = 0.0f;
    juce::Image imgs[2];
};

/* a lens LED (the footswitches') */
class Led : public juce::Component, public Panel::Live
{
public:
    std::function<float()> lit;
    void paint(juce::Graphics &g) override
    {
        /* a diamond of light: lit, white-hot with a bloom; off, only its outline */
        const auto c = getLocalBounds().toFloat().getCentre();
        juce::Path d;
        const float r = 9.0f;
        d.startNewSubPath(c.x, c.y - r), d.lineTo(c.x + r, c.y), d.lineTo(c.x, c.y + r), d.lineTo(c.x - r, c.y), d.closeSubPath();
        if (shown > 0.05f)
            glowFill(g, d, shown);
        glowStroke(g, d, 1.0f, 0.4f + 0.6f * shown);
    }
    void poll() override
    {
        const float l = lit ? lit() : 0.0f;
        if (std::abs(l - shown) > 0.02f) {
            shown = l;
            repaint();
        }
    }

private:
    float shown = -1.0f;
};

/* the PROGRAM encoder beside the display */
class Encoder : public juce::Component
{
public:
    Encoder(Panel &p) : panel(p) {}
    static constexpr float D = 66.0f;
    void paint(juce::Graphics &g) override
    {
        /* endless: a ring of faint segments, the one under the dot lit */
        const float r = D * 0.5f;
        const juce::Point<float> c(r + 14.0f, r + 6.0f + r * 0.31f);
        const int n = 16;
        const float th = r * 0.22f;
        const int litK = ((int)std::floor(turn / (2.0f * PI) * (float)n) % n + n) % n;
        for (int i = 0; i < n; i++) {
            const float t0 = 2.0f * PI * (float)i / (float)n + 0.06f, t1 = 2.0f * PI * (float)(i + 1) / (float)n - 0.06f;
            juce::Path p;
            p.addCentredArc(c.x, c.y, r, r, 0.0f, t0, t1, true);
            p.lineTo(c.getPointOnCircumference(r - th, t1));
            p.addCentredArc(c.x, c.y, r - th, r - th, 0.0f, t1, t0, false);
            p.closeSubPath();
            if (i == litK)
                glowFill(g, p, 1.0f);
            else
                g.setColour(holo::GLOW.withAlpha(0.12f)), g.fillPath(p);
        }
        juce::Path hub;
        hub.addEllipse(juce::Rectangle<float>(r * 0.3f, r * 0.3f).withCentre(c));
        glowFill(g, hub, 0.8f);
        scanOver(g, getLocalBounds().toFloat(), (float)getY());
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        y0 = e.position.y;
        acc = 0;
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        const int k = (int)((y0 - e.position.y) / 22.0f);
        if (k != acc) {
            go(k - acc);
            acc = k;
        }
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (e.mouseWasClicked() && !e.mods.isPopupMenu())
            panel.programMenu();
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override { go(swtd::wheelSteps(this, w)); }
    void go(int k)
    {
        turn += 0.45f * (float)k;
        repaint();
        panel.stepProgram(k);
    }
    swtd::Found tip() const { return {nullptr, "PROGRAM"}; }

private:
    Panel &panel;
    float y0 = 0.0f, turn = 0.3f, imgSc = 0.0f;
    int acc = 0;
    juce::Image img;
};

/* the display: the program (or a touched control) on top; the two lines as a scope of their repeats, live (where
   each line's echoes fall, how loud they come back, the wobble, FREEZE, OSC, DUCK); the times at the foot */
class Oled : public juce::Component, public Panel::Live
{
public:
    explicit Oled(Panel &p) : panel(p) {}
    juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor(BinaryData::ChakraPetchSemiBold_ttf, BinaryData::ChakraPetchSemiBold_ttfSize);
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(juce::Colour(0xff02070b));
        g.fillRect(r);
        auto in = r.reduced(12.0f, 9.0f);
        auto mono = [&](float h) { return juce::Font(juce::FontOptions(face).withHeight(h)).withExtraKerningFactor(0.08f); };
        auto head = in.removeFromTop(19.0f);
        cyberText(g, mono(19.0f), top, head, juce::Justification::centredLeft);
        cyberText(g, mono(17.0f), topRight, head, juce::Justification::centredRight, 0.75f);
        g.setColour(OLED.withAlpha(0.3f));
        g.drawHorizontalLine((int)head.getBottom() + 3, in.getX(), in.getRight());
        in.removeFromTop(8.0f);
        auto foot = in.removeFromBottom(16.0f);
        in.removeFromBottom(4.0f);
        /* the scope: a lane per line, time to the right (0 .. the longest four repeats) */
        const float span = juce::jmax(400.0f, 4.2f * juce::jmax(ms[0], ms[1]));
        auto lanes = in;
        const float lw = lanes.getWidth();
        g.setColour(OLED.withAlpha(0.10f));
        for (int k = 1; k < 8; k++)   /* (a faint grid) */
            g.drawVerticalLine((int)(lanes.getX() + lw * (float)k / 8.0f), lanes.getY(), lanes.getBottom());
        for (int s = 0; s < 2; s++) {
            auto lane = juce::Rectangle<float>(lanes.getX(), lanes.getY() + lanes.getHeight() * 0.5f * (float)s, lw, lanes.getHeight() * 0.5f).reduced(0, 3);
            cyberText(g, mono(13.0f), s ? "R" : "L", lane.withWidth(12.0f), juce::Justification::centredLeft, 0.7f);
            const float base = lane.getBottom() - 2.0f, x0 = lane.getX() + 16.0f, w = lane.getRight() - x0;
            g.setColour(OLED.withAlpha(0.35f));
            g.drawHorizontalLine((int)base, x0, lane.getRight());
            /* the repeats: where they fall and how loud (from the feedback and the path), lit by the line's level now */
            for (int k = 1; k <= 12; k++) {
                const float t = tapTime(s, k);
                if (t > span)
                    break;
                const float h = tapLevel(s, k);
                if (h < 0.02f)
                    continue;
                const float x = x0 + w * t / span + wob[s] * 2.0f * (float)k;
                const float hh = (lane.getHeight() - 6.0f) * juce::jmin(1.0f, h);
                const float glow = 0.45f + 0.55f * juce::jlimit(0.0f, 1.0f, lvl[s] * 3.0f);
                const float smear = 1.5f + smog * 6.0f * (float)k;
                juce::ColourGradient cg(OLED.withAlpha(0.9f * glow), x, base, OLED.withAlpha(0.0f), x + smear, base, true);
                g.setGradientFill(cg);
                g.fillRect(juce::Rectangle<float>(x - smear, base - hh, 2.0f * smear, hh));
                g.setColour(OLED.withAlpha(glow));
                g.fillRect(juce::Rectangle<float>(x - 1.0f, base - hh, 2.0f, hh));
            }
        }
        /* the states */
        if (frozen || osc)
            cyberText(g, mono(13.0f), frozen ? "FROZEN" : "OSC", lanes.withTrimmedLeft(lw - 70.0f).withHeight(14.0f), juce::Justification::centredRight);
        if (duck < 0.97f) {   /* (DUCK at work: a bar, how far the repeats step aside) */
            g.setColour(OLED.withAlpha(0.6f));
            g.fillRect(juce::Rectangle<float>(lanes.getRight() - 4.0f, lanes.getY() + lanes.getHeight() * duck, 3.0f, lanes.getHeight() * (1.0f - duck)));
        }
        cyberText(g, mono(15.0f), bottom, foot, juce::Justification::centred, 0.85f);
        {
            juce::Path gl;
            gl.addRectangle(r);
            neonGlass(g, gl);
        }
    }
    /* lane s's k-th repeat: when (ms) and how loud (0..1) */
    float tapTime(int s, int k) const
    {
        if (path == 1)   /* PING-PONG: left, right, left ... */
            return s == 0 ? (float)k * ms[0] + (float)(k - 1) * ms[1] : (float)k * (ms[0] + ms[1]);
        if (path == 2 && s == 1)   /* SERIES: the right line after the left one */
            return ms[0] + (float)k * ms[1];
        return (float)k * ms[s];
    }
    float tapLevel(int s, int k) const
    {
        if (frozen || osc)
            return 0.85f;
        const float a = juce::jmin(1.0f, fb[0]), b = juce::jmin(1.0f, fb[1]);
        if (path == 1)
            return 0.9f * (s == 0 ? 1.0f : a) * std::pow(a * b, (float)(k - 1));
        return 0.9f * std::pow(s ? b : a, (float)(k - 1));
    }
    void poll() override
    {
        auto &proc = panel.proc;
        auto v = [&](const char *id) { return proc.apvts.getRawParameterValue(id)->load(); };
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        juce::String t, tr, b;
        if (now - panel.shownAt < SHOW_FOR && panel.shownParam >= 0) {
            const int i = panel.shownParam;
            char txt[32];
            const float val = proc.apvts.getRawParameterValue(PARAMS[i].id)->load();
            paramText(i, val, txt, sizeof txt);
            t = juce::String(PARAMS[i].name).toUpperCase();
            tr = txt;
            if ((i == TIMEL || i == TIMER) && v("sync") >= 0.5f)
                tr = syncNoteName(val);
        } else {
            t = juce::String(proc.getCurrentProgram() + 1).paddedLeft('0', 2) + " " + proc.getProgramName(proc.getCurrentProgram());
            tr = v("on") > 0.5f ? choiceName(PATH, (int)std::lround(v("path"))) : "BYPASS";
        }
        const float bpm = proc.hostBpm.load();
        auto msTxt = [](float m) { return juce::String((int)std::lround(m)) + "MS"; };
        b = "L " + msTxt(proc.lineMs[0].load()) + "   R " + msTxt(proc.lineMs[1].load());
        if (v("sync") >= 0.5f)
            b += bpm > 1.0f ? "   " + juce::String(bpm, 1) + " BPM" : "   NO TEMPO";
        bool change = t != top || tr != topRight || b != bottom;
        for (int s = 0; s < 2; s++) {
            const float m = proc.lineMs[(size_t)s].load(), l = proc.lineLvl[(size_t)s].load(), w = proc.lfoNow[(size_t)s].load() * v(s ? "mod_r" : "mod");
            const float f = v(s ? "fb_r" : "fb_l");
            change |= std::abs(m - ms[s]) > 0.5f || std::abs(l - lvl[s]) > 0.01f || std::abs(w - wob[s]) > 0.02f || f != fb[s];
            ms[s] = m, lvl[s] = l, wob[s] = w, fb[s] = f;
        }
        const bool fz = v("freeze") >= 0.5f, os = proc.loopNow.load() > 1.02f;
        const int pth = (int)std::lround(v("path"));
        const float dk = proc.duckNow.load(), sm = v("smog");
        change |= fz != frozen || os != osc || pth != path || std::abs(dk - duck) > 0.01f || sm != smog;
        frozen = fz, osc = os, path = pth, duck = dk, smog = sm;
        top = t, topRight = tr, bottom = b;
        if (change)
            repaint();
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (e.mouseWasClicked() && !e.mods.isPopupMenu())
            panel.programMenu();
    }
    swtd::Found tip() const { return {nullptr, "DISPLAY"}; }

private:
    Panel &panel;
    juce::String top, topRight, bottom;
    float ms[2] = {420, 420}, lvl[2] = {}, wob[2] = {}, fb[2] = {}, duck = 1.0f, smog = 0.0f;
    bool frozen = false, osc = false;
    int path = 0;
};

/* the projection's life, over everything (it never takes a click): every few seconds a band of light runs up through
   the pedal, and now and then a slice of the picture slips sideways for a moment - D4WN's glitch */
class HoloFx : public juce::Component, private juce::Timer
{
public:
    explicit HoloFx(Panel &p) : panel(p)
    {
        setInterceptsMouseClicks(false, false);
        nextGlitch = now() + 6.0 + 6.0 * rnd.nextDouble();
        startTimerHz(20);
    }
    static double now() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }
    juce::Rectangle<float> band(double t) const
    {
        const double period = 7.0, ph = std::fmod(t, period) / period;
        if (ph >= 0.45)
            return {};
        const float y = ENC.getBottom() - (ENC.getHeight() + 80.0f) * (float)(ph / 0.45);
        return {ENC.getX(), y - 40.0f, ENC.getWidth(), 80.0f};
    }
    void timerCallback() override
    {
        const double t = now();
        auto b = band(t);
        juce::Rectangle<float> dirty = b.getUnion(lastBand);
        lastBand = b;
        if (t > nextGlitch && glitchUntil < t) {
            glitchUntil = t + 0.09 + 0.08 * rnd.nextDouble();
            slice = {ENC.getX(), ENC.getY() + rnd.nextFloat() * (ENC.getHeight() - 40.0f), ENC.getWidth(), 6.0f + 26.0f * rnd.nextFloat()};
            dx = (rnd.nextBool() ? 1.0f : -1.0f) * (4.0f + 10.0f * rnd.nextFloat());
            nextGlitch = t + 8.0 + 9.0 * rnd.nextDouble();
        }
        const bool g = t < glitchUntil;
        if (g || wasGlitch)
            dirty = dirty.getUnion(slice.expanded(16.0f, 0.0f));
        wasGlitch = g;
        if (!dirty.isEmpty())
            repaint(dirty.expanded(2.0f).getSmallestIntegerContainer());
    }
    void paint(juce::Graphics &g) override
    {
        const double t = now();
        if (auto b = band(t); !b.isEmpty()) {
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path box;
            box.addRoundedRectangle(ENC, 40.0f);
            g.reduceClipRegion(box);
            g.setGradientFill(juce::ColourGradient(holo::GLOW.withAlpha(0.0f), 0, b.getY(), holo::GLOW.withAlpha(0.0f), 0, b.getBottom(), false));
            juce::ColourGradient cg(holo::GLOW.withAlpha(0.0f), 0, b.getY(), holo::GLOW.withAlpha(0.0f), 0, b.getBottom(), false);
            cg.addColour(0.5, holo::GLOW.withAlpha(0.09f));
            g.setGradientFill(cg);
            g.fillRect(b);
            g.setColour(juce::Colour(0xffd8f8ff).withAlpha(0.10f));
            g.fillRect(b.withY(b.getCentreY()).withHeight(1.0f));
        }
        if (t < glitchUntil && panel.background().isValid()) {
            const auto &bg = panel.background();
            const float k = (float)bg.getWidth() / (float)Panel::W;
            g.setColour(holo::NIGHT);
            g.fillRect(slice);
            g.setOpacity(0.9f);
            g.drawImage(bg, (int)(slice.getX() + dx), (int)slice.getY(), (int)slice.getWidth(), (int)slice.getHeight(),
                        (int)(slice.getX() * k), (int)(slice.getY() * k), (int)(slice.getWidth() * k), (int)(slice.getHeight() * k));
            g.setOpacity(1.0f);
        }
    }

private:
    Panel &panel;
    juce::Random rnd;
    juce::Rectangle<float> lastBand, slice;
    float dx = 0.0f;
    double nextGlitch = 0.0, glitchUntil = 0.0;
    bool wasGlitch = false;
};

/* the gimmick left of the name on the plate (RPL_GIMMICK 1 reels, 2 level columns, 3 LIFESPAN screen, 4 radar) */
#ifndef RPL_GIMMICK
#define RPL_GIMMICK 3
#endif
class Gimmick : public juce::Component, public Panel::Live
{
public:
    explicit Gimmick(Panel &p) : panel(p) { setInterceptsMouseClicks(false, false); }
    juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor(BinaryData::ChakraPetchSemiBold_ttf, BinaryData::ChakraPetchSemiBold_ttfSize);
    /* centred between the BYPASS pad's ticks (x 250) and the name's first letter (x ~532), and on the name's middle */
    static juce::Rectangle<float> area() { return juce::Rectangle<float>(180.0f, 180.0f).withCentre({391.0f, 728.0f}); }
    void poll() override
    {
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const float ms = juce::jmax(40.0f, panel.proc.lineMs[0].load());
        const bool frz = panel.proc.apvts.getRawParameterValue("freeze")->load() > 0.5f;
        if (!frz)
            turn += (float)(now - last) * 1.6f * 420.0f / ms;   /* (the longer the time, the slower the reels) */
        last = now;
        lv[0] = 0.8f * lv[0] + 0.2f * panel.proc.meterIn.load();
        lv[1] = 0.8f * lv[1] + 0.2f * panel.proc.meterOut.load();
        repaint();
    }
    void paint(juce::Graphics &g) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto c = r.getCentre();
#if RPL_GIMMICK == 1
        /* two tape reels of light and the tape running over a head between them */
        for (int k = 0; k < 2; k++) {
            const juce::Point<float> rc(c.x + (k ? 44.0f : -44.0f), c.y - 18.0f);
            const float R = 38.0f, hub = 9.0f;
            juce::Path rim, inner, spokes;
            rim.addEllipse(rc.x - R, rc.y - R, 2 * R, 2 * R);
            inner.addEllipse(rc.x - R * 0.72f, rc.y - R * 0.72f, R * 1.44f, R * 1.44f);   /* (the tape wound on it) */
            for (int s = 0; s < 3; s++) {
                const float a = turn * (k ? 1.0f : 1.15f) + (float)s * 2.0f * PI / 3.0f;
                spokes.addCentredArc(rc.x, rc.y, R * 0.5f, R * 0.5f, 0.0f, a - 0.35f, a + 0.35f, true);
                spokes.startNewSubPath(rc.x + std::sin(a) * hub, rc.y - std::cos(a) * hub);
                spokes.lineTo(rc.x + std::sin(a) * R * 0.5f, rc.y - std::cos(a) * R * 0.5f);
            }
            spokes.addEllipse(rc.x - hub, rc.y - hub, 2 * hub, 2 * hub);
            glowStroke(g, rim, 1.3f, 0.8f);
            g.setColour(holo::GLOW.withAlpha(0.07f));
            g.fillPath(inner);
            glowStroke(g, inner, 0.8f, 0.45f);
            glowStroke(g, spokes, 1.2f, 0.9f);
        }
        juce::Path tape;
        tape.startNewSubPath(c.x - 44.0f - 38.0f * 0.72f, c.y - 18.0f);
        tape.lineTo(c.x - 30.0f, c.y + 48.0f), tape.lineTo(c.x + 30.0f, c.y + 48.0f);
        tape.lineTo(c.x + 44.0f + 38.0f * 0.72f, c.y - 18.0f);
        glowStroke(g, tape, 1.0f, 0.6f);
        glowFill(g, chamfer(juce::Rectangle<float>(26.0f, 10.0f).withCentre({c.x, c.y + 54.0f}), 3.0f), 0.8f);   /* (the head) */
        sui::print(g, "TAPE", juce::Rectangle<float>(80.0f, 12.0f).withCentre({c.x, c.y + 74.0f}), 10.0f, juce::Justification::centred, OLED, 0.3f);
#elif RPL_GIMMICK == 2
        /* IN and OUT as two columns of light segments */
        for (int k = 0; k < 2; k++) {
            const float x = c.x + (k ? 26.0f : -26.0f), top = r.getY() + 14.0f, bot = r.getBottom() - 30.0f;
            const int n = 14;
            const float db = juce::jlimit(0.0f, 1.0f, lv[k] > 1e-5f ? (20.0f * std::log10(lv[k]) + 42.0f) / 42.0f : 0.0f);
            const float lit = juce::jmax(db, k ? 0.58f : 0.66f);   /* (the preview: a signal playing) */
            for (int i = 0; i < n; i++) {
                const float y = bot - (bot - top) * ((float)i + 0.5f) / (float)n;
                auto seg = chamfer(juce::Rectangle<float>(26.0f, 7.0f).withCentre({x, y}), 2.0f);
                if ((float)i < lit * (float)n)
                    glowFill(g, seg, i >= n - 2 ? 1.0f : 0.75f);
                else
                    glowStroke(g, seg, 0.7f, 0.3f);
            }
            sui::print(g, k ? "OUT" : "IN", juce::Rectangle<float>(50.0f, 12.0f).withCentre({x, bot + 18.0f}), 10.0f, juce::Justification::centred, OLED, 0.2f);
        }
        for (int i = 0; i <= 6; i++) {   /* (a scale between them) */
            const float y = r.getBottom() - 30.0f - (r.getHeight() - 44.0f) * (float)i / 6.0f;
            g.setColour(holo::GLOW.withAlpha(0.5f));
            g.fillRect(c.x - 4.0f, y, 8.0f, 1.0f);
        }
#elif RPL_GIMMICK == 3
        /* a small screen: LIFESPAN - how much every repeat has aged, as bars that shrink */
        auto scr = r.reduced(4.0f, 24.0f);
        g.setColour(juce::Colour(0xff02070b));
        g.fillPath(chamfer(scr, 8.0f));
        glowStroke(g, chamfer(scr, 8.0f), 1.0f, 0.6f);
        auto in = scr.reduced(10.0f, 8.0f);
        const auto cf = juce::Font(juce::FontOptions(face).withHeight(13.0f)).withExtraKerningFactor(0.08f);
        cyberText(g, cf, "LIFESPAN", in.removeFromTop(14.0f), juce::Justification::centredLeft);
        const float life = panel.proc.apvts.getRawParameterValue("lifespan")->load();
        cyberText(g, cf, juce::String((int)std::lround(life * 100.0f)) + "%", in.withHeight(14.0f).translated(0.0f, -14.0f), juce::Justification::centredRight, 0.8f);
        auto foot = in.removeFromBottom(14.0f);
        in.removeFromBottom(4.0f);
        const int n = 8;
        for (int i = 0; i < n; i++) {
            const float w = in.getWidth() / (float)n, h = in.getHeight() * std::pow(0.82f - 0.35f * life, (float)i);
            auto bar = juce::Rectangle<float>(in.getX() + w * (float)i + 2.0f, in.getBottom() - h, w - 4.0f, h);
            glowFill(g, chamfer(bar, 1.5f), 0.9f - 0.08f * (float)i);
        }
        cyberText(g, cf, "REPEATS  1 > 8", foot, juce::Justification::centredLeft, 0.7f);
        neonGlass(g, chamfer(scr, 8.0f));
#else
        /* a radar: every repeat a ring running out and fading */
        const float R = 74.0f;
        juce::Path cross;
        cross.startNewSubPath(c.x - R, c.y), cross.lineTo(c.x + R, c.y);
        cross.startNewSubPath(c.x, c.y - R), cross.lineTo(c.x, c.y + R);
        g.setColour(holo::GLOW.withAlpha(0.25f));
        g.strokePath(cross, juce::PathStrokeType(0.8f));
        juce::Path outer;
        outer.addEllipse(c.x - R, c.y - R, 2 * R, 2 * R);
        glowStroke(g, outer, 1.0f, 0.5f);
        for (int k = 0; k < 5; k++) {
            const float rr = R * (0.2f + 0.19f * (float)k);
            juce::Path ring;
            ring.addEllipse(c.x - rr, c.y - rr, 2 * rr, 2 * rr);
            glowStroke(g, ring, 1.2f, 0.95f * std::pow(0.62f, (float)k));
        }
        glowFill(g, chamfer(juce::Rectangle<float>(6.0f, 6.0f).withCentre(c), 1.5f), 1.0f);
#endif
        scanOver(g, r, (float)getY());
    }

private:
    Panel &panel;
    float turn = 0.6f, lv[2] = {};
    double last = 0.0;
};
} // namespace

/* ======================================================================================= panel === */
Panel::ReplPanel(ReplProcessor &p) : proc(p)
{
    setOpaque(true);
    build();
    startTimerHz(30);
}

Panel::~ReplPanel() { stopTimer(); }

juce::RangedAudioParameter *Panel::param(int i) const { return proc.apvts.getParameter(ReplProcessor::paramId(i)); }

template <class T, class... A> T *Panel::add(A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    addAndMakeVisible(*raw);
    if (auto *l = dynamic_cast<Live *>(raw))
        live.push_back(l);
    parts.push_back(std::move(c));
    return raw;
}

void Panel::build()
{
    for (auto &k : KNOBS) {
        auto *c = add<Knob>(*this, k.param, k.d, juce::String(k.name));
        c->setBounds(Knob::boxFor(k.x, k.y, k.d).toNearestInt());
    }
    for (auto &t : TOGGLES) {
        auto *c = add<Toggle>(*this, t.param, juce::String(t.name));
        c->setBounds(juce::Rectangle<float>(40.0f * TG_K, 54.0f * TG_K).withCentre({t.x, TROW}).toNearestInt());
    }
    /* the footswitches (placed by their axis), their LEDs above them */
    const FootSwitch::Kind kinds[3] = {FootSwitch::bypass, FootSwitch::freeze, FootSwitch::tapOsc};
    for (int i = 0; i < 3; i++) {
        auto *f = add<FootSwitch>(*this, kinds[i]);
        f->setBounds(juce::Rectangle<float>(FS_X[i] - 40.0f * FS_K, FS_Y - 60.0f * FS_K, 88.0f * FS_K, 106.0f * FS_K).toNearestInt());
        auto *l = add<Led>();
        if (i == 0)
            l->lit = [this] { return param(ON)->getValue() > 0.5f ? 1.0f : 0.0f; };
        else if (i == 1)
            l->lit = [this] { return param(FREEZE)->getValue() > 0.5f ? 1.0f : 0.0f; };
        else   /* TAP: blinks with the left line's time; steady while it sings */
            l->lit = [this] {
                if (proc.loopNow.load() > 1.02f)
                    return 1.0f;
                const double ms = juce::jmax(30.0, (double)proc.lineMs[0].load());
                const double ph = std::fmod(juce::Time::getMillisecondCounterHiRes(), ms) / ms;
                return ph < 0.18 ? 0.9f : 0.0f;
            };
        l->setBounds(juce::Rectangle<int>(40, 40).withCentre({(int)FS_X[i], (int)LED_Y}));
    }
    add<Oled>(*this)->setBounds(OLED_R.toNearestInt());
    add<Encoder>(*this)->setBounds(Knob::boxFor(ENC_AT.x, ENC_AT.y, Encoder::D).toNearestInt());
    add<Gimmick>(*this)->setBounds(Gimmick::area().toNearestInt());
    add<HoloFx>(*this)->setBounds(0, 0, W, H);   /* (last: over everything) */
}

void Panel::touch(int prm)
{
    shownParam = prm;
    shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
}

void Panel::stepProgram(int d)
{
    const int n = proc.programCount();
    if (n > 0)
        proc.setCurrentProgram((juce::jlimit(0, n - 1, proc.getCurrentProgram()) + d + n) % n);
    shownParam = -1;
    shownAt = -10.0;
}

void Panel::programMenu()
{
    juce::PopupMenu m, user;
    const int cur = proc.getCurrentProgram();
    for (int i = 0; i < numPresets(); i++)
        m.addItem(1 + i, presetName(i), true, i == cur);
    std::map<juce::String, juce::PopupMenu> cats;
    for (size_t i = 0; i < proc.userPresets.size(); i++) {
        const int idx = numPresets() + (int)i;
        auto &c = proc.userCategories[i];
        if (c.isEmpty())
            user.addItem(1 + idx, proc.userPresets[i].name, true, idx == cur);
        else
            cats[c].addItem(1 + idx, proc.userPresets[i].name, true, idx == cur);
    }
    for (auto &[name, sub] : cats)
        user.addSubMenu(name, sub);
    if (proc.userPresets.size() > 0) {
        m.addSeparator();
        m.addSubMenu("Your sounds", user);
    }
    m.addSeparator();
    m.addItem(9001, "Save as ...");
    m.addItem(9002, "Import presets ...");
    m.addItem(9003, "Open the preset folder");
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options(), [self](int r) {
        if (!self || r <= 0)
            return;
        if (r == 9001)
            self->saveDialog();
        else if (r == 9002) {
            self->chooser = std::make_unique<juce::FileChooser>("Import REPLIKANT presets", juce::File(), "*.replikant");
            self->chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles |
                                           juce::FileBrowserComponent::canSelectMultipleItems,
                                       [self](const juce::FileChooser &fc) {
                                           if (!self)
                                               return;
                                           auto dir = ReplProcessor::presetFolder();
                                           dir.createDirectory();
                                           for (auto &f : fc.getResults())
                                               f.copyFileTo(dir.getChildFile(f.getFileName()));
                                           self->proc.loadUserPresets();
                                       });
        } else if (r == 9003) {
            auto dir = ReplProcessor::presetFolder();
            dir.createDirectory();
            dir.revealToUser();
        } else
            self->proc.setCurrentProgram(r - 1);
        self->shownAt = -10.0;
    });
}

void Panel::saveDialog()
{
    if (dialog != nullptr)
        return;
    auto *w = new juce::AlertWindow("Save the sound", "A name for it:", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor("name", proc.getProgramName(proc.getCurrentProgram()));
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog = w;
    juce::Component::SafePointer<Panel> self(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int r) {
                           if (self && r == 1)
                               self->proc.writePreset(w->getTextEditorContents("name"));
                       }),
                       true);
}

void Panel::pollAll()
{
    for (auto *l : live)
        l->poll();
}

void Panel::timerCallback()
{
    for (auto *l : live)
        l->poll();
    if (const int gen = sui::knobGeneration(); gen != knobGen) {
        knobGen = gen;
        for (auto *c : getChildren())
            c->repaint();
    }
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (lastResize > 0.0 && now - lastResize > 0.25) {
        lastResize = 0.0;
        bgScale = 0.0f;
        repaint();
    }
}

void Panel::resized() { lastResize = juce::Time::getMillisecondCounterHiRes() * 0.001; }

std::vector<szoom::Section> Panel::zoomSections()
{
    std::vector<szoom::Section> v;
    for (auto &s : SECS) {
        auto a = secBox(s);
        const float w = sui::textWidth(sui::font(sui::Face::wide, 13.0f).withExtraKerningFactor(0.45f), s.title) + 24.0f;
        v.push_back({a, juce::Rectangle<float>(w, 20.0f).withCentre({a.getCentreX(), FRAME.getY()})});   /* (the title in the frame's gap) */
    }
    return v;
}

/* ------------------------------------------------------------------------------- the picture --- */
void Panel::paint(juce::Graphics &g)
{
    const float sc = pixelScale(g);
    if (bg.isNull() || (bgScale != sc && lastResize == 0.0)) {
        bg = juce::Image(juce::Image::RGB, (int)std::lround(W * sc), (int)std::lround(H * sc), true, juce::SoftwareImageType());   /* (in memory: on Windows a GPU picture would not take the hologram pass) */
        juce::Graphics gg(bg);
        gg.addTransform(juce::AffineTransform::scale(sc));
        bgScale = sc;
        renderBackground(gg);
        lightLogo(gg);   /* (the name in light: then through the same projection and its faults) */
        /* all of it as projected light; outside the box only the night */
        holo::face(bg, 1.0f / sc, [](float x, float y) {
            const float r = 40.0f;
            const float cx = juce::jlimit(ENC.getX() + r, ENC.getRight() - r, x), cy = juce::jlimit(ENC.getY() + r, ENC.getBottom() - r, y);
            return ENC.contains(x, y) && (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r;
        });
    }
    g.drawImage(bg, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
}


/* ------------------------------------------------------------------------------ the picture --- */
namespace
{
const juce::Colour CREAM{0xffeadfca};
/* the eye: an almond, the iris a halftone of dots (denser towards the pupil), the pupil with the lamp in it */
void eye(juce::Graphics &g, juce::Point<float> c, float w, juce::Colour ink, juce::Colour under)
{
    const float h = w * 0.42f, ir = h * 0.62f;
    juce::Path lid;
    lid.startNewSubPath(c.x - w * 0.5f, c.y);
    lid.quadraticTo(c.x, c.y - h * 1.05f, c.x + w * 0.5f, c.y);
    lid.quadraticTo(c.x, c.y + h * 1.05f, c.x - w * 0.5f, c.y);
    lid.closeSubPath();
    g.setColour(ink);
    g.strokePath(lid, juce::PathStrokeType(w * 0.018f + 0.6f));
    juce::Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(lid);
    for (int ring = 0; ring < 7; ring++) {
        const float rr = ir * (0.34f + 0.11f * (float)ring);
        const int n = (int)(2.0f * PI * rr / (ir * 0.11f));
        const float dot = ir * (0.075f - 0.0075f * (float)ring);
        for (int i = 0; i < n; i++) {
            const float a = 2.0f * PI * ((float)i + 0.5f * (float)(ring % 2)) / (float)n;
            g.fillEllipse(juce::Rectangle<float>(2 * dot, 2 * dot).withCentre({c.x + std::cos(a) * rr, c.y + std::sin(a) * rr}));
        }
    }
    g.fillEllipse(juce::Rectangle<float>(ir * 0.56f, ir * 0.56f).withCentre(c));
    g.setColour(under);
    g.fillEllipse(juce::Rectangle<float>(ir * 0.13f, ir * 0.13f).withCentre(c.translated(ir * 0.09f, -ir * 0.09f)));
}
/* screen print worn: small flakes of the ink gone, hard-edged, only inside the print */
void flakes(juce::Graphics &g, const juce::Path &ink, juce::Colour under, int n, juce::uint32 seed)
{
    juce::Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(ink);
    auto b = ink.getBounds();
    juce::Random r((juce::int64)seed);
    for (int i = 0; i < n; i++) {
        const float x = b.getX() + r.nextFloat() * b.getWidth(), y = b.getY() + r.nextFloat() * b.getHeight();
        const float s = 0.4f + r.nextFloat() * r.nextFloat() * 2.2f;
        g.setColour(under.withAlpha(0.75f + 0.25f * r.nextFloat()));
        juce::Path f;
        f.addTriangle(x - s, y - s * 0.4f, x + s * 0.8f, y - s * 0.7f, x + s * 0.3f, y + s);
        g.fillPath(f);
    }
}
juce::Path textPath(const juce::Font &f, const juce::String &t, juce::Point<float> centre, float tracking)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText(f.withExtraKerningFactor(tracking), t, 0, 0);
    juce::Path p;
    ga.createPath(p);
    auto bb = p.getBounds();
    p.applyTransform(juce::AffineTransform::translation(centre.x - bb.getCentreX(), centre.y - bb.getCentreY()));
    return p;
}
}

void Panel::printPlate(juce::Graphics &g, float sc)
{
    juce::ignoreUnused(sc);
    const auto r = PLATE_R;
    /* no plate any more: only its outline */
    g.setColour(juce::Colour(0xff8a8e92));
    g.drawRoundedRectangle(r, 12.0f, 1.6f);

    /* the gold frame inside, broken under each footswitch for its name */
    const auto fr = r.reduced(12.0f);
    const char *names[3] = {"BYPASS", "FREEZE", "TAP / OSC"};
    const auto lf = sui::font(sui::Face::wide, 13.0f).withExtraKerningFactor(0.12f);
    {
        juce::Graphics::ScopedSaveState ss(g);
        for (int i = 0; i < 3; i++) {
            const float w = sui::textWidth(lf, names[i]) + 22.0f;
            g.excludeClipRegion(juce::Rectangle<float>(w, 14.0f).withCentre({FS_X[i], fr.getBottom()}).toNearestInt());
        }
        g.setColour(GOLD);
        g.drawRoundedRectangle(fr, 7.0f, 1.8f);
    }
    for (int i = 0; i < 3; i++)
        sui::print(g, names[i], juce::Rectangle<float>(200.0f, 16.0f).withCentre({FS_X[i], fr.getBottom()}), 13.0f, juce::Justification::centred, CREAM, 0.12f);

}


/* the emblem and the name written in light, after the projection: a wide soft bloom, a cyan body, a white-hot core;
   cut by the scanlines, dropping out in places, a row torn sideways - a hologram with faults */
void Panel::lightLogo(juce::Graphics &g)
{
    auto light = [&](const juce::Path &p, float core, juce::uint32 seed) {
        /* the bloom: wider and fainter strokes */
        for (auto [w, a] : {std::pair{22.0f, 0.035f}, {13.0f, 0.06f}, {7.0f, 0.10f}, {3.5f, 0.18f}}) {
            g.setColour(holo::GLOW.withAlpha(a));
            g.strokePath(p, juce::PathStrokeType(w * core, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(p);
        auto b = p.getBounds().expanded(4.0f);
        /* the body: cyan, white at the core (the middle rows) */
        juce::ColourGradient cg(holo::GLOW.withAlpha(0.85f), 0, b.getY(), holo::GLOW.withAlpha(0.85f), 0, b.getBottom(), false);
        cg.addColour(0.5, juce::Colour(0xffe8fcff));
        g.setGradientFill(cg);
        g.fillRect(b);
        /* the faults: scanlines, patches where the light drops out, a few grains of dust in front */
        g.setColour(holo::NIGHT.withAlpha(0.55f));
        for (float y = std::floor(b.getY() / 3.0f) * 3.0f; y < b.getBottom(); y += 3.0f)
            g.fillRect(b.getX(), y + 1.6f, b.getWidth(), 1.0f);
        juce::Random r((juce::int64)seed);
        for (int i = 0; i < 14; i++) {
            const float x = b.getX() + r.nextFloat() * b.getWidth(), y = b.getY() + r.nextFloat() * b.getHeight();
            g.setColour(holo::NIGHT.withAlpha(0.35f + 0.5f * r.nextFloat()));
            g.fillRect(x, y, 6.0f + 40.0f * r.nextFloat(), 1.0f + 3.0f * r.nextFloat());
        }
    };
    /* the eye */
    juce::Path eyeP;
    {
        const juce::Point<float> c(LOGO_X, 676.0f);
        const float w = 120.0f, h = w * 0.42f, ir = h * 0.62f;
        juce::Path lid;
        lid.startNewSubPath(c.x - w * 0.5f, c.y);
        lid.quadraticTo(c.x, c.y - h * 1.05f, c.x + w * 0.5f, c.y);
        lid.quadraticTo(c.x, c.y + h * 1.05f, c.x - w * 0.5f, c.y);
        lid.closeSubPath();
        juce::PathStrokeType(2.6f).createStrokedPath(eyeP, lid);
        for (int ring = 0; ring < 6; ring++) {
            const float rr = ir * (0.36f + 0.12f * (float)ring);
            const int n = (int)(2.0f * PI * rr / (ir * 0.12f));
            const float dot = ir * (0.075f - 0.008f * (float)ring);
            for (int i = 0; i < n; i++) {
                const float a = 2.0f * PI * ((float)i + 0.5f * (float)(ring % 2)) / (float)n;
                eyeP.addEllipse(juce::Rectangle<float>(2 * dot, 2 * dot).withCentre({c.x + std::cos(a) * rr, c.y + std::sin(a) * rr}));
            }
        }
        eyeP.addEllipse(juce::Rectangle<float>(ir * 0.5f, ir * 0.5f).withCentre(c));
    }
    light(eyeP, 0.6f, 7u);
    /* the name: one row torn a little sideways */
    juce::GlyphArrangement ga;
    ga.addLineOfText(sui::font(sui::Face::wide, 52.0f).withExtraKerningFactor(0.1f), "REPLIKANT", 0, 0);
    juce::Path word;
    ga.createPath(word);
    auto bb = word.getBounds();
    word.applyTransform(juce::AffineTransform::translation(LOGO_X - bb.getCentreX(), 742.0f - bb.getCentreY()));
    {
        auto wb = word.getBounds();
        const float ty = wb.getY() + wb.getHeight() * 0.62f;
        light(word, 1.0f, 9u);
        /* the torn row: a thin band of the word shown again a few units to the side, the band itself darker */
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(juce::Rectangle<float>(wb.getX() - 30, ty, wb.getWidth() + 60, 3.0f).toNearestInt());
        g.setColour(juce::Colour(0xffe8fcff).withAlpha(0.55f));
        g.fillPath(word, juce::AffineTransform::translation(9.0f, 0.0f));
    }
    /* the line under it, quieter */
    juce::GlyphArrangement gb;
    gb.addLineOfText(sui::font(sui::Face::wide, 15.0f).withExtraKerningFactor(0.3f), "STEREO  ANALOG  DELAY", 0, 0);
    juce::Path sub;
    gb.createPath(sub);
    auto sb = sub.getBounds();
    sub.applyTransform(juce::AffineTransform::translation(LOGO_X - sb.getCentreX(), 786.0f - sb.getCentreY()));
    light(sub, 0.45f, 13u);
}

void Panel::renderBackground(juce::Graphics &g)
{
    const float sc = bgScale > 0.0f ? bgScale : 1.0f;
    /* all black: the pedal is only its light - the box's outline, the display's bezel */
    g.fillAll(juce::Colours::black);
    g.setColour(juce::Colour(0xff6f7378));
    g.drawRoundedRectangle(ENC.reduced(1.0f), 40.0f, 2.2f);
    g.setColour(juce::Colour(0xff34373a));
    g.drawRoundedRectangle(FACEAREA, 28.0f, 1.2f);
    g.setColour(juce::Colour(0xff060606));
    g.fillRoundedRectangle(OLED_R.expanded(8.0f), 7.0f);
    g.setColour(juce::Colour(0x40ffffff));
    g.drawRoundedRectangle(OLED_R.expanded(8.0f), 7.0f, 1.0f);

    /* the print: the frame line round the face, broken for the titles and the jacks' names */
    const auto tf = sui::font(sui::Face::wide, 13.0f).withExtraKerningFactor(0.45f);
    {
        juce::Graphics::ScopedSaveState ss(g);
        for (auto &s : SECS)
            g.excludeClipRegion(juce::Rectangle<float>(sui::textWidth(tf, s.title) + 30.0f, 16.0f).withCentre({secBox(s).getCentreX(), FRAME.getY()}).toNearestInt());
        for (float y : {300.0f, 482.0f})
            for (float x : {FRAME.getX(), FRAME.getRight()})
                g.excludeClipRegion(juce::Rectangle<float>(16.0f, 150.0f).withCentre({x, y}).toNearestInt());
        g.excludeClipRegion(juce::Rectangle<float>(300.0f, 16.0f).withCentre({270.0f, FRAME.getBottom()}).toNearestInt());
        g.excludeClipRegion(juce::Rectangle<float>(170.0f, 16.0f).withCentre({1225.0f, FRAME.getBottom()}).toNearestInt());
        g.excludeClipRegion(juce::Rectangle<float>(84.0f, 16.0f).withCentre({1241.5f, FRAME.getY()}).toNearestInt());   /* (Ko-fi and ?) */
        g.setColour(GOLD.withAlpha(0.9f));
        g.drawRoundedRectangle(FRAME, 20.0f, 1.2f);
    }
    for (auto &s : SECS)
        sui::print(g, s.title, juce::Rectangle<float>(300.0f, 16.0f).withCentre({secBox(s).getCentreX(), FRAME.getY()}), 13.0f, juce::Justification::centred, GOLD, 0.45f);
    auto vertical = [&](const juce::String &t, float x, float y, bool up) {
        juce::Graphics::ScopedSaveState ss(g);
        g.addTransform(juce::AffineTransform::rotation(up ? -PI * 0.5f : PI * 0.5f, x, y));
        sui::print(g, t, juce::Rectangle<float>(150.0f, 12.0f).withCentre({x, y}), 9.5f, juce::Justification::centred, GOLD, 0.2f);
    };
    vertical("OUT  L / R", FRAME.getX(), 300.0f, true);
    vertical("9VDC - 500MA", FRAME.getX(), 482.0f, true);
    vertical("IN  L / R", FRAME.getRight(), 300.0f, false);
    vertical("EXP / TAP", FRAME.getRight(), 482.0f, false);
    sui::print(g, "RIGHT CLICK: MIDI LEARN", juce::Rectangle<float>(300.0f, 12.0f).withCentre({270.0f, FRAME.getBottom()}), 9.5f, juce::Justification::centred, GOLD_DIM, 0.12f);
    {
        auto tag = swtd::soft(juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize));
        if (tag.isValid()) {
            g.setOpacity(0.85f);
            g.drawImage(tag, juce::Rectangle<float>(140.0f, 22.0f).withCentre({1225.0f, FRAME.getBottom()}), juce::RectanglePlacement::centred);
            g.setOpacity(1.0f);
        }
    }
    /* between the sections, a fine line */
    g.setColour(GOLD.withAlpha(0.35f));
    g.drawLine(790.0f, 108.0f, 790.0f, 548.0f, 0.9f);

    /* the knobs' names under them; MIX with its printed scale */
    for (auto &k : KNOBS) {
        const bool big = k.d > 100.0f;
        sui::print(g, k.name, juce::Rectangle<float>(220.0f, 18.0f).withCentre({k.x, k.y + k.d * 0.5f + (big ? 28.0f : 24.0f)}), big ? 15.5f : 12.5f,
                   juce::Justification::centred, GOLD, 0.1f);
    }
    /* the toggles' names and positions */
    for (auto &t : TOGGLES) {
        sui::print(g, t.name, juce::Rectangle<float>(190.0f, 16.0f).withCentre({t.x, TROW + 26.0f}), 12.5f, juce::Justification::centred, GOLD, 0.08f);
        const float y = TROW + 47.0f;
        g.setColour(GOLD);
        if (t.symbols == 1) {
            for (int k = 0; k < 3; k++)
                noteSymbol(g, {t.x - 30.0f + 30.0f * (float)k, y}, 17.0f, k);
            g.fillRect(t.x - 15.5f, y - 7.0f, 1.0f, 14.0f);
            g.fillRect(t.x + 14.5f, y - 7.0f, 1.0f, 14.0f);
        } else if (t.symbols == 2) {
            for (int k = 0; k < 3; k++)
                waveSymbol(g, {t.x - 32.0f + 32.0f * (float)k, y}, 18.0f, k);
        } else
            sui::print(g, t.pos, juce::Rectangle<float>(200.0f, 16.0f).withCentre({t.x, y}), 12.0f, juce::Justification::centred, GOLD, 0.06f);
    }
    sui::print(g, "PROGRAM", juce::Rectangle<float>(120.0f, 14.0f).withCentre({ENC_AT.x, ENC_AT.y + 56.0f}), 11.0f, juce::Justification::centred, GOLD, 0.12f);

    /* the line over the plate, the small eye in its middle */
    g.setColour(GOLD);
    g.drawLine(100.0f, SEP_Y, 700.0f - 30.0f, SEP_Y, 1.2f);
    g.drawLine(700.0f + 30.0f, SEP_Y, 1300.0f, SEP_Y, 1.2f);
    eye(g, {700.0f, SEP_Y}, 40.0f, GOLD, FACE);

    printPlate(g, sc);

    /* dust: a few grains between the parts, never on them */
    {
        juce::Random rnd(4711);
        for (int i = 0; i < 200; i++) {
            const juce::Point<float> p(FACEAREA.getX() + rnd.nextFloat() * FACEAREA.getWidth(), FACEAREA.getY() + rnd.nextFloat() * FACEAREA.getHeight());
            bool onPart = OLED_R.expanded(12.0f).contains(p) || p.getDistanceFrom(ENC_AT) < 50.0f;
            for (auto &k : KNOBS)
                onPart |= p.getDistanceFrom({k.x, k.y}) < k.d * 0.72f;
            for (auto &t : TOGGLES)
                onPart |= p.getDistanceFrom({t.x, TROW}) < 44.0f;
            for (float x : FS_X)
                onPart |= p.getDistanceFrom({x, FS_Y}) < 70.0f || p.getDistanceFrom({x, LED_Y}) < 22.0f;
            if (onPart || !FACEAREA.reduced(20.0f).contains(p))
                continue;
            const float s = 0.25f + rnd.nextFloat() * 0.5f;
            g.setColour(juce::Colour(0xffcac5ba).withAlpha(0.12f + 0.25f * rnd.nextFloat()));
            g.fillEllipse(p.x - s, p.y - s, 2 * s, 2 * s);
        }
    }
}

/* ======================================================================================= editor === */
ReplEditor::ReplEditor(ReplProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, ReplPanel::W, ReplPanel::H);
    zoom.setSections(panel.zoomSections());
    const double W = ReplPanel::W, H = ReplPanel::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    const double first = juce::jmin(1.0, 0.7 * area.getWidth() / W, 0.7 * area.getHeight() / H);
    const double last = winsize::last("REPLIKANT", -1.0);
    const auto sc = winmath::start(W, H, area.getWidth(), area.getHeight(), proc.uiScaleSet.load(), (double)proc.uiScale.load(), last > 0.0 ? last : first);
    setResizable(true, true);
    setResizeLimits((int)(W * 0.35), (int)(H * 0.35), (int)(W * sc.most), (int)(H * sc.most));
    getConstrainer()->setFixedAspectRatio(W / H);
    sized = true;
    setSize((int)std::lround(W * sc.start), (int)std::lround(H * sc.start));
    help.withManual(kManual, juce::String::fromUTF8("REPLIKANT"));
    addAndMakeVisible(help);
    help.kofiSide(-1);   /* Ko-fi between PROGRAM and the ? */
    help.place(1257.0f / 1400.0f, 52.0f / 900.0f, 24.0f / 1400.0f);   /* (the ? and Ko-fi in a gap of the frame's top line, centred in the room right of REPLICANT) */
    swtd::fitToScreen(*this);
    tips.setFinder([](juce::Component &c, juce::Point<int>) -> swtd::Found {
        if (auto *k = dynamic_cast<Knob *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<FootSwitch *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Toggle *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Encoder *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Oled *>(&c)) return k->tip();
        return {};
    });
}

void ReplEditor::setScaleFactor(float newScale)
{
    AudioProcessorEditor::setScaleFactor(newScale);
    const double W = ReplPanel::W, H = ReplPanel::H;
    auto &ds = juce::Desktop::getInstance().getDisplays();
    const auto *d = isShowing() ? ds.getDisplayForRect(getScreenBounds()) : ds.getPrimaryDisplay();
    if (d != nullptr) {
        const double eff = juce::jmax(1.0, (double)newScale / juce::jmax(0.25, d->scale > 0.0 ? d->scale : 1.0));
        const auto a = d->userArea;
        const double most = juce::jmax(0.35, juce::jmin((a.getWidth() - 40.0) / W, (a.getHeight() - 90.0) / H) / eff);
        setResizeLimits((int)(W * 0.35), (int)(H * 0.35), (int)(W * most), (int)(H * most));
    }
    swtd::fitToScreen(*this);
}

void ReplEditor::resized()
{
    help.place(1257.0f / 1400.0f, 52.0f / 900.0f, 24.0f / 1400.0f);   /* (the ? and Ko-fi in a gap of the frame's top line, centred in the room right of REPLICANT) */
    const float s = (float)getWidth() / (float)ReplPanel::W;
    zoom.resized();
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("REPLIKANT", (double)s);
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<sui::Resources> r0;
};

} // namespace

juce::AudioProcessorEditor *ReplProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new ReplEditor(*this); }
