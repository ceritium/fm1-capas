/* SPDX-License-Identifier: GPL-3.0-only */
/* LOOP (Capas): a song of two bars, filled a layer at a time; KNOB 1 picks the layer. In the drums the first
 * five black keys hit them, in the bass the white keys play a major scale up from C2, in the chords the black
 * keys play C, F, G, Am, Dm, in the melody the white keys play two octaves above the bass. While REC records,
 * each hit and note goes to the nearest step. The drums play as the player's last rhythm (LP_SLOT), the rest
 * from the song's tables (om_layers). REC from stopped waits for the first note, and the loop starts with it. Every time round that adds
 * something can be undone (EDIT), and so can clearing a layer (EDIT held). SEQ edits step by step instead:
 * OCT- / OCT+ (or ALGORITHM) move a cursor, a black key puts or takes away its drum or chord there, a white key
 * a note, held to stretch it. PRESET picks one of LP_NSONG songs (SAVE held: the one to copy this one to), each
 * with its own tempo (SELECT). HOME goes to Jambox's pages, and held, back here. The songs are a flash object
 * of their own (OBJ_SONG). Part of ui.c's unity build. */
#define LP_SLOT (OM_NURHY - 1)
#define LP_STEPS 32u
#define LP_BEAT 4u
#define LP_UNDO 8
#define LP_NPADS 5
#define LP_HOLD_MS 800u
#define LP_NLAYERS 4
#include <stddef.h>
#define LP_NKEYS 16
#define LP_NSONG 5
#define LP_NPART OM_NPART
#define LP_ONSONG 12                    /* the songs before format 6: the first LP_NSONG that hold something kept */
#define SONG_MAGIC 0x53504143u          /* "CAPS" */
#define SONG_FORMAT 6u                  /* 2: sounds, levels; 3: chords, melody; 4: how they play; 5: two parts, the
                                         * arpeggio; 6: five parts (older: as they come) */
enum { L_DRUMS, L_BASS, L_CHORDS, L_MELODY };
/* the drums under the first five black keys: their bits in a rhythm (BD CL HH CY SD) */
static const uint8_t LP_DRUM[LP_NPADS] = {0, 4, 2, 1, 3};
static const char *const LP_NAME[LP_NPADS] = {"Bombo", "Caja", "Charles", "Claves", "Plato"};
/* the chords under them: C F G Am Dm, the ones a song in C mostly needs */
static const uint8_t LP_CROOT[LP_NPADS] = {0, 5, 7, 9, 2};
static const uint8_t LP_CTYPE[LP_NPADS] = {CH_MAJ, CH_MAJ, CH_MAJ, CH_MIN, CH_MIN};
static const char *const LP_ROOT[12] = {"Do", "Do#", "Re", "Mib", "Mi", "Fa", "Fa#", "Sol", "Lab", "La", "Sib", "Si"};
static const char *const LP_LAYER[LP_NLAYERS] = {"Ritmo", "Bajo", "Acordes", "Melodia"};
static const uint8_t LP_MAJOR[7] = {0, 2, 4, 5, 7, 9, 11};

typedef struct {
    uint32_t magic, format;
    uint8_t drum[LP_STEPS];             /* the drums' bits, as a rhythm's */
    uint8_t bass[LP_STEPS];             /* 0 silence, 0x80 | n n starts, n it goes on (om_layers) */
    uint8_t kit, bsound, bvol;          /* the drums' kit (om_kit), the bass's sound and level (om_bass*) */
    uint8_t tempo;                      /* 0: none yet (the one playing) */
    uint8_t chord[LP_STEPS];            /* as the bass, n: 1 + root + 12 * type */
    uint8_t mel[LP_STEPS];
    uint8_t csound, msound, cvol, mvol; /* 0 the OM's organ / harp, 1.. a built-in sound */
    int8_t oct[LP_NLAYERS], bri[LP_NLAYERS], dur[LP_NLAYERS];   /* each layer's om_lay_set */
    uint8_t eco[LP_NLAYERS], swing, dvol;   /* dvol: the drums' level, 0xFF none yet (the one there was) */
    int8_t tone;
    uint8_t arp;                        /* the chords: OM_LS_ARP */
    uint8_t turns, part;                /* the parts take turns; the one in the tables above (0 A .. 4 E) */
    uint8_t rsv[2];
    uint8_t pt[LP_NPART - 1][LP_NLAYERS][LP_STEPS];   /* the others, the one after `part` first (om_layers) */
} song_t;
#define SONG3_SIZE offsetof(song_t, oct)
#define SONG4_SIZE offsetof(song_t, turns)
#define SONG5_SIZE (offsetof(song_t, pt) + LP_NLAYERS * LP_STEPS)
static song_t song;                     /* the one shown: bank.s[bank.cur] while it changes */
/* the object kept: the songs, and the one last shown. (Before, it was a song alone: loaded, it is the first) */
typedef struct {
    song_t s[LP_NSONG];
    uint8_t cur, rsv[3];
    uint8_t old[LP_ONSONG * SONG5_SIZE - LP_NSONG * sizeof(song_t)];   /* room to load the older, longer bank */
} bank_t;
#define BANK_SIZE offsetof(bank_t, old)
_Static_assert(BANK_SIZE <= PLAT_STORE_MAX, "the songs fit a flash object");
static bank_t bank;
static uint8_t *const LP_TAB[LP_NLAYERS] = {song.drum, song.bass, song.chord, song.mel};

static struct {
    uint8_t layer;                      /* the one the keys play: L_* */
    uint8_t rec;                        /* 0 no, 1 waiting for the first note (stopped), 2 recording */
    uint8_t step;                       /* om_step as last seen, */
    uint32_t step_t;                    /* and when it began */
    uint8_t added;                      /* this time round added something (the song before it is kept) */
    uint8_t pend, pend_bits;            /* hits for the step about to begin: written once it has, so they */
                                        /* sound once */
    /* the note (or chord) being played: its key (white 0..15, black 16..), value and first step; written as the
     * steps go by */
    int8_t bkey;
    uint8_t bval, bstart, bpend, bend, bend_pend;
    uint8_t undo[LP_UNDO][LP_NLAYERS][LP_STEPS], nundo, top;
    uint8_t dirty;                      /* the song: saved with the project's autosave */
    uint8_t sent;                       /* the drums are in the rhythm slot (from the page's first visit) */
    uint32_t hit_t[LP_NPADS];           /* when each drum last sounded: it glows */
    uint32_t edit_t, home_t;            /* when EDIT went down (held, it clears) and HOME (held: here) */
    uint32_t rec_t;                     /* when the first note started it: the engine plays a moment later */
    uint8_t edit, cur;                  /* editing step by step (SEQ), at the cursor's step */
    uint8_t edrag, estart;              /* a note being put in: its first step; the cursor is its last */
    uint32_t rep_t;                     /* OCT held while editing: when the cursor last moved */
    int8_t copy_to;                     /* SAVE held, PRESET turned: the song to copy this one to */
    uint8_t page;                       /* what the knobs do: LP_P* (FX SEL ENV LFO) */
    uint8_t fx;                         /* ARP held, black keys: the effects held (OM_FX_*) */
    uint8_t undo_part[LP_UNDO];         /* the part each undo was taken from */
} lp;
enum { LP_PLAYER, LP_PSET, LP_PMIX, LP_PSONG };

static int lp_rhythm(void) { return om_nrhythm() + LP_SLOT; }
static uint32_t lp_step_ms(void) { return 15000u / (uint32_t)(song.tempo ? song.tempo : 120); }
static int lp_note_of(int base, int key) { return base + 12 * (key / 7) + LP_MAJOR[key % 7]; }
static int lp_base(int l) { return l == L_MELODY ? 60 : 36; }   /* the white keys' lowest: C4, C2 */
static int lp_chord_of(int p) { return 1 + LP_CROOT[p] + 12 * LP_CTYPE[p]; }
static int lp_key_of(int base, int n)   /* the white key playing note n, -1 none */
{
    int k;
    for (k = 0; k < LP_NKEYS; k++)
        if (lp_note_of(base, k) == n)
            return k;
    return -1;
}
static void lp_chord_name(int c, char *b)
{
    const char *r = LP_ROOT[(c - 1) % 12];
    while ((*b = *r++))
        b++;
    if ((c - 1) / 12 == CH_MIN)
        *b++ = 'm';
    *b = 0;
}
static int lp_voice(int s) { return s ? OM_NCV + OM_NDX + s - 1 : 0; }   /* (OM_NSV == OM_NCV) */
static void lp_live(int v)              /* the layer's note now (0: let go) */
{
    if (lp.layer == L_BASS)
        om_bass_note(v);
    else if (lp.layer == L_CHORDS)
        om_lay_chord(v);
    else
        om_lay_mel(v);
}

static void lp_send(void)                   /* the drums to the rhythm the engine plays */
{
    uint8_t *p = proj.rhy[LP_SLOT];
    int i;
    memset(p, 0, OM_RHY_BYTES);
    p[0] = LP_STEPS;
    p[1] = LP_BEAT;
    memcpy(p + 2, "Mi ritmo", OM_RHY_NAME);
    for (i = 0; i < (int)LP_STEPS; i++)
        p[2 + OM_RHY_NAME + 2 * i] = song.drum[i];
    om_rhythm_user(LP_SLOT, p);
    lp.dirty = 1;
    lp.sent = 1;
}

static void song_play_new(song_t *s)       /* the layers as they come */
{
    memset(s->oct, 0, sizeof s->oct + sizeof s->bri + sizeof s->dur);
    memset(s->eco, 5, sizeof s->eco);
    s->eco[L_DRUMS] = 0;
    s->swing = 0;
    s->tone = 0;
    s->dvol = 0xFFu;
    s->arp = 0;
}

static int song_ok(void)                    /* (an older song was loaded over zeros) */
{
    int i, n;
    if (song.magic != SONG_MAGIC || song.format < 1u || song.format > SONG_FORMAT)
        return 0;
    if (song.format < 2u) {
        song.kit = song.bsound = 0;
        song.bvol = 50;
    }
    if (song.format < 3u) {
        song.csound = 0;
        song.msound = 1;
        song.cvol = song.mvol = 50;
    }
    if (song.format < 4u)
        song_play_new(&song);
    if (song.format < 5u) {
        song.turns = song.part = 0;
        memset(song.pt, 0, sizeof song.pt);
    } else if (song.format < 6u) {          /* A and B: the other one was in pt[0] */
        if (song.part)
            memcpy(song.pt[LP_NPART - 2], song.pt[0], sizeof song.pt[0]);
        memset(song.part ? song.pt[0] : song.pt[1], 0, (LP_NPART - 2) * sizeof song.pt[0]);
    }
    song.format = SONG_FORMAT;
    if (song.kit >= OM_NKIT || song.bsound >= OM_NBASS || song.bvol > 100u || song.csound > OM_NFX ||
        song.msound > OM_NFX || song.cvol > 100u || song.mvol > 100u || song.swing > 10u ||
        (song.dvol > 100u && song.dvol != 0xFFu) || song.tone < -6 || song.tone > 5 || song.arp > 3u ||
        song.turns > 1u || song.part >= LP_NPART)
        return 0;
    for (i = 0; i < LP_NLAYERS; i++)
        if (song.oct[i] < (i ? -2 : -6) || song.oct[i] > (i ? 2 : 6) || song.bri[i] < -5 || song.bri[i] > 5 ||
            song.dur[i] < -5 || song.dur[i] > 5 || song.eco[i] > 10u)
            return 0;
    for (i = 0; i < (int)LP_STEPS; i++)
        if (song.drum[i] > 31u || (song.bass[i] & 0x7Fu) > 108u || (song.mel[i] & 0x7Fu) > 108u ||
            (song.chord[i] & 0x7Fu) > 12u * CH_NTYPES)
            return 0;
    for (n = 0; n < LP_NPART - 1; n++)
        for (i = 0; i < (int)LP_STEPS; i++)
            if (song.pt[n][L_DRUMS][i] > 31u || (song.pt[n][L_BASS][i] & 0x7Fu) > 108u ||
                (song.pt[n][L_MELODY][i] & 0x7Fu) > 108u || (song.pt[n][L_CHORDS][i] & 0x7Fu) > 12u * CH_NTYPES)
                return 0;
    return 1;
}

static void song_new(void)
{
    memset(&song, 0, sizeof song);
    song.magic = SONG_MAGIC;
    song.format = SONG_FORMAT;
    song.bvol = song.cvol = song.mvol = 50;
    song.msound = 1;
    song_play_new(&song);
}

static uint8_t *song_tab(song_t *s, int p, int l)   /* part p's layer l, wherever it is now */
{
    if (p == s->part)
        return l == L_DRUMS ? s->drum : l == L_BASS ? s->bass : l == L_CHORDS ? s->chord : s->mel;
    return s->pt[(p - s->part + LP_NPART - 1) % LP_NPART][l];
}

static int part_empty(song_t *s, int p)
{
    int l, i;
    for (l = 0; l < LP_NLAYERS; l++)
        for (i = 0; i < (int)LP_STEPS; i++)
            if (song_tab(s, p, l)[i])
                return 0;
    return 1;
}

static int song_empty(song_t *s)
{
    int p;
    for (p = 0; p < LP_NPART; p++)
        if (!part_empty(s, p))
            return 0;
    return 1;
}

/* an older bank, n bytes in: its songs sz bytes each, LP_ONSONG of them. The first LP_NSONG that hold something are
 * kept: put together at the start, then spread out to their new size (no memmove here), the rest of each zeroed */
static void bank_old(int n)
{
    uint32_t sz = (uint32_t)(n - 4) / LP_ONSONG, j, k = 0, i;
    uint8_t *b = (uint8_t *)&bank, cur = b[LP_ONSONG * sz], ncur = 0;
    for (j = 0; j < LP_ONSONG && k < LP_NSONG; j++) {
        const uint8_t *s = b + j * sz;
        int any = 0;
        for (i = offsetof(song_t, drum); i < offsetof(song_t, csound); i++)   /* the tables */
            any |= s[i] && (i < offsetof(song_t, kit) || i >= offsetof(song_t, chord));
        for (i = offsetof(song_t, pt); i < sz; i++)
            any |= s[i];
        if (!any)
            continue;
        if (j == cur)
            ncur = (uint8_t)k;
        for (i = 0; i < sz; i++)
            b[k * sz + i] = s[i];
        k++;
    }
    for (j = LP_NSONG; j-- > 0;) {
        uint8_t *d = (uint8_t *)&bank.s[j];
        for (i = sizeof(song_t); i-- > 0;)
            d[i] = j < k && i < sz ? b[j * sz + i] : 0;
    }
    bank.cur = ncur;
}

static void lp_init(void)                   /* boot: the songs from flash, or empty ones */
{
    int n, i;
    memset(&lp, 0, sizeof lp);
    lp.bkey = -1;
    lp.copy_to = -1;
    memset(&bank, 0, sizeof bank);
    n = plat_store_load(OBJ_SONG, &bank, sizeof bank);
    if (n == (int)(LP_ONSONG * SONG3_SIZE + 4u) || n == (int)(LP_ONSONG * SONG4_SIZE + 4u) ||
        n == (int)(LP_ONSONG * SONG5_SIZE + 4u)) {
        bank_old(n);
    } else if (n > 0 && n <= (int)SONG3_SIZE) {     /* a song alone */
        memset((uint8_t *)&bank + SONG3_SIZE, 0, sizeof bank - SONG3_SIZE);
    }
    if (n < 8 || bank.cur >= LP_NSONG)
        bank.cur = 0;
    for (i = 0; i < LP_NSONG; i++) {
        song = bank.s[i];
        if (n < 8 || !song_ok())
            song_new();
        bank.s[i] = song;
    }
    song = bank.s[bank.cur];
    om_layers(lp_rhythm(), song.drum, song.bass, song.chord, song.mel, song.pt[0][0], &song.part);
}

/* the song's sounds while the page is shown; Jambox's own on its pages */
static void lp_sounds(int on)
{
    if (on && !song.tempo)                  /* a new song: the tempo there was */
        song.tempo = (uint8_t)proj.par[P_TEMPO];
    om_set(P_TEMPO, on ? song.tempo : proj.par[P_TEMPO]);   /* (Jambox's own kept) */
    if (!on && lp.fx)
        om_lay_fx(lp.fx = 0);
    om_kit(on ? song.kit : 0);
    om_bass_sound(on ? song.bsound : 0);
    om_bass(on ? song.bvol : proj.bass + 50);
    om_cvoice(on ? lp_voice(song.csound) : proj.cvoice);
    om_voice(on ? lp_voice(song.msound) : proj.voice);
    om_lay_level(0, song.cvol);
    om_lay_level(1, song.mvol);
    if (on && song.dvol == 0xFFu)
        song.dvol = (uint8_t)proj.par[P_RHYVOL];
    om_set(P_RHYVOL, on ? song.dvol : proj.par[P_RHYVOL]);
    if (on) {
        int l;
        for (l = 0; l < LP_NLAYERS; l++) {
            om_lay_set(l, OM_LS_OCT, song.oct[l]);
            om_lay_set(l, OM_LS_BRI, song.bri[l]);
            om_lay_set(l, OM_LS_DUR, song.dur[l]);
            om_lay_set(l, OM_LS_ECO, song.eco[l]);
        }
        om_lay_set(0, OM_LS_SWING, song.swing);
        om_lay_set(0, OM_LS_TONE, song.tone);
        om_lay_set(0, OM_LS_ARP, song.arp);
        om_lay_set(0, OM_LS_TURNS, song.turns);
    }
}

/* the knobs: the layer, its level and sound (LP_PLAYER); how it plays (LP_PSET); the levels (LP_PMIX); the song */
static uint8_t *lp_vol(int l)
{
    return l == L_BASS ? &song.bvol : l == L_CHORDS ? &song.cvol : l == L_MELODY ? &song.mvol : &song.dvol;
}
static int8_t *lp_how(int k)                /* K_LOCT .. K_LDUR, of the layer chosen */
{
    return k == K_LOCT ? &song.oct[lp.layer] : k == K_LBRI ? &song.bri[lp.layer] : &song.dur[lp.layer];
}

static int lp_knob_get(int k)
{
    if (k == K_LAYER)
        return lp.layer;
    if (k == K_LVOL || (k >= K_MIX && k < K_MIX + LP_NLAYERS))
        return *lp_vol(k == K_LVOL ? lp.layer : k - K_MIX);
    if (k >= K_LOCT && k <= K_LDUR)
        return *lp_how(k);
    if (k == K_LECO)
        return song.eco[lp.layer];
    if (k == K_SWING)
        return song.swing;
    if (k == K_TONE)
        return song.tone;
    if (k == K_TEMPO)
        return song.tempo;
    if (k == K_TURNS)
        return song.turns;
    return lp.layer == L_BASS ? song.bsound : lp.layer == L_CHORDS ? song.csound : lp.layer == L_MELODY ? song.msound :
           song.kit;
}

static void lp_knob_range(int k, int *lo, int *hi)
{
    *lo = 0;
    if (k == K_TEMPO) {
        *lo = om_param_info(P_TEMPO)->lo;
        *hi = om_param_info(P_TEMPO)->hi;
        return;
    }
    if (k == K_LAYER || k == K_TURNS)
        *hi = k == K_TURNS ? 1 : LP_NLAYERS - 1;
    else if (k == K_LVOL || k >= K_MIX)
        *hi = k == K_SWING ? 10 : k == K_TONE ? 5 : 100;
    else if (k == K_LOCT)
        *hi = lp.layer == L_DRUMS ? 6 : 2;
    else if (k == K_LECO)
        *hi = 10;
    else if (k == K_LBRI || k == K_LDUR)
        *hi = 5;
    else
        *hi = lp.layer == L_BASS ? OM_NBASS - 1 : lp.layer == L_DRUMS ? OM_NKIT - 1 : OM_NFX;
    if (k == K_LOCT || k == K_LBRI || k == K_LDUR || k == K_TONE)
        *lo = k == K_TONE ? -6 : -*hi;
}

static const char *lp_knob_text(int k, int v)   /* 0: the number */
{
    static char b[4];
    if (k == K_LAYER)
        return LP_LAYER[v];
    if (k == K_TONE)                            /* the key the song is in */
        return LP_ROOT[(v + 12) % 12];
    if (k == K_TURNS)
        return v ? "Si" : "No";
    if (k >= K_LOCT && k <= K_LDUR) {
        b[0] = v < 0 ? '-' : '+';
        itoa_u((uint32_t)(v < 0 ? -v : v), b + 1);
        return v ? b : "0";
    }
    if (k != K_LSND)
        return 0;
    if (lp.layer == L_CHORDS)
        return v ? om_cvoice_name(lp_voice(v)) : "Organo OM";
    if (lp.layer == L_MELODY)
        return v ? om_voice_name(lp_voice(v)) : "Arpa OM";
    return lp.layer == L_BASS ? om_bass_name(v) : OM_KIT_NAME[v];
}

static const char *lp_knob_name(int k)
{
    static const char *const N[] = {"Capa", "Volumen", "Sonido", "Octava", "Brillo", "Duracion", "Eco",
                                    "Ritmo", "Bajo", "Acordes", "Melodia", "Swing", "Tono", "Tempo", "En orden"};
    return k == K_LOCT && lp.layer == L_DRUMS ? "Afinar" : N[k - K_LAYER];
}

static void lp_vol_set(int l, int v)
{
    *lp_vol(l) = (uint8_t)v;
    if (l == L_BASS)
        om_bass(v);
    else if (l == L_DRUMS)
        om_set(P_RHYVOL, v);
    else
        om_lay_level(l - L_CHORDS, v);
}

static void lp_layer(int l);
static void lp_knob_set(int k, int v)
{
    if (k == K_LAYER) {
        lp_layer(v);
        return;
    }
    if (k == K_LVOL || (k >= K_MIX && k < K_MIX + LP_NLAYERS)) {
        lp_vol_set(k == K_LVOL ? lp.layer : k - K_MIX, v);
    } else if (k >= K_LOCT && k <= K_LDUR) {
        *lp_how(k) = (int8_t)v;
        om_lay_set(lp.layer, k == K_LOCT ? OM_LS_OCT : k == K_LBRI ? OM_LS_BRI : OM_LS_DUR, v);
    } else if (k == K_LECO) {
        om_lay_set(lp.layer, OM_LS_ECO, song.eco[lp.layer] = (uint8_t)v);
    } else if (k == K_SWING) {
        om_lay_set(0, OM_LS_SWING, song.swing = (uint8_t)v);
    } else if (k == K_TONE) {
        om_lay_set(0, OM_LS_TONE, song.tone = (int8_t)v);
    } else if (k == K_TEMPO) {
        om_set(P_TEMPO, song.tempo = (uint8_t)v);
    } else if (k == K_TURNS) {
        om_lay_set(0, OM_LS_TURNS, song.turns = (uint8_t)v);
    } else if (lp.layer == L_BASS) {
        om_bass_sound(song.bsound = (uint8_t)v);
    } else if (lp.layer == L_CHORDS) {
        om_cvoice(lp_voice(song.csound = (uint8_t)v));
    } else if (lp.layer == L_MELODY) {
        om_voice(lp_voice(song.msound = (uint8_t)v));
    } else {
        om_kit(song.kit = (uint8_t)v);
    }
    lp.dirty = 1;
}

static void lp_release(void);
static char lp_pname[8] = "PARTE A";
static const char *lp_pn(int p) { lp_pname[6] = (char)('A' + p); return lp_pname; }

/* GLO + a black key: part p (at the loop's top, if it plays; asked again while it waits, now). GLO alone (p < 0):
 * the next, but no further than the first empty one (from there, back to A) */
static void lp_part(int p)
{
    int i, wait;
    if (p < 0) {
        for (i = song.part; i < LP_NPART && part_empty(&song, i); i++)
            ;
        p = i == LP_NPART ? 0 : song.part + 1 < LP_NPART ? song.part + 1 : 0;
        if (p == song.part) {
            say(lp_pn(p), "VACIA");
            return;
        }
    }
    lp_release();
    wait = om_playing && p != song.part && om_lay_next != p + 1;   /* (the engine takes it in a moment) */
    om_lay_part(p, 0);
    if (!om_playing || (p != song.part && !wait))
        say(lp_pn(p), 0);
    else
        say(wait ? "LUEGO:" : "SIGUE:", lp_pn(p));
}

static void lp_part_copy(void)              /* SAVE held, GLO: this part into the first empty one, and there */
{
    int p, l;
    for (p = 0; p < LP_NPART && !part_empty(&song, p); p++)
        ;
    if (p == LP_NPART) {
        say("NO HAY PARTES", "VACIAS");
        return;
    }
    lp_release();
    for (l = 0; l < LP_NLAYERS; l++)
        memcpy(song_tab(&song, p, l), LP_TAB[l], LP_STEPS);
    lp.dirty = 1;
    om_lay_part(p, 1);                      /* (the same notes: heard as it was) */
    say("COPIADA EN", lp_pn(p));
}

static void lp_arp(void)                    /* ARP: the chords as an arpeggio, or not */
{
    static const char *const N[4] = {"NO", "SUBE", "BAJA", "SUBE Y BAJA"};
    song.arp = (uint8_t)((song.arp + 1u) % 4u);
    om_lay_set(0, OM_LS_ARP, song.arp);
    lp.dirty = 1;
    say("ARPEGIO:", N[song.arp]);
}

static void lp_fx(int p, int down)          /* ARP held, a black key: an effect while it is */
{
    static const char *const N[LP_NPADS] = {"TARTAMUDEO", "BAJO EL AGUA", "LENTO", "ECO", "SIN RITMO"};
    if (p >= LP_NPADS)
        return;
    if (down)
        lp.fx |= (uint8_t)(1u << p);
    else
        lp.fx &= (uint8_t)~(1u << p);
    om_lay_fx(lp.fx);
    if (down)
        say(N[p], 0);
}

static void lp_page(int p)                  /* FX SEL ENV LFO: what the knobs do */
{
    static const char *const N[] = {"CAPA", "AJUSTES", "MEZCLA", "CANCION"};
    lp.page = (uint8_t)p;
    say(N[p], p == LP_PSET ? LP_LAYER[lp.layer] : 0);
}

static void lp_save(void)
{
    bank.s[bank.cur] = song;
    if (lp.dirty && plat_store_save(OBJ_SONG, &bank, BANK_SIZE) == 0)
        lp.dirty = 0;
}

static void lp_enter(void)                  /* the loop playing as the rhythm */
{
    if (!lp.sent) {
        lp_send();
        lp.dirty = 0;
    }
    if (proj.par[P_RHYTHM] != lp_rhythm()) {
        proj.par[P_RHYTHM] = (int16_t)lp_rhythm();
        om_set(P_RHYTHM, lp_rhythm());
        mark_dirty();
    }
}

/* -- changes, each time round's undoable */
static void lp_touch(void)
{
    int l;
    if (lp.added)
        return;
    lp.added = 1;
    lp.top = (uint8_t)((lp.top + 1u) % LP_UNDO);
    for (l = 0; l < LP_NLAYERS; l++)
        memcpy(lp.undo[lp.top][l], LP_TAB[l], LP_STEPS);
    lp.undo_part[lp.top] = song.part;   /* (it can have moved round by the time it's undone) */
    if (lp.nundo < LP_UNDO)
        lp.nundo++;
}

static void lp_drum_put(int i, uint32_t bits)
{
    if ((song.drum[i] & bits) == bits)
        return;
    lp_touch();
    song.drum[i] |= (uint8_t)bits;
    lp_send();
}

static void lp_put(int i, uint8_t v)        /* the layer in use (not the drums) */
{
    uint8_t *t = LP_TAB[lp.layer];
    i &= (int)LP_STEPS - 1;
    if (t[i] == v)
        return;
    lp_touch();
    t[i] = v;
    lp.dirty = 1;
}

static void lp_end(int i)                   /* a note's end: silence, unless another one starts there */
{
    if (!(LP_TAB[lp.layer][i & 31] & 0x80u))
        lp_put(i, 0);
}

static void lp_undo(void)
{
    int l;
    if (!lp.nundo) {
        say("NADA QUE", "DESHACER");
        return;
    }
    for (l = 0; l < LP_NLAYERS; l++)
        memcpy(song_tab(&song, lp.undo_part[lp.top], l), lp.undo[lp.top][l], LP_STEPS);
    lp.top = (uint8_t)((lp.top + LP_UNDO - 1u) % LP_UNDO);
    lp.nundo--;
    lp.added = 0;
    lp.pend_bits = 0;
    lp.bpend = lp.bend_pend = 0;
    lp.edrag = 0;
    lp_send();
    say("DESHECHO", 0);
}

static void lp_clear(void)                  /* the layer in use */
{
    uint8_t *t = LP_TAB[lp.layer];
    int i, any = 0;
    for (i = 0; i < (int)LP_STEPS; i++)
        any |= t[i];
    if (!any)
        return;
    lp.added = 0;
    lp_touch();
    memset(t, 0, LP_STEPS);
    lp.added = 0;
    lp.pend_bits = 0;
    lp.bpend = lp.bend_pend = 0;
    lp.edrag = 0;
    lp_send();
    say("BORRADO", "EDIT: DESHACER");
}

static void lp_rec_off(void);
static void lp_part_clear(void)             /* GLO held, EDIT: the part shown, all its layers */
{
    int l;
    if (part_empty(&song, song.part))
        return;
    if (lp.rec)
        lp_rec_off();
    lp_release();
    lp.added = 0;
    lp_touch();
    for (l = 0; l < LP_NLAYERS; l++)
        memset(LP_TAB[l], 0, LP_STEPS);
    lp.added = 0;
    lp.pend_bits = 0;
    lp.edrag = 0;
    lp_send();
    say(lp_pn(song.part), "BORRADA");
}

/* -- recording */
static void lp_rec_off(void)
{
    if (lp.rec == 2 && lp.bkey >= 0 && !lp.bpend && lp.layer != L_DRUMS)
        lp_end(lp.step + 1);
    lp.rec = 0;
    lp.pend_bits = 0;
    lp.bpend = lp.bend_pend = 0;
    om_click(0);
}

static void lp_rec(void)
{
    if (lp.rec) {
        lp_rec_off();
        return;
    }
    if (lp.edit && lp.bkey >= 0)
        return;
    lp.edit = 0;
    lp_enter();
    om_click(1);
    lp.added = 0;
    if (om_playing) {
        lp.rec = 2;
        return;
    }
    lp.rec = 1;
    say("TOCA PARA", "EMPEZAR");
}

/* waiting, the first note: the loop starts on it, and it goes to step 0 once that has begun (heard once) */
static void lp_rec_go(void)
{
    lp.rec = 2;
    om_play(1);
    lp.step = LP_STEPS - 1;
    lp.step_t = lp.rec_t = plat_ms();
}

static void lp_play(void)
{
    if (om_playing) {
        om_play(0);
        lp_rec_off();
    } else {
        lp_enter();
        om_play(1);
        if (lp.rec)
            lp_rec_go();
    }
}

/* the step something played now belongs to: this one, or the next when nearer it. -1: not recording */
static int lp_target(void)
{
    int late = plat_ms() - lp.step_t >= lp_step_ms() / 2u;
    if (!om_playing || lp.rec != 2)
        return -1;
    return late ? (lp.step + 1) % (int)LP_STEPS : lp.step;
}

/* -- editing step by step: what starts at s, taken away; v from s for len steps, over whatever was there */
static void lp_del(uint8_t *t, int s)
{
    uint8_t v = t[s] & 0x7Fu;
    int i;
    t[s] = 0;
    for (i = 1; i < (int)LP_STEPS && t[(s + i) & 31] == v; i++)
        t[(s + i) & 31] = 0;
}

static void lp_span(uint8_t *t, int s, int len, int v)
{
    int i, e = (s + len) & 31;
    for (i = 0; i < len; i++)
        if (t[(s + i) & 31] & 0x80u)
            lp_del(t, (s + i) & 31);
    t[s] = (uint8_t)(0x80u | (uint32_t)v);
    for (i = 1; i < len; i++)
        t[(s + i) & 31] = (uint8_t)v;
    if (len < (int)LP_STEPS && !(t[e] & 0x80u))
        t[e] = 0;
    lp.dirty = 1;
}

static void lp_edit_on(int on)
{
    if (lp.rec)
        lp_rec_off();
    lp.edit = (uint8_t)on;
    lp.edrag = 0;
    say("EDITAR", on ? "OCT - + MUEVE" : "LISTO");
}

static void lp_cursor(int d)
{
    if (lp.edrag && ((d < 0 && lp.cur == lp.estart) || (d > 0 && ((lp.cur + 1) & 31) == lp.estart)))
        return;                             /* a note being put in: from its first step, at most round once */
    lp.cur = (uint8_t)((lp.cur + d) & 31);
    if (lp.edrag) {
        lp_del(LP_TAB[lp.layer], lp.estart);
        lp_span(LP_TAB[lp.layer], lp.estart, ((lp.cur - lp.estart) & 31) + 1, lp.bval);
    } else if (!om_playing && lp.layer == L_DRUMS && song.drum[lp.cur]) {
        om_drum(song.drum[lp.cur]);         /* stopped: the step heard as the cursor reaches it */
    }
}

/* a key of the bass, the chords or the melody: v, the value it writes */
static void lp_mono(int key, int v, int down)
{
    int t;
    if (lp.edit) {                          /* at the cursor: put in (held: OCT stretches it) or, if there */
        uint8_t *tab = LP_TAB[lp.layer];    /* already, taken away */
        if (!down) {
            if (key == lp.bkey) {
                lp.bkey = -1;
                lp.edrag = 0;
                lp_live(0);
            }
            return;
        }
        lp.bkey = (int8_t)key;
        lp_live(v);
        lp.added = 0;
        lp_touch();
        if (tab[lp.cur] == (uint8_t)(0x80u | (uint32_t)v)) {
            lp_del(tab, lp.cur);
            lp.dirty = 1;
            return;
        }
        lp.bval = (uint8_t)v;
        lp.estart = lp.cur;
        lp.edrag = 1;
        lp_span(tab, lp.cur, 1, v);
        return;
    }
    if (!down) {
        if (key != lp.bkey)
            return;
        lp.bkey = -1;
        lp_live(0);
        if ((t = lp_target()) < 0 || lp.rec != 2)
            return;
        if (t == lp.bstart && (lp.bpend || t == lp.step))   /* a note lasts a step at least */
            t = (lp.bstart + 1) % (int)LP_STEPS;
        if (t == lp.step) {
            lp_end(t);
        } else {
            lp.bend = (uint8_t)t;
            lp.bend_pend = 1;
        }
        return;
    }
    lp.bkey = (int8_t)key;
    lp_live(v);
    if (lp.rec == 1) {
        lp_rec_go();
        t = 0;
    } else if ((t = lp_target()) < 0) {
        return;
    }
    if (lp.bend_pend && lp.bend != t)       /* the last note's end, before this one starts */
        lp_end(lp.bend);
    lp.bend_pend = 0;
    lp.bval = (uint8_t)v;
    lp.bstart = (uint8_t)t;
    lp.bpend = 0;
    if (lp.rec == 2 && t == lp.step)
        lp_put(t, (uint8_t)(0x80u | (uint32_t)v));
    else
        lp.bpend = 1;
}

static void lp_pad(int p, int down)
{
    uint32_t bit;
    int target;
    if (p >= LP_NPADS)
        return;
    if (lp.layer == L_CHORDS) {
        lp_mono(LP_NKEYS + p, lp_chord_of(p), down);
        return;
    }
    if (!down)
        return;
    bit = 1u << LP_DRUM[p];
    om_drum((int)bit);
    if (lp.edit) {
        lp.added = 0;
        lp_touch();
        song.drum[lp.cur] ^= (uint8_t)bit;
        lp_send();
        return;
    }
    if (lp.rec == 1) {
        lp_rec_go();
        target = 0;
    } else if ((target = lp_target()) < 0) {
        return;
    }
    if (lp.rec == 2 && target == lp.step) {
        lp_drum_put(target, bit);
        return;
    }
    if (lp.pend_bits && lp.pend != target)
        lp_drum_put(lp.pend, lp.pend_bits);
    lp.pend = (uint8_t)target;
    lp.pend_bits |= (uint8_t)bit;
}

static void lp_white(int k, int down)
{
    if (lp.layer == L_BASS || lp.layer == L_MELODY)
        lp_mono(k, lp_note_of(lp_base(lp.layer), k), down);
    else if (down)
        om_strum(k);                        /* the harp, on the chord that sounds */
}

static void lp_release(void)
{
    if (lp.bkey >= 0)                       /* the key held let go, what it played written down */
        lp_mono(lp.bkey, lp.bval, 0);
    if (lp.bpend)
        lp_put(lp.bstart, (uint8_t)(0x80u | lp.bval));
    if (lp.bend_pend)
        lp_end(lp.bend);
    lp.bpend = lp.bend_pend = 0;
    lp.edrag = 0;
}

static void lp_song(int i)                  /* another song: shown, and played if the loop plays */
{
    i = i < 0 ? 0 : i >= LP_NSONG ? LP_NSONG - 1 : i;
    if (i == bank.cur)
        return;
    if (lp.rec)
        lp_rec_off();
    lp_release();
    if (om_lay_next)                        /* (a part change waiting: not for this one) */
        om_lay_part(song.part, 0);
    bank.s[bank.cur] = song;
    bank.cur = (uint8_t)i;
    song = bank.s[i];
    lp.nundo = 0;
    lp.added = 0;
    lp.edrag = 0;
    lp_send();                              /* (and the bank's choice kept) */
    lp_sounds(1);
}

/* SAVE held, PRESET turned: the song to copy this one to; SAVE let go, copied (and shown) */
static void lp_copy_pick(int d)
{
    int t = (lp.copy_to < 0 ? bank.cur : lp.copy_to) + d;
    char a[12] = "COPIAR A ";
    t = t < 0 ? 0 : t >= LP_NSONG ? LP_NSONG - 1 : t;
    lp.copy_to = (int8_t)t;
    itoa_u((uint32_t)t + 1u, a + 9);
    bank.s[bank.cur] = song;
    say(a, t == bank.cur ? "ES ESTA" : song_empty(&bank.s[t]) ? "VACIA" : "SE BORRA");
}

static void lp_copy(void)
{
    int t = lp.copy_to;
    char a[12] = "CANCION ";
    lp.copy_to = -1;
    if (t < 0 || t == bank.cur)
        return;
    bank.s[bank.cur] = song;
    bank.s[t] = song;
    lp_song(t);
    itoa_u((uint32_t)t + 1u, a + 8);
    say("COPIADA:", a);
}

static void lp_layer(int l)
{
    if (l == lp.layer)
        return;
    lp_release();
    lp.layer = (uint8_t)l;
}

static void lp_tick(void)                   /* from input(): follows the steps */
{
    uint32_t now = plat_ms(), k;
    uint8_t s = om_step, hit = om_drum_hit;
    if (hit) {
        om_drum_hit = 0;
        for (k = 0; k < LP_NPADS; k++)
            if (hit >> LP_DRUM[k] & 1u)
                lp.hit_t[k] = now;
    }
    if (!om_playing) {
        if (lp.rec == 2 && now - lp.rec_t > 100u)
            lp_rec_off();
        return;
    }
    if (s == lp.step)
        return;
    lp.step = s;
    lp.step_t = now;
    if (lp.rec != 2)
        return;
    if (s == 0)                             /* a new time round */
        lp.added = 0;
    if (lp.pend_bits && s == lp.pend) {
        lp_drum_put(s, lp.pend_bits);
        lp.pend_bits = 0;
    }
    if (lp.layer == L_DRUMS)
        return;
    if (lp.bend_pend && s == lp.bend) {
        lp_end(s);
        lp.bend_pend = 0;
    }
    if (lp.bpend && s == lp.bstart) {
        lp_put(s, (uint8_t)(0x80u | lp.bval));
        lp.bpend = 0;
    } else if (lp.bkey >= 0 && !lp.bpend && s != lp.bstart) {
        lp_put(s, lp.bval);                 /* held on */
    }
}

static int lp_glows(int k) { return plat_ms() - lp.hit_t[k] < 150u; }

/* -- the screen: the loop's 32 steps from left to right. The layers' tabs on top, a row for each drum, then the
 * chords, the melody and the bass (higher notes higher), and the step playing marked */
#define LP_X0 8
#define LP_CW 7                         /* a step's width */
#define LP_TAB_H 15
#define LP_DY 19                        /* the drums' rows */
#define LP_DH 8
#define LP_CY 61                        /* the chords' lane */
#define LP_CH 15
#define LP_MY 79                        /* the melody's */
#define LP_MH 21
#define LP_BY 103                       /* the bass's */
#define LP_BH 21
#define LP_END (LP_BY + LP_BH)
#define K_LBASS RGB(64, 112, 216)
#define K_LMEL RGB(40, 160, 120)

static uint16_t lp_color(int k)
{
    switch (k) {
    case 0: return K_CHORD;
    case 1: return K_HARP;
    case 2: return RGB(222, 168, 32);
    case 3: return RGB(140, 104, 200);
    default: return K_RHY;
    }
}

static uint16_t lp_layer_color(int l)
{
    return l == L_DRUMS ? K_RHY : l == L_BASS ? K_LBASS : l == L_CHORDS ? K_CHORD : K_LMEL;
}

static void lp_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t dy, w;
    for (dy = -r; dy <= r; dy++) {
        for (w = 0; (w + 1) * (w + 1) + dy * dy <= r * r + r; w++)
            ;
        cv_rect(cx - w, cy + dy, 2 * w + 1, 1, c);
    }
}

static void lp_sounding(const uint8_t *t, int8_t *snd)   /* what sounds at each step (twice round: across the end) */
{
    int i, v = -1;
    for (i = 0; i < 2 * (int)LP_STEPS; i++) {
        uint8_t c = t[i & 31];
        if (c & 0x80u)
            v = c & 0x7F;
        else if (!c)
            v = -1;
        if (i >= (int)LP_STEPS)
            snd[i - (int)LP_STEPS] = (int8_t)v;
    }
}

static void lp_draw_notes(int l, int32_t top, int32_t h)   /* a bar as long as the note, a gap before each new one */
{
    const uint8_t *t = LP_TAB[l];
    int8_t snd[LP_STEPS];
    int i;
    lp_sounding(t, snd);
    for (i = 0; i < (int)LP_STEPS; i++) {
        int st = t[i] & 0x80u ? 1 : 0, k = snd[i] >= 0 ? lp_key_of(lp_base(l), snd[i]) : 0;
        if (snd[i] >= 0)
            cv_rect(LP_X0 + i * LP_CW + st, top + h - 4 - (k < 0 ? 0 : k) * (h - 4) / (LP_NKEYS - 1), LP_CW - st, 3,
                    lp_layer_color(l));
    }
}

static void lp_draw_chords(void)            /* a block each, named when there is room */
{
    int8_t snd[LP_STEPS];
    int i, j;
    lp_sounding(song.chord, snd);
    for (i = 0; i < (int)LP_STEPS; i = j) {
        char name[6];
        int st = song.chord[i] & 0x80u ? 1 : 0;
        for (j = i + 1; j < (int)LP_STEPS && snd[j] == snd[i] && !(song.chord[j] & 0x80u); j++)
            ;
        if (snd[i] < 0)
            continue;
        cv_rect(LP_X0 + i * LP_CW + st, LP_CY, (j - i) * LP_CW - st, LP_CH - 1, K_CHORD);
        lp_chord_name(snd[i], name);
        if (text_w(&FONT_XS, name) + 3 <= (j - i) * LP_CW)
            cv_text(LP_X0 + i * LP_CW + 2, LP_CY - 1, &FONT_XS, name, K_BG);
    }
}

static void lp_draw(void)
{
    uint32_t h = 2166136261u, i, k, glow = 0;
    int cur = om_playing ? om_step : -1;
    const int32_t lane[3] = {LP_CY, LP_MY, LP_BY}, lh[3] = {LP_CH, LP_MH, LP_BH};
    const uint8_t ll[3] = {L_CHORDS, L_MELODY, L_BASS};
    for (k = 0; k < LP_NPADS; k++)
        glow |= (uint32_t)lp_glows((int)k) << k;
    for (i = 0; i < LP_STEPS; i++)
        h = hash(h, song.drum[i] | (uint32_t)song.bass[i] << 8 | (uint32_t)song.chord[i] << 16 |
                        (uint32_t)song.mel[i] << 24);
    h = hash(h, (uint32_t)(cur + 1) | (uint32_t)lp.rec << 8 | proj.dark << 10 | glow << 12 | (uint32_t)om_playing << 20 |
                    (uint32_t)lp.layer << 21 | (uint32_t)lp.edit << 23 | (uint32_t)lp.cur << 24);
    if (h == ui.sig[1])
        return;
    ui.sig[1] = h;
    cv_begin(240, MAIN_H, K_BG);
    for (k = 0; k < LP_NLAYERS; k++) {      /* the layers' tabs, the one in use filled */
        int32_t x = 2 + (int32_t)k * 59, on = (int)k == lp.layer;
        if (on)
            cv_rect(x, 0, 57, LP_TAB_H, lp_layer_color((int)k));
        text_c(x + 28, 0, &FONT_XS, LP_LAYER[k], on ? K_BG : K_DIM);
    }
    if (lp.rec)                             /* recording (or about to): a red line under the tabs */
        cv_rect(0, LP_TAB_H + 1, 240, 2, K_RHY);
    if (cur >= 0)                           /* the step playing */
        cv_rect(LP_X0 + cur * LP_CW, LP_DY - 1, LP_CW, LP_END - LP_DY + 1, K_LINE);
    if (lp.edit) {                          /* the cursor: a frame round its step */
        int32_t x = LP_X0 + lp.cur * LP_CW, y = LP_DY - 2, hh = LP_END - LP_DY + 3;
        cv_rect(x - 1, LP_TAB_H + 1, LP_CW + 2, 2, K_TEXT);
        cv_rect(x - 1, y, 1, hh, K_TEXT);
        cv_rect(x + LP_CW, y, 1, hh, K_TEXT);
    }
    for (i = 0; i <= LP_STEPS; i += LP_BEAT)   /* the beats, the bars stronger */
        cv_rect(LP_X0 + (int32_t)i * LP_CW - (i % 16u ? 0 : 1), LP_DY, i % 16u ? 1 : 2, LP_END - LP_DY,
                i % 16u ? K_LINE : K_DIM);
    for (k = 0; k < LP_NPADS; k++) {        /* the drums: a row each, its colour at the left */
        int32_t y = LP_DY + (int32_t)k * LP_DH;
        lp_disc(3, y + LP_DH / 2, glow >> k & 1u ? 3 : 2, lp_color((int)k));
        for (i = 0; i < LP_STEPS; i++) {
            int32_t x = LP_X0 + (int32_t)i * LP_CW;
            if (song.drum[i] >> LP_DRUM[k] & 1u)
                cv_rect(x + 1, y + 1, LP_CW - 2, LP_DH - 2, lp_color((int)k));
            else
                cv_rect(x + LP_CW / 2, y + LP_DH / 2, 1, 1, K_DIM);
        }
    }
    for (k = 0; k < 3; k++) {               /* the lanes: a line above, the layer's colour at the left */
        cv_rect(LP_X0, lane[k] - 2, (int32_t)LP_STEPS * LP_CW, 1, K_LINE);
        lp_disc(3, lane[k] + lh[k] / 2, ll[k] == lp.layer ? 3 : 2, lp_layer_color(ll[k]));
    }
    lp_draw_chords();
    lp_draw_notes(L_MELODY, LP_MY, LP_MH);
    lp_draw_notes(L_BASS, LP_BY, LP_BH);
    if (lp.edit) {
        char t[24] = "Editar: paso ";
        itoa_u(lp.cur + 1u, t + 13);
        cv_text(4, LP_END + 2, &FONT_XS, t, K_TEXT);
        cv_text(150, LP_END + 2, &FONT_XS, "OCT - + mueve", K_DIM);
    } else if (lp.layer == L_DRUMS) {       /* what the keys play */
        int32_t x = 4;
        for (k = 0; k < LP_NPADS; k++) {
            cv_text(x, LP_END + 2, &FONT_XS, LP_NAME[k], glow >> k & 1u ? K_TEXT : lp_color((int)k));
            x += text_w(&FONT_XS, LP_NAME[k]) + 9;
        }
    } else if (lp.layer == L_CHORDS) {
        int32_t x = 4 + text_w(&FONT_XS, "Teclas negras:") + 6;
        cv_text(4, LP_END + 2, &FONT_XS, "Teclas negras:", K_DIM);
        for (k = 0; k < LP_NPADS; k++) {
            char name[6];
            lp_chord_name(lp_chord_of((int)k), name);
            cv_text(x, LP_END + 2, &FONT_XS, name, K_CHORD);
            x += text_w(&FONT_XS, name) + 7;
        }
    } else {
        cv_text(4, LP_END + 2, &FONT_XS, lp.layer == L_BASS ? "Teclas blancas: el bajo" : "Teclas blancas: la melodia",
                lp_layer_color(lp.layer));
    }
    cv_blit(0, MAIN_Y);
}
