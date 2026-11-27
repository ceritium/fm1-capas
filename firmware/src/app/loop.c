/* SPDX-License-Identifier: GPL-3.0-only */
/* LOOP (Capas): a song of two bars, filled a layer at a time. FX picks the drums: the first five black keys hit
 * them. SEL picks the bass: the white keys play it, a major scale up from C2. While REC records, each hit and
 * note goes to the nearest step. The drums play as the player's last rhythm (LP_SLOT), the bass from the song's
 * table (om_layers). REC from stopped counts a bar in first. Every time round that adds something can be undone
 * (EDIT), and so can clearing a layer (EDIT held). HOME goes to Jambox's pages, and held, back here. The song is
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
#define SONG_FORMAT 1u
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
    if (song.magic != SONG_MAGIC || song.format != SONG_FORMAT)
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
    if (plat_store_load(OBJ_SONG, &song, sizeof song) != (int)sizeof song || !song_ok()) {
        memset(&song, 0, sizeof song);
        song.magic = SONG_MAGIC;
        song.format = SONG_FORMAT;
    }
    om_layers(lp_rhythm(), song.bass);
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

static void lp_white(int k, int down)
{
    int n = lp_bass_of(k), t;
    if (lp.layer != L_BASS) {
        if (down)
            om_strum(k);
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

/* -- the screen: a clock of the loop's 32 steps, the step 0 on top. A ring for each drum, and inside them the
 * bass, nearer the rim the higher it is */
#define LP_CX 140
#define LP_CY 72
static const int16_t LP_COS[LP_STEPS] = {0, 200, 392, 569, 724, 851, 946, 1004, 1024, 1004, 946, 851, 724, 569, 392, 200,
                                         0, -200, -392, -569, -724, -851, -946, -1004, -1024, -1004, -946, -851, -724,
                                         -569, -392, -200};
static const int16_t LP_SIN[LP_STEPS] = {-1024, -1004, -946, -851, -724, -569, -392, -200, 0, 200, 392, 569, 724, 851,
                                         946, 1004, 1024, 1004, 946, 851, 724, 569, 392, 200, 0, -200, -392, -569,
                                         -724, -851, -946, -1004};
static const uint8_t LP_RING[LP_NPADS] = {66, 60, 54, 48, 42};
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

static int32_t lp_x(int i, int r) { return LP_CX + r * LP_COS[i & 31] / 1024; }
static int32_t lp_y(int i, int r) { return LP_CY + r * LP_SIN[i & 31] / 1024; }
static int lp_bass_r(int n) { int k = lp_bass_key(n); return 15 + (k < 0 ? 0 : k) * 21 / (LP_NBASS - 1); }

static void lp_draw_bass(int cur)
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
    for (i = 0; i < (int)LP_STEPS; i++) {
        int j = (i + 1) & 31, r;
        if (snd[i] < 0)
            continue;
        r = lp_bass_r(snd[i]);
        if (snd[j] == snd[i] && !(song.bass[j] & 0x80u)) {   /* held on: a thick arc */
            int d;
            for (d = -1; d <= 1; d++)
                cv_line(lp_x(i, r + d), lp_y(i, r + d), lp_x(j, r + d), lp_y(j, r + d), K_LBASS);
        }
        if (song.bass[i] & 0x80u)
            lp_disc(lp_x(i, r), lp_y(i, r), i == cur ? 4 : 3, K_LBASS);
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
                    (uint32_t)lp.layer << 21);
    if (lp.rec == 1)
        h = hash(h, om_step / LP_BEAT);
    if (h == ui.sig[1])
        return;
    ui.sig[1] = h;
    cv_begin(240, MAIN_H, K_BG);
    for (k = 0; k < LP_NLAYERS; k++) {      /* the layers, the one in use marked */
        int32_t y = 2 + (int32_t)k * 15, on = (int)k == lp.layer;
        lp_disc(7, y + 7, on ? 4 : 2, on ? lp_layer_color((int)k) : K_DIM);
        cv_text(15, y, &FONT_XS, LP_LAYER[k], on ? K_TEXT : K_DIM);
    }
    cv_rect(4, 64, 56, 1, K_LINE);
    if (lp.layer == L_DRUMS) {
        for (k = 0; k < LP_NPADS; k++) {    /* the drums, and their keys' colours */
            int32_t y = 68 + (int32_t)k * 15;
            lp_disc(7, y + 7, glow >> k & 1u ? 5 : 3, lp_color((int)k));
            cv_text(15, y, &FONT_XS, LP_NAME[k], glow >> k & 1u ? K_TEXT : K_DIM);
        }
    } else {
        cv_text(6, 70, &FONT_XS, "Teclas", K_DIM);
        cv_text(6, 85, &FONT_XS, "blancas", K_DIM);
    }
    for (i = 0; i < LP_STEPS; i += LP_BEAT)  /* the beats, the bar's first bigger */
        cv_rect(lp_x((int)i, 71) - 1, lp_y((int)i, 71) - 1, i % 16u ? 2 : 3, i % 16u ? 2 : 3, i % 16u ? K_DIM : K_TEXT);
    for (i = 0; i < LP_STEPS; i++)
        for (k = 0; k < LP_NPADS; k++)
            cv_rect(lp_x((int)i, LP_RING[k]), lp_y((int)i, LP_RING[k]), 1, 1, K_LINE);
    if (cur >= 0)
        cv_line(LP_CX, LP_CY, lp_x(cur, 69), lp_y(cur, 69), K_DIM);
    lp_draw_bass(cur);
    for (i = 0; i < LP_STEPS; i++) {
        uint8_t d = song.drum[i];
        for (k = 0; k < LP_NPADS; k++)
            if (d >> LP_DRUM[k] & 1u)
                lp_disc(lp_x((int)i, LP_RING[k]), lp_y((int)i, LP_RING[k]), (int)i == cur ? 3 : 2, lp_color((int)k));
    }
    if (lp.rec == 1) {                      /* counting in: 4 3 2 1 */
        char t[2] = {(char)('4' - om_step / LP_BEAT % 4u), 0};
        text_c(LP_CX, LP_CY - FONT_L.h / 2, &FONT_L, t, K_RHY);
    } else if (lp.rec == 2) {
        lp_disc(LP_CX, LP_CY, 6, K_RHY);
    } else if (om_playing) {
        lp_disc(LP_CX, LP_CY, 3, K_DIM);
    } else {                                /* a play sign */
        for (i = 0; i < 12u; i++)
            cv_rect(LP_CX - 4 + (int32_t)i, LP_CY - 7 + (int32_t)i * 7 / 12, 1, 14 - (int32_t)i * 14 / 12, K_DIM);
    }
    if (lp.rec)
        cv_text(210, 2, &FONT_S, "REC", K_RHY);
    cv_blit(0, MAIN_Y);
}
