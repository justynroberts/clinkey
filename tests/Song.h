// MIT License - Copyright (c) fintonlabs.com
// Test music in a known key: chords, a bass, a tune from the scale and a noise hit on each beat. Made here, so nothing is borrowed.
#pragma once
#include "Engine.h"
#include <random>
#include <vector>

namespace song {

struct Chord { int root; bool minor; };
struct Options { double rate = 48000, seconds = 16, cents = 0; int progression = 0; unsigned seed = 1; float gain = 0.2f; bool drums = true; const Chord* loop = nullptr; };   // loop: four chords of its own, one a bar
constexpr int kProgressions = 3;
// Major: I V vi IV, I IV V I, ii V I vi.  Minor: i VI VII i, i iv v i, i iv V i.
constexpr Chord kMajor[kProgressions][4] = { { {0,0},{7,0},{9,1},{5,0} }, { {0,0},{5,0},{7,0},{0,0} }, { {2,1},{7,0},{0,0},{9,1} } };
constexpr Chord kMinor[kProgressions][4] = { { {0,1},{8,0},{10,0},{0,1} }, { {0,1},{5,1},{7,1},{0,1} }, { {0,1},{5,1},{7,0},{0,1} } };

// Evenly spread from -1 to 1, the same on every system.
inline float unit(std::mt19937& r) { return (float) (r() >> 8) / 8388608.0f - 1.0f; }

inline void addNote(std::vector<float>& out, double rate, double startSeconds, double lengthSeconds, double midi, float level) {
    const double hz = 440.0 * std::exp2((midi - 69.0) / 12.0); const auto first = (size_t) (startSeconds * rate), n = (size_t) (lengthSeconds * rate);
    for (size_t i = 0; i < n && first + i < out.size(); ++i) {
        const double t = (double) i / rate, fade = std::min(1.0, t / 0.005) * std::min(1.0, (lengthSeconds - t) / 0.02) * std::exp(-t * 1.5); double v = 0;
        for (int h = 1; h <= 6 && hz * h < 0.45 * rate; ++h) v += std::sin(6.283185307179586 * hz * h * t) / h;
        out[first + i] += (float) (v * fade) * level;
    }
}

inline std::vector<float> make(int key, const Options& o = {}) {
    std::vector<float> out((size_t) (o.seconds * o.rate), 0.0f); std::mt19937 rng(o.seed + (unsigned) key * 31u);
    const bool minor = clinkey::isMinor(key); const double home = clinkey::tonic(key) + o.cents / 100.0;
    const int scaleMajor[7] = { 0, 2, 4, 5, 7, 9, 11 }, scaleMinor[7] = { 0, 2, 3, 5, 7, 8, 10 };
    // The standard library's distributions give different numbers on each system, which made a test pass on a Mac and fail on Windows.
    // These two use the generator's own output, which is the same everywhere.
    auto step = [](std::mt19937& r) { return (int) (r() % 7u); }; auto noise = [](std::mt19937& r) { return unit(r) * 1.7f; };
    for (int bar = 0; bar < (int) o.seconds; ++bar) {                            // one chord a second
        const Chord c = o.loop ? o.loop[bar % 4] : (minor ? kMinor : kMajor)[o.progression % kProgressions][bar % 4];
        addNote(out, o.rate, bar, 1.0, 36 + (c.root + clinkey::tonic(key)) % 12 + o.cents / 100.0, o.gain * 1.2f);
        for (int third : { 0, c.minor ? 3 : 4, 7 }) addNote(out, o.rate, bar, 1.0, 60 + home + c.root + third - (c.root + third > 9 ? 12 : 0), o.gain * 0.6f);
        for (int eighth = 0; eighth < 4; ++eighth) addNote(out, o.rate, bar + eighth * 0.25, 0.25, 72 + home + (minor ? scaleMinor : scaleMajor)[step(rng)], o.gain * 0.7f);
        if (o.drums) for (int beat = 0; beat < 2; ++beat) { const auto first = (size_t) ((bar + beat * 0.5) * o.rate);
            for (size_t i = 0; i < (size_t) (0.05 * o.rate) && first + i < out.size(); ++i) out[first + i] += noise(rng) * o.gain * 0.6f * std::exp(-(float) i / (float) (0.012 * o.rate)); }
    }
    return out;
}

} // namespace song
