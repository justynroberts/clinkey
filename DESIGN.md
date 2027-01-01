# Design

- **The one recognisable idea:** the answer floods. One tile takes the colour of the key it names, with the key's letter
  about 200 px tall in it. Every key has its own colour: one step round the circle of fifths is one 30 degree step round
  the colour wheel (C is yellow at 90 degrees), so keys that share most of their notes look alike. A minor key takes the
  hue of the major key with the same notes, dark with light ink; a major key is bright with dark ink.
- **Palette:** ground `#131211`, raised `#232120`, hairline `#45413d`, text `#f4f1ea`, quiet text `#aaa59c`, ink on bright
  tiles `#141312`. Key colours are worked out in OKLCH so all twelve are equally light: major 0.84 lightness, 0.13 chroma;
  minor 0.36 lightness, 0.085 chroma. No gradients; colour only ever means a key.
- **Typeface:** Kanit (SIL OFL, in `assets/` with its licence): Black for the letter and the percentage, SemiBold and
  Regular for the rest. Nothing under 14 px at the design size. Sharp and flat signs are drawn as shapes, since the
  typeface has none.
- **Layout:** one fixed 960 x 540 panel, scaled as a whole from 70% to 200%. A header (name, Memory, Freeze, Reset, the `i`
  button), the answer tile on the left (verdict in words, share of confidence, letter, major or minor, its relative minor or major, the twelve notes),
  and five runners-up on the right, each with its share, a bar in its own colour and how it relates to the answer.
- **Voice:** the verdict is said plainly and a little cheekily: "No doubt about it", "Pretty sure", "Probably", "Could go
  either way", "Your guess is as good as mine".
- **Motion:** the tile's colour and the bars ease for about a fifth of a second when the answer changes; with the system's
  reduce-motion setting they jump. Nothing loops.
- "Made by FintonLabs" is behind the `i` button, top right.
- Differs from Topline and Headcase (Obsidian Depth, teal), KickAss (Charcoal Studio), Tenet (peat, mono type) and
  ChordBlueprint (cyanotype paper): this is the only one where most of the window is a single flat colour that changes.
