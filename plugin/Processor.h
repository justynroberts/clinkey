// MIT License - Copyright (c) fintonlabs.com
#pragma once
#include "Engine.h"
#include <juce_audio_utils/juce_audio_utils.h>

class ClinkeyProcessor : public juce::AudioProcessor {
public:
    ClinkeyProcessor();

    void prepareToPlay(double sampleRate, int) override { engine.prepare(sampleRate); }
    void releaseResources() override {}
    void reset() override {}                                    // a host's reset (transport stop, bypass) must not wipe what was heard
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Clinkey"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    float value(const juce::String& id) const { return apvts.getRawParameterValue(id)->load(); }
    void setValue(const juce::String& id, float plain);

    juce::AudioProcessorValueTreeState apvts;
    clinkey::Engine engine;                                     // the window reads its results, which are all atomic
    std::atomic<int> editorWidth { 960 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    std::atomic<float> *memory, *freeze;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ClinkeyProcessor)
};
