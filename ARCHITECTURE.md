# Architecture

- `core/Engine.h` is all of the listening, header-only, no JUCE. `plugin/` wraps it. `tests/` covers both without a DAW.
- The sound passes through untouched: `Engine::process()` takes const pointers and never allocates (`prepare()` does).
- How a key is chosen: mono mix, low-pass, thinned to about 11 kHz; eight times a second a tuned filter per semitone
  (C2 to B6, longer for low notes) measures the last half second or less; overtones a fifth and a third up are
  subtracted; only notes louder than both neighbours count; they fold into twelve pitch classes, added to a total that
  fades at the Memory setting. The total is correlated with the Krumhansl-Kessler major and minor shapes for all 24 keys.
  A total that is too even (noise) scales every score down.
- While the host plays, the first bar of every eight (counted from the first sound after Reset, after the host starts or
  after a second of silence) is weighted 8 times and the fifth 3 times. Note counts alone cannot tell a key from the key
  with the same notes, and sequences with borrowed chords have no key by note count: the loop's first chord settles both.
  The count restarts from the host's loop brace when it is on, and from wherever the song position lands after a jump.
  `kFirstBar` and `kFifthBar` were set with `tools/score-midi.cpp` on key-labelled chord clips (85 clips: 30 right
  unweighted, 66 weighted; the packs are not in this repository).
- The measuring is the only heavy work. It is split into twelve lots of equal cost, done twelve thinned samples apart, so no
  single block carries it (2% of a 64-sample block, from 26% when it was done at once).
- `clinkey::rank()` turns the 24 scores into shares of confidence (a softmax, adding up to 1). The window and the tests
  both call it. It is a share among the keys, not a probability of being right.
- Results leave the audio thread as single atomic values (`scores()`, `note()`, `heardSeconds()`, `sounding()`). Reset is a
  flag the audio thread acts on at its next block.
- The window (`Content::refresh`) runs 30 times a second. It shows each share averaged over about three seconds, and the
  answer only gives way to a key that has led for three seconds running or leads by 20 points: on real music the raw shares
  swing bar by bar (a song in A leans to E whenever the E chord plays). It repaints only when something shown has changed.
- Keys are numbered 0 to 11 for C major up to B major and 12 to 23 for C minor up to B minor.
- Parameter IDs (`memory`, `freeze`), the order of the Memory choices, `PLUGIN_CODE` (`Clky`), the maker code and the
  bundle ID never change.
- `<plugin tests> --snapshots <folder>` writes pictures of the window in every state.
