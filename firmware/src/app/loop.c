/* SPDX-License-Identifier: GPL-3.0-only */
/* LOOP (Capas): a song of two bars, filled a layer at a time. FX picks the drums: the first five black keys hit
 * them. SEL picks the bass: the white keys play it, a major scale up from C2. While REC records, each hit and
 * note goes to the nearest step. The drums play as the player's last rhythm (LP_SLOT), the bass from the song's
 * table (om_layers). REC from stopped counts a bar in first. Every time round that adds something can be undone
 * (EDIT), and so can clearing a layer (EDIT held). SEQ edits step by step instead: OCT- / OCT+ (or ALGORITHM)
 * move a cursor, a black key puts or takes away its drum there, a white key a bass note, held to stretch it. HOME goes to Jambox's pages, and held, back here. The song is
 * a flash object of its own (OBJ_SONG). Part of ui.c's unity build. */
#define LP_SLOT (OM_NURHY - 1)
#define LP_CSLOT (OM_NURHY - 2)         /* the count-in, only while it plays */
#define LP_STEPS 32u
#define LP_BEAT 4u
#define LP_UNDO 8
#define LP_NPADS 5
#define LP_HOLD_MS 800u
#define LP_NLAYERS 4
#define LP_NBASS 16
#define SONG_MAGIC 0x53504143u          /* "CAPS" */
#define SONG_FORMAT 2u                  /* 2: the layers' sounds and levels (1: without, so as they come) */
enum { L_DRUMS, L_BASS, L_CHORDS, L_MELODY };
/* the drums under the first five black keys: their bits in a rhythm (BD CL HH CY SD) */
static const uint8_t LP_DRUM[LP_NPADS] = {0, 4, 2, 1, 3};
static const char *const LP_NAME[LP_NPADS] = {"Bombo", "Caja", "Charles", "Claves", "Plato"};
static const char *const LP_LAYER[LP_NLAYERS] = {"Ritmo", "Bajo", "Acordes", "Melodia"};
static const uint8_t LP_LAYER_BTN[LP_NLAYERS] = {B_FX, B_SEL, B_ENV, B_LFO};
static const uint8_t LP_MAJOR[7] = {0, 2, 4, 5, 7, 9, 11};

typedef struct {
    uint32_t magic, format;
    uint8_t drum[LP_STEPS];             /* the drums' bits, as a rhythm's */
    uint8_t bass[LP_STEPS];             /* 0 silence, 0x80 | n the note n starts, n it goes on (om_layers) */
    uint8_t kit, bsound, bvol, rsv;     /* the drums' kit (om_kit), the bass's sound and level (om_bass*) */
} song_t;
static song_t song;

static struct {
    uint8_t layer;                      /* the one the keys play: L_* */
    uint8_t rec;                        /* 0 no, 1 counting in, 2 recording */
    uint8_t step;                       /* om_step as last seen, */
    uint32_t step_t;                    /* and when it began */
    uint8_t added;                      /* this time round added something (the song before it is kept) */
    uint8_t pend, pend_bits;            /* hits for the step about to begin: written once it has, so they */
                                        /* sound once */
    /* the bass note being played: its key, note and first step; written as the steps go by */
    int8_t bkey;
    uint8_t bnote, bstart, bpend, bend, bend_pend;
    uint8_t undo[LP_UNDO][2][LP_STEPS], nundo, top;
    uint8_t dirty;                      /* the song: saved with the project's autosave */
    uint8_t sent;                       /* the drums are in the rhythm slot (from the page's first visit) */
    uint32_t hit_t[LP_NPADS];           /* when each drum last sounded: it glows */
    uint32_t edit_t, home_t;            /* when EDIT went down (held, it clears) and HOME (held: here) */
    uint32_t rec_t;                     /* when REC started it: the engine starts playing a moment later */
    uint8_t edit, cur;                  /* editing step by step (SEQ), at the cursor's step */
    uint8_t edrag, estart;              /* a bass note being put in: its first step; the cursor is its last */
    uint32_t rep_t;                     /* OCT held while editing: when the cursor last moved */
} lp;

static int lp_rhythm(void) { return om_nrhythm() + LP_SLOT; }
static uint32_t lp_step_ms(void) { return 15000u / (uint32_t)(proj.par[P_TEMPO] > 0 ? proj.par[P_TEMPO] : 120); }
static int lp_bass_of(int key) { return 36 + 12 * (key / 7) + LP_MAJOR[key % 7]; }
static int lp_bass_key(int n)           /* the white key playing note n, -1 none */
{
    int k;
    for (k = 0; k < LP_NBASS; k++)
        if (lp_bass_of(k) == n)
            return k;
    return -1;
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

static int song_ok(void)
{
    int i;
    if (song.magic != SONG_MAGIC || song.format < 1u || song.format > SONG_FORMAT)
        return 0;
    if (song.format == 1u) {
        song.kit = song.bsound = 0;
        song.bvol = 50;
        song.format = SONG_FORMAT;
    }
    if (song.kit >= OM_NKIT || song.bsound >= OM_NBASS || song.bvol > 100u)
        return 0;
    for (i = 0; i < (int)LP_STEPS; i++)
        if (song.drum[i] > 31u || (song.bass[i] & 0x7Fu) > 108u)
            return 0;
    return 1;
}

static void lp_init(void)                   /* boot: the song from flash, or an empty one */
{
    memset(&lp, 0, sizeof lp);
    lp.bkey = -1;
    memset(&song, 0, sizeof song);
    if (plat_store_load(OBJ_SONG, &song, sizeof song) < 8 || !song_ok()) {
        memset(&song, 0, sizeof song);
        song.magic = SONG_MAGIC;
        song.format = SONG_FORMAT;
        song.bvol = 50;
    }
    om_layers(lp_rhythm(), song.bass);
    om_kit(song.kit);
    om_bass_sound(song.bsound);
    om_bass(song.bvol);
}

/* the knobs: the layer, and its level and sound */
static int lp_knob_get(int k)
{
    if (k == K_LAYER)
        return lp.layer;
    if (k == K_LVOL)
        return lp.layer == L_BASS ? song.bvol : proj.par[P_RHYVOL];
    return lp.layer == L_BASS ? song.bsound : song.kit;
}

static int lp_knob_max(int k)
{
    return k == K_LAYER ? LP_NLAYERS - 1 : k == K_LVOL ? 100 : lp.layer == L_BASS ? OM_NBASS - 1 : OM_NKIT - 1;
}

static const char *lp_knob_text(int k, int v)   /* 0: the number */
{
    if (k == K_LAYER)
        return LP_LAYER[v];
    if (k == K_LSND)
        return lp.layer == L_BASS ? om_bass_name(v) : OM_KIT_NAME[v];
    return 0;
}

static void lp_layer(int l);
static void lp_knob_set(int k, int v)
{
    if (k == K_LAYER) {
        lp_layer(v);
        return;
    }
    if (k == K_LVOL && lp.layer != L_BASS) {
        proj.par[P_RHYVOL] = (int16_t)v;
        om_set(P_RHYVOL, v);
        mark_dirty();
        return;
    }
    if (k == K_LVOL) {
        song.bvol = (uint8_t)v;
        om_bass(v);
    } else if (lp.layer == L_BASS) {
        song.bsound = (uint8_t)v;
        om_bass_sound(v);
    } else {
        song.kit = (uint8_t)v;
        om_kit(v);
    }
    lp.dirty = 1;
}

static void lp_save(void)
{
    if (lp.dirty && plat_store_save(OBJ_SONG, &song, sizeof song) == 0)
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
    if (lp.added)
        return;
    lp.added = 1;
    lp.top = (uint8_t)((lp.top + 1u) % LP_UNDO);
    memcpy(lp.undo[lp.top][0], song.drum, LP_STEPS);
    memcpy(lp.undo[lp.top][1], song.bass, LP_STEPS);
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

static void lp_bass_put(int i, uint8_t v)
{
    i &= (int)LP_STEPS - 1;
    if (song.bass[i] == v)
        return;
    lp_touch();
    song.bass[i] = v;
    lp.dirty = 1;
}

static void lp_undo(void)
{
    if (!lp.nundo) {
        say("NADA QUE", "DESHACER");
        return;
    }
    memcpy(song.drum, lp.undo[lp.top][0], LP_STEPS);
    memcpy(song.bass, lp.undo[lp.top][1], LP_STEPS);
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
    uint8_t *t = lp.layer == L_BASS ? song.bass : lp.layer == L_DRUMS ? song.drum : 0;
    int i, any = 0;
    if (!t)
        return;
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
    lp_send();
    say("BORRADO", "EDIT: DESHACER");
}

/* -- recording */
static void lp_rec_off(void)
{
    if (lp.rec == 1)                        /* the slot the count-in borrowed */
        om_rhythm_user(LP_CSLOT, proj.rhy[LP_CSLOT]);
    if (lp.rec == 2 && lp.bkey >= 0 && !lp.bpend)
        lp_bass_put(lp.step + 1, 0);
    lp.rec = 0;
    lp.pend_bits = 0;
    lp.bpend = lp.bend_pend = 0;
    om_click(0);
}

static void lp_rec(void)
{
    static uint8_t count[OM_RHY_BYTES];     /* a bar of nothing but the tick */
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
    memset(count, 0, sizeof count);
    count[0] = 16;
    count[1] = LP_BEAT;
    om_rhythm_user(LP_CSLOT, count);
    om_set(P_RHYTHM, om_nrhythm() + LP_CSLOT);
    om_play(1);
    om_set(P_RHYTHM, lp_rhythm());          /* next: the loop, when the bar comes round */
    lp.rec = 1;
    lp.rec_t = plat_ms();
    lp.step = 0;
    lp.step_t = plat_ms();
}

static void lp_play(void)
{
    if (om_playing) {
        om_play(0);
        lp_rec_off();
    } else {
        lp_enter();
        om_play(1);
    }
}

/* the step something played now belongs to: this one, or the next when nearer it. -1: not recording */
static int lp_target(void)
{
    int late = plat_ms() - lp.step_t >= lp_step_ms() / 2u;
    if (!om_playing || !lp.rec)
        return -1;
    if (lp.rec == 1)                        /* counting in: only just before the loop's first step */
        return lp.step == 15u && late ? 0 : -1;
    return late ? (lp.step + 1) % (int)LP_STEPS : lp.step;
}

static void lp_pad(int p)
{
    uint32_t bit;
    int target;
    if (p >= LP_NPADS)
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
    if ((target = lp_target()) < 0)
        return;
    if (lp.rec == 2 && target == lp.step) {
        lp_drum_put(target, bit);
        return;
    }
    if (lp.pend_bits && lp.pend != target)
        lp_drum_put(lp.pend, lp.pend_bits);
    lp.pend = (uint8_t)target;
    lp.pend_bits |= (uint8_t)bit;
}

/* -- editing step by step */
static void lp_bass_del(int s)              /* the note starting at s, taken away */
{
    uint8_t n = song.bass[s] & 0x7Fu;
    int i;
    song.bass[s] = 0;
    for (i = 1; i < (int)LP_STEPS && song.bass[(s + i) & 31] == n; i++)
        song.bass[(s + i) & 31] = 0;
}

static void lp_bass_span(int s, int len, int n)   /* note n from step s, len steps: over whatever was there */
{
    int i, e = (s + len) & 31;
    for (i = 0; i < len; i++)
        if (song.bass[(s + i) & 31] & 0x80u)
            lp_bass_del((s + i) & 31);
    song.bass[s] = (uint8_t)(0x80u | (uint32_t)n);
    for (i = 1; i < len; i++)
        song.bass[(s + i) & 31] = (uint8_t)n;
    if (len < (int)LP_STEPS && !(song.bass[e] & 0x80u))
        song.bass[e] = 0;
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
        lp_bass_del(lp.estart);
        lp_bass_span(lp.estart, ((lp.cur - lp.estart) & 31) + 1, lp.bnote);
    } else if (!om_playing && lp.layer == L_DRUMS && song.drum[lp.cur]) {
        om_drum(song.drum[lp.cur]);         /* stopped: the step heard as the cursor reaches it */
    }
}

static void lp_white(int k, int down)
{
    int n = lp_bass_of(k), t;
    if (lp.layer != L_BASS) {
        if (down)
            om_strum(k);
        return;
    }
    if (lp.edit) {                          /* at the cursor: the note put in (held: OCT stretches it) or, */
        if (!down) {                        /* if there already, taken away */
            if (k == lp.bkey) {
                lp.bkey = -1;
                lp.edrag = 0;
                om_bass_note(0);
            }
            return;
        }
        lp.bkey = (int8_t)k;
        om_bass_note(n);
        lp.added = 0;
        lp_touch();
        if (song.bass[lp.cur] == (uint8_t)(0x80u | (uint32_t)n)) {
            lp_bass_del(lp.cur);
            lp.dirty = 1;
            return;
        }
        lp.bnote = (uint8_t)n;
        lp.estart = lp.cur;
        lp.edrag = 1;
        lp_bass_span(lp.cur, 1, n);
        return;
    }
    if (!down) {
        if (k != lp.bkey)
            return;
        lp.bkey = -1;
        om_bass_note(0);
        if ((t = lp_target()) < 0 || lp.rec != 2)
            return;
        if (t == lp.bstart && (lp.bpend || t == lp.step))   /* a note lasts a step at least */
            t = (lp.bstart + 1) % (int)LP_STEPS;
        if (t == lp.step) {
            lp_bass_put(t, 0);
        } else {
            lp.bend = (uint8_t)t;
            lp.bend_pend = 1;
        }
        return;
    }
    lp.bkey = (int8_t)k;
    om_bass_note(n);
    if ((t = lp_target()) < 0)
        return;
    if (lp.bend_pend && lp.bend != t)       /* the last note's end, before this one starts */
        lp_bass_put(lp.bend, 0);
    lp.bend_pend = 0;
    lp.bnote = (uint8_t)n;
    lp.bstart = (uint8_t)t;
    lp.bpend = 0;
    if (lp.rec == 2 && t == lp.step)
        lp_bass_put(t, (uint8_t)(0x80u | (uint32_t)n));
    else
        lp.bpend = 1;
}

static void lp_layer(int l)
{
    if (l >= L_CHORDS) {
        say(LP_LAYER[l], "PRONTO");
        return;
    }
    if (lp.bkey >= 0)
        lp_white(lp.bkey, 0);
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
        if (lp.rec && now - lp.rec_t > 100u)
            lp_rec_off();
        return;
    }
    if (lp.rec == 1 && om_steps != LP_STEPS)
        ;                                   /* still the count-in's bar */
    else if (lp.rec == 1 && s == 0 && s != lp.step) {
        om_rhythm_user(LP_CSLOT, proj.rhy[LP_CSLOT]);
        lp.rec = 2;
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
    if (lp.bend_pend && s == lp.bend) {
        lp_bass_put(s, 0);
        lp.bend_pend = 0;
    }
    if (lp.bpend && s == lp.bstart) {
        lp_bass_put(s, (uint8_t)(0x80u | lp.bnote));
        lp.bpend = 0;
    } else if (lp.bkey >= 0 && !lp.bpend && s != lp.bstart) {
        lp_bass_put(s, lp.bnote);           /* held on */
    }
}

static int lp_glows(int k) { return plat_ms() - lp.hit_t[k] < 150u; }

/* -- the screen: the loop's 32 steps from left to right. The layers' tabs on top, a row for each drum, the bass
 * below them (higher notes higher), and the step playing marked */
#define LP_X0 8
#define LP_CW 7                         /* a step's width */
#define LP_TAB_H 15
#define LP_DY 19                        /* the drums' rows */
#define LP_DH 12
#define LP_BY 83                        /* the bass's lane */
#define LP_BH 42
#define K_LBASS RGB(64, 112, 216)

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
    return l == L_DRUMS ? K_RHY : l == L_BASS ? K_LBASS : l == L_CHORDS ? K_CHORD : K_HARP;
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

static int32_t lp_bass_y(int n)             /* the top of note n's bar */
{
    int k = lp_bass_key(n);
    return LP_BY + LP_BH - 4 - (k < 0 ? 0 : k) * (LP_BH - 5) / (LP_NBASS - 1);
}

static void lp_draw_bass(void)
{
    int8_t snd[LP_STEPS];
    int i, note = -1;
    for (i = 0; i < 2 * (int)LP_STEPS; i++) {   /* what sounds at each step (twice round: a note across the end) */
        uint8_t c = song.bass[i & 31];
        if (c & 0x80u)
            note = c & 0x7F;
        else if (!c)
            note = -1;
        if (i >= (int)LP_STEPS)
            snd[i - (int)LP_STEPS] = (int8_t)note;
    }
    for (i = 0; i < (int)LP_STEPS; i++) {   /* a bar as long as the note, a gap before each new one */
        int st = song.bass[i] & 0x80u ? 1 : 0;
        if (snd[i] >= 0)
            cv_rect(LP_X0 + i * LP_CW + st, lp_bass_y(snd[i]), LP_CW - st, 4, K_LBASS);
    }
}

static void lp_draw(void)
{
    uint32_t h = 2166136261u, i, k, glow = 0;
    int cur = om_playing && lp.rec != 1 ? om_step : -1;
    for (k = 0; k < LP_NPADS; k++)
        glow |= (uint32_t)lp_glows((int)k) << k;
    for (i = 0; i < LP_STEPS; i++)
        h = hash(h, song.drum[i] | (uint32_t)song.bass[i] << 8 | i << 16);
    h = hash(h, (uint32_t)(cur + 1) | (uint32_t)lp.rec << 8 | proj.dark << 10 | glow << 12 | (uint32_t)om_playing << 20 |
                    (uint32_t)lp.layer << 21 | (uint32_t)lp.edit << 23 | (uint32_t)lp.cur << 24);
    if (lp.rec == 1)
        h = hash(h, om_step / LP_BEAT);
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
    if (lp.rec == 2)                        /* recording: a red line under the tabs */
        cv_rect(0, LP_TAB_H + 1, 240, 2, K_RHY);
    if (cur >= 0)                           /* the step playing */
        cv_rect(LP_X0 + cur * LP_CW, LP_DY - 1, LP_CW, LP_BY + LP_BH - LP_DY + 1, K_LINE);
    if (lp.edit) {                          /* the cursor: a frame round its step */
        int32_t x = LP_X0 + lp.cur * LP_CW, y = LP_DY - 2, hh = LP_BY + LP_BH - LP_DY + 3;
        cv_rect(x - 1, LP_TAB_H + 1, LP_CW + 2, 2, K_TEXT);
        cv_rect(x - 1, y, 1, hh, K_TEXT);
        cv_rect(x + LP_CW, y, 1, hh, K_TEXT);
    }
    for (i = 0; i <= LP_STEPS; i += LP_BEAT)   /* the beats, the bars stronger */
        cv_rect(LP_X0 + (int32_t)i * LP_CW - (i % 16u ? 0 : 1), LP_DY, i % 16u ? 1 : 2, LP_BY + LP_BH - LP_DY,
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
    cv_rect(LP_X0, LP_BY - 2, (int32_t)LP_STEPS * LP_CW, 1, K_LINE);
    lp_disc(3, LP_BY + LP_BH / 2, 2, K_LBASS);
    lp_draw_bass();
    if (lp.edit) {
        char t[24] = "Editar: paso ";
        itoa_u(lp.cur + 1u, t + 13);
        cv_text(4, LP_BY + LP_BH + 2, &FONT_XS, t, K_TEXT);
        cv_text(150, LP_BY + LP_BH + 2, &FONT_XS, "OCT - + mueve", K_DIM);
    } else if (lp.layer == L_DRUMS) {       /* what the keys play */
        int32_t x = 4;
        for (k = 0; k < LP_NPADS; k++) {
            cv_text(x, LP_BY + LP_BH + 2, &FONT_XS, LP_NAME[k], glow >> k & 1u ? K_TEXT : lp_color((int)k));
            x += text_w(&FONT_XS, LP_NAME[k]) + 9;
        }
    } else {
        cv_text(4, LP_BY + LP_BH + 2, &FONT_XS, "Teclas blancas: el bajo", K_LBASS);
    }
    if (lp.rec == 1) {                      /* counting in: 4 3 2 1 */
        char t[2] = {(char)('4' - om_step / LP_BEAT % 4u), 0};
        int32_t cy = LP_DY + (LP_BY + LP_BH - LP_DY) / 2;
        lp_disc(120, cy, 22, K_BG);
        text_c(120, cy - FONT_L.h / 2, &FONT_L, t, K_RHY);
    }
    cv_blit(0, MAIN_Y);
}
