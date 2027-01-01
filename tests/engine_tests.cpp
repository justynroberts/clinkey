// MIT License - Copyright (c) fintonlabs.com
// Measures the listening itself. No JUCE:  clang++ -std=c++17 -O2 -Icore tests/engine_tests.cpp -o /tmp/et && /tmp/et
#include "Engine.h"
#include "Song.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
using namespace clinkey;

static int checks = 0, failures = 0;
static void check(bool ok, const char* what, double got) { ++checks; if (!ok) ++failures; std::printf("%s %s (%.3f)\n", ok ? "ok:  " : "FAIL:", what, got); }
static std::string name(int key) { const auto n = keyName(key); return std::string(1, n.letter) + (n.accidental > 0 ? "#" : n.accidental < 0 ? "b" : "") + (isMinor(key) ? " minor" : " major"); }

static void play(Engine& e, const std::vector<float>& sound, const Settings& s = {}, int block = 256) {
    for (size_t done = 0; done < sound.size(); done += (size_t) block) e.process(sound.data() + done, sound.data() + done, (int) std::min((size_t) block, sound.size() - done), s);
}
static Candidate hear(const std::vector<float>& sound, double rate = 48000, const Settings& s = {}) { Engine e; e.prepare(rate); play(e, sound, s); return rank(e.scores())[0]; }

int main() {
    // Every key, three chord sequences each.
    int exact = 0, related = 0, total = 0; double weakest = 1;
    for (int key = 0; key < kKeys; ++key) for (int p = 0; p < song::kProgressions; ++p) {
        song::Options o; o.progression = p; const auto got = hear(song::make(key, o)); ++total;
        if (got.key == key) { ++exact; weakest = std::min(weakest, (double) got.confidence); }
        else { const bool near = relation(key, got.key) == Relation::relative; related += near;
               std::printf("      %s, sequence %d: heard as %s at %.0f%%%s\n", name(key).c_str(), p, name(got.key).c_str(), got.confidence * 100, near ? " (same notes)" : ""); }
    }
    std::printf("      %d of %d exactly right, %d more named the key with the same notes, weakest right answer %.0f%%\n", exact, total, related, weakest * 100);
    check(exact >= total * 9 / 10, "nine in ten made-up songs are named exactly", (double) exact / total);
    check(exact + related == total, "and a miss is only ever the key that shares its notes", (double) (exact + related) / total);
    check(weakest > 0.3, "the weakest right answer still has over 30% of the confidence", weakest);
    { const auto r = [] { Engine e; play(e, song::make(0)); return rank(e.scores()); }();       // C, G, A minor, F: the chords of C major and of A minor alike
      check(r[0].key == 0 && r[1].key == 21 && r[1].confidence > 0.05, "chords that fit two keys show the other one second", r[1].confidence); }

    { const auto r = rank(Engine().scores()); float sum = 0; bool ordered = true;
      for (size_t i = 0; i < kKeys; ++i) { sum += r[i].confidence; if (i) ordered = ordered && r[i].confidence <= r[i - 1].confidence; }
      check(std::abs(sum - 1) < 1e-4 && ordered, "the confidences add up to 1 and come in order", sum);
      check(std::abs(r[0].confidence - 1.0f / kKeys) < 1e-4, "with nothing heard, no key is favoured", r[0].confidence); }

    check(relation(0, 21) == Relation::relative && relation(21, 0) == Relation::relative && relation(0, 12) == Relation::parallel
          && relation(0, 7) == Relation::fifthUp && relation(0, 5) == Relation::fifthDown && relation(0, 2) == Relation::none && relation(21, 16) == Relation::fifthUp,
          "related keys are recognised", 0);
    check(relativeKey(0) == 21 && relativeKey(21) == 0 && relativeKey(18) == 9 && relativeKey(8) == 17 && relation(5, relativeKey(5)) == Relation::relative, "each key knows its relative major or minor", relativeKey(0));
    check(fifthsPosition(0) == fifthsPosition(21) && fifthsPosition(7) == 1 && inScale(21, 0) && !inScale(21, 1) && inScale(2, 6), "the circle of fifths and the scales are right", 0);

    for (double rate : { 22050.0, 44100.0, 88200.0, 96000.0, 192000.0 }) { song::Options o; o.rate = rate; o.seconds = 12; o.progression = 1; const auto got = hear(song::make(18, o), rate);
        check(got.key == 18, ("F# minor is heard at " + std::to_string((int) rate) + " Hz").c_str(), got.confidence); }
    for (double cents : { -25.0, 25.0 }) { song::Options o; o.cents = cents; check(hear(song::make(3, o)).key == 3, "a song a quarter of a semitone out of tune is still named", cents); }
    { song::Options o; o.gain = 0.004f; check(hear(song::make(10, o)).key == 10, "a very quiet song is still named", 0); }

    // The same four chords in two orders, played as a host would loop them: only where the loop starts tells the keys apart.
    { const song::Chord fromMinor[4] = { {0,1},{8,0},{3,0},{10,0} }, fromMajor[4] = { {9,1},{5,0},{0,0},{7,0} }, majorFirst[4] = { {0,0},{7,0},{9,1},{5,0} }; int minors = 0, majors = 0, stopped = 0;
      auto loop = [](int key, const song::Chord* chords, bool playing) { song::Options o; o.loop = chords; o.seconds = 32; const auto s = song::make(key, o); Engine e; Transport t; t.playing = playing; t.bpm = 240;
          for (size_t d = 0; d < s.size(); d += 256) { t.beat = (double) d / 48000.0 * 4 + 64; e.process(s.data() + d, s.data() + d, (int) std::min<size_t>(256, s.size() - d), {}, t); }   // a bar a second, starting at bar 17
          return rank(e.scores())[0].key; };
      for (int t = 0; t < kNotes; ++t) { minors += loop(kNotes + t, fromMinor, true) == kNotes + t; majors += loop(t, majorFirst, true) == t; stopped += loop(t, fromMajor, false) == t; }
      check(minors == kNotes, "a loop that starts on its minor chord is named minor in every key", minors);
      check(majors == kNotes, "and the same chords starting on the major one are named major", majors);
      check(stopped == kNotes, "with no host playing, the order is ignored and the note count decides", stopped); }
    // Playback started half way through a four-bar loop, so the first bar heard is not the loop's first. When the loop comes round,
    // or the host says where its loop brace starts, the right bar is found.
    { const song::Chord heard[4] = { {3,0},{10,0},{0,1},{8,0} }; int wrapped = 0, braced = 0, neither = 0;      // III VII i VI: the loop is i VI III VII
      auto loop = [&](int key, int mode) { song::Options o; o.loop = heard; o.seconds = 32; const auto s = song::make(key, o); Engine e; Transport t; t.playing = true; t.bpm = 240;
          for (size_t d = 0; d < s.size(); d += 256) { const double bars = (double) d / 48000.0;
              t.beat = mode == 0 ? (72 + bars) * 4 : (8 + std::fmod(bars + 2, 4.0)) * 4; t.looping = mode == 2; t.loopStart = 32;
              e.process(s.data() + d, s.data() + d, (int) std::min<size_t>(256, s.size() - d), {}, t); }
          return rank(e.scores())[0].key; };
      for (int t = 0; t < kNotes; ++t) { neither += loop(kNotes + t, 0) == kNotes + t; wrapped += loop(kNotes + t, 1) == kNotes + t; braced += loop(kNotes + t, 2) == kNotes + t; }
      check(wrapped == kNotes, "a loop joined half way through is named right once it has come round", wrapped);
      check(braced == kNotes, "and at once when the host says where its loop starts", braced);
      std::printf("      (with neither clue, %d of 12 are right)\n", neither); }

    { Engine a, b; const auto s = song::make(7); play(a, s, {}, 64); play(b, s, {}, 480); double d = 0; const auto x = a.scores(), y = b.scores();
      for (size_t k = 0; k < kKeys; ++k) d = std::max(d, (double) std::abs(x[k] - y[k]));
      check(d == 0, "the host's block size makes no difference", d); }

    { Engine e; std::vector<float> silence(96000, 0.0f); play(e, silence);
      check(e.heardSeconds() == 0 && !e.sounding(), "silence is not counted as listening", e.heardSeconds());
      std::mt19937 rng(5); std::vector<float> hiss(48000 * 12); for (auto& v : hiss) v = song::unit(rng) * 0.17f;
      const auto got = hear(hiss); check(got.confidence < 0.3, "noise gets no confident answer", got.confidence); }

    { Engine e; Settings quick; quick.memory = 0; song::Options o; o.seconds = 20; o.progression = 1;      // ends on its home chord, so a short memory is not left leaning elsewhere play(e, song::make(0, o), quick);
      check(rank(e.scores())[0].key == 0, "C major first", 0);
      Settings frozen = quick; frozen.freeze = true; const float before = e.heardSeconds(); play(e, song::make(6, o), frozen);
      check(rank(e.scores())[0].key == 0 && e.heardSeconds() == before, "frozen, it keeps its answer through a key change", e.heardSeconds());
      check(e.sounding(), "but still shows the notes going by", 0);
      play(e, song::make(6, o), quick); check(rank(e.scores())[0].key == 6, "unfrozen, a quick memory moves to the new key", 0);
      Engine slow; Settings whole; whole.memory = 3; o.seconds = 40; play(slow, song::make(0, o), whole); o.seconds = 8; play(slow, song::make(6, o), whole);
      check(rank(slow.scores())[0].key == 0, "a whole-song memory is not swayed by eight bars", 0);
      e.requestForget(); float l[1] {}; e.process(l, l, 1, quick);
      check(e.heardSeconds() == 0 && rank(e.scores())[0].confidence < 0.05, "Reset forgets everything", e.heardSeconds()); }

    { Engine e; std::vector<float> bad(4800, std::numeric_limits<float>::quiet_NaN()); bad[100] = std::numeric_limits<float>::infinity(); play(e, bad);
      const auto got = [&] { song::Options o; o.progression = 2; play(e, song::make(14, o)); return rank(e.scores())[0]; }();
      check(got.key == 14 && std::isfinite(got.confidence), "broken samples from the host do no lasting harm", got.confidence); }

    { std::mt19937 rng(7); auto u = [](std::mt19937& r) { return song::unit(r) * 0.5f + 0.5f; }; bool sane = true; const double rates[] = { 192000, 44100, 96000, 8000, 22050, 48000, 16000 }; Engine e;
      for (int i = 0; i < 140; ++i) { const double rate = rates[(i / 4) % 7]; if (i % 4 == 0) e.prepare(rate);
        std::vector<float> s((size_t) (rate * 0.4)); for (auto& v : s) v = (u(rng) - 0.5f) * (i % 5 == 0 ? 40.0f : 1.0f);
        play(e, s, { (int) (u(rng) * 4), u(rng) < 0.2f }, 1 + (int) (u(rng) * 700));
        for (float v : e.scores()) sane = sane && std::isfinite(v) && std::abs(v) <= 1.001f; for (int n = 0; n < kNotes; ++n) sane = sane && e.note(n) >= 0 && e.note(n) <= 1; }
      check(sane, "random input, settings and falling sample rates stay sane", 0); }

    // The limit for an ordinary setting is 10% of one core at 48 kHz. Best of three, as other work slows a run. The busiest blocks matter too:
    // the measuring happens in bursts, eight times a second. One block in a thousand is left out, because on a busy machine the system
    // sometimes stops the test for a moment, which says nothing about the engine.
    double best = 1e9, burst = 0; const auto s = song::make(0);
    for (int k = 0; k < 3; ++k) { Engine e; const auto t0 = std::chrono::steady_clock::now(); std::vector<double> took;
      for (size_t done = 0; done + 64 <= s.size(); done += 64) { const auto b0 = std::chrono::steady_clock::now(); e.process(s.data() + done, s.data() + done, 64, {});
        took.push_back(std::chrono::duration<double>(std::chrono::steady_clock::now() - b0).count()); }
      const double used = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 16 * 100;
      const auto nth = took.begin() + (long) (took.size() * 999 / 1000); std::nth_element(took.begin(), nth, took.end());
      if (used < best) { best = used; burst = *nth / (64.0 / 48000) * 100; } }
    check(best < 10, "it uses under 10% of one core", best);
    check(burst < 25, "and its busiest 64-sample blocks take under a quarter of the time they have", burst);
    std::printf("%d checks, %d failed\n", checks, failures); return failures != 0;
}
