// MIT License - Copyright (c) fintonlabs.com
#include "Processor.h"
#include "Editor.h"
using namespace clinkey;

// Parameter IDs are for ever: sessions and automation are saved by them. Add new ones, never rename or reorder choices.
juce::AudioProcessorValueTreeState::ParameterLayout ClinkeyProcessor::layout() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout out; StringArray memories;
    for (const auto* name : kMemoryNames) memories.add(name);
    out.add(std::make_unique<AudioParameterChoice>(ParameterID { "memory", 1 }, "Memory", memories, 2));
    out.add(std::make_unique<AudioParameterBool>(ParameterID { "freeze", 1 }, "Freeze", false));
    return out;
}

ClinkeyProcessor::ClinkeyProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo()).withOutput("Output", juce::AudioChannelSet::stereo())),
      apvts(*this, nullptr, "Clinkey", layout()),
      memory(apvts.getRawParameterValue("memory")), freeze(apvts.getRawParameterValue("freeze")) {}

// The sound goes through untouched, so the output has whatever the input has.
bool ClinkeyProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    const auto in = l.getMainInputChannelSet();
    return in == l.getMainOutputChannelSet() && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

void ClinkeyProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples(), channels = juce::jmin(buffer.getNumChannels(), getTotalNumInputChannels());
    if (channels < 1 || total == 0) return;
    const Settings s { juce::roundToInt(memory->load()), freeze->load() > 0.5f };
    // Where the song is, so the engine can tell which bar a loop starts on. A loop wrapping round or a jump is just a new position.
    Transport t;
    if (auto* head = getPlayHead())
        if (auto p = head->getPosition()) {
            if (auto bpm = p->getBpm(); bpm && *bpm > 0) t.bpm = *bpm;
            if (auto sig = p->getTimeSignature(); sig && sig->denominator > 0 && sig->numerator > 0) t.quartersPerBar = 4.0 * sig->numerator / sig->denominator;
            if (auto ppq = p->getPpqPosition(); ppq && p->getIsPlaying()) { t.beat = *ppq; t.playing = true; }
            if (auto loop = p->getLoopPoints(); loop && p->getIsLooping() && loop->ppqEnd > loop->ppqStart) { t.looping = true; t.loopStart = loop->ppqStart; }
        }
    engine.process(buffer.getReadPointer(0), buffer.getReadPointer(channels > 1 ? 1 : 0), total, s, t);
}

void ClinkeyProcessor::setValue(const juce::String& id, float plain) {
    if (auto* p = apvts.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(plain));
}

void ClinkeyProcessor::getStateInformation(juce::MemoryBlock& out) {
    auto state = apvts.copyState();
    state.setProperty("version", 1, nullptr); state.setProperty("editorWidth", editorWidth.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, out);
}

void ClinkeyProcessor::setStateInformation(const void* data, int size) {
    const auto xml = getXmlFromBinary(data, size);
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;        // damaged or someone else's: change nothing
    const auto state = juce::ValueTree::fromXml(*xml);
    editorWidth = juce::jlimit(672, 1920, (int) state.getProperty("editorWidth", 960));
    apvts.replaceState(state);
}

juce::AudioProcessorEditor* ClinkeyProcessor::createEditor() { return new ClinkeyEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ClinkeyProcessor(); }
