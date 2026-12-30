// SPDX-License-Identifier: AGPL-3.0-only
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <BinaryData.h>
#include <sstream>

static juce::AudioProcessorValueTreeState::ParameterLayout layout() {
    using namespace juce;
    StringArray names;
    for (auto& p : kPresets) names.add(String::fromUTF8(p.name));
    auto pct = AudioParameterFloatAttributes().withLabel("%");
    auto db = AudioParameterFloatAttributes().withLabel("dB");
    return { std::make_unique<AudioParameterChoice>(ParameterID { "preset", 1 }, "Preset", names, 0),
             std::make_unique<AudioParameterFloat>(ParameterID { "blend", 1 }, "Blend", NormalisableRange<float>(0, 100, 0.1f), 50.0f, pct),
             std::make_unique<AudioParameterFloat>(ParameterID { "input", 1 }, "Input", NormalisableRange<float>(-24, 24, 0.1f), 0.0f, db),
             std::make_unique<AudioParameterFloat>(ParameterID { "output", 1 }, "Output", NormalisableRange<float>(-24, 24, 0.1f), 0.0f, db) };
}

VoiceProcessor::VoiceProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo()).withOutput("Output", juce::AudioChannelSet::stereo())),
      params(*this, nullptr, "state", layout()),
      pPreset(params.getRawParameterValue("preset")), pBlend(params.getRawParameterValue("blend")),
      pIn(params.getRawParameterValue("input")), pOut(params.getRawParameterValue("output")) {}

bool VoiceProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return (in == mono && (out == mono || out == stereo)) || (in == stereo && out == stereo);
}

void VoiceProcessor::prepareToPlay(double sr, int) {
    for (size_t i = 0; i < kPresets.size(); ++i) {
        int size = 0;
        const char* data = BinaryData::getNamedResource(kPresets[i].resource, size);
        voice::Preset p;
        std::istringstream text(std::string(data != nullptr ? data : "", (size_t) size));
        const bool ok = data != nullptr && voice::readPreset(text, p);
        jassert(ok); juce::ignoreUnused(ok);
        chains[i].prepare(sr, p, bpm);
    }
    current = (int) pPreset->load(); previous = -1; fade = 1; fadeStep = 1 / (0.03 * sr);
    blend.reset(sr, 0.03); inGain.reset(sr, 0.03); outGain.reset(sr, 0.03);
    blend.setCurrentAndTargetValue(*pBlend / 100.0);
    inGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain((double) *pIn));
    outGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain((double) *pOut));
}

void VoiceProcessor::reset() { for (auto& c : chains) c.reset(); }

void VoiceProcessor::processBlock(juce::AudioBuffer<float>& buf, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto t = pos->getBpm(); t && *t > 0) bpm = *t;

    const int want = juce::jlimit(0, (int) kPresets.size() - 1, (int) pPreset->load());
    if (want != current && previous < 0) {   // one 30 ms crossfade at a time
        previous = current; current = want; fade = 0;
        chains[(size_t) current].reset();
    }
    chains[(size_t) current].setTempo(bpm);
    if (previous >= 0) chains[(size_t) previous].setTempo(bpm);
    blend.setTargetValue(*pBlend / 100.0);
    inGain.setTargetValue(juce::Decibels::decibelsToGain((double) *pIn));
    outGain.setTargetValue(juce::Decibels::decibelsToGain((double) *pOut));

    const int ins = getMainBusNumInputChannels(), outs = getMainBusNumOutputChannels(), n = buf.getNumSamples();
    if (ins == 0 || outs == 0) return;
    const float* inL = buf.getReadPointer(0);
    const float* inR = buf.getReadPointer(ins > 1 ? 1 : 0);
    float* outL = buf.getWritePointer(0);
    float* outR = outs > 1 ? buf.getWritePointer(1) : nullptr;
    for (int i = 0; i < n; ++i) {
        const double g = inGain.getNextValue(), b = blend.getNextValue(), o = outGain.getNextValue();
        double l = inL[i] * g, r = inR[i] * g;
        double pl = l, pr = r;
        chains[(size_t) current].setBlend(b);
        chains[(size_t) current].process(l, r);
        if (previous >= 0) {
            chains[(size_t) previous].setBlend(b);
            chains[(size_t) previous].process(pl, pr);
            l = fade * l + (1 - fade) * pl; r = fade * r + (1 - fade) * pr;
            if ((fade += fadeStep) >= 1) previous = -1;
        }
        l *= o; r *= o;
        if (outR != nullptr) { outL[i] = (float) l; outR[i] = (float) r; }
        else outL[i] = (float) (0.5 * (l + r));
    }
}

juce::AudioProcessorEditor* VoiceProcessor::createEditor() { return new VoiceEditor(*this); }

void VoiceProcessor::getStateInformation(juce::MemoryBlock& m) {
    auto state = params.copyState();
    state.setProperty("windowWidth", windowWidth.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, m);
}
void VoiceProcessor::setStateInformation(const void* d, int n) {
    if (auto xml = getXmlFromBinary(d, n); xml != nullptr && xml->hasTagName(params.state.getType()))
{
        auto state = juce::ValueTree::fromXml(*xml);
        windowWidth = juce::jlimit(420, 1200, (int) state.getProperty("windowWidth", 600));
        params.replaceState(state);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VoiceProcessor(); }
