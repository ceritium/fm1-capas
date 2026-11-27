#!/usr/bin/env python3
"""Sounds for Jambox from the SynprezFM cartridges that ship with Dexed (compiled by Jean-Marc Desprez), renamed in
Spanish (ASCII: the FM-1's font has no accents), built into the firmware (firmware/src/dsp/jx_factory.h).
    python3 tools/sounds/make_bank.py"""
import hashlib, io, sys, urllib.request, zipfile
from pathlib import Path
DEXED = "https://raw.githubusercontent.com/asb2m10/dexed/f20667ed9a4981673e0f830e84f17e81e76ef3d7/assets/builtin_pgm.zip"
SHA = "6ab2487b1e76f58ba748858ecf0867b7cc91708cfc46a0dcec6f2922bf9cbb8d"
HERE = Path(__file__).resolve().parent
CACHE = HERE.parents[2] / "build" / "dexed_builtin_pgm.zip"
if not CACHE.exists() or hashlib.sha256(CACHE.read_bytes()).hexdigest() != SHA:
    CACHE.parent.mkdir(exist_ok=True)
    data = urllib.request.urlopen(DEXED).read()
    if hashlib.sha256(data).hexdigest() != SHA:
        sys.exit("builtin_pgm.zip: not the file this bank was made from")
    CACHE.write_bytes(data)
CARTS = zipfile.ZipFile(io.BytesIO(CACHE.read_bytes()))
PICK1 = [  # (cartridge, voice name there, name here)
    ("30", "GRANDPIANO", "Piano"), ("01", "PIANO   3", "Piano 2"), ("31", "E.PIANO 11", "Piano elec"),
    ("30", "HONKY-TONK", "Honky-tonk"), ("01", "HARPSICH 1", "Clavecin"), ("18", "Celesta", "Celesta"),
    ("13", "MusicBoxII", "Caja music"), ("30", "MARIMBA 2", "Marimba"), ("13", "VIBRAPHON2", "Vibrafono"),
    ("29", "XYLO 2", "Xilofono"), ("09", "Glockensp", "Metalofono"), ("11", "Kalimba.3", "Kalimba"),
    ("03", "STEEL DRUM", "Steel drum"), ("24", "BELLS", "Campanas"), ("32", "XMAS BELLS", "Campanitas"),
    ("01", "glassbell", "Cristal"), ("01", "HARP    2", "Arpa"), ("17", "CELTIC HRP", "Arpa celta"),
    ("09", "ACOUSTGUIT", "Guitarra"), ("06", "JAZZ GUIT1", "Guitarra 2"), ("09", "BANJO", "Banjo"),
    ("01", "SITAR", "Sitar"), ("27", "DAVE KOTO", "Koto"), ("19", "Pizzicato2", "Pizzicato"),
    ("27", "PIPE ORGAN", "Organo"), ("02", "HAMMOND2", "Organo 2"), ("23", "ACCORDEON", "Acordeon"),
    ("10", "Strings-1", "Violines"), ("15", "FEM. CHOI1", "Coro"), ("08", "Flute   22", "Flauta"),
    ("09", "Pan Pipe 8", "Flauta pan"), ("29", "BR TRUMPET", "Trompeta"),
]
PICK2 = [  # more instruments, synths and fun sounds
    ("08", "CLARINET", "Clarinete"), ("15", "SAXY", "Saxofon"), ("21", "Harmonica7", "Armonica"),
    ("16", "Bag Pipes", "Gaita"), ("02", "VIOLIN  14", "Violin"), ("09", "CELLO    2", "Chelo"),
    ("07", "Oboe  6 BC", "Oboe"), ("18", "TUBA 11", "Tuba"), ("07", "FRENCHHRN1", "Trompa"),
    ("16", "Whistle.7", "Silbido"), ("15", "GAMELAN", "Gamelan"), ("08", "LOG DRUM", "Tronco"),
    ("30", "MOOG 8A", "Sinte 1"), ("08", "OBERHEIM.1", "Sinte 2"), ("13", "PROPHET600", "Sinte 3"),
    ("11", "SYN-LEAD 1", "Sinte 4"), ("29", "HYPER SQR1", "Videojuego"), ("04", "Fairyland", "Hadas"),
    ("26", "kirakira", "Brillos"), ("06", "STARDUST", "Estrellas"), ("12", "HEAVEN", "Cielo"),
    ("07", "ANGELS", "Angeles"), ("08", "BABY CAT", "Gatito"), ("28", "MerryGoRnd", "Tiovivo"),
    ("06", "Bugs&Birds", "Pajaros"), ("22", "ELEPHANT 1", "Elefante"), ("26", "HaHa Voice", "Risas"),
    ("09", "HELICOPTER", "Helicopter"), ("09", "LASER PLUS", "Laser"), ("29", "SPACE WAR", "Marcianos"),
    ("19", "ChimeClock", "Reloj"), ("18", "DOORBELSS", "Timbre"),
]
assert len(PICK1) == 32 and len(PICK2) == 32
BASS = [  # Capas's bass layer
    ("17", "E BASS 8", "Electrico"), ("20", "BASS    1", "Profundo"), ("23", "ChopperBas", "Saltarin"),
    ("21", "MS-20 BASS", "Sinte"), ("06", "*DISCOBASS", "Disco"), ("18", "TUBA 11", "Tuba"),
    ("08", "Bassoon 7", "Fagot"),
]
BASS_LEVEL = {"Sinte": -3, "Disco": -5, "Tuba": -2, "Fagot": -3}   # to Jambox's bass (the others are at their top)
# dB to even out how loud they are strummed (measured in Jambox's host simulator): on the carriers' output
# levels, about 0.75 dB a step
LEVEL = {"Piano 2": 4, "Piano elec": 3, "Clavecin": 5, "Celesta": 3, "Vibrafono": 3, "Xilofono": 3, "Kalimba": 7,
         "Cristal": 2, "Steel drum": 2, "Guitarra": 2, "Banjo": 7, "Sitar": 5, "Koto": 2, "Pizzicato": 2,
         "Violines": 7, "Coro": 4, "Trompeta": 5, "Organo 2": -6,
         "Gaita": 2, "Tuba": 3, "Gamelan": 2, "Sinte 4": 2, "Brillos": 3, "Gatito": 5,
         "Pajaros": 5, "Risas": 6, "Helicopter": 6, "Marcianos": 5}
CAR = [0x05, 0x05, 0x09, 0x09, 0x15, 0x15, 0x05, 0x05, 0x05, 0x09, 0x09, 0x05, 0x05, 0x05, 0x05, 0x01,
       0x01, 0x01, 0x19, 0x0B, 0x1B, 0x1D, 0x1B, 0x1F, 0x1F, 0x0B, 0x0B, 0x25, 0x17, 0x27, 0x1F, 0x3F]
def bank(pick, level=LEVEL):
    voices = []
    for cart, name, here in pick:
        b = CARTS.read(f"SynprezFM_{cart}.syx")
        for i in range(32):
            v = bytearray(b[6 + 128 * i: 6 + 128 * (i + 1)])
            if v[118:128].decode("ascii").strip() == name.strip():
                break
        else:
            sys.exit(f"{name} not in SynprezFM_{cart}")
        assert len(here) <= 10 and here.isascii()
        v[118:128] = here.ljust(10).encode("ascii")
        for i in range(6):                              # op i + 1, packed at 17 * (5 - i)
            if CAR[v[110] & 31] >> i & 1 and v[17 * (5 - i) + 14]:
                o = 17 * (5 - i) + 14
                v[o] = max(0, min(99, v[o] + round(level.get(here, 0) / 0.75)))
        voices.append(bytes(v))
    return voices
both = bank(PICK1) + bank(PICK2)
rows = ",\n".join("    {" + ", ".join(str(x) for x in v) + "}" for v in both)
(HERE.parents[1] / "firmware/src/dsp/jx_factory.h").write_text(f"""/* SPDX-License-Identifier: GPL-3.0-only */
/* generated by tools/sounds/make_bank.py: the built-in sounds, DX7 patches as a bank holds them */
#define JX_NFACTORY {len(both)}
static const uint8_t JX_FACTORY[JX_NFACTORY][128] = {{
{rows}
}};
""")
basses = bank(BASS, BASS_LEVEL)
rows = ",\n".join("    {" + ", ".join(str(x) for x in v) + "}" for v in basses)
(HERE.parents[1] / "firmware/src/dsp/jx_bass.h").write_text(f"""/* SPDX-License-Identifier: GPL-3.0-only */
/* generated by tools/sounds/make_bank.py: the bass layer's DX7 patches */
#define JX_NBASS {len(basses)}
static const uint8_t JX_BASS[JX_NBASS][128] = {{
{rows}
}};
""")
print("sounds:", ", ".join(p[2] for p in PICK1 + PICK2))
print("basses:", ", ".join(p[2] for p in BASS))
