/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (REPLIKANT) */
/* The editor: the pedal. Above, the lines (as on the original: FEEDBACK L, MIX, FEEDBACK R / MOD, TIME, TONE and the
 * four toggles DIV L, FEEDBACK PATH, MOD // TIME, DIV R) and the replicant's own (the display with its PROGRAM
 * encoder, SMOG, LIFESPAN, DUCK, MOD RATE and the toggles WAVE, PHASE, SYNC, TRAILS); below, the lacquered plate with
 * the footswitches BYPASS, FREEZE and TAP / OSC. Matte black powder coat, gold print, traced knobs, toggles and
 * footswitches. Drawn in units (1400 x 900), scaled to the window (drag the corner). */
#pragma once
#include "PluginProcessor.h"
#include "SectionZoom.h"
#include "TipsText.h"
#include "ManualText.h"
#include "ui/SaunaUi.h"
#include "SwtdPicture.h"

class ReplPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1400, H = 900;
    explicit ReplPanel(ReplProcessor &);
    ~ReplPanel() override;
    void paint(juce::Graphics &) override;
    void resized() override;

    ReplProcessor &proc;
    juce::RangedAudioParameter *param(int i) const;
    std::vector<szoom::Section> zoomSections();

    void touch(int param);                   /* a control in hand: its value on the display */
    void programMenu();
    void stepProgram(int d);
    void pollAll();
    bool resizing() const { return lastResize > 0.0; }
    const juce::Image &background() const { return bg; }
    int shownParam = -1;
    double shownAt = -10.0;

    struct Live {
        virtual ~Live() = default;
        virtual void poll() = 0;
    };

private:
    void timerCallback() override;
    void build();
    void renderBackground(juce::Graphics &);
    void printPlate(juce::Graphics &, float scale);
    void lightLogo(juce::Graphics &);
    juce::Image bg;
    float bgScale = 0.0f;
    double lastResize = 0.0;
    int knobGen = -1;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Live *> live;
    template <class T, class... A> T *add(A &&...a);
    void saveDialog();
    juce::Component::SafePointer<juce::AlertWindow> dialog;
    std::unique_ptr<juce::FileChooser> chooser;
};

class ReplEditor : public juce::AudioProcessorEditor
{
public:
    explicit ReplEditor(ReplProcessor &);
    void resized() override;
    void setScaleFactor(float newScale) override;
    bool sized = false;

private:
    ReplProcessor &proc;
    juce::SharedResourcePointer<sui::Resources> resources;   // (before the panel: let go after it)
    ReplPanel panel;
    szoom::Driver zoom{*this, panel, (float)ReplPanel::W, (float)ReplPanel::H, juce::Colour(0xffffa040), juce::Colour(0xffd9b25a), nullptr};
    swtd::Tips tips{this, "replikant", kTips};
    swtd::ValueEntry values{this, tips};
    swtd::HelpButton help{"replikant"};
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ReplEditor)
};
