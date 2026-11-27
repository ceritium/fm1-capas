/* SPDX-License-Identifier: GPL-3.0-only */
/* Jambox's screen, part by part, for apps that explain it: one line a part, "id x y w h arg", placed as ui.c's
 * draw_header, draw_main, draw_seq and draw_knobs place them. In the unity build after ui.c (editor.c's GUIDE), so
 * no stdio: the firmware has none */
static char jg_buf[2560];
static int jg_n;

static void jg_cat(char *d, int max, const char *s)
{
    int n = str_len_(d);
    while (*s && n < max - 1)
        d[n++] = *s++;
    d[n] = 0;
}
static void jg_cati(char *d, int max, int v)
{
    char t[12];
    if (v < 0) {
        jg_cat(d, max, "-");
        v = -v;
    }
    itoa_u((uint32_t)v, t);
    jg_cat(d, max, t);
}
static void jg_add(const char *id, int x, int y, int w, int h, const char *arg)
{
    char l[160];
    int i;
    if (jg_n > (int)sizeof jg_buf - (int)sizeof l)
        return;
    l[0] = 0;
    jg_cat(l, sizeof l, id);
    for (i = 0; i < 4; i++) {
        jg_cat(l, sizeof l, " ");
        jg_cati(l, sizeof l, i == 0 ? x : i == 1 ? y : i == 2 ? w : h);
    }
    jg_cat(l, sizeof l, " ");
    jg_cat(l, sizeof l, arg ? arg : "");
    for (i = 0; l[i]; i++)
        jg_buf[jg_n++] = l[i];
    jg_buf[jg_n++] = '\n';
    jg_buf[jg_n] = 0;
}
#define JG_FMT(d, ...) ((d)[0] = 0, __VA_ARGS__)

static const char *jx_guide(void)
{
    char t[24], a[64], name[16];
    int v = ui.view, x, w, k;
    jg_n = 0;
    jg_buf[0] = 0;
    if (plat_ms() < ui.msg_until) {
        JG_FMT(a, jg_cat(a, sizeof a, ui.msg[0]), jg_cat(a, sizeof a, " "), jg_cat(a, sizeof a, ui.msg[1]));
        jg_add("msg", 4, 2, 232, 24, a);
    } else {
        jg_add("page", 8, 4, text_w(&FONT_B, VIEW_NAME[v]) + 4, FONT_B.h + 4, VIEW_NAME[v]);
        x = 232;
        if (om_ext)
            JG_FMT(t, jg_cat(t, sizeof t, "EXT"));
        else
            itoa_u((uint32_t)proj.par[P_TEMPO], t);
        w = text_w(&FONT_S, t);
        x -= w;
        jg_add(om_ext ? "ext" : "tempo", x - 2, 4, w + 4, FONT_S.h + 4, t);
        if (!om_rec) {
            const char *r = om_rhythm(proj.par[P_RHYTHM])->name;
            w = text_w(&FONT_S, r);
            x -= 8 + w;
            jg_add("rhythm", x - 2, 4, w + 4, FONT_S.h + 4, r);
        }
        x -= 16;
        jg_add(om_playing ? "playing" : ui.armed ? "armed" : "stopped", x - 2, 6, 14, 16, "");
        x = 18 + text_w(&FONT_B, VIEW_NAME[v]);
        if (proj.hold) {
            w = text_w(&FONT_XS, "HOLD") + 10;
            jg_add("hold", x, 6, w, 16, "");
            x += w + 4;
        }
        if (proj.sync) {
            w = text_w(&FONT_XS, "SYNC") + 10;
            jg_add("sync", x, 6, w, 16, "");
            x += w + 4;
        }
        if (proj.seq_on || v == V_SEQ) {
            t[0] = 0;
            if (!proj.seq_on) {
                jg_cat(t, sizeof t, "OFF");
            } else {
                jg_cat(t, sizeof t, "SEQ ");
                if (seq_plays() && om_seq_trk != proj.seq_trk) {
                    jg_cati(t, sizeof t, om_seq_trk + 1);
                    jg_cat(t, sizeof t, ">");
                }
                jg_cati(t, sizeof t, proj.seq_trk + 1);
            }
            w = text_w(&FONT_XS, t) + 10;
            jg_add(proj.seq_on ? "seq" : "seqoff", x, 6, w, 16, t);
            x += w + 4;
        }
        if (om_rec) {
            t[0] = 0;
            if (om_rec == 1) {
                int b = om_rec_beat ? om_rec_beat : 4, left = om_rec_len ? (om_rec_len - om_rec_pos + b) / b : 0;
                jg_cat(t, sizeof t, "COUNT ");
                jg_cati(t, sizeof t, left < 1 ? 1 : left > 9 ? 9 : left);
            } else {
                jg_cat(t, sizeof t, proj.mel_layer ? "REC+" : "REC");
            }
            w = text_w(&FONT_XS, t) + 10;
            jg_add(om_rec == 1 ? "count" : "rec", x, 6, w, 16, t);
            x += w + 4;
        }
        if (ui.dirty)
            jg_add("dirty", x - 3, 9, 11, 11, "");
    }
    if (om_rec && om_rec_len)
        jg_add("recbar", 6, 22, 228, 7, "");
    {   /* the chord, its notes, the chord set and what is beside it */
        uint8_t hp[OM_NSTR], cn[OM_NCHORD], bn;
        const char *tn = OM_TYPE_NAME[ui.type];
        char notes[24];
        int i, j = 0;
        chord_name(ui.root, ui.type, a);
        for (i = 0; i < (int)sizeof name - 1 && a[i]; i++)
            name[i] = a[i];
        name[i] = 0;
        name[str_len_(name) - str_len_(tn)] = 0;
        w = text_w(&FONT_L, name) + 2 + text_w(&FONT_B, tn) + (ui.inv > INV_ROOT ? 24 : 0);
        jg_add("chord", 9, 30, w + 6, FONT_L.h + 2, a);
        om_voicing_inv(ui.root, ui.type, ui.inv, proj.par[P_TRANSPOSE], proj.par[P_OCTAVE], hp, cn, &bn);
        for (i = 0; i < 3; i++) {
            const char *n = OM_NOTE_NAME[cn[i] % 12];
            if (i)
                notes[j++] = ' ';
            while (*n)
                notes[j++] = *n++;
        }
        notes[j] = 0;
        w = text_w(&FONT_S, notes);
        jg_add("notes", 240 - 12 - w - 2, 28 + 12, w + 4, FONT_S.h + 4, notes);
        JG_FMT(t, jg_cat(t, sizeof t, "SET "), jg_cati(t, sizeof t, proj.set + 1));
        w = text_w(&FONT_XS, t);
        x = 240 - 12 - w;
        jg_add("set", x - 2, 28, w + 4, FONT_XS.h + 2, t);
        if (v == V_SEQ) {
            JG_FMT(t, jg_cat(t, sizeof t, "TRACK "), jg_cati(t, sizeof t, proj.seq_trk + 1),
                   jg_cat(t, sizeof t, seq_half() ? "  17-32" : "  1-16"));
            w = text_w(&FONT_XS, t);
            jg_add("track", x - 6 - w - 2, 28, w + 4, FONT_XS.h + 2, t);
        } else if (v == V_MELODY) {
            int note = om_mel_note;
            JG_FMT(t, jg_cat(t, sizeof t, "MELODY"));
            if (proj.mel && om_mel_level > 0.2f) {
                jg_cat(t, sizeof t, " ");
                jg_cat(t, sizeof t, OM_NOTE_NAME[note % 12]);
                jg_cati(t, sizeof t, (note / 12 - 1) % 10);
            }
            w = text_w(&FONT_XS, t);
            jg_add("melnote", x - 6 - w - 2, 28, w + 4, FONT_XS.h + 2, t);
        } else if (proj.plate) {
            const char *m = proj.plate == PL_CHORD ? "REL SCALE" : proj.plate == PL_LINEAR ? "LINEAR" : "SCALE";
            w = text_w(&FONT_XS, m);
            jg_add("plate", x - 6 - w - 2, 28, w + 4, FONT_XS.h + 2, m);
        }
#ifdef JX_SND_X
        if (v == V_PLAY) {                          /* the sounds by the chord, as draw_main names them */
            int32_t e = 12 + text_w(&FONT_L, name) + 2 + text_w(&FONT_B, tn) + (ui.inv > INV_ROOT ? 26 : 0);
            int32_t sx = e + 10 > JX_SND_X ? e + 10 : JX_SND_X;
            const char *sn = om_voice_name(proj.voice), *cn2 = om_cvoice_name(proj.cvoice);
            jg_add("sound", sx - 2, 28 + JX_SND_Y, text_w(&FONT_XS, sn) + 4, FONT_XS.h + 2, sn);
            jg_add("csound", sx - 2, 28 + JX_SND_Y + 13, text_w(&FONT_XS, cn2) + 4, FONT_XS.h + 2, cn2);
        }
#endif
    }
    if (v == V_RHYTHM) {
        const om_rhythm_t *r = om_rhythm(proj.par[P_RHYTHM]);
        int cw = 224 / r->len, x0 = 120 - cw * r->len / 2, rowh = 62 / 6;
        jg_add("drums", x0, 28 + 44, cw * r->len, rowh * 5, r->name);
        jg_add("bassline", x0, 28 + 44 + rowh * 5, cw * r->len, rowh, "");
    } else if (v == V_SEQ) {
        int len = seq_len(), i0 = seq_half() * 16;
        for (k = 0; k < 16; k++) {
            int i = i0 + k, in = i < len;
            a[0] = 0;
            jg_cati(a, sizeof a, i + 1);
            if (in) {
                chord_name((int)(SQ_ROOT(i) + (uint32_t)seq_key()) % 12, (int)SQ_TYPE(i), name);
                jg_cat(a, sizeof a, "|");
                jg_cat(a, sizeof a, name);
                jg_cat(a, sizeof a, "|");
                jg_cati(a, sizeof a, (int)SQ_BEATS(i));
                jg_cat(a, sizeof a, "|");
                if (om_rec_step_ui() == i) jg_cat(a, sizeof a, "rec,");
                if (ui.seq_sel == i) jg_cat(a, sizeof a, "cursor,");
                if (seq_plays() && om_seq_trk == proj.seq_trk && om_seq_at == i) jg_cat(a, sizeof a, "playing,");
                if (SQ_NOTES(i)) jg_cat(a, sizeof a, "own,");
                else if (SQ_MEL[i]) jg_cat(a, sizeof a, "made,");
            } else {
                jg_cat(a, sizeof a, "|||");
                if (ui.seq_sel == i) jg_cat(a, sizeof a, "cursor,");
            }
            jg_add(in ? "cell" : "empty", 8 + (k % 8) * 28, 28 + 45 + (k / 8) * 32, 27, 30, a);
        }
    } else {
        jg_add("strings", 6, 28 + 42, 228, 58, "");
    }
    {   /* the chord buttons as draw_pads shows them: "framed|sounding|root,type,inversion|..." (-1: none) */
        char pa[140];
        pa[0] = 0;
        jg_cati(pa, sizeof pa, v == V_PADS ? ui.pad_sel : -1);
        jg_cat(pa, sizeof pa, "|");
        jg_cati(pa, sizeof pa, ui.pad >= 0 ? ui.pad : -1);
        for (k = 0; k < NPADS; k++) {
            chord_name(proj.pad_root[proj.set][k], 0, name);
            jg_cat(pa, sizeof pa, "|");
            jg_cat(pa, sizeof pa, name);
            jg_cat(pa, sizeof pa, ",");
            jg_cat(pa, sizeof pa, OM_TYPE_NAME[proj.pad_type[proj.set][k]]);
            jg_cat(pa, sizeof pa, ",");
            jg_cati(pa, sizeof pa, proj.pad_inv[proj.set][k]);
        }
        jg_add("pads", 3, 28 + 111, 234, 31, pa);
    }
    for (k = 0; k < 4; k++) {
        int kk = VIEW_KNOB[v][k];
        char val[16];
        if (kk == K_NONE)
            continue;
        knob_text(kk, val);
        a[0] = 0;
        jg_cati(a, sizeof a, k + 1);
        jg_cat(a, sizeof a, "|");
        jg_cat(a, sizeof a, VIEW_NAME[v]);
        jg_cat(a, sizeof a, "|");
        jg_cat(a, sizeof a, knob_name(kk));
        jg_cat(a, sizeof a, "|");
        jg_cat(a, sizeof a, val);
        jg_add("knob", k * 60 + 4, 174, 52, 62, a);
    }
    return jg_buf;
}
