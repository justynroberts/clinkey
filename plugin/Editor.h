// MIT License - Copyright (c) fintonlabs.com
// Laid out once at a fixed size and scaled as a whole. The design is written down in DESIGN.md.
#pragma once
#include "Processor.h"

class ClinkeyLook : public juce::LookAndFeel_V4 {
public:
    ClinkeyLook();
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
};

class Content : public juce::Component, private juce::Timer {
public:
    static constexpr int kWidth = 960, kHeight = 540, kOthers = 5;
    explicit Content(ClinkeyProcessor&);
    ~Content() override { setLookAndFeel(nullptr); }
    void paint(juce::Graphics&) override;
    void resized() override;

    // Reads the engine and repaints if anything it shows has changed. settle skips the easing, for tests and pictures.
    void refresh(bool settle = false);
    int shownKey() const { return key; }                        // -1 until there is an answer
    juce::String resultText() const;                            // what the window says, in words

    juce::ComboBox memory;
    juce::TextButton freeze { "Freeze" }, forget { "Reset" }, info { "i" };
private:
    void timerCallback() override { refresh(); }
    void showAbout();
    ClinkeyProcessor& proc; ClinkeyLook look;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> memoryLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freezeLink;

    enum class State { waiting, listening, answer };
    State state = State::waiting; int key = -1, ticks = 0; bool reduceMotion = false;
    std::array<float, clinkey::kKeys> calm {};                   // each key's share, averaged over about three seconds
    int challenger = -1, ahead = 0;                             // the key trying to take over, and for how many ticks it has led
    std::array<clinkey::Candidate, kOthers + 1> rows {};         // the answer, then the runners-up
    float relativeShare = 0;                                     // the confidence of the key with the same notes as the answer
    std::array<float, kOthers + 1> bars {}; std::array<float, clinkey::kNotes> notes {};
    juce::Colour tile; std::array<int, 40> drawn {};
};

class ClinkeyEditor : public juce::AudioProcessorEditor {
public:
    explicit ClinkeyEditor(ClinkeyProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;
    Content content;
private:
    ClinkeyProcessor& proc; juce::TooltipWindow tips { this };
};
