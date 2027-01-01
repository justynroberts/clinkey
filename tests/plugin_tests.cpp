// MIT License - Copyright (c) fintonlabs.com
// Drives the real processor and window without a DAW.  <program> --snapshots <folder>  also writes pictures of the window in every state.
#include "Editor.h"
#include "Song.h"
#include <cstdio>
static int checks = 0, failures = 0;
static void check(bool ok, const char* what) { ++checks; if (!ok) ++failures; std::printf("%s %s\n", ok ? "ok:  " : "FAIL:", what); }

// Plays sound through the plug-in as a host would, and says whether it came out exactly as it went in.
static bool play(ClinkeyProcessor& p, const std::vector<float>& sound, bool prepare = true) {
    const int channels = p.getTotalNumInputChannels(), block = 512; bool same = true;
    if (prepare) { p.setRateAndBufferSizeDetails(48000, block); p.prepareToPlay(48000, block); }
    juce::AudioBuffer<float> b(channels, block); juce::MidiBuffer m;
    for (size_t done = 0; done + (size_t) block <= sound.size(); done += (size_t) block) {
        for (int c = 0; c < channels; ++c) b.copyFrom(c, 0, sound.data() + done, block, c == 0 ? 1.0f : 0.5f);
        p.processBlock(b, m);
        for (int c = 0; c < channels; ++c) for (int i = 0; i < block; ++i) same = same && b.getSample(c, i) == sound[done + (size_t) i] * (c == 0 ? 1.0f : 0.5f);
    }
    return same;
}
static std::vector<float> songIn(int key, int progression = 1, double seconds = 16) { song::Options o; o.progression = progression; o.seconds = seconds; return song::make(key, o); }
static std::vector<float> hiss() { std::vector<float> v(48000 * 10); juce::Random r(5); for (auto& x : v) x = r.nextFloat() * 0.2f - 0.1f; return v; }

static void picture(ClinkeyProcessor& p, const juce::File& dir, const juce::String& name, int width = 960) {
    p.editorWidth = width; std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor()); static_cast<ClinkeyEditor*>(e.get())->content.refresh(true);
    const auto f = dir.getChildFile(name + ".png"); f.deleteFile(); juce::FileOutputStream out(f);
    juce::PNGImageFormat().writeImageToStream(e->createComponentSnapshot(e->getLocalBounds(), true, width > 1200 ? 1.0f : 2.0f), out);
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 2 && juce::String(argv[1]) == "--snapshots") {
        const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]); dir.createDirectory();
        { ClinkeyProcessor p; picture(p, dir, "waiting"); }
        { ClinkeyProcessor p; play(p, songIn(0, 1, 1)); picture(p, dir, "listening"); }
        { ClinkeyProcessor p; play(p, songIn(0, 1)); picture(p, dir, "c-major"); picture(p, dir, "smallest", 672); picture(p, dir, "largest", 1920); }
        { ClinkeyProcessor p; play(p, songIn(18, 2)); picture(p, dir, "f-sharp-minor"); }
        { ClinkeyProcessor p; play(p, songIn(8, 0)); picture(p, dir, "a-flat-major"); }
        { ClinkeyProcessor p; play(p, songIn(22, 1)); p.setValue("freeze", 1); picture(p, dir, "b-flat-minor-frozen"); }
        { ClinkeyProcessor p; play(p, songIn(7, 2)); picture(p, dir, "g-major-close-call"); }
        { ClinkeyProcessor p; play(p, hiss()); picture(p, dir, "noise"); }
        return 0;
    }
    ClinkeyProcessor p;
    check(play(p, songIn(18, 2)), "the sound comes out exactly as it went in");
    std::unique_ptr<ClinkeyEditor> e(static_cast<ClinkeyEditor*>(p.createEditor())); auto& c = e->content;
    check(c.shownKey() == 18 && c.resultText().startsWith("F sharp minor, "), "the window names the key that was played");
    check(c.resultText().contains("Relative major A major"), "and names its relative major");
    bool named = true; for (auto* child : c.getChildren()) named = named && child->getTitle().isNotEmpty() && child->getWantsKeyboardFocus(); check(named, "every control has a name and can be reached by keyboard");

    c.freeze.setToggleState(true, juce::sendNotificationSync);
    check(p.value("freeze") > 0.5f, "the Freeze button sets its parameter");
    play(p, songIn(0, 1), false); c.refresh(true); check(c.shownKey() == 18, "frozen, the window keeps its answer through a key change");
    c.freeze.setToggleState(false, juce::sendNotificationSync); c.memory.setSelectedId(1, juce::sendNotificationSync);
    check(juce::roundToInt(p.value("memory")) == 0, "the Memory menu sets its parameter");
    play(p, songIn(0, 1, 24), false); c.refresh(true); check(c.shownKey() == 0, "unfrozen with a quick memory, it moves to the new key");
    { ClinkeyProcessor calm; play(calm, songIn(0, 1)); std::unique_ptr<ClinkeyEditor> w(static_cast<ClinkeyEditor*>(calm.createEditor()));
      calm.setValue("memory", 0); play(calm, songIn(6, 1, 24), false);                 // the engine now says F sharp major
      w->content.refresh(); check(w->content.shownKey() == 0, "the window does not jump to a new leader at once");
      for (int i = 0; i < 300; ++i) w->content.refresh(); check(w->content.shownKey() == 6, "but follows it within a few seconds"); }
    c.forget.onClick(); play(p, std::vector<float>(2048, 0.0f), false); c.refresh(true);
    check(c.shownKey() == -1 && c.resultText() == "Play something", "Reset clears the answer");

    p.setValue("memory", 2); p.setValue("freeze", 1); juce::MemoryBlock saved; p.getStateInformation(saved);
    ClinkeyProcessor q; q.setStateInformation(saved.getData(), (int) saved.getSize());
    check(juce::roundToInt(q.value("memory")) == 2 && q.value("freeze") > 0.5f, "a saved session restores the settings");
    const char junk[] = "not a session"; q.setStateInformation(junk, sizeof junk); check(juce::roundToInt(q.value("memory")) == 2, "damaged state is ignored");

    { ClinkeyProcessor mono; check(mono.setBusesLayout({ { juce::AudioChannelSet::mono() }, { juce::AudioChannelSet::mono() } }), "a mono track is accepted");
      check(play(mono, songIn(3, 1)) && clinkey::rank(mono.engine.scores())[0].key == 3, "and is passed through and named"); }
    { ClinkeyProcessor r; play(r, songIn(5, 1)); r.reset(); r.prepareToPlay(48000, 512); check(r.engine.heardSeconds() == 0, "a new sample rate starts the listening afresh"); }

    e->setSize(672, 378); e.reset(); e.reset(static_cast<ClinkeyEditor*>(p.createEditor())); check(e->getWidth() == 672, "the window opens at the size it was left");
    std::printf("%d checks, %d failed\n", checks, failures); return failures != 0;
}
