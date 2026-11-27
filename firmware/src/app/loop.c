/* SPDX-License-Identifier: GPL-3.0-only */
/* LOOP (Capas): a loop of two bars, filled a layer at a time. The first layer is the drums: the first five
 * black keys hit them, and while REC records each hit goes to the nearest step of the loop, which plays as the
 * player's last rhythm (LP_SLOT). REC from stopped counts a bar in first. Every time round that adds hits can be
 * undone (EDIT), and so can clearing the loop (EDIT held). HOME goes to Jambox's pages, and held, back here.
 * Part of ui.c's unity build. */
#define LP_SLOT (OM_NURHY - 1)
#define LP_CSLOT (OM_NURHY - 2)         /* the count-in, only while it plays */
#define LP_STEPS 32u
#define LP_BEAT 4u
#define LP_UNDO 8
#define LP_NPADS 5
#define LP_HOLD_MS 800u
/* the drums under the first five black keys: their bits in a rhythm (BD CL HH CY SD) */
static const uint8_t LP_DRUM[LP_NPADS] = {0, 4, 2, 1, 3};
static const char *const LP_NAME[LP_NPADS] = {"Bombo", "Caja", "Charles", "Claves", "Plato"};

static struct {
    uint8_t rec;                        /* 0 no, 1 counting in, 2 recording */
    uint8_t step;                       /* om_step as last seen, */
    uint32_t step_t;                    /* and when it began */
    uint8_t added;                      /* this time round added hits (the loop before them is kept) */
    uint8_t pend, pend_bits;            /* hits for the step about to begin: written once it has, so they */
                                        /* sound once */
    uint8_t undo[LP_UNDO][LP_STEPS], nundo, top;
    uint32_t hit_t[LP_NPADS];           /* when each drum last sounded: it glows */
    uint32_t edit_t, home_t;            /* when EDIT went down (held, it clears) and HOME (held: here) */
    uint32_t rec_t;                     /* when REC started it: the engine starts playing a moment later */
} lp;

static uint8_t *lp_cell(int i) { return &proj.rhy[LP_SLOT][2 + OM_RHY_NAME + 2 * i]; }
static int lp_rhythm(void) { return om_nrhythm() + LP_SLOT; }
static uint32_t lp_step_ms(void) { return 15000u / (uint32_t)(proj.par[P_TEMPO] > 0 ? proj.par[P_TEMPO] : 120); }

static void lp_send(void)
{
    om_rhythm_user(LP_SLOT, proj.rhy[LP_SLOT]);
    mark_dirty();
}

static void lp_enter(void)                  /* the loop there, and playing as the rhythm */
{
    uint8_t *p = proj.rhy[LP_SLOT];
    if (p[0] != LP_STEPS || p[1] != LP_BEAT) {
        memset(p, 0, OM_RHY_BYTES);
        p[0] = LP_STEPS;
        p[1] = LP_BEAT;
        memcpy(p + 2, "Mi ritmo", OM_RHY_NAME);
        lp_send();
    }
    if (proj.par[P_RHYTHM] != lp_rhythm()) {
        proj.par[P_RHYTHM] = (int16_t)lp_rhythm();
        om_set(P_RHYTHM, lp_rhythm());
        mark_dirty();
    }
}

static void lp_snap(void)
{
    int i;
    lp.top = (uint8_t)((lp.top + 1u) % LP_UNDO);
    for (i = 0; i < (int)LP_STEPS; i++)
        lp.undo[lp.top][i] = *lp_cell(i);
    if (lp.nundo < LP_UNDO)
        lp.nundo++;
}

static void lp_write(int i, uint32_t bits)
{
    uint8_t *c = lp_cell(i);
    if ((*c & bits) == bits)
        return;
    if (!lp.added) {
        lp_snap();
        lp.added = 1;
    }
    *c |= (uint8_t)bits;
    lp_send();
}

static void lp_undo(void)
{
    int i;
    if (!lp.nundo) {
        say("NADA QUE", "DESHACER");
        return;
    }
    for (i = 0; i < (int)LP_STEPS; i++)
        *lp_cell(i) = lp.undo[lp.top][i];
    lp.top = (uint8_t)((lp.top + LP_UNDO - 1u) % LP_UNDO);
    lp.nundo--;
    lp.added = 0;
    lp.pend_bits = 0;
    lp_send();
    say("DESHECHO", 0);
}

static void lp_clear(void)
{
    int i, any = 0;
    for (i = 0; i < (int)LP_STEPS; i++)
        any |= *lp_cell(i);
    if (!any)
        return;
    lp_snap();
    for (i = 0; i < (int)LP_STEPS; i++)
        *lp_cell(i) = 0;
    lp.added = 0;
    lp.pend_bits = 0;
    lp_send();
    say("BORRADO", "EDIT: DESHACER");
}

static void lp_rec_off(void)
{
    if (lp.rec == 1)                        /* the slot the count-in borrowed */
        om_rhythm_user(LP_CSLOT, proj.rhy[LP_CSLOT]);
    lp.rec = 0;
    lp.pend_bits = 0;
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

static void lp_pad(int p)
{
    uint32_t bit, now = plat_ms(), late;
    int target;
    if (p >= LP_NPADS)
        return;
    bit = 1u << LP_DRUM[p];
    om_drum((int)bit);
    if (!om_playing || !lp.rec)
        return;
    late = now - lp.step_t >= lp_step_ms() / 2u;  /* nearer the next step than the one sounding */
    if (lp.rec == 1) {                      /* counting in: only a hit just before the loop's first step */
        if (lp.step != 15u || !late)
            return;
        target = 0;
    } else {
        target = late ? (lp.step + 1) % (int)LP_STEPS : lp.step;
    }
    if (lp.rec == 2 && target == lp.step) {
        lp_write(target, bit);
        return;
    }
    if (lp.pend_bits && lp.pend != target)
        lp_write(lp.pend, lp.pend_bits);
    lp.pend = (uint8_t)target;
    lp.pend_bits |= (uint8_t)bit;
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
        lp_write(s, lp.pend_bits);
        lp.pend_bits = 0;
    }
}

static int lp_glows(int k) { return plat_ms() - lp.hit_t[k] < 150u; }

/* -- the screen: a clock of the loop's 32 steps, the step 0 on top, a ring for each drum */
#define LP_CX 136
#define LP_CY 72
static const int16_t LP_COS[LP_STEPS] = {0, 200, 392, 569, 724, 851, 946, 1004, 1024, 1004, 946, 851, 724, 569, 392, 200,
                                         0, -200, -392, -569, -724, -851, -946, -1004, -1024, -1004, -946, -851, -724,
                                         -569, -392, -200};
static const int16_t LP_SIN[LP_STEPS] = {-1024, -1004, -946, -851, -724, -569, -392, -200, 0, 200, 392, 569, 724, 851,
                                         946, 1004, 1024, 1004, 946, 851, 724, 569, 392, 200, 0, -200, -392, -569,
                                         -724, -851, -946, -1004};
static const uint8_t LP_RING[LP_NPADS] = {62, 52, 42, 32, 22};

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

static void lp_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t dy, w;
    for (dy = -r; dy <= r; dy++) {
        for (w = 0; (w + 1) * (w + 1) + dy * dy <= r * r + r; w++)
            ;
        cv_rect(cx - w, cy + dy, 2 * w + 1, 1, c);
    }
}

static int32_t lp_x(int i, int r) { return LP_CX + r * LP_COS[i] / 1024; }
static int32_t lp_y(int i, int r) { return LP_CY + r * LP_SIN[i] / 1024; }

static void lp_draw(void)
{
    uint32_t h = 2166136261u, i, k, glow = 0;
    int cur = om_playing && lp.rec != 1 ? om_step : -1;
    for (k = 0; k < LP_NPADS; k++)
        glow |= (uint32_t)lp_glows((int)k) << k;
    for (i = 0; i < LP_STEPS; i++)
        h = hash(h, *lp_cell((int)i) | i << 8);
    h = hash(h, (uint32_t)(cur + 1) | (uint32_t)lp.rec << 8 | proj.dark << 10 | glow << 12 | (uint32_t)om_playing << 20);
    if (lp.rec == 1)
        h = hash(h, om_step / LP_BEAT);
    if (h == ui.sig[1])
        return;
    ui.sig[1] = h;
    cv_begin(240, MAIN_H, K_BG);
    for (k = 0; k < LP_NPADS; k++) {        /* the drums, and their keys' colours */
        int32_t y = 10 + (int32_t)k * 26;
        lp_disc(10, y + 6, glow >> k & 1u ? 6 : 4, lp_color((int)k));
        cv_text(20, y, &FONT_XS, LP_NAME[k], glow >> k & 1u ? K_TEXT : K_DIM);
    }
    for (i = 0; i < LP_STEPS; i += LP_BEAT)  /* the beats, the bar's first bigger */
        cv_rect(lp_x((int)i, 68) - 1, lp_y((int)i, 68) - 1, i % 16u ? 2 : 3, i % 16u ? 2 : 3, i % 16u ? K_DIM : K_TEXT);
    for (i = 0; i < LP_STEPS; i++)
        for (k = 0; k < LP_NPADS; k++)
            cv_rect(lp_x((int)i, LP_RING[k]), lp_y((int)i, LP_RING[k]), 1, 1, K_LINE);
    if (cur >= 0)
        cv_line(LP_CX, LP_CY, lp_x(cur, 66), lp_y(cur, 66), K_DIM);
    for (i = 0; i < LP_STEPS; i++) {
        uint8_t d = *lp_cell((int)i);
        for (k = 0; k < LP_NPADS; k++)
            if (d >> LP_DRUM[k] & 1u)
                lp_disc(lp_x((int)i, LP_RING[k]), lp_y((int)i, LP_RING[k]), (int)i == cur ? 4 : 3, lp_color((int)k));
    }
    if (lp.rec == 1) {                      /* counting in: 4 3 2 1 */
        char t[2] = {(char)('4' - om_step / LP_BEAT % 4u), 0};
        text_c(LP_CX, LP_CY - FONT_L.h / 2, &FONT_L, t, K_RHY);
    } else if (lp.rec == 2) {
        lp_disc(LP_CX, LP_CY, 8, K_RHY);
    } else if (om_playing) {
        lp_disc(LP_CX, LP_CY, 4, K_DIM);
    } else {                                /* a play sign */
        for (i = 0; i < 12u; i++)
            cv_rect(LP_CX - 4 + (int32_t)i, LP_CY - 7 + (int32_t)i * 7 / 12, 1, 14 - (int32_t)i * 14 / 12, K_DIM);
    }
    if (lp.rec)
        cv_text(206, 4, &FONT_S, "REC", K_RHY);
    cv_blit(0, MAIN_Y);
}
