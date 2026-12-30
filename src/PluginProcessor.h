// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PresetIO.h"
#include <array>
#include <atomic>

struct PresetInfo { const char* name; const char* hint; const char* resource; };
// Order is saved in projects: only ever add to the end.
inline constexpr std::array<PresetInfo, 10> kPresets { {
    { "Finest Hour", "shiny, wide, echo on the beat", "finesthour_preset" },
    { "Angry Neighbour", "loud, gritty, in your face", "angryneighbour_preset" },
    { "Porridge", "thick and warm", "porridge_preset" },
    { "Whispers in the Dark", "all breath, right in your ear", "whispersinthedark_preset" },
    { "Superglue", "sits in the mix, light echo", "superglue_preset" },
    { "Too Confident", "three of you, wide and up front", "tooconfident_preset" },
    { "Three Blankets", "dark, soft, a slow wobble", "threeblankets_preset" },
    { "Drive-Through Order", "small broken speaker", "drivethroughorder_preset" },
    { "Crying on the Bus", "thin, wet, looking out the window", "cryingonthebus_preset" },
    { "Karaoke Regret", "too much echo, on purpose", "karaokeregret_preset" },
} };

class VoiceProcessor final : public juce::AudioProcessor {
public:
    VoiceProcessor();
    void prepareToPlay(double sampleRate, int) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Kauns"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState params;
    std::atomic<int> windowWidth { 600 };

private:
    std::array<voice::VoiceChain, kPresets.size()> chains;   // all allocated up front, only the chosen one runs
    int current = 0, previous = -1;
    double fade = 1, fadeStep = 1, bpm = 120;
    juce::SmoothedValue<double> blend, inGain, outGain;
    std::atomic<float>*pPreset, *pBlend, *pIn, *pOut;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VoiceProcessor)
};
