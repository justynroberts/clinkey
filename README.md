# Clinkey

Names the musical key of whatever is playing through it, in very large letters, with the runners-up and how sure it is
of each. An effect plug-in (VST3, Audio Unit, standalone) that leaves the sound untouched. By Fintonlabs.

## Get it

The [Audio by Fintonlabs](https://github.com/justynroberts/audio-by-fintonlabs) app installs it on Mac and Windows and keeps
it up to date. There is also a [disk image for Mac](https://github.com/justynroberts/clinkey/releases/latest) and a
[zip for Windows](https://github.com/justynroberts/audio-by-fintonlabs/releases/latest/download/Clinkey-Windows.zip).

## Using it

Put it on a track or the master and play. After about two seconds of sound it names a key.

- **The percentage** is that key's share of the confidence among all 24 keys. It is not a probability of being right.
- **Relative major / minor** is always shown under the answer: the key with the same notes, and its share. If the answer
  is A minor and the tune feels major, it is C major.
- **Or it could be** lists the next five, with how each relates to the answer. The key with the same notes and the keys
  one step round the circle of fifths are the usual runners-up.
- **Memory** is how far back it listens: Quick (8 s) follows key changes, Patient (2 min) is the default, Whole song never
  forgets. A shorter memory changes its mind more often.
- **Freeze** keeps the answer while the music carries on. **Reset** forgets everything heard so far.

**Loops.** While the host plays, the first bar of every eight counts for much more than the rest, counted from where the
sound began. A loop's home chord is nearly always the one it starts on, and the same chords in another order are another
key (E minor, C, G, D against G, D, E minor, C).

It finds the loop's start by itself when the host gives it away: from the loop brace when that is on, and from wherever
the song position lands when it jumps back. Nothing heard is thrown away when that happens; only the bar that counts as
first moves. Hosts do not tell a plug-in about a Session clip's own loop, though, so for a clip launched while the song is
already running, press Reset just before the clip comes round, or stop and launch it from a standstill.

It assumes concert pitch (A = 440 Hz) and copes with a quarter of a semitone either way.

## Build and test

```sh
cmake -B build                       # fetches JUCE 8.0.9, or pass -DCLINKEY_JUCE_PATH=<checkout>
cmake --build build -j6
ctest --test-dir build --output-on-failure
```

Add `-DCLINKEY_INSTALL=ON` to copy the plug-ins to `~/Library/Audio/Plug-Ins` after each build.

## Licence

MIT. Built with [JUCE](https://juce.com), which has its own licence. The typeface is Kanit, under the SIL Open Font
Licence (`assets/OFL-Kanit.txt`).
