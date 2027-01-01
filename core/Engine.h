// MIT License - Copyright (c) fintonlabs.com
// All of the listening. No JUCE, so it compiles and tests in seconds.
// The sound passes through untouched: process() only reads. Nothing is allocated there; prepare() does that.
//
// How it decides: the input is mixed to mono, low-passed and thinned to about 11 kHz, then measured eight times a
// second at every semitone from C2 to B6 (a tuned filter per note, longer for low notes). The loudest notes of each
// moment are folded into twelve pitch classes and added to a running total that fades at the Memory setting. That
// total is compared with the expected shape of all 24 keys; rank() turns the 24 scores into shares of confidence.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace clinkey {

constexpr bool kSynth = false;
constexpr int kKeys = 24, kNotes = 12;                 // keys 0 to 11 are C major up to B major, 12 to 23 C minor up to B minor
constexpr int kLowNote = 36, kBins = 60;               // C2 up to B6

// Memory choices. Sessions save the index: add to the end, never reorder. 0 seconds means it never forgets.
constexpr int kNumMemories = 4;
constexpr float kMemorySeconds[kNumMemories] = { 8, 30, 120, 0 };
constexpr const char* kMemoryNames[kNumMemories] = { "Quick (8 s)", "Steady (30 s)", "Patient (2 min)", "Whole song" };

struct Settings { int memory = 2; bool freeze = false; };
// Where the host's song is. beat counts quarter notes from the start of the song; it is only used while playing.
// looping and loopStart are the host's own loop (its loop brace), when it has one on.
struct Transport { bool playing = false; double beat = 0, bpm = 120, quartersPerBar = 4; bool looping = false; double loopStart = 0; };

// ---- Keys, shared by the engine, the window and the tests ----
inline bool isMinor(int key) { return key >= kNotes; }
inline int tonic(int key) { return key % kNotes; }

struct KeyName { char letter; int accidental; };       // accidental: -1 flat, 0 natural, 1 sharp
inline KeyName keyName(int key) {
    constexpr KeyName major[kNotes] = { {'C',0},{'D',-1},{'D',0},{'E',-1},{'E',0},{'F',0},{'F',1},{'G',0},{'A',-1},{'A',0},{'B',-1},{'B',0} };
    constexpr KeyName minor[kNotes] = { {'C',0},{'C',1},{'D',0},{'E',-1},{'E',0},{'F',0},{'F',1},{'G',0},{'G',1},{'A',0},{'B',-1},{'B',0} };
    return isMinor(key) ? minor[tonic(key)] : major[tonic(key)];
}
// Where the key sits on the circle of fifths, 0 to 11. A minor key sits with the major key that shares its notes.
inline int fifthsPosition(int key) { return ((isMinor(key) ? tonic(key) + 3 : tonic(key)) * 7) % kNotes; }
inline bool inScale(int key, int note) {
    constexpr bool major[kNotes] = { 1,0,1,0,1,1,0,1,0,1,0,1 }, minor[kNotes] = { 1,0,1,1,0,1,0,1,1,0,1,0 };
    const int step = ((note - tonic(key)) % kNotes + kNotes) % kNotes;
    return isMinor(key) ? minor[step] : major[step];
}
// The key with the same notes: A minor for C major, C major for A minor.
inline int relativeKey(int key) { return isMinor(key) ? (tonic(key) + 3) % kNotes : kNotes + (tonic(key) + 9) % kNotes; }
enum class Relation { none, relative, parallel, fifthUp, fifthDown };
inline Relation relation(int from, int to) {
    const int up = ((tonic(to) - tonic(from)) % kNotes + kNotes) % kNotes;
    if (isMinor(from) != isMinor(to)) {
        if (up == 0) return Relation::parallel;
        return up == (isMinor(from) ? 3 : 9) ? Relation::relative : Relation::none;
    }
    return up == 7 ? Relation::fifthUp : up == 5 ? Relation::fifthDown : Relation::none;
}

// The 24 scores as shares of confidence that add up to 1, most likely first. The window and the tests both use this,
// so what is shown is what was measured. It is a share among the 24 keys, not a probability of being right.
struct Candidate { int key = 0; float confidence = 0; };
inline std::array<Candidate, kKeys> rank(const std::array<float, kKeys>& scores) {
    constexpr float sharpness = 0.1f;                  // smaller makes the leader take more of the total
    std::array<Candidate, kKeys> out; const float best = *std::max_element(scores.begin(), scores.end()); float sum = 0;
    for (int k = 0; k < kKeys; ++k) { const auto i = (size_t) k; out[i] = { k, std::exp((scores[i] - best) / sharpness) }; sum += out[i].confidence; }
    for (auto& c : out) c.confidence /= sum;
    std::stable_sort(out.begin(), out.end(), [](const Candidate& a, const Candidate& b) { return a.confidence > b.confidence; });
    return out;
}

class Engine {
public:
    Engine() { buildShapes(); prepare(48000); }

    // Can be called again with a lower rate: every position and filter starts afresh, and so does what was heard.
    void prepare(double sampleRate) {
        rate = sampleRate > 1000 ? sampleRate : 48000;
        thin = std::max(1, (int) std::lround(rate / 11025.0)); thinRate = rate / thin;
        hop = std::max(1, (int) std::lround(thinRate / 8.0));
        const double cut = std::min(0.23 * thinRate, 0.45 * rate);
        low[0].set(cut, rate, 0.5412); low[1].set(cut, rate, 1.3066);
        size_t taps = 0;
        for (int b = 0; b < kBins; ++b) {
            const double hz = 440.0 * std::exp2((kLowNote + b - 69) / 12.0);
            const int n = hz < 0.45 * thinRate ? std::min(kRing, (int) std::lround(34.0 * thinRate / hz)) : 0;
            length[(size_t) b] = n; offset[(size_t) b] = taps; taps += (size_t) n;
        }
        re.assign(taps, 0); im.assign(taps, 0); ring.assign((size_t) kRing * 2, 0);
        // The notes in kGroups lots of about equal work: the low ones are measured over far more samples than the high ones.
        { size_t done = 0, g = 1; groupStart[0] = 0;
          for (size_t b = 0; b < kBins && g < kGroups; ++b) { done += (size_t) length[b]; while (g < kGroups && done * kGroups >= taps * g) groupStart[g++] = b + 1; }
          while (g <= kGroups) groupStart[g++] = kBins; groupStart[kGroups] = kBins; }
        for (int b = 0; b < kBins; ++b) {
            const double hz = 440.0 * std::exp2((kLowNote + b - 69) / 12.0); const int n = length[(size_t) b]; double sum = 0;
            for (int i = 0; i < n; ++i) sum += 0.5 - 0.5 * std::cos(6.283185307179586 * (i + 0.5) / n);
            for (int i = 0; i < n; ++i) {
                const double w = (0.5 - 0.5 * std::cos(6.283185307179586 * (i + 0.5) / n)) / sum, a = 6.283185307179586 * hz * i / thinRate;
                re[offset[(size_t) b] + (size_t) i] = (float) (w * std::cos(a)); im[offset[(size_t) b] + (size_t) i] = (float) (w * std::sin(a));
            }
        }
        reset();
    }
    void reset() { for (auto& f : low) f.clear(); std::fill(ring.begin(), ring.end(), 0.0f); pos = 0; phase = 0; sinceHop = 0; energy = 0; group = -1; wait = 0; mag = {}; forget(); }

    // Safe from any thread: the audio thread forgets everything at its next block.
    void requestForget() { forgetAsked.store(true); }

    void process(const float* left, const float* right, int count, const Settings& s, const Transport& t = {}) {
        if (forgetAsked.exchange(false)) forget();
        const double beatStep = t.bpm / 60.0 / rate;
        // Where the loop starts, when the host gives it away: its loop brace if that is on, or the place the song position lands
        // when it jumps (a loop coming round, or the user moving the playhead). Nothing heard is thrown away; only the bar
        // that counts as first moves.
        if (t.playing && t.quartersPerBar > 0) {
            if (t.looping && t.beat >= t.loopStart) { anchorBar = std::round(t.loopStart / t.quartersPerBar); anchored = true; }
            else if (wasPlaying && std::abs(t.beat - nextBeat) > 0.25) { anchorBar = std::round(t.beat / t.quartersPerBar); anchored = true; }
            nextBeat = t.beat + count * beatStep;
        }
        wasPlaying = t.playing;
        for (int i = 0; i < count; ++i) {
            float x = 0.5f * (left[i] + right[i]);
            if (!std::isfinite(x)) x = 0;                                       // one bad sample must not poison the filters for ever
            x = low[1].next(low[0].next(x));
            if (++phase < thin) continue;
            phase = 0;
            ring[(size_t) pos] = ring[(size_t) (pos + kRing)] = x; pos = (pos + 1) & (kRing - 1);
            energy += x * x;
            // Eight times a second the notes are measured. That is the only heavy work here, so it is done a few notes at a time over
            // the next 140 or so samples, not all in one block: a host running small blocks never sees it as a spike.
            if (++sinceHop >= hop) {
                frameLoud = std::sqrt(energy / (float) hop) > 0.001f;           // about -60 dB: below that it is not music
                sinceHop = 0; energy = 0;
                if (frameLoud) { group = 0; wait = 0; } else finish(s, t, t.beat + i * beatStep);
            }
            if (group >= 0 && --wait <= 0) {
                measure(groupStart[(size_t) group], groupStart[(size_t) group + 1]);
                if (++group == kGroups) { group = -1; finish(s, t, t.beat + i * beatStep); } else wait = 12;
            }
        }
    }

    // ---- What the window reads. Each is one atomic value, written by the audio thread. ----
    std::array<float, kKeys> scores() const { std::array<float, kKeys> out; for (size_t k = 0; k < kKeys; ++k) out[k] = score[k].load(std::memory_order_relaxed); return out; }
    float note(int n) const { return live[(size_t) n].load(std::memory_order_relaxed); }  // 0 to 1, how strongly each note sounds right now
    float heardSeconds() const { return heard.load(std::memory_order_relaxed); }           // of sound, since it last forgot
    bool sounding() const { return loud.load(std::memory_order_relaxed); }
    uint32_t updates() const { return measured.load(std::memory_order_relaxed); }             // goes up with every measurement

private:
    struct LowPass {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, s1 = 0, s2 = 0;
        void set(double hz, double sampleRate, double q) {
            const double w = 6.283185307179586 * hz / sampleRate, c = std::cos(w), alpha = std::sin(w) / (2 * q), a0 = 1 + alpha;
            b0 = b2 = (float) ((1 - c) / 2 / a0); b1 = (float) ((1 - c) / a0); a1 = (float) (-2 * c / a0); a2 = (float) ((1 - alpha) / a0);
        }
        void clear() { s1 = s2 = 0; }
        float next(float x) { const float y = b0 * x + s1; s1 = b1 * x - a1 * y + s2; s2 = b2 * x - a2 * y; if (std::abs(s1) < 1e-20f) s1 = 0; if (std::abs(s2) < 1e-20f) s2 = 0; return y; }
    };

    void forget() {
        total = {}; heardNow = 0; anchored = false; wasPlaying = false; quiet = 0; group = -1; heard.store(0); loud.store(false);
        for (auto& v : score) v.store(0); for (auto& v : live) v.store(0);
        measured.fetch_add(1);
    }

    // The expected weight of each scale step in a major and a minor key (Krumhansl and Kessler's listener ratings),
    // centred and scaled once so that a score is a plain correlation, from -1 to 1.
    void buildShapes() {
        constexpr float major[kNotes] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
        constexpr float minor[kNotes] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
        for (int m = 0; m < 2; ++m) {
            const float* p = m ? minor : major; float mean = 0, power = 0;
            for (int i = 0; i < kNotes; ++i) mean += p[i] / kNotes;
            for (int i = 0; i < kNotes; ++i) power += (p[i] - mean) * (p[i] - mean);
            for (int i = 0; i < kNotes; ++i) shape[(size_t) m][(size_t) i] = (p[i] - mean) / std::sqrt(power);
        }
    }

    void measure(size_t from, size_t to) {
        const float* end = ring.data() + pos + kRing;                            // the ring is written twice, so the newest samples are always in one piece
        for (size_t b = from; b < to; ++b) {
            const int n = length[b]; const float *x = end - n, *kr = re.data() + offset[b], *ki = im.data() + offset[b];
            float r0 = 0, r1 = 0, i0 = 0, i1 = 0; int i = 0;
            for (; i + 1 < n; i += 2) { r0 += x[i] * kr[i]; i0 += x[i] * ki[i]; r1 += x[i + 1] * kr[i + 1]; i1 += x[i + 1] * ki[i + 1]; }
            for (; i < n; ++i) { r0 += x[i] * kr[i]; i0 += x[i] * ki[i]; }
            mag[b] = std::sqrt((r0 + r1) * (r0 + r1) + (i0 + i1) * (i0 + i1));
        }
    }

    void finish(const Settings& s, const Transport& t, double beat) {
        const bool isLoud = frameLoud;
        std::array<float, kNotes> frame {};
        if (isLoud) {
            // A played note also rings a fifth and a third higher up (its 3rd, 5th and 6th overtones), which drags the answer towards
            // the key a fifth away. Working upwards, take an estimate of those away from the notes they land on.
            for (size_t b = 0; b < kBins; ++b) {
                constexpr int interval[3] = { 19, 28, 31 }; constexpr float share[3] = { kOvertone, kOvertone * 0.6f, kOvertone * 0.5f };
                for (size_t h = 0; h < 3; ++h) if (const size_t up = b + (size_t) interval[h]; up < kBins) mag[up] = std::max(0.0f, mag[up] - mag[b] * share[h]);
            }
            // Only the notes that stand above their neighbours count, so a note between two semitones is not heard as both.
            float top = 0;
            for (size_t b = 0; b < kBins; ++b) {
                const float below = b > 0 ? mag[b - 1] : 0, above = b + 1 < kBins ? mag[b + 1] : 0;
                if (mag[b] >= below && mag[b] >= above) frame[(size_t) (kLowNote + (int) b) % kNotes] += std::sqrt(mag[b]);
            }
            for (float v : frame) top = std::max(top, v);
            if (top > 0) for (float& v : frame) v /= top;
        }
        // Where a phrase starts is counted from the first sound after Reset, after the host starts, or after a second of silence.
        if (!t.playing) anchored = false;
        if (isLoud) quiet = 0; else if (++quiet > 8) anchored = false;
        loud.store(isLoud, std::memory_order_relaxed);
        for (size_t n = 0; n < kNotes; ++n) live[n].store(frame[n], std::memory_order_relaxed);
        if (isLoud && !s.freeze) {
            const float seconds = (float) (hop / thinRate), memory = kMemorySeconds[std::clamp(s.memory, 0, kNumMemories - 1)];
            const float keep = memory > 0 ? std::exp(-seconds / memory) : 1.0f;
            float mean = 0, power = 0;
            // The same chords in another order are another key (E minor, C, G, D against G, D, E minor, C), and a sequence that
            // borrows chords from outside its scale has no key at all by note count. What settles both is where the loop starts:
            // its home chord is nearly always its first. So the first bar counts for much more. While the host plays, that is the
            // first bar of every eight, and the fifth a little, counted from the host's loop start when it shows one (see process) and
            // otherwise from where the sound began. With no host playing, nothing is weighted.
            float weight = 1;
            if (t.playing && t.quartersPerBar > 0) {
                const double bar = (beat - 0.15 * t.bpm / 60.0) / t.quartersPerBar;                 // what is measured was played a moment ago
                if (!anchored) { anchorBar = std::round(bar); anchored = true; }
                const long phrase = ((long) std::floor(bar - anchorBar + 0.02) % 8 + 8) % 8;
                weight = phrase == 0 ? kFirstBar : phrase == 4 ? kFifthBar : 1.0f;
            }
            for (size_t n = 0; n < kNotes; ++n) { total[n] = total[n] * keep + frame[n] * weight; mean += total[n] / kNotes; }
            for (float v : total) power += (v - mean) * (v - mean);
            // Noise spreads evenly over all twelve notes, and the small bumps left in it would still correlate with something.
            // So a score also needs the notes to be uneven: fully trusted once their spread reaches kUneven of their average.
            const float spread = mean > 1e-9f ? std::sqrt(power / kNotes) / mean : 0.0f;
            const float scale = power > 1e-12f ? std::min(1.0f, spread / kUneven) / std::sqrt(power) : 0.0f;
            for (int k = 0; k < kKeys; ++k) {
                float sum = 0; const auto& p = shape[isMinor(k) ? 1 : 0];
                for (int n = 0; n < kNotes; ++n) sum += (total[(size_t) ((n + tonic(k)) % kNotes)] - mean) * p[(size_t) n];
                score[(size_t) k].store(sum * scale, std::memory_order_relaxed);
            }
            heardNow = std::min(heardNow + seconds, 1.0e6f); heard.store(heardNow, std::memory_order_relaxed);
        }
        measured.fetch_add(1, std::memory_order_relaxed);
    }

    static constexpr int kRing = 8192;
    static constexpr float kOvertone = 0.33f, kUneven = 0.3f, kFirstBar = 8.0f, kFifthBar = 3.0f;   // the last two were set on labelled clips: see tools/score-midi.cpp
    static constexpr int kGroups = 12;
    std::array<float, kBins> mag {}; std::array<size_t, kGroups + 1> groupStart {}; int group = -1, wait = 0; bool frameLoud = false;
    double anchorBar = 0, nextBeat = 0; bool anchored = false, wasPlaying = false; int quiet = 0;
    double rate = 48000, thinRate = 12000; int thin = 4, hop = 1500, pos = 0, phase = 0, sinceHop = 0; float energy = 0, heardNow = 0;
    std::array<LowPass, 2> low {};
    std::vector<float> ring, re, im; std::array<int, kBins> length {}; std::array<size_t, kBins> offset {};
    std::array<std::array<float, kNotes>, 2> shape {}; std::array<float, kNotes> total {};
    std::array<std::atomic<float>, kKeys> score {}; std::array<std::atomic<float>, kNotes> live {};
    std::atomic<float> heard { 0 }; std::atomic<bool> loud { false }, forgetAsked { false }; std::atomic<uint32_t> measured { 0 };
};

} // namespace clinkey
