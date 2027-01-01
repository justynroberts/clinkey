// MIT License - Copyright (c) fintonlabs.com
#include "Editor.h"
#include "BinaryData.h"
using namespace juce;
using clinkey::kNotes;

#if JUCE_MAC
bool systemReducesMotion();
#else
static bool systemReducesMotion() { return false; }
#endif

namespace {
const Colour kGround { 0xff131211 }, kRaised { 0xff232120 }, kLine { 0xff45413d }, kText { 0xfff4f1ea }, kSoft { 0xffaaa59c }, kInk { 0xff141312 };

enum Weight { regular, semibold, black };
Font font(float em, Weight w = regular) {
    static const Typeface::Ptr faces[3] = {
        Typeface::createSystemTypefaceFor(BinaryData::KanitRegular_ttf, (size_t) BinaryData::KanitRegular_ttfSize),
        Typeface::createSystemTypefaceFor(BinaryData::KanitSemiBold_ttf, (size_t) BinaryData::KanitSemiBold_ttfSize),
        Typeface::createSystemTypefaceFor(BinaryData::KanitBlack_ttf, (size_t) BinaryData::KanitBlack_ttfSize) };
    return Font(FontOptions(faces[w]).withPointHeight(em));
}
float widthOf(const Font& f, const String& s) { return GlyphArrangement::getStringWidth(f, s); }
void text(Graphics& g, const Font& f, const String& s, float x, float baseline) { GlyphArrangement a; a.addLineOfText(f, s, x, baseline); a.draw(g); }
void textRight(Graphics& g, const Font& f, const String& s, float right, float baseline) { text(g, f, s, right - widthOf(f, s), baseline); }

// Each key has its own colour, a step round the colour wheel for each step round the circle of fifths, so keys that
// share most of their notes look alike. A minor key takes the hue of the major key with the same notes, darker.
Colour oklch(float lightness, float chroma, float degrees) {
    const float h = degreesToRadians(degrees), a = chroma * std::cos(h), b = chroma * std::sin(h);
    const float l = std::pow(lightness + 0.3963377774f * a + 0.2158037573f * b, 3.0f), m = std::pow(lightness - 0.1055613458f * a - 0.0638541728f * b, 3.0f),
                s = std::pow(lightness - 0.0894841775f * a - 1.2914855480f * b, 3.0f);
    auto gamma = [](float v) { v = jlimit(0.0f, 1.0f, v); return v <= 0.0031308f ? 12.92f * v : 1.055f * std::pow(v, 1.0f / 2.4f) - 0.055f; };
    return Colour::fromFloatRGBA(gamma(4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s), gamma(-1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s),
                                 gamma(-0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s), 1.0f);
}
float hueOf(int key) { return 90.0f + 30.0f * (float) clinkey::fifthsPosition(key); }
Colour bright(int key) { return oklch(0.84f, 0.13f, hueOf(key)); }
Colour deep(int key) { return oklch(0.36f, 0.085f, hueOf(key)); }

// Sharp and flat signs are drawn, not typed: few typefaces have them. Both are one unit tall.
void accidental(Graphics& g, int kind, float x, float top, float height) {
    const auto place = AffineTransform::scale(height).translated(x, top); Path p;
    if (kind > 0) {
        p.addRectangle(0.13f, 0.07f, 0.11f, 0.93f); p.addRectangle(0.38f, 0.0f, 0.11f, 0.93f);
        for (float y : { 0.30f, 0.62f }) p.addQuadrilateral(0.0f, y, 0.62f, y - 0.10f, 0.62f, y + 0.07f, 0.0f, y + 0.17f);
    } else {
        p.addRectangle(0.0f, 0.0f, 0.12f, 1.0f); g.fillPath(p, place); p.clear(); p.setUsingNonZeroWinding(false);
        p.startNewSubPath(0.10f, 0.52f); p.quadraticTo(0.56f, 0.30f, 0.51f, 0.64f); p.quadraticTo(0.45f, 0.88f, 0.10f, 1.0f); p.closeSubPath();
        p.startNewSubPath(0.12f, 0.69f); p.quadraticTo(0.34f, 0.56f, 0.33f, 0.68f); p.quadraticTo(0.30f, 0.78f, 0.12f, 0.87f); p.closeSubPath();
    }
    g.fillPath(p, place);
}
float accidentalWidth(int kind) { return kind > 0 ? 0.62f : kind < 0 ? 0.52f : 0.0f; }

// A note's letter and sign on one line. Returns where it ended.
float noteName(Graphics& g, clinkey::KeyName n, float x, float baseline, const Font& f, float em) {
    const auto letter = String::charToString((juce_wchar) n.letter); text(g, f, letter, x, baseline); x += widthOf(f, letter);
    if (n.accidental != 0) { const float h = em * 0.62f; accidental(g, n.accidental, x + em * 0.05f, baseline - em * 0.70f, h); x += em * 0.05f + accidentalWidth(n.accidental) * h; }
    return x;
}
float noteNameWidth(clinkey::KeyName n, const Font& f, float em) { return widthOf(f, String::charToString((juce_wchar) n.letter)) + (n.accidental != 0 ? em * 0.05f + accidentalWidth(n.accidental) * em * 0.62f : 0.0f); }

String spoken(int key) { const auto n = clinkey::keyName(key); return String::charToString((juce_wchar) n.letter) + (n.accidental > 0 ? " sharp" : n.accidental < 0 ? " flat" : "") + (clinkey::isMinor(key) ? " minor" : " major"); }
const char* verdict(float confidence) {
    return confidence >= 0.85f ? "No doubt about it" : confidence >= 0.65f ? "Pretty sure" : confidence >= 0.45f ? "Probably"
         : confidence >= 0.30f ? "Could go either way" : "Your guess is as good as mine";
}
const char* relationText(int from, int to) {
    switch (clinkey::relation(from, to)) {
        case clinkey::Relation::relative:  return "same notes, different home";
        case clinkey::Relation::parallel:  return "same home, different mood";
        case clinkey::Relation::fifthUp:   return "one step sharper";
        case clinkey::Relation::fifthDown: return "one step flatter";
        case clinkey::Relation::none:      break;
    }
    return "";
}
}

ClinkeyLook::ClinkeyLook() {
    setColour(PopupMenu::backgroundColourId, kRaised); setColour(PopupMenu::textColourId, kText); setColour(PopupMenu::headerTextColourId, kSoft);
    setColour(PopupMenu::highlightedBackgroundColourId, kLine); setColour(PopupMenu::highlightedTextColourId, kText);
    setColour(ComboBox::backgroundColourId, kRaised); setColour(ComboBox::textColourId, kText); setColour(ComboBox::outlineColourId, kLine);
    setColour(ComboBox::focusedOutlineColourId, kText); setColour(ComboBox::arrowColourId, kSoft);
}
Font ClinkeyLook::getComboBoxFont(ComboBox&) { return font(15); }
Font ClinkeyLook::getPopupMenuFont() { return font(15); }

// A button that is on (Freeze) is filled with the text colour. Keyboard focus is a bright 2 px edge.
void ClinkeyLook::drawButtonBackground(Graphics& g, Button& b, const Colour&, bool over, bool down) {
    const auto r = b.getLocalBounds().toFloat().reduced(1.0f); const bool on = b.getToggleState();
    g.setColour(on ? kText : down ? kLine : over ? kRaised.brighter(0.08f) : kRaised); g.fillRoundedRectangle(r, 6.0f);
    const bool focus = b.hasKeyboardFocus(true);
    g.setColour(focus ? (on ? kSoft : kText) : kLine); g.drawRoundedRectangle(r, 6.0f, focus ? 2.0f : 1.0f);
}
void ClinkeyLook::drawButtonText(Graphics& g, TextButton& b, bool, bool) {
    g.setColour(b.getToggleState() ? kInk : kText); g.setFont(font(15, b.getButtonText().length() == 1 ? semibold : regular));
    g.drawText(b.getButtonText(), b.getLocalBounds(), Justification::centred);
}

Content::Content(ClinkeyProcessor& p) : proc(p), tile(kRaised) {
    setLookAndFeel(&look); setTitle("Clinkey");
    for (int i = 0; i < clinkey::kNumMemories; ++i) memory.addItem(clinkey::kMemoryNames[i], i + 1);
    memory.setTitle("Memory"); memory.setTooltip("How far back it listens before deciding");
    freeze.setTitle("Freeze"); freeze.setClickingTogglesState(true); freeze.setTooltip("Keep the answer while the music carries on");
    forget.setTitle("Reset"); forget.setTooltip("Forget everything heard so far");
    info.setTitle("About this app");
    forget.onClick = [this] { proc.engine.requestForget(); }; info.onClick = [this] { showAbout(); };
    for (auto* c : std::initializer_list<Component*> { &memory, &freeze, &forget, &info }) { c->setWantsKeyboardFocus(true); addAndMakeVisible(c); }
    memoryLink = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(p.apvts, "memory", memory);
    freezeLink = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, "freeze", freeze);
    reduceMotion = systemReducesMotion();
    setSize(kWidth, kHeight); refresh(true); startTimerHz(30);
}

void Content::showAbout() {
    PopupMenu m; m.setLookAndFeel(&look);
    m.addSectionHeader("Clinkey " JucePlugin_VersionString); m.addItem("Made by FintonLabs", [] { URL("https://fintonlabs.com").launchInDefaultBrowser(); });
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(info));
}

String Content::resultText() const {
    if (state == State::waiting) return "Play something";
    if (state == State::listening) return "Listening";
    String s = spoken(key) + ", " + String(roundToInt(rows[0].confidence * 100)) + " percent. " + verdict(rows[0].confidence) + ".";
    s << " Relative " << (clinkey::isMinor(key) ? "major" : "minor") << " " << spoken(clinkey::relativeKey(key)) << " " << roundToInt(relativeShare * 100) << ".";
    for (int i = 1; i <= kOthers; ++i) s << " " << spoken(rows[(size_t) i].key) << " " << roundToInt(rows[(size_t) i].confidence * 100) << ".";
    return s;
}

void Content::refresh(bool settle) {
    if (++ticks % 30 == 0) reduceMotion = systemReducesMotion();
    const auto& e = proc.engine; const float heard = e.heardSeconds(); auto ranked = clinkey::rank(e.scores());
    const bool fresh = state != State::answer;
    state = heard < 0.05f ? State::waiting : heard < 1.5f ? State::listening : State::answer;
    if (state == State::answer) {
        // Real music leans one way for a bar and another way for the next, so the raw shares swing by the second. What is shown
        // is their average over about three seconds, and the answer only gives way to a key that has led it for three seconds
        // running, or that leads it by 20 points.
        const float follow = settle || fresh ? 1.0f : 1.0f - std::exp(-1.0f / (30.0f * 3.0f));
        for (const auto& c : ranked) calm[(size_t) c.key] += (c.confidence - calm[(size_t) c.key]) * follow;
        for (int k = 0; k < clinkey::kKeys; ++k) ranked[(size_t) k] = { k, calm[(size_t) k] };
        std::stable_sort(ranked.begin(), ranked.end(), [](const clinkey::Candidate& x, const clinkey::Candidate& y) { return x.confidence > y.confidence; });
        const int leader = ranked[0].key;
        if (key < 0 || settle) key = leader;
        else if (leader == key) { challenger = -1; ahead = 0; }
        else {
            if (leader != challenger) { challenger = leader; ahead = 0; }
            if (++ahead >= 90 || calm[(size_t) leader] > calm[(size_t) key] + 0.2f) { key = leader; challenger = -1; ahead = 0; }
        }
        size_t n = 1; for (const auto& c : ranked) { if (c.key == key) rows[0] = c; else if (n < rows.size()) rows[n++] = c; }
        relativeShare = calm[(size_t) clinkey::relativeKey(key)];
    } else { key = -1; rows = {}; relativeShare = 0; challenger = -1; ahead = 0; }

    const bool jump = settle || reduceMotion; const float ease = jump ? 1.0f : 0.3f;
    const Colour target = key < 0 ? kRaised : clinkey::isMinor(key) ? deep(key) : bright(key);
    tile = tile.interpolatedWith(target, ease);
    if (std::abs(tile.getRed() - target.getRed()) < 4 && std::abs(tile.getGreen() - target.getGreen()) < 4 && std::abs(tile.getBlue() - target.getBlue()) < 4) tile = target;
    for (size_t i = 0; i < bars.size(); ++i) bars[i] += (rows[i].confidence - bars[i]) * ease;
    for (size_t n = 0; n < notes.size(); ++n) notes[n] += ((e.sounding() ? e.note((int) n) : 0.0f) - notes[n]) * (jump ? 1.0f : 0.4f);

    // Everything the picture depends on, rounded to what can be seen. Nothing is redrawn unless one of these moved.
    std::array<int, 40> now {}; size_t at = 0;
    now[at++] = (int) state; now[at++] = key; now[at++] = roundToInt(relativeShare * 100); now[at++] = (int) tile.getARGB(); now[at++] = proc.value("freeze") > 0.5f;
    for (size_t i = 0; i < rows.size(); ++i) { now[at++] = rows[i].key; now[at++] = roundToInt(rows[i].confidence * 100); now[at++] = roundToInt(bars[i] * 600); }
    for (float v : notes) now[at++] = roundToInt(v * 60);
    if (now != drawn) { drawn = now; setDescription(resultText()); repaint(); }
}

void Content::paint(Graphics& g) {
    g.fillAll(kGround);
    const auto name = font(24, semibold);
    g.setColour(kText); text(g, name, "Clinkey", 24, 39);
    g.setColour(kSoft); text(g, font(14), "by Fintonlabs", 24 + widthOf(name, "Clinkey") + 10, 39);
    textRight(g, font(14), "Memory", 544, 35);

    // The answer: one tile, flooded with the key's colour.
    const Rectangle<float> box(24, 72, 572, 444); const bool minor = key >= 0 && clinkey::isMinor(key);
    const Colour ink = key < 0 || minor ? kText : kInk;
    g.setColour(tile); g.fillRoundedRectangle(box, 8.0f);
    const float left = box.getX() + 28, right = box.getRight() - 28;
    if (state != State::answer) {
        g.setColour(kText); text(g, font(60, black), state == State::waiting ? "Play something" : "Listening...", left, 300);
        g.setColour(kSoft); text(g, font(17), state == State::waiting ? "Put Clinkey on a track and start the music." : "A couple of seconds and it will name the key.", left, 336);
    } else {
        const auto n = clinkey::keyName(key); const float conf = rows[0].confidence;
        g.setColour(ink.withAlpha(0.8f)); text(g, font(24, semibold), String(verdict(conf)) + (proc.value("freeze") > 0.5f ? ", frozen" : ""), left, 126);
        g.setColour(ink); textRight(g, font(64, black), String(roundToInt(conf * 100)) + "%", right, 142);
        const float em = 286, baseline = 362; const auto big = font(em, black); const auto letter = String::charToString((juce_wchar) n.letter);
        text(g, big, letter, left - em * 0.03f, baseline);
        const float after = left - em * 0.03f + widthOf(big, letter) + 12;
        if (n.accidental != 0) accidental(g, n.accidental, after + 2, baseline - em * 0.70f, 96);
        text(g, font(60, semibold), minor ? "minor" : "major", after, baseline);
        // The key with the same notes, always shown: it is the one most often meant when the answer is "wrong".
        const int other = clinkey::relativeKey(key); const auto line = font(22, semibold); const String lead = minor ? "Relative major: " : "Relative minor: ";
        g.setColour(ink.withAlpha(0.8f)); text(g, line, lead, left, 410);
        g.setColour(ink); const float end = noteName(g, clinkey::keyName(other), left + widthOf(line, lead), 410, line, 22);
        text(g, line, String(minor ? " major" : " minor") + ", " + String(roundToInt(relativeShare * 100)) + "%", end, 410);
    }
    // The twelve notes: how strongly each sounds now, and which belong to the key.
    const float cell = (right - left) / kNotes, nameEm = 15; const auto small = font(nameEm, semibold);
    for (int i = 0; i < kNotes; ++i) {
        const float x = left + cell * (float) i; const bool member = key >= 0 && clinkey::inScale(key, i); const auto n = clinkey::keyName(i);
        g.setColour(ink.withAlpha(0.16f)); g.fillRect(x + 4, 434.0f, cell - 8, 30.0f);
        const float h = 30.0f * jlimit(0.0f, 1.0f, notes[(size_t) i]);
        g.setColour(ink.withAlpha(member || key < 0 ? 0.95f : 0.5f)); g.fillRect(x + 4, 464.0f - h, cell - 8, h);
        if (member) g.fillRect(x + 4, 468.0f, cell - 8, 3.0f);
        g.setColour(ink.withAlpha(member || key < 0 ? 1.0f : 0.62f));
        noteName(g, n, x + (cell - noteNameWidth(n, small, nameEm)) * 0.5f, 494, small, nameEm);
    }

    // The runners-up, each with its share and how it is related to the answer.
    const float listLeft = 620, listRight = 936;
    g.setColour(kSoft); text(g, font(15), "Or it could be", listLeft, 88);
    if (state != State::answer) { text(g, font(15), "The other candidates show up here.", listLeft, 132); return; }
    const auto rowFont = font(30, semibold);
    for (int i = 1; i <= kOthers; ++i) {
        const auto& c = rows[(size_t) i]; const float top = 104 + 82.0f * (float) (i - 1), base = top + 34;
        g.setColour(kText);
        const float end = noteName(g, clinkey::keyName(c.key), listLeft, base, rowFont, 30);
        text(g, rowFont, clinkey::isMinor(c.key) ? " minor" : " major", end, base);
        textRight(g, rowFont, String(roundToInt(c.confidence * 100)) + "%", listRight, base);
        g.setColour(kSoft); text(g, font(14), relationText(key, c.key), listLeft, base + 21);
        g.setColour(kLine); g.fillRect(listLeft, top + 66, listRight - listLeft, 6.0f);
        g.setColour(bright(c.key)); g.fillRect(listLeft, top + 66, (listRight - listLeft) * jlimit(0.0f, 1.0f, bars[(size_t) i]), 6.0f);
    }
}

void Content::resized() {
    memory.setBounds(552, 14, 172, 32); freeze.setBounds(732, 14, 80, 32); forget.setBounds(820, 14, 76, 32); info.setBounds(904, 14, 32, 32);
}

ClinkeyEditor::ClinkeyEditor(ClinkeyProcessor& p) : AudioProcessorEditor(p), content(p), proc(p) {
    addAndMakeVisible(content); const int w = p.editorWidth.load();
    setResizable(true, true); setResizeLimits(672, 378, 1920, 1080); getConstrainer()->setFixedAspectRatio((double) Content::kWidth / Content::kHeight);
    setSize(w, roundToInt(w * (double) Content::kHeight / Content::kWidth));
}
void ClinkeyEditor::paint(Graphics& g) { g.fillAll(kGround); }
void ClinkeyEditor::resized() { content.setTransform(AffineTransform::scale((float) getWidth() / Content::kWidth)); proc.editorWidth = getWidth(); }
