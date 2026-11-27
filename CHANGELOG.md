# Changelog

What changes in each release of Capas. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and versions are X.Y.Z as in [Semantic Versioning](https://semver.org/), each number at most 99 (the FM-1 shows the
version as its identity, FM-1_8XXYYZZ). `./release.sh X.Y.Z` turns *Unreleased* into the release.

## [Unreleased]

## [0.2.0] - 2026-11-27

The first release. Capas is a looper for kids, built on Jambox FM-1 0.8.1, whose pages are still there under HOME.

### Added

- A song is four layers over a loop of 32 steps: drums, bass, chords and melody, each on the keys that suit it.
- REC records into the layer as the loop goes round, each time round one undo (EDIT; held, clears the layer).
  Stopped, REC waits for the first note, and the loop starts with it.
- Step editing: OCT− / OCT+ (or ALGORITHM) move a cursor, a key puts its note or drum there, held to stretch it.
- Five songs of five parts (A to E). GLO goes to the next part, GLO + a black key picks one, from the loop's top
  while it plays; SAVE + GLO copies a part into the first empty one, GLO + EDIT clears it. "En orden" plays the
  parts that hold something by turns.
- Knob pages on FX, SEL, ENV and LFO: the layer and its sound, how it plays (octave, brightness, length, echo), the
  levels, and the song (tempo, swing, key, parts in order). Each song keeps its own.
- ARP: the chords as an arpeggio. Held with a black key: stutter, under water, slow, echo, no drums.
- 64 built-in sounds for the chords and the melody.
- Capas's name and version at boot.

[Unreleased]: https://github.com/ceritium/fm1-capas/compare/v0.2.0...HEAD
[0.2.0]: https://github.com/ceritium/fm1-capas/releases/tag/v0.2.0
