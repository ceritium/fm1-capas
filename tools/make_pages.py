#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Make the Capas site for GitHub Pages (https://ceritium.github.io/fm1-capas/):

  index.html                    what Capas is, how it plays, and the ways in: try, install, download, source
  img/                          screenshots (docs/img)
  emu/                          Capas in the browser (build/emu, from web/emu/build.sh)
  install/index.html            the web installer (web/omni_installer.html, with fm1pkg.js, fm1ota.js and
                                the package's metadata inlined; Chrome or Edge, Web MIDI)
  editor/index.html             Jambox's editor of chord sets, rhythms and FM sounds (web/omni_editor.html, with fomni_ed.js inlined; it talks
                                to the FM-1 over Web MIDI, or to emu/ in another tab)
  switch/                       the firmware switcher (web/omni_switch.html: several packages kept in the browser,
                                any of them installed; with switch_sw.js it works off line, as an app on a phone)
  firmware/omni-VERSION.fwsc    the package the installer writes; also the download

  tools/make_pages.py build/omni-0.1-beta.fwsc 0.1-beta OUT_DIR

The package must be a release build (./build.sh --release X.Y): its identity, FM-1_8XXYYZZ, is what
the installer checks the download against and what the FM-1 reports after the install."""
import hashlib
import html
import json
import re
import shutil
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(SRC / "web"))
from make_site import product_of, strip_module  # noqa: E402  (Felucca's: the package format)

REPO = "https://github.com/ceritium/fm1-capas"

LANDING = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Capas</title>
<meta name="description" content="A looper for kids on the M-VAVE FM-1: drums, bass, chords and melody, a layer at a time, over a loop of two bars.">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Barlow:wght@400;600&family=Barlow+Semi+Condensed:wght@600;700&display=swap">
<style>
:root { --ground: #faf4e8; --ink: #48392f; --muted: #8a7764; --rule: #e6dccb; --accent: #e0683a; --teal: #26a69a; --card: #fffaf1; color-scheme: light; }
@media (prefers-color-scheme: dark) {
  :root:not([data-theme="light"]) { --ground: #1c1814; --ink: #f2e8d8; --muted: #b3a28e; --rule: #3a322a; --accent: #f28a5a; --teal: #4cc3b6; --card: #26201b; color-scheme: dark; }
}
:root[data-theme="dark"] { --ground: #1c1814; --ink: #f2e8d8; --muted: #b3a28e; --rule: #3a322a; --accent: #f28a5a; --teal: #4cc3b6; --card: #26201b; color-scheme: dark; }
body { background: var(--ground); color: var(--ink); margin: 0; padding-inline: 16px; padding-block: 48px 64px;
       font: 400 17px/1.6 "Barlow", "Helvetica Neue", Arial, sans-serif; }
main { max-width: 42rem; margin: 0 auto; }
h1 { font: 700 3rem/1 "Barlow Semi Condensed", "Barlow", sans-serif; margin: 0 0 .5rem; color: var(--accent); }
h2 { font: 700 1.4rem "Barlow Semi Condensed", "Barlow", sans-serif; margin: 2.2rem 0 .6rem; }
.lede { font-size: 1.15rem; margin: 0 0 1.6rem; max-width: 36rem; }
.shots { display: grid; grid-template-columns: repeat(auto-fit, minmax(150px, 1fr)); gap: 12px; margin: 0 0 1.8rem; }
.shots img { width: 100%; height: auto; border-radius: 14px; image-rendering: pixelated; box-shadow: 0 1px 0 var(--rule), 0 6px 18px rgba(72, 57, 47, .12); }
.status { border: 1px solid var(--rule); background: var(--card); border-radius: 14px; padding: 12px 16px; margin: 0 0 1.6rem; }
.ways { display: grid; gap: 12px; margin: 0 0 1rem; }
.ways a { display: block; text-decoration: none; color: var(--ink); background: var(--card); border: 1px solid var(--rule);
          border-radius: 14px; padding: 14px 18px; }
.ways a:hover, .ways a:focus-visible { border-color: var(--accent); outline: none; }
.ways strong { font: 600 1.25rem "Barlow Semi Condensed", "Barlow", sans-serif; color: var(--accent); display: block; }
.ways span { color: var(--muted); font-size: .95rem; }
table { border-collapse: collapse; width: 100%; font-size: .95rem; }
td { border-top: 1px solid var(--rule); padding: 8px 10px 8px 0; vertical-align: top; }
td:first-child { font-weight: 600; white-space: nowrap; color: var(--teal); }
p.small { color: var(--muted); font-size: .9rem; }
a { color: var(--accent); }
code { font-size: .9em; }
ul.pages { padding-left: 1.2rem; margin: 0 0 1rem; }
ul.pages li { margin: 0 0 .4rem; }
ul.pages b { color: var(--teal); }
</style>
</head>
<body>
<main>
<h1>Capas</h1>
<p class="lede">A looper for kids on the M-VAVE FM-1. A song is four layers over a loop of 32 steps (two bars):
drums, bass, chords and melody. Record them one at a time while the loop plays, or put the notes in step by step,
and change how each one sounds with the knobs. There are five songs, each with five parts (A to E), kept on the FM-1 as you go.</p>
<div class="shots">
  <img src="img/capas-song.png" width="240" height="240" alt="Capas's screen: a song's drums, bass, chords and melody over two bars">
  <img src="img/capas-settings.png" width="240" height="240" alt="Capas's settings page: how the bass plays">
</div>
<div class="status"><strong>Version __VERSION__.</strong> Not yet tried much on a real FM-1. It installs and
uninstalls the way Felucca and X0X do, and the installer can put M-VAVE's own firmware back. Installing is at your own risk.</div>
<nav class="ways" aria-label="Get Capas">
  <a href="emu/"><strong>Try it in the browser</strong><span>The same code the FM-1 runs, with sound; no FM-1 needed.</span></a>
  <a href="install/"><strong>Install</strong><span>From Chrome or Edge, with the FM-1 connected by USB. Nothing to install on the computer.</span></a>
  <a href="switch/"><strong>Firmware switcher</strong><span>Keep several FM-1 firmwares on a phone or laptop and write any of them over USB. It works without a network once opened.</span></a>
  <a href="firmware/__PKG__"><strong>Download __PKG__</strong><span>For the command-line installer: <code>python3 tools/fm1_install.py __PKG__</code></span></a>
  <a href="__REPO__"><strong>Source</strong><span>GitHub, GPL-3.0. Built on Jambox FM-1, FoMni-1 and Felucca; sounds and rhythms from Jan125's Chordian.</span></a>
</nav>

<h2>Playing</h2>
<table>
<tr><td>KNOB 1</td><td>The layer the keys play: drums, bass, chords or melody (on the FX page, as it starts).</td></tr>
<tr><td>Black keys</td><td>The drums (kick, snare, hi-hat, claves, cymbal), or on the chords layer the chords C, F, G, Am and Dm.</td></tr>
<tr><td>White keys</td><td>The bass and the melody, in C major.</td></tr>
<tr><td>PLAY</td><td>The loop, on and off.</td></tr>
<tr><td>REC</td><td>Record into the layer as the loop goes round (stopped: it waits for your first note, and the loop starts with it). Each time round that adds something is one undo.</td></tr>
<tr><td>EDIT</td><td>Undo; held, clears the layer.</td></tr>
<tr><td>OCT− · OCT+</td><td>Edit step by step: the first press starts editing, then they move the cursor (and repeat while held); so does ALGORITHM. A key puts its note or drum at the cursor, and held while the cursor moves it makes the note longer. SEQ leaves.</td></tr>
<tr><td>SELECT</td><td>The song's tempo.</td></tr>
<tr><td>PRESETS</td><td>The song, 1 to 5. Hold SAVE while turning it to copy this song to another.</td></tr>
<tr><td>GLO</td><td>The song's next part (A to E): at once when stopped, from the loop's top while it plays (GLO blinks meanwhile; asked again, at once). It goes no further than the first empty part. GLO + a black key picks that part. SAVE + GLO copies this part into the first empty one; GLO + EDIT clears it (EDIT undoes).</td></tr>
<tr><td>ARP</td><td>The chords as an arpeggio, a note a step: up, down, up and down, off. Held with a black key, an effect while you hold it: stutter, under water, slow, echo, no drums.</td></tr>
<tr><td>HOME</td><td>Jambox FM-1's pages: its chord harp, rhythms and sequencer. HOME held comes back.</td></tr>
</table>

<h2>The knobs</h2>
<p>FX, SEL, ENV and LFO pick what KNOB 1–4 do; the button of the page in use is lit. Each song keeps its layers, sounds, levels, settings and tempo.</p>
<ul class="pages">
  <li><b>FX: the layer.</b> Layer, its level, its sound (drum kits, bass sounds, 64 built-in sounds), reverb.</li>
  <li><b>SEL: how the layer plays.</b> Octave (the drums: tuning), brightness, length (shorter dies away while held, longer rings on after), echo.</li>
  <li><b>ENV: the levels.</b> Drums, bass, chords, melody.</li>
  <li><b>LFO: the song.</b> Tempo, swing, key (all but the drums), and En orden: the parts that hold something take turns by themselves, a time round each.</li>
</ul>

<h2>Jambox FM-1's pages</h2>
<p>Under HOME, everything of <a href="https://github.com/RayDNoper/fm1-jambox">Jambox FM-1</a> is there: the chord
harp, its rhythms, chord sequence and setup. Its <a href="editor/">editor</a> works with them (chord sets, rhythms of
your own and DX7 sounds for the harp), over USB or with the emulator; Capas's songs aren't in it.</p>

<p class="small">To go back to the official
firmware, use the installer's "Back to the stock firmware", or M-VAVE's updater, M-UPGRADE, from
<a href="https://www.m-vave.com/download">m-vave.com/download</a>. Omnichord is a trademark of Suzuki; M-VAVE and FM-1 are
trademarks of their owners. Capas is not affiliated with any of them.</p>
<p class="small">Capas is built on <a href="https://github.com/RayDNoper/fm1-jambox">Jambox FM-1</a>, which is
inspired by and forked from <a href="https://github.com/charlesvestal/fm1-fomni">FoMni-1</a>. The rhythms, waves and
drum sounds come from <a href="https://github.com/Jan125/pb.chordian">Chordian</a>, Jan125's OM-84 emulator (CC0); the
platform is <a href="https://github.com/hugelton/Felucca">Felucca</a>'s by Leo Kuroshita (Hügelton Instruments), by way
of <a href="https://github.com/charlesvestal/fm1-x0x">X0X</a>.</p>
</main>
</body>
</html>
"""


def switcher(out, lib, meta, raw):
    """switch/: the page, its service worker (a cache named after what it holds), the app manifest and icons"""
    from PIL import Image, ImageDraw, ImageFont
    page = (SRC / "web" / "omni_switch.html").read_text(encoding="utf-8")
    for mark in ("/*LIB*/", "/*META*/"):
        if page.count(mark) != 1:
            raise SystemExit(f"omni_switch.html must contain {mark} once")
    page = page.replace("/*LIB*/", lib).replace("/*META*/", meta)
    pkg = json.loads(meta)["pkg"]
    keep = ["./", "manifest.webmanifest", "icon-192.png", "icon-512.png", pkg]
    ver = hashlib.sha256(page.encode() + raw).hexdigest()[:12]
    sw = (SRC / "web" / "switch_sw.js").read_text(encoding="utf-8")
    d = out / "switch"
    (d / "index.html").write_text(page, encoding="utf-8")
    (d / "sw.js").write_text(sw.replace("/*VER*/", ver).replace("/*KEEP*/", json.dumps(keep)), encoding="utf-8")
    (d / "manifest.webmanifest").write_text(json.dumps({
        "name": "FM-1 firmware switcher", "short_name": "FM-1 switch", "start_url": "./", "scope": "./",
        "display": "standalone", "background_color": "#1c1816", "theme_color": "#1c1816",
        "icons": [{"src": f"icon-{n}.png", "sizes": f"{n}x{n}", "type": "image/png", "purpose": "any maskable"}
                  for n in (192, 512)]}, indent=1), encoding="utf-8")
    font = ImageFont.truetype(str(SRC / "assets" / "fonts" / "BarlowSemiCondensed-Bold.ttf"), 200)
    icon = Image.new("RGB", (512, 512), (224, 104, 58))
    draw = ImageDraw.Draw(icon)
    box = draw.textbbox((0, 0), "FM-1", font=font)
    draw.text(((512 - box[2] - box[0]) / 2, (512 - box[3] - box[1]) / 2), "FM-1", font=font, fill=(250, 244, 232))
    icon.save(d / "icon-512.png")
    icon.resize((192, 192), Image.LANCZOS).save(d / "icon-192.png")


def main(pkg, version, out):
    pkg, out = Path(pkg), Path(out)
    raw = pkg.read_bytes()
    product = product_of(raw)
    if not re.fullmatch(r"FM-1_8\d{6}", product):
        raise SystemExit(f"{pkg}: identity {product!r}: make a release build (./build.sh --release X.Y)")
    if b"FELUCCA-LOADER-1" not in raw:
        raise SystemExit(f"{pkg}: no update loader in it")
    name = f"omni-{re.sub(r'[^A-Za-z0-9.-]', '-', version)}.fwsc"
    if out.exists():
        shutil.rmtree(out)
    for d in ("install", "firmware", "editor", "switch"):
        (out / d).mkdir(parents=True)
    shutil.copy(pkg, out / "firmware" / name)
    page = (SRC / "web" / "omni_installer.html").read_text(encoding="utf-8")
    lib = strip_module((SRC / "web" / "fm1pkg.js").read_text(encoding="utf-8")) + "\n" + \
        strip_module((SRC / "web" / "fm1ota.js").read_text(encoding="utf-8"))
    meta = json.dumps({"version": version, "product": product, "pkg": "../firmware/" + name})
    for mark in ("/*LIB*/", "/*META*/"):
        if page.count(mark) != 1:
            raise SystemExit(f"omni_installer.html must contain {mark} once")
    (out / "install" / "index.html").write_text(page.replace("/*LIB*/", lib).replace("/*META*/", meta), encoding="utf-8")
    switcher(out, lib, meta, raw)
    page = (SRC / "web" / "omni_editor.html").read_text(encoding="utf-8")
    if page.count("/*LIB*/") != 1:
        raise SystemExit("omni_editor.html must contain /*LIB*/ once")
    (out / "editor" / "index.html").write_text(
        page.replace("/*LIB*/", strip_module((SRC / "web" / "fomni_ed.js").read_text(encoding="utf-8"))), encoding="utf-8")
    shutil.copytree(SRC / "docs" / "img", out / "img")
    (out / "index.html").write_text(LANDING.replace("__VERSION__", html.escape(version)).replace("__PKG__", name)
                                    .replace("__REPO__", REPO), encoding="utf-8")
    emu = SRC / "build" / "emu"
    if not (emu / "omni.wasm").exists():
        raise SystemExit("no build/emu/omni.wasm: run web/emu/build.sh (needs Emscripten)")
    shutil.copytree(emu, out / "emu")
    (out / ".nojekyll").write_text("")
    print(f"site: {out}: index.html, install/ ({product}), editor/, switch/, emu/, firmware/{name} ({len(raw)} B)")


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    main(*sys.argv[1:4])
