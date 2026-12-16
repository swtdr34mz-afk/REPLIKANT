/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (REPLIKANT) */
#include "PluginProcessor.h"
#include "SwtdFolder.h"
#include "SwtdPresets.h"

using namespace rpl;

juce::AudioProcessorValueTreeState::ParameterLayout ReplProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < NPARAMS; i++) {
        const ParamDef &d = PARAMS[i];
        juce::ParameterID pid{d.id, 1};
        if (d.kind == K) {
            juce::StringArray names;
            for (int k = 0; k < numChoices(i); ++k)
                names.add(choiceName(i, k));
            layout.add(std::make_unique<juce::AudioParameterChoice>(pid, d.name, names, (int)d.def));
        } else if (d.kind == S)
            layout.add(std::make_unique<juce::AudioParameterChoice>(pid, d.name, juce::StringArray{"OFF", "ON"}, d.def >= 0.5f ? 1 : 0));
        else
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                pid, d.name, juce::NormalisableRange<float>(d.min, d.max), d.def,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([i](float v, int) {
                    char t[32];
                    paramText(i, v, t, sizeof t);
                    return juce::String(t);
                })));
    }
    return layout;
}

ReplProcessor::ReplProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "REPLIKANT", createLayout())
{
    for (int i = 0; i < NPARAMS; i++)
        raw.push_back(apvts.getRawParameterValue(paramId(i)));
    loadUserPresets();
    setCurrentProgram(1);   /* (NEONREGEN, the first SIGNATURE sound, when the plugin opens) */
    setupRemote();
}

/* the phone remote: the main controls, the footswitches and the presets */
void ReplProcessor::setupRemote()
{
    using K = swtd::remote::Kind;
    for (auto [id, label, group] : {std::tuple{"time_l", "Time L", "TIME"}, {"time_r", "Time R", "TIME"}, {"fb_l", "Feedback L", "LINES"},
                                    {"fb_r", "Feedback R", "LINES"}, {"mix", "Mix", "LINES"}, {"mod", "Mod", "MOD"},
                                    {"rate", "Rate", "MOD"}, {"tone", "Tone", "LINES"}, {"smog", "Smog", "REPLICANT"},
                                    {"lifespan", "Lifespan", "REPLICANT"}, {"duck", "Duck", "REPLICANT"}})
        remote.addParam(id, label, group, K::knob);
    remote.setPresetHooks([this](int d) {
                              const int n = programCount();
                              if (n > 0)
                                  setCurrentProgram((juce::jlimit(0, n - 1, program) + d + n) % n);
                          },
                          [this] { return getProgramName(program); });
    remote.start();
}

/* ----------------------------------------------------------------------------------- programs --- */
juce::File ReplProcessor::presetFolder() { return swtd::folder::of("REPLIKANT").getChildFile("Presets"); }

void ReplProcessor::loadUserPresets()
{
    userPresets.clear();
    userCategories.clear();
    for (auto &f : swtd::presets::files(presetFolder(), "*.replikant"))
        if (auto xml = juce::XmlDocument::parse(f)) {
            if (!xml->hasTagName("REPLPRESET"))
                continue;
            UserPreset u;
            u.name = xml->getStringAttribute("name", f.getFileNameWithoutExtension());
            u.v.resize(NPARAMS);
            for (int i = 0; i < NPARAMS; i++)
                u.v[(size_t)i] = juce::jlimit(PARAMS[i].min, PARAMS[i].max, (float)xml->getDoubleAttribute(PARAMS[i].id, PARAMS[i].def));
            userPresets.push_back(std::move(u));
            userCategories.push_back(swtd::presets::categoryOf(f, presetFolder()));
        }
}

int ReplProcessor::writePreset(const juce::String &name)
{
    auto clean = name.trim().toUpperCase().substring(0, 18);
    if (clean.isEmpty())
        return -1;
    juce::XmlElement xml("REPLPRESET");
    xml.setAttribute("name", clean);
    xml.setAttribute("version", 1);
    for (int i = 0; i < NPARAMS; i++)
        if (i != ON && i != FREEZE && i != OSC)   /* (the footswitches are not part of a sound) */
            xml.setAttribute(PARAMS[i].id, raw[(size_t)i]->load());
    auto folder = presetFolder();
    folder.createDirectory();
    if (!xml.writeTo(folder.getChildFile(juce::File::createLegalFileName(clean) + ".replikant")))
        return -1;
    loadUserPresets();
    for (size_t i = 0; i < userPresets.size(); i++)
        if (userPresets[i].name == clean) {
            program = numPresets() + (int)i;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return program;
        }
    return -1;
}

void ReplProcessor::setCurrentProgram(int index)
{
    std::vector<float> v((size_t)NPARAMS);
    if (index >= 0 && index < numPresets())
        presetValues(index, v.data());
    else if (index >= numPresets() && index < programCount())
        v = userPresets[(size_t)(index - numPresets())].v;
    else
        return;
    program = index;
    for (int i = 0; i < NPARAMS; i++) {
        if (i == ON || i == FREEZE || i == OSC)   /* (a program change leaves the footswitches where they are) */
            continue;
        if (auto *p = apvts.getParameter(paramId(i)))
            p->setValueNotifyingHost(p->convertTo0to1(v[(size_t)i]));
    }
}

const juce::String ReplProcessor::getProgramName(int index)
{
    if (index >= 0 && index < numPresets())
        return presetName(index);
    if (index >= numPresets() && index < programCount())
        return userPresets[(size_t)(index - numPresets())].name;
    return {};
}

/* -------------------------------------------------------------------------------------- audio --- */
bool ReplProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    const auto out = layouts.getMainOutputChannelSet(), in = layouts.getMainInputChannelSet();
    return out == juce::AudioChannelSet::stereo() && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

void ReplProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    engine.prepare(sampleRate, juce::jmax(16, samplesPerBlock));
    setLatencySamples(engine.latency());
    fresh = true;
}

void ReplProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int ins = getTotalNumInputChannels();
    for (const auto meta : midi)
        midiLearn.handle(meta.getMessage(), *this, false);
    midi.clear();
    for (int i = 0; i < NPARAMS; i++) {
        const float v = raw[(size_t)i]->load();
        if (fresh || v != sent[i]) {
            engine.setParam(i, v);
            sent[i] = v;
        }
    }
    fresh = false;
    if (buffer.getNumChannels() < 2)
        return;
    float *L = buffer.getWritePointer(0), *R = buffer.getWritePointer(1);
    if (ins < 2)   /* (a mono input: the same on both sides) */
        buffer.copyFrom(1, 0, buffer, 0, 0, n);
    for (int c = 2; c < buffer.getNumChannels(); c++)
        buffer.clear(c, 0, n);
    double bpm = 0.0;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                bpm = *b;
    hostBpm = (float)bpm;
    engine.setTempo(bpm);
    engine.process(L, R, L, R, n);
    meterIn = engine.inLevel();
    meterOut = engine.outLevel();
    duckNow = engine.duckGain();
    loopNow = engine.loopGain();
    for (int s = 0; s < 2; s++) {
        lineMs[(size_t)s] = engine.lineMs(s);
        lineLvl[(size_t)s] = engine.lineLevel(s);
        lfoNow[(size_t)s] = engine.lfo(s);
    }
}

/* the tap: the time between two taps (under two seconds) becomes the quarter note of the line(s) MOD // TIME picks */
void ReplProcessor::tap()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const double dt = now - lastTap;
    lastTap = now;
    if (dt < 60.0 || dt > 2000.0 || raw[SYNC]->load() >= 0.5f)
        return;
    tapAvg = tapAvg > 0.0 && std::abs(dt - tapAvg) < 0.25 * tapAvg ? 0.5 * (tapAvg + dt) : dt;
    const float ms = juce::jlimit(PARAMS[TIMEL].min, PARAMS[TIMEL].max, (float)tapAvg);
    const int edit = (int)std::lround(raw[EDIT]->load());
    for (int s = 0; s < 2; s++)
        if (edit == 0 || edit == s + 1)
            if (auto *p = apvts.getParameter(paramId(s == 0 ? TIMEL : TIMER)))
                p->setValueNotifyingHost(p->convertTo0to1(ms));
}

/* -------------------------------------------------------------------------------------- state --- */
void ReplProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    state.setProperty("program", program, nullptr);
    state.setProperty("programName", getProgramName(program), nullptr);
    state.setProperty("uiScale", uiScale.load(), nullptr);
    state.setProperty("uiScaleSet", uiScaleSet.load(), nullptr);
    midiLearn.save(state, *this);
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void ReplProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType())) {
            auto state = juce::ValueTree::fromXml(*xml);
            program = juce::jlimit(0, juce::jmax(0, programCount() - 1), (int)state.getProperty("program", 0));
            if (state.hasProperty("programName")) {
                const auto want = state.getProperty("programName").toString();
                if (getProgramName(program) != want)
                    for (int i = 0; i < programCount(); i++)
                        if (getProgramName(i) == want) {
                            program = i;
                            break;
                        }
            }
            state.removeProperty("programName", nullptr);
            program = juce::jlimit(0, juce::jmax(0, programCount() - 1), program);
            uiScale = juce::jlimit(0.3f, 2.0f, (float)state.getProperty("uiScale", 0.8f));
            uiScaleSet = (bool)state.getProperty("uiScaleSet", false);
            midiLearn.load(state, *this);
            apvts.replaceState(state);
        }
}

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new ReplProcessor(); }
