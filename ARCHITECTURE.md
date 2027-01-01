# Architecture

- `core/Engine.h` is all of the listening, header-only, no JUCE. `plugin/` wraps it. `tests/` covers both without a DAW.
- The sound passes through untouched: `Engine::process()` takes const pointers and never allocates (`prepare()` does).
- How a key is chosen: mono mix, low-pass, thinned to about 11 kHz; eight times a second a tuned filter per semitone
  (C2 to B6, longer for low notes) measures the last half second or less; overtones a fifth and a third up are
  subtracted; only notes louder than both neighbours count; they fold into twelve pitch classes, added to a total that
  fades at the Memory setting. The total is correlated with the Krumhansl-Kessler major and minor shapes for all 24 keys.
  A total that is too even (noise) scales every score down.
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
