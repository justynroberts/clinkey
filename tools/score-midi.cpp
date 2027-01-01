// MIT License - Copyright (c) fintonlabs.com
// Scores the engine on MIDI clips whose file names say their key ("3 Eminor.mid", "12 Dsharp major.mid", "26 Bflatminor riff.mid").
// Each clip is played as a loop with a plain tone, as a host would loop it, and the answer is compared with the name.
//   clang++ -std=c++17 -O2 -Icore -Itests tools/score-midi.cpp -o /tmp/score && /tmp/score <folder> [<folder> ...]
// The clips are not part of this repository: point it at your own.
#include "Engine.h"
#include "Song.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
using namespace clinkey;

struct Note { double start, length; int pitch; };
struct Clip { std::vector<Note> notes; double bpm = 120, quarters = 0; };

static bool readMidi(const std::filesystem::path& path, Clip& clip) {
    std::ifstream in(path, std::ios::binary); std::vector<unsigned char> d((std::istreambuf_iterator<char>(in)), {});
    if (d.size() < 22 || d[0] != 'M' || d[1] != 'T' || d[2] != 'h' || d[3] != 'd') return false;
    const int division = (d[12] << 8) | d[13]; if (division <= 0 || (division & 0x8000)) return false;
    size_t at = 14; double end = 0;
    while (at + 8 <= d.size()) {
        const bool track = d[at] == 'M' && d[at + 1] == 'T' && d[at + 2] == 'r' && d[at + 3] == 'k';
        const size_t size = ((size_t) d[at + 4] << 24) | ((size_t) d[at + 5] << 16) | ((size_t) d[at + 6] << 8) | d[at + 7]; at += 8;
        const size_t stop = std::min(d.size(), at + size);
        if (track) {
            long tick = 0; int status = 0; double on[16][128]; for (auto& c : on) for (auto& v : c) v = -1;
            auto number = [&] { long v = 0; while (at < stop) { const int b = d[at++]; v = (v << 7) | (b & 0x7f); if (!(b & 0x80)) break; } return v; };
            while (at < stop) {
                tick += number(); if (at >= stop) break;
                int b = d[at]; if (b & 0x80) { status = b; ++at; }
                const double now = (double) tick / division; const int kind = status & 0xf0, ch = status & 0x0f;
                if (status == 0xff) { const int type = d[at++]; const long len = number();
                    if (type == 0x51 && len == 3 && clip.notes.empty()) clip.bpm = 60000000.0 / ((d[at] << 16) | (d[at + 1] << 8) | d[at + 2]);
                    at += (size_t) len; status = 0; }
                else if (status == 0xf0 || status == 0xf7) { at += (size_t) number(); status = 0; }
                else if (kind == 0x90 || kind == 0x80) { const int p = d[at] & 0x7f, v = d[at + 1]; at += 2;
                    if (on[ch][p] >= 0) { clip.notes.push_back({ on[ch][p], now - on[ch][p], p }); on[ch][p] = -1; end = std::max(end, now); }
                    if (kind == 0x90 && v > 0 && ch != 9) on[ch][p] = now; }
                else at += (kind == 0xc0 || kind == 0xd0) ? 1 : 2;
            }
        }
        at = stop;
    }
    clip.quarters = std::max(4.0, std::ceil(end / 4.0 - 1e-6) * 4.0);       // a loop is a whole number of bars
    return !clip.notes.empty();
}

// The key a file name claims, or -1.
static int labelled(std::string name) {
    for (auto& c : name) c = (char) std::tolower((unsigned char) c);
    size_t i = 0; while (i < name.size() && (std::isdigit((unsigned char) name[i]) || name[i] == ' ' || name[i] == '-' || name[i] == '_')) ++i;
    if (i >= name.size() || name[i] < 'a' || name[i] > 'g') return -1;
    const int base[7] = { 9, 11, 0, 2, 4, 5, 7 }; int note = base[name[i] - 'a']; ++i;
    auto has = [&](const char* w) { const size_t n = std::char_traits<char>::length(w); if (name.compare(i, n, w) == 0) { i += n; return true; } return false; };
    while (has(" ")) {}
    if (has("sharp") || has("#")) ++note; else if (has("flat")) --note; else if (i < name.size() && name[i] == 'b' && name.compare(i, 2, "b ") != 0 && name.find("m", i + 1) != std::string::npos && name[i + 1] != 'a') { --note; ++i; }
    while (has(" ") || has("_") || has("-")) {}
    const bool minor = has("minor") || has("min"); if (!minor && !has("major") && !has("maj")) return -1;
    return (minor ? kNotes : 0) + (note + kNotes) % kNotes;
}
static std::string named(int key) { const auto n = keyName(key); return std::string(1, n.letter) + (n.accidental > 0 ? "#" : n.accidental < 0 ? "b" : "") + (isMinor(key) ? "m" : ""); }

int main(int argc, char** argv) {
    const double rate = 22050, seconds = 40; int files = 0, right = 0, relative = 0, fifth = 0, parallel = 0; const bool quiet = argc > 1 && std::string(argv[1]) == "-q";
    for (int a = quiet ? 2 : 1; a < argc; ++a) {
        std::vector<std::filesystem::path> paths;
        for (const auto& f : std::filesystem::recursive_directory_iterator(argv[a])) if (f.path().extension() == ".mid") paths.push_back(f.path());
        std::sort(paths.begin(), paths.end());
        for (const auto& path : paths) {
            const int want = labelled(path.stem().string()); Clip clip; if (want < 0 || !readMidi(path, clip)) continue;
            std::vector<float> sound((size_t) (seconds * rate), 0.0f); const double perQuarter = 60.0 / clip.bpm;
            for (double from = 0; from * perQuarter < seconds; from += clip.quarters)
                for (const auto& n : clip.notes) song::addNote(sound, rate, (from + n.start) * perQuarter, std::max(0.05, n.length * perQuarter), n.pitch, 0.1f);
            Engine e; e.prepare(rate); Transport t; t.playing = true; t.bpm = clip.bpm; int first = -1;
            for (size_t done = 0; done < sound.size(); done += 256) { t.beat = (double) done / rate / perQuarter;
                e.process(sound.data() + done, sound.data() + done, (int) std::min<size_t>(256, sound.size() - done), {}, t);
                if (first < 0 && e.heardSeconds() > 3) first = rank(e.scores())[0].key; }
            const auto r = rank(e.scores()); const int got = r[0].key; ++files;
            const auto how = relation(want, got); const char* note = got == want ? "" : how == Relation::relative ? "  <- relative" : how == Relation::parallel ? "  <- parallel"
                : how == Relation::fifthUp || how == Relation::fifthDown ? "  <- a fifth away" : "  <- WRONG";
            right += got == want; relative += how == Relation::relative; parallel += how == Relation::parallel; fifth += how == Relation::fifthUp || how == Relation::fifthDown;
            if (!quiet || got != want) std::printf("%-44.44s %-4s heard %-4s %3.0f%%, then %-4s %3.0f%% (after 3 s: %s)%s\n", path.filename().string().c_str(), named(want).c_str(), named(got).c_str(), r[0].confidence * 100,
                        named(r[1].key).c_str(), r[1].confidence * 100, named(first).c_str(), note);
        }
    }
    std::printf("%d clips: %d right (%.0f%%), %d relative, %d a fifth away, %d parallel, %d other\n", files, right, files ? 100.0 * right / files : 0, relative, fifth, parallel, files - right - relative - fifth - parallel);
    return 0;
}
