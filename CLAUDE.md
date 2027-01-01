# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Clinkey is a JUCE 8 audio plug-in (VST3, AU, standalone) by Fintonlabs that names the musical key of the audio passing
through it. Load the `vst-plugin` skill before changing it, and `uncodixfy` plus `house-style` before touching the window.
Read `ARCHITECTURE.md` (how a key is chosen, threading) and `DESIGN.md` (the look) first.

## Commands

```sh
# Engine only, no JUCE, seconds: do detection work here first
clang++ -std=c++17 -O2 -Icore tests/engine_tests.cpp -o /tmp/et && /tmp/et

# Everything (the first build compiles JUCE and takes minutes: run it in the background)
cmake -B build -DCLINKEY_JUCE_PATH=$HOME/work/vst-2026/chordblueprint/external/JUCE   # omit the path to fetch JUCE 8.0.9
cmake --build build -j8
ctest --test-dir build --output-on-failure        # two tests: engine, plugin
ctest --test-dir build -R engine                  # one of them

# Pictures of the real window in every state: look at them after any change to Editor.cpp
build/clinkey_plugin_tests_artefacts/Release/clinkey_plugin_tests --snapshots <folder>

# Score the engine on key-labelled MIDI clips ("3 Eminor.mid"). The user's packs are in ~/Music/midi: never commit them
clang++ -std=c++17 -O2 -Icore -Itests tools/score-midi.cpp -o /tmp/score && /tmp/score -q ~/Music/midi/"DMS Epic Chords MIDI Vol 2"

# Install to ~/Library/Audio/Plug-Ins after each build, then load it as hosts do
cmake -B build -DCLINKEY_INSTALL=ON && cmake --build build -j8
~/.claude/skills/vst-plugin/reference/validate-mac.sh build/Clinkey_artefacts/Release/VST3/Clinkey.vst3 aufx Clky Fntl
```

## Things that are easy to get wrong

- `core/Engine.h` must stay free of JUCE and must not allocate in `process()`. The audio is read, never written.
- The window and the tests both get confidences from `clinkey::rank()`. Do not compute them anywhere else.
- `tests/Song.h` makes the test music. Its chord sequences were chosen to be unambiguous; a sequence such as
  i-VI-III-VII uses the same four chords as its relative major and cannot be told apart by note content.
- `tests/Song.h` music is synthetic, and the labelled clips are MIDI played with a plain tone. Neither is a real record:
  say so when reporting accuracy. Tune `kFirstBar`, `kFifthBar`, `kOvertone`, `kUneven`, the `sharpness` in `rank()` or the
  key shapes on one pack and check on another.
- Sample-pack labels name the chord a loop starts on. Clips whose first chord is not the labelled key cannot be got right.
- Never change `PLUGIN_CODE` (`Clky`), the maker code `Fntl`, the bundle ID, the parameter IDs or the order of
  `kMemoryNames`. Add to the end.
- Ableton keeps the old copy of a plug-in until it is quit and reopened.
