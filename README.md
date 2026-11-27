# Capas

Capas is a looper for kids on the M-VAVE FM-1, built on [Jambox FM-1](https://github.com/RayDNoper/fm1-jambox).
A song is four layers over a loop of 32 steps (two bars): drums, bass, chords and melody. You record them one at
a time while the loop plays, or put the notes in step by step, and change how each one sounds with the knobs.
There are five songs, each with five parts (A to E), and everything is kept on the FM-1 as you go.

![A song: drums, bass, chords and melody over two bars](docs/img/capas-song.png) ![The settings page: how the bass plays](docs/img/capas-settings.png)

The FM-1 starts on Capas's page. HOME goes to Jambox's pages (its chord harp, rhythms and sequencer, described
in [Jambox's README](https://github.com/RayDNoper/fm1-jambox#readme)); HOME held comes back.

## Installing

With the FM-1 plugged in over USB, in Chrome or Edge, from [Capas's site](https://ceritium.github.io/fm1-capas/):

- the [installer](https://ceritium.github.io/fm1-capas/install/) writes the latest Capas, or
- the [firmware switcher](https://ceritium.github.io/fm1-capas/switch/) keeps several firmwares in the browser
  (Capas, and any `.fwsc` you add, such as Jambox or M-VAVE's own) and installs whichever you pick.

You can also try it first in the [emulator](https://ceritium.github.io/fm1-capas/emu/), or build it yourself (see
below) and install `build/omni-X.Y.fwsc` with `python3 tools/fm1_install.py build/omni-X.Y.fwsc`.

Installing is at your own risk, though it's hard to get stuck: an FM-1 that keeps crashing starts in a safe mode,
and the installer can put the stock firmware back.

## Playing

| | |
|---|---|
| PLAY | The loop, on and off. |
| REC | Record into the layer chosen, as the loop goes round (stopped: it waits for your first note, and the loop starts with it). Each time round that adds something is one undo. |
| Black keys | The drums (kick, snare, hi-hat, claves, cymbal), or on the chords layer the chords C, F, G, Am and Dm. |
| White keys | The bass and the melody, in C major. |
| OCT− / OCT+ | Edit step by step: the first press starts editing (as SEQ does), then they move the cursor, and repeat while held; so does ALGORITHM. A key puts its note or drum at the cursor, and held while the cursor moves it makes the note longer. SEQ leaves. |
| EDIT | Undo; held, clears the layer. |
| SELECT | The song's tempo (Jambox's own is kept apart). |
| PRESET | The song, 1 to 5. Hold SAVE while turning it to copy this song to another: the screen says whether that one is empty, and letting SAVE go copies it. |
| GLO | The song's next part (A to E), no further than the first empty one: at once when stopped, from the loop's top while it plays (GLO blinks meanwhile; asked again, at once). GLO + a black key picks that part. GLO is lit on B to E. SAVE + GLO copies this part into the first empty one; GLO + EDIT clears it (EDIT undoes). |
| ARP | The chords as an arpeggio, a note a step: up, down, up and down, off. |
| ARP held + a black key | An effect while you hold it: stutter (two steps over and over), under water (a low pass), slow (steps twice as long), echo (everything into the reverb), no drums. |

### The knobs

FX, SEL, ENV and LFO pick what the four knobs do; the button of the page in use is lit.

| | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| FX: the layer | Layer (drums, bass, chords, melody) | Its level | Its sound (drum kits, bass sounds, 64 built-in sounds) | Reverb |
| SEL: how the layer plays | Octave (the drums: tuning in semitones) | Brightness | Length: shorter dies away while held, longer rings on after | Echo |
| ENV: the levels | Drums | Bass | Chords | Melody |
| LFO: the song | Tempo | Swing | Key (all but the drums) | En orden: the parts that hold something take turns, a time round each |

Each song keeps its layers, sounds, levels, settings and tempo.

## Building and testing

The toolchain is X0X's and Jambox's (see [BUILDING.md](BUILDING.md)):

```
tests/run_tests.sh                  # the instrument, the platform pieces, the app in a simulator
./build.sh --release X.Y            # build/omni-X.Y.fwsc
```

Releases come from a tag: `./release.sh X.Y.Z`, then GitHub builds, publishes and deploys the site (see
[BUILDING.md](BUILDING.md) and [CHANGELOG.md](CHANGELOG.md)).

`build/host/omni_host SCRIPT OUTDIR` runs the whole app on a computer from a script, with audio and screenshots
coming out; Capas's are `tests/scenarios/loop_*.omni`. `web/emu/build.sh` builds the same code for the browser.

## Credits

Capas is built on [Jambox FM-1](https://github.com/RayDNoper/fm1-jambox): it adds the loop page and 64
built-in sounds, and the rest is Jambox's.

Jambox FM-1 is inspired by and forked from [FoMni-1](https://github.com/charlesvestal/fm1-fomni),
and most of it is FoMni-1's. This fork adds a
reggae rhythm, chord sets, scales on the strum plate, a dark screen, a chord sequence, a melody generator, DX7 voices from a bank, an editor for chord sets, rhythms and those and
a firmware switcher. The DX7 voices follow msfa, the engine of
[Dexed](https://github.com/asb2m10/dexed).

The rhythms, waves, drum sounds and envelope shapes come from
[Chordian](https://github.com/Jan125/pb.chordian), Jan125's OM-84 emulator (CC0). The platform
(hardware layer, USB, update loader, storage, installer) is
[Felucca](https://github.com/hugelton/Felucca)'s by Leo Kuroshita (Hügelton Instruments), by way of
[X0X](https://github.com/charlesvestal/fm1-x0x). GPL-3.0-only; see [LICENSING.md](LICENSING.md).

Omnichord is a trademark of Suzuki. Capas and Jambox aren't affiliated with or endorsed by Suzuki, M-VAVE or
Hügelton Instruments.
