/* SPDX-License-Identifier: GPL-3.0-only */
/* Drumtonic's FM-1 panel (app_fm1.c includes it): the interface for one drum machine of 10 channels. Its six rules:
 *
 *   1  three bands: the 4 knobs on top (level with the real ones), the page in the middle, the state at the bottom
 *   2  the black keys: 1-10 mute the channel on LIVE (HOME), pick it on every other page;
 *      11 held + white keys = accents. With REC on, the channels are white keys 1-10 (they play and
 *      record)
 *   3  the three left encoders, on every page: SELECT the channel (1-10, then ALL), PRESETS (on SEQ) the part's length
 *      (longer copies the steps; back to where it started, the original), ALGORITHM moves the channel's steps (ALL:
 *      every channel's); with a step held, ALGORITHM is its condition (clockwise 95..5 %, anticlockwise FILL, NOT
 *      FILL, then the cycles 1:2 .. 8:8; 100 % in the middle). In a list: SELECT the row, ALGORITHM the value
 *   4  a button opens one page; again, the next bank of knobs (the dots under the knobs). The open page's button is
 *      lit, the others that open something glow
 *   5  hold a step and turn: on SOUND a knob locks that step's value (a p-lock), ALGORITHM sets its condition
 *   6  combinations of three kinds only: GLO (let go alone: copy; + a key: paste there; + REC: clear; + a knob: its motion and
 *      LFO go; + a white key on MIX: save the kit), HOME + (a white key: a pattern from any page; a black key: solo;
 *      REC: the pattern as last saved), holding (a step; LFO + a knob puts an LFO on it; black 11 + whites). SEL
 *      held: FILL, as long as it is held
 *
 *   HOME   LIVE: white keys = patterns (OCT-/OCT+: 1-16, 17-32; hold one and tap others: a chain, in that order);
 *          TEMPO, SWING, the master's RESO and FILTER. Again: SETTINGS
 *   ENV    MIX: the channel chosen's level, reverb and delay sends, pan; white keys 1-8 = the kits (load; GLO + key: save)
 *   SEQ    STEPS: the 10 x 16 grid (OCT-/OCT+: steps 17-64); RATE, MICRO: with a step held, its micro timing (knob 2,
 *          or OCT-/OCT+ held then), 1/24 of a step a click as Elektron's, 23/24 early .. 23/24 late, stopping at 0 on
 *          its way across; a mark at the cell's bottom
 *   EDIT   SOUND: OSC, MOD, AMP, NOISE, N.ENV, OUT, CHANNEL (level, pan, the sends)
 *   LFO    the pattern's 8 LFOs; SELECT one, its RATE, SHAPE, DEPTH, SYNC
 *   FX     REVERB, REVERB 2, DELAY, DELAY 2, MASTER, COMP
 *   SAVE   everything;  PLAY, REC on the press;  ARP: nothing (no 303 here)
 * A button held alone for 0.9 s shows what it does on this page. */
#include "saira_font.h"

static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t BLACK[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
#define BLACK_ACC 10u                           /* black 11 */
#define UI_NKEY 27u                             /* F3 .. G5 */
#define PANEL_NBTN 14u
static uint8_t key_role[UI_NKEY];               /* 0x10 | white index, 0x20 | black index */

/* ---- graphics B "Blocks": colours, boxes, text */
#define B_BG RGB(0, 0, 0)
#define B_BOX RGB(23, 24, 26)
#define B_ACT RGB(36, 38, 42)
#define B_TRACK RGB(46, 48, 52)
#define B_EMPTY RGB(48, 50, 55)                 /* (1.5:1 on the background, the beats 2.3:1: seen in the half-dark; every */
#define B_BEAT RGB(74, 77, 82)                  /* channel's colour still 3:1 on a beat, WCAG 1.4.11) */
#define B_OUT RGB(18, 19, 20)
#define B_USED RGB(74, 77, 82)
#define B_HEAD RGB(104, 107, 112)               /* the playhead on an empty step: above a beat (1.6:1), and darker than any
                                                 * channel's colour, in grey too */
#define B_TXT RGB(244, 244, 242)
#define B_SEC RGB(142, 145, 150)
#define B_REC RGB(255, 46, 62)
/* the three bands (FM1-INTERFACCIA.md): the knobs 0..73 (cells 58 x 64, the bank's dots at 68), the page 74..207 (its
 * content in the top 136 rows), the state band 216..239; SETTINGS and the library: one list over 0..215, in two strips */
#define TOP_H 74
#define MID_Y 74
#define MID_H 142
#define MID_C 136                               /* (the page's content: the top 136 rows of it) */
#define BOT_Y 216
#define BOT_H 24                                /* (32 until 2026-11-13, its text high with 11 rows empty under it; then
                                                 * 26, the last row of SEQ against it) */
#define BOT_TY 1                                /* (the state band's text: its capitals, 17 px, centred) */
#define SR 14                                   /* STEPS: a row's pitch, a cell's height (13 and 10 until 2026-11-13) */
#define SCH 12                                  /* (the user's choice of 11 and 12: 3 px over the state band) */
#define LIST_STRIP (BOT_Y / 2)
/* Text in a box: FONT_LB's capitals are 11 px from 2 under its y, FONT_SB's 12 px from 2 under (measured): centred in a
 * box of height h at y, LB at y + (h - 11) / 2 - 2, SB at y + (h - 12) / 2 - 2 (2026-11-13: several were 2-8 px high) */

#define B_LFO RGB(184, 255, 61)
#define B_LOCK RGB(255, 176, 32)
#define B_INK RGB(0, 0, 0)
static const uint8_t UI_CH[DRUM_NCH][3] = {     /* each channel's colour here (CH_RGB's hues, light enough for 4.5:1) */
    {255, 107, 74}, {255, 163, 71}, {255, 214, 61}, {140, 224, 74}, {61, 224, 208}, {124, 156, 255},
    {120, 186, 255}, {165, 212, 255},           /* MT, HT: LT's blue, lighter */
    {180, 140, 255}, {255, 111, 181}};
static uint16_t chc(uint32_t c) { return c < DRUM_NCH ? RGB(UI_CH[c][0], UI_CH[c][1], UI_CH[c][2]) : B_TXT; }

static void box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)   /* corners rounded (3 px) */
{
    static const uint8_t IN[3] = {2, 1, 0};
    int32_t r;
    for (r = 0; r < h; r++) {
        int32_t k = r < 3 ? IN[r] : r >= h - 3 ? IN[h - 1 - r] : 0;
        cv_rect(x + k, y + r, w - 2 * k, 1, c);
    }
}
static int32_t tx(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c, uint16_t bg)   /* blended
                                                 * from bg to c */
{
    uint16_t ramp[16];
    int32_t a, r0 = bg >> 11, g0 = bg >> 5 & 63, b0 = bg & 31, r1 = c >> 11, g1 = c >> 5 & 63, b1 = c & 31;
    for (a = 0; a < 16; a++)
        ramp[a] = (uint16_t)(((r0 + (r1 - r0) * a / 15) << 11) | ((g0 + (g1 - g0) * a / 15) << 5) | (b0 + (b1 - b0) * a / 15));
    for (; *s; s++) {
        uint32_t gi = glyph(f, (uint8_t)*s), gx, gy, w = f->bw[gi], bpr = (w + 1u) / 2u;
        const uint8_t *gd = f->data + f->off[gi];
        for (gy = 0; gy < f->h; gy++)
            for (gx = 0; gx < w; gx++) {
                uint32_t v = gd[gy * bpr + gx / 2u];
                v = (gx & 1u) ? (v & 15u) : (v >> 4);
                if (v) cv_pset(x - f->pad + (int32_t)gx, y + (int32_t)gy, ramp[v]);
            }
        x += f->adv[gi];
    }
    return x;
}
static void txr(int32_t xr, int32_t y, const felucca_font_t *f, const char *s, uint16_t c, uint16_t bg)   /* right-aligned */
{
    tx(xr - text_w(f, s), y, f, s, c, bg);
}
static void txc(int32_t xc, int32_t y, const felucca_font_t *f, const char *s, uint16_t c, uint16_t bg)   /* centred */
{
    tx(xc - text_w(f, s) / 2, y, f, s, c, bg);
}

/* ---- the state */
enum { V_LIVE, V_SET, V_MIX, V_STEPS, V_SOUND, V_LFO, V_FX, V_SONG, NVIEW };   /* (V_SONG last: the numbers before it
                                                 * are the tests' "view") */
enum { CB_NONE, CB_PAT, CB_TRACK, CB_STEP, CB_SOUND, CB_LFO, CB_EL };
enum { A_NONE, A_PASTE_PAT, A_PASTE_TRACK, A_CLEAR_PAT, A_CLEAR_TRACK, A_KIT_SAVE, A_FACTORY, A_LIB_SAVE, A_KIT_ERASE, A_RESTORE,
       A_CLEAR_SONG, A_SONG_REC };
static struct {
    uint8_t view, bank[NVIEW], spage, pbank, row, lfo_sel;
    uint8_t song, el;                           /* SONG: the song shown (0..7), the element chosen (its elements: END) */
    uint32_t btn, btn_used, down_t[PANEL_NBTN], turn_t, keys;
    int8_t held;                                /* the step held, -1 none */
    uint8_t held_created, held_used, acc_hold, help, fill;
    uint8_t nr_on, nr_rate;                     /* note repeat (SEQ, ARP): on; its rate, NR_DIV's */
    uint8_t br_mode;                            /* beat repeat (HOME): ARP's tap turns it on, whites 1-4 then repeat */
    int8_t br_k;                                /* (repeating: its length, BR_LEN's, -1: not) */
    uint8_t br_w;                               /* (the white key holding it) */
    uint16_t nr_held, nr_new;                   /* (note repeat: the keys repeating at the last loop; pressed this loop) */
    uint32_t held_t;
    int8_t touched;
    uint8_t touched_kind;                       /* (what knob touched was: knob_touched) */
    uint32_t touch_until;
    uint8_t ask, ask_a, ask_b;
    char ask_q[32];
    uint8_t chain[SEQ_NCHAIN], chain_n;
    int8_t chain_key;
    uint8_t chain_view;                         /* (the page the chain gesture began on) */
    uint8_t clip_kind, clip_pat, clip_ch, clip_step, clip_lfo;
    uint8_t lib_row;
    float gr;                                   /* the COMP page's meter: dB of reduction, held and falling 60 dB/s */
    float mpk, mhold, lim;                      /* the meters (meters_tick), dB, held and falling 60 dB/s: the peak into the
                                                 * limiter, its highest of 2 s, the limiter's cut (>= 0) */
    float cpk[DRUM_NCH], chold[DRUM_NCH];       /* each channel's peak after its level and pan, its highest of 2 s */
    uint32_t mhold_t, chold_t[DRUM_NCH];        /* (when each hold was taken) */
    float cin, cinh;                            /* COMP's: the compressor's input, its highest of 2 s */
    uint32_t cin_t;
    uint32_t gr_t;                            /* the library's row: SND_LIB's, then the user's (LIB_USER) */
    uint32_t enc_t[7], enc_rate[7], djf_t, micro_t, ramp_t;   /* (micro_t: MICRO stopped at 0 then, 0: not; ramp_t:
                                                 * RAMP at FLAT) */
    uint32_t eat_b, eat_k;                      /* the buttons and keys that closed the opening: do nothing until released */
    uint32_t splash, splash_t, cpu;   /* splash: when the opening began (0: over); splash_t: its last frame */
    uint32_t h_top, h_mid, h_bot, h_led, h_midm, mid_t;   /* h_midm, mid_t: the middle band with its meters, when */
    uint32_t big_until;                         /* the big bubble (big()): until then, its two lines, grey: the first */
    char big_l1[10], big_l2[10], copied[24];      /* copied: what GLO let go would copy, for its guide (0: nothing) */
    char clip_name[17];                           /* what is copied: "STEP 3", "BD", "P1" (the guide's PASTE) */
    uint8_t big_grey;
    uint32_t guide_seen;                        /* the buttons whose guide showed in this press */
} ui = {.held = -1, .chain_key = -1, .touched = -1};
static int8_t song_on = -1;                     /* the song the play list is (cued with SEL, or playing), -1: none */
static uint16_t song_list;                      /* (seq.list as the song published it: another one, the song was left) */
static uint8_t song_bpm_wait;                   /* (a jump into it asked for while playing: its tempo as it is taken) */

static void big(const char *a, const char *b, uint32_t grey);
static void big_n(const char *a, const char *pre, int32_t n);
static int32_t guide_btn(void);
static uint32_t cur_pat(void) { return seq.pat; }   /* the pattern edited: the one playing */
static uint32_t one_ch(void) { return set.ch < DRUM_NCH; }
static uint32_t len_ch(void) { return one_ch() ? set.ch : DRUM_NCH; }   /* whose length PRESETS moves */
static uint32_t len_now(uint32_t pat) { return one_ch() ? track_len(pat, set.ch) : pat_len(pat); }

/* ---- the knobs: what each page's banks hold */
enum { R_NONE, R_PARAM, R_LEVEL, R_FX, R_TEMPO, R_SWING, R_RATE, R_LFO, R_MICRO, R_NREP, R_QUANT, R_RATCH, R_RAMP };
typedef struct { uint8_t kind, a; } pref_t;
typedef struct { const char *name; pref_t k[4]; } bank_t;
#define PP(p) {R_PARAM, p}
#define FXP(p) {R_FX, p}
#define NOK {R_NONE, 0}
static const bank_t BANK_LIVE[1] = {{"LIVE", {{R_TEMPO, 0}, {R_SWING, 0}, FXP(FX_M_RESO), FXP(FX_M_FILTER)}}};
static const bank_t BANK_SET[1] = {{"SETTINGS", {NOK, NOK, NOK, NOK}}};
static const bank_t BANK_SONG[1] = {{"SONG", {NOK, NOK, NOK, NOK}}};
static const bank_t BANK_MIX[1] = {{"MIX", {PP(P_LEVEL), PP(P_REV), PP(P_DLY), PP(P_PAN)}}};   /* the channel chosen */
static const bank_t BANK_STEPS[1] = {{"STEPS", {{R_RATE, 0}, {R_MICRO, 0}, {R_NREP, 0}, {R_QUANT, 0}}}};   /* (MICRO: the
                                                 * step held's; REPEAT: note repeat's rate, ARP; QUANT: the part's) */
#define NSOUND 8u
#define B_LIB 7u                                /* SOUND's last bank: the library */
static const bank_t BANK_SOUND[NSOUND] = {
    {"OSC", {PP(P_WAVE), PP(P_FREQ), PP(P_PHASE), PP(P_MIX)}},
    {"MOD", {PP(P_PMODE), PP(P_PAMT), PP(P_PRATE), NOK}},
    {"AMP", {PP(P_OATK), PP(P_ODEC), PP(P_OVEL), NOK}},
    {"NOISE", {PP(P_NFILT), PP(P_NFREQ), PP(P_NQ), PP(P_NSTEREO)}},
    {"N.ENV", {PP(P_NENV), PP(P_NATK), PP(P_NDEC), PP(P_NVEL)}},
    {"OUT", {PP(P_EQF), PP(P_EQG), PP(P_CHOKE), PP(P_DIST)}},
    {"CHANNEL", {PP(P_LEVEL), PP(P_PAN), PP(P_REV), PP(P_DLY)}},
    {"LIBRARY", {NOK, NOK, NOK, NOK}}};          /* (a list: lib_*) */
static const bank_t BANK_LFO[1] = {{"LFO", {{R_LFO, 0}, {R_LFO, 1}, {R_LFO, 2}, {R_LFO, 3}}}};
#define NFXB 6u                                 /* FX's banks */
#define B_REV2 1u                               /* REVERB and REVERB 2 (0, 1): TYPE on ALGORITHM, its name large */
#define B_COMP 5u                               /* FX's COMP page: its meter, MIX on ALGORITHM */
#define B_MASTER 4u                             /* FX's MASTER page: the level into the limiter and its cut */
static const bank_t BANK_FX[NFXB] = {
    {"REVERB", {FXP(FX_RV_DECAY), FXP(FX_RV_PRE), FXP(FX_RV_SIZE), FXP(FX_RV_TONE)}},   /* (no RETURN: unity, fx.c) */
    {"REVERB 2", {FXP(FX_RV_HPF), FXP(FX_RV_MOD), FXP(FX_RV_WIDTH), NOK}},
    {"DELAY", {FXP(FX_DL_TIME), FXP(FX_DL_FDBK), FXP(FX_DL_TONE), FXP(FX_DL_TAPE)}},
    {"DELAY 2", {FXP(FX_DL_HPF), FXP(FX_DL_PING), FXP(FX_DL_REV), FXP(FX_DL_BITS)}},   /* (no RETURN: fixed, fx.c; BITS
                                                 * 2026-11-26) */
    {"MASTER", {FXP(FX_M_DRIVE), FXP(FX_M_FILTER), FXP(FX_M_RESO), FXP(FX_M_GAIN)}},   /* (GAIN: 2026-11-26) */
    {"COMP", {FXP(FX_M_THRESH), FXP(FX_M_RATIO), FXP(FX_M_ATTACK), FXP(FX_M_RELEASE)}}};
static const struct { const bank_t *b; uint8_t n; const char *name; } VIEWS[NVIEW] = {
    {BANK_LIVE, 1, "LIVE"}, {BANK_SET, 1, "SETTINGS"}, {BANK_MIX, 1, "MIX"}, {BANK_STEPS, 1, "STEPS"},
    {BANK_SOUND, NSOUND, "SOUND"}, {BANK_LFO, 1, "LFO"}, {BANK_FX, NFXB, "FX"}, {BANK_SONG, 1, "SONG"}};
static const bank_t *bank_now(void) { return &VIEWS[ui.view].b[ui.bank[ui.view] % VIEWS[ui.view].n]; }
/* STEPS, a step held on one channel: knobs 3 and 4 are its RATCH (hits, 1..8) and RAMP (-100..+100 %) instead of
 * REPEAT and QUANT (the user's choice, 2026-11-23: docs/dev/RATCHET-KNOB.md), as knob 2 is its MICRO */
static const pref_t HELD_K[2] = {{R_RATCH, 0}, {R_RAMP, 0}};
static const pref_t *knob_pref(uint32_t k)     /* knob k (0..3) as it is now */
{
    k &= 3u;
    if (ui.view == V_STEPS && ui.held >= 0 && one_ch() && k >= 2u) return &HELD_K[k - 2u];
    return &bank_now()->k[k];
}
static uint32_t knob_touched(const pref_t *r)  /* r is the knob turned (ui.touched) as it was: RATCH and RAMP turn
                                                 * back into REPEAT and QUANT as the step is let go, and their bubble
                                                 * goes (the others as before: the knob's place) */
{
    return r->kind == ui.touched_kind || (r->kind < R_RATCH && ui.touched_kind < R_RATCH);
}

static uint32_t is_mode(uint32_t p) { return p == P_WAVE || p == P_PMODE || p == P_NFILT || p == P_NENV; }
static uint32_t is_switch(const pref_t *r)
{
    return (r->kind == R_PARAM && (is_mode(r->a) || r->a == P_NSTEREO || r->a == P_CHOKE)) ||
           (r->kind == R_FX && FX_P[r->a].max < 16u) || r->kind == R_RATE || r->kind == R_NREP || (r->kind == R_LFO && r->a != 2u);
}
/* note repeat's rates (SEQ, ARP): hits a half note (seq_fm1.c's seq_nr_div) */
#define NR_N 8u
static const uint8_t NR_DIV[NR_N] = {2, 3, 4, 6, 8, 12, 16, 24};
static const char NR_NAME[NR_N][6] = {"1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T"};
static void nr_set(int32_t r)
{
    ui.nr_rate = (uint8_t)(r < 0 ? 0 : r >= (int32_t)NR_N ? NR_N - 1u : (uint32_t)r);
    seq_nr_div = NR_DIV[ui.nr_rate];
}
static uint32_t knob_ch(const pref_t *r) { return r->kind == R_LEVEL ? r->a : set.ch; }
static uint32_t pref_param(const pref_t *r) { return r->kind == R_LEVEL ? P_LEVEL : r->a; }

static void micro_held_set(int32_t m)           /* the step held's micro timing to m 24ths (0: on the step) */
{
    uint32_t pat = cur_pat();
    m = m > MICRO_MAX ? MICRO_MAX : m < -MICRO_MAX ? -MICRO_MAX : m;
    if (mot_set(pat, set.ch, P_MICRO, (uint32_t)ui.held, m ? (uint32_t)((int32_t)MICRO0 + m) : MOT_NONE)) say("MOTION FULL");
    ui.held_used = 1;
}

static uint32_t quant_get(uint32_t pat)         /* QUANT: the channel's; ALL: the highest */
{
    uint32_t c, q = 0;
    if (one_ch()) return mot_quant[pat % SEQ_NPAT][set.ch];
    for (c = 0; c < DRUM_NCH; c++) if (mot_quant[pat % SEQ_NPAT][c] > q) q = mot_quant[pat % SEQ_NPAT][c];
    return q;
}
static void quant_set(uint32_t pat, int32_t v)  /* QUANT to v %: the channel's; ALL: every channel's */
{
    uint32_t c;
    v = v < 0 ? 0 : v > 100 ? 100 : v;
    for (c = 0; c < DRUM_NCH; c++) if (!one_ch() || c == set.ch) mot_quant[pat % SEQ_NPAT][c] = (uint8_t)v;
}
/* the LFO's SYNC knob: three places, left to right SYNC, TRIG, FREE (the user's order, 2026-11-26), one a click */
static const uint8_t LFO_POS[3] = {LFO_SYNC, LFO_TRIG, LFO_FREE};
static const char *const LFO_POS_N[3] = {"SYNC", "TRIG", "FREE"};
static uint32_t lfo_pos(uint32_t sync) { return sync == LFO_SYNC ? 0u : sync == LFO_TRIG ? 1u : 2u; }
static int32_t clk_bpm(void)                    /* CLOCK EXT: the tempo of the clock coming in, for the screen (0: none).
                                                 * It stays until 0.6 off: one at 122.5 does not flicker */
{
    static int32_t shown;
    float b, d;
    if (!ck_on) return shown = 0;
    b = fx_bpm();
    d = b - (float)shown;
    if (d > 0.6f || d < -0.6f) shown = (int32_t)(b + 0.5f);
    return shown;
}
static uint8_t play_bpm(void)                   /* the tempo playing, as a song keeps it: TEMPO, or the clock's */
{
    int32_t v = set.ext ? clk_bpm() : 0;
    return !v ? set.bpm : (uint8_t)(v < 40 ? 40 : v > 250 ? 250 : v);
}
static int32_t pref_get(const pref_t *r)
{
    uint32_t ch = knob_ch(r) % DRUM_NCH, pat = cur_pat();
    const lfo_t *l = &lfos[pat][ui.lfo_sel % NLFO];
    switch (r->kind) {
    case R_PARAM: case R_LEVEL: {
        uint32_t prm = pref_param(r), v = MOT_NONE;
        if (ui.held >= 0 && ui.view == V_SOUND) v = mot_get(pat, ch, prm, (uint32_t)ui.held);
        return (int32_t)(v != MOT_NONE ? v : mot_base(ch, prm));
    }
    case R_FX: return (int32_t)fx_get(kitx + X_FX, r->a);
    case R_TEMPO: return set.ext ? clk_bpm() : set.bpm;
    case R_SWING: return seq_song.p[pat].swing;
    case R_RATE: return seq_song.p[pat].rate;
    case R_LFO: return !l->used ? 0 : r->a == 0 ? l->rate : r->a == 1 ? l->shape : r->a == 2 ? l->depth : lfo_pos(l->sync);
    case R_MICRO: return ui.held >= 0 && one_ch() ? micro_of(mot_get(pat, ch, P_MICRO, (uint32_t)ui.held)) : 0;
    case R_NREP: return ui.nr_rate;
    case R_QUANT: return (int32_t)quant_get(pat);
    case R_RATCH: return ui.held >= 0 && one_ch() ? (int32_t)ratch_of(mot_get(pat, ch, P_RATCH, (uint32_t)ui.held)) : 1;
    case R_RAMP: return ui.held >= 0 && one_ch() ? ramp_of(mot_get(pat, ch, P_RAMP, (uint32_t)ui.held)) : 0;   /* (-100
                                                 * DOWN 100 % .. +100 UP 100 %) */
    }
    return 0;
}
static uint32_t pref_bar(const pref_t *r)       /* 0..127 for the bar under the value */
{
    int32_t v = pref_get(r);
    switch (r->kind) {
    case R_FX: return (uint32_t)v * 127u / FX_P[r->a].max;
    case R_TEMPO: return v <= 40 ? 0u : v >= 250 ? 127u : (uint32_t)(v - 40) * 127u / 210u;   /* (a MIDI clock: any) */
    case R_SWING: return (uint32_t)(v - 50) * 127u / 25u;
    case R_RATE: return (uint32_t)v * 127u / 3u;
    case R_NREP: return (uint32_t)v * 127u / (NR_N - 1u);
    case R_LFO: return r->a == 0 ? (uint32_t)v * 127u / 9u : r->a == 1 ? (uint32_t)v * 127u / 3u : r->a == 2 ? (uint32_t)(v + 100) * 127u / 200u : (uint32_t)v * 127u / 2u;
    case R_MICRO: return (uint32_t)(v + MICRO_MAX) * 127u / (2u * MICRO_MAX);
    case R_QUANT: return (uint32_t)v * 127u / 100u;
    case R_RATCH: return (uint32_t)(v - 1) * 127u / (RATCH_MAX - 1u);
    case R_RAMP: return (uint32_t)(v + RAMP_MAX) * 127u / (2u * RAMP_MAX);   /* (drawn from the middle: bar_draw) */
    }
    return (uint32_t)v;
}
static const char *pref_name(const pref_t *r)
{
    static const char *const LFON[4] = {"RATE", "SHAPE", "DEPTH", "SYNC"};
    switch (r->kind) {
    case R_PARAM: return r->a == P_REV ? "REV" : r->a == P_DLY ? "DLY" : r->a == P_FREQ ? "PITCH" : r->a == P_PAMT ? "AMT"
                       : r->a == P_PMODE ? "MOD" : PARAM_NAME[r->a];
    case R_LEVEL: return kit.ch[r->a];
    case R_FX: return FX_P[r->a].name;
    case R_TEMPO: return "TEMPO";
    case R_SWING: return "SWING";
    case R_RATE: return "RATE";
    case R_LFO: return LFON[r->a & 3u];
    case R_MICRO: return "MICRO";
    case R_NREP: return "REPEAT";
    case R_QUANT: return "QUANT";
    case R_RATCH: return "RATCH";
    case R_RAMP: return "RAMP";
    }
    return "";
}
static void param_text(char *s, uint32_t p, uint32_t v)
{
    static const char *const WAVE[3] = {"SIN", "TRI", "SAW"}, *const PMOD[3] = {"DEC", "LFO", "RND"},
                      *const FILT[3] = {"LP", "BP", "HP"}, *const ENV[3] = {"EXP", "LIN", "CLAP"};
    switch (p) {
    case P_WAVE: cat(s, WAVE[knob_mode(v)]); break;
    case P_PMODE: cat(s, PMOD[knob_mode(v)]); break;
    case P_NFILT: cat(s, FILT[knob_mode(v)]); break;
    case P_NENV:
        if (v > NENV_V_EXP && v < NENV_V_LIN) cat(catn(s, (int32_t)((v - NENV_V_EXP) * 100u / (NENV_V_LIN - NENV_V_EXP))), "%");
        else cat(s, ENV[knob_mode(v)]);
        break;
    case P_NSTEREO: cat(s, v >= 64u ? "ON" : "OFF"); break;
    case P_CHOKE: if (v >> 5) catn(cat(s, "G"), (int32_t)(v >> 5)); else cat(s, "-"); break;
    case P_PAN: if (v == 64u) cat(s, "C"); else catn(cat(s, v < 64u ? "L" : "R"), (int32_t)(v < 64u ? 64u - v : v - 64u)); break;
    case P_PAMT: case P_EQG: catn(s, (int32_t)v - 64); break;
    default: catn(s, (int32_t)v); break;
    }
}
static void pref_text(char *s, const pref_t *r)
{
    static const char *const RATE_N[SEQ_NRATE] = {"1/16", "1/16T", "1/32", "1/8T"};
    int32_t v = pref_get(r);
    const lfo_t *l = &lfos[cur_pat()][ui.lfo_sel % NLFO];
    *s = 0;
    switch (r->kind) {
    case R_PARAM: case R_LEVEL: param_text(s, pref_param(r), (uint32_t)v); break;
    case R_FX:
        if (r->a == FX_M_FILTER) { if (v < 64) catn(cat(s, "L"), 64 - v); else if (v > 64) catn(cat(s, "H"), v - 64); else cat(s, "OFF"); }   /* (short: one size of figures, LP / HP 1-63) */
        else if (r->a == FX_M_THRESH) catn(s, (v * 48 + 63) / 127 - 48);   /* dB, -48..0 (fx.c c_thr) */
        else if (r->a == FX_DL_BITS) { if (v) catn(s, 13 - v); else cat(s, "OFF"); }   /* (right: fewer bits) */
        else if (r->a == FX_M_GAIN) {           /* half dB: "+3", "-1.5", "0"; "dB" in the name ("-23.5dB" is wider
                                                 * than a knob's cell) */
            int32_t h = v - (int32_t)FX_GAIN0, a = h < 0 ? -h : h;
            s = catn(cat(s, h > 0 ? "+" : h < 0 ? "-" : ""), a / 2);
            if (a & 1) cat(s, ".5");
        }
        else if (r->a == FX_M_ATTACK || r->a == FX_M_RELEASE) {   /* the times fx.c sets: 0.1 .. 100 ms, 10 .. 1500 ms */
            uint32_t t = (uint32_t)((r->a == FX_M_ATTACK ? 1.0f * fx_exp2(fx_pot((uint32_t)v) * 9.966f) : 100.0f * fx_exp2(fx_pot((uint32_t)v) * 7.229f)) + 0.5f);   /* (tenths of a ms) */
            if (t < 100u) cat(catn(cat(catn(s, (int32_t)(t / 10u)), "."), (int32_t)(t % 10u)), "ms");
            else if (t < 10000u) cat(catn(s, (int32_t)((t + 5u) / 10u)), "ms");
            else cat(catn(cat(catn(s, (int32_t)((t + 500u) / 10000u)), "."), (int32_t)((t + 500u) / 1000u % 10u)), "s");
        }
        else if (r->a == FX_RV_HPF || r->a == FX_DL_HPF) {   /* HP IN: the cutoff fx.c's fx_hpa sets, 20 .. 1000 Hz */
            uint32_t hz = (uint32_t)(20.0f * fx_exp2(fx_pot((uint32_t)v) * 5.644f) + 0.5f);
            if (hz >= 1000u) cat(s, "1kHz"); else cat(catn(s, (int32_t)hz), "Hz");
        }
        else if (r->a == FX_RV_PRE) cat(catn(s, v), "ms");
        else if (r->a == FX_RV_SIZE) cat(catn(s, v + 10), "%");   /* (10 .. 100 %) */
        else if (r->a == FX_RV_MOD || r->a == FX_RV_WIDTH || r->a == FX_DL_REV) cat(catn(s, v), "%");
        else if (FX_P[r->a].names) cat(s, FX_P[r->a].names[v]);
        else catn(s, v);
        break;
    case R_TEMPO: if (v) catn(s, v); else cat(s, "---"); break;   /* (CLOCK EXT, no clock in) */
    case R_SWING: cat(catn(s, v), "%"); break;
    case R_RATE: cat(s, RATE_N[v % SEQ_NRATE]); break;
    case R_NREP: cat(s, NR_NAME[(uint32_t)v % NR_N]); break;
    case R_QUANT: cat(catn(s, v), "%"); break;
    case R_RATCH: catn(s, v); break;
    case R_RAMP: {                              /* "-40%" "FLAT" "+40%" (the box and the bubble's big figure; the bubble
                                                 * names it RAMP DOWN / UP: draw_bubble); one hit: no RAMP, - */
        const pref_t h = {R_RATCH, 0};
        if (pref_get(&h) < 2) cat(s, "-");
        else if (!v) cat(s, "FLAT");
        else cat(catn(cat(s, v > 0 ? "+" : ""), v), "%");
        break;
    }
    case R_LFO:
        if (!l->used) { cat(s, "-"); break; }
        if (r->a == 0) cat(s, (l->sync ? LFO_SYNC_N : LFO_HZ_N)[v % LFO_NRATE]);
        else if (r->a == 1) cat(s, LFO_SHAPE_N[v & 3]);
        else if (r->a == 2) cat(catn(cat(s, v > 0 ? "+" : ""), v), "%");
        else cat(s, LFO_POS_N[v % 3]);
        break;
    case R_MICRO:                               /* the step held's, in 24ths (short: the big figures; the state band
                                                 * spells it, "-2/24"); no step held: - */
        if (ui.held < 0 || !one_ch()) cat(s, "-");
        else catn(cat(s, v > 0 ? "+" : ""), v);
        break;
    }
}

/* ---- turning */
static uint32_t knob_span(const pref_t *r)      /* the values a knob goes through (0: no acceleration) */
{
    switch (r->kind) {
    case R_PARAM: return is_switch(r) ? 0u : 128u;
    case R_LEVEL: return 128u;
    case R_FX: return is_switch(r) ? 0u : FX_P[r->a].max + 1u;
    case R_LFO: return r->a == 2u ? 128u : 0u;  /* (its depth) */
    case R_RAMP: return 128u;                   /* (201 values, as LFO's depth: up to x6) */
    case R_QUANT: return 101u;
    default: return 0u;                         /* (TEMPO: a BPM a click, always; SWING, RATE, MICRO, REPEAT, RATCH:
                                                 * few) */
    }
}
#define ACC_SLOW 12u                            /* clicks a second: up to it one step a click */
#define ACC_GAP 150u                            /* ms: a longer pause, a new turn (one step a click again) */
static int32_t accel(uint32_t e, int32_t n, const pref_t *r)   /* the 4 knobs: one click, one step; spun, up to x6
                                                 * (a quick turn crosses 0..127 in about a turn and a half; x8 until
                                                 * 2026-11-17, the user: a little less). The speed is the
                                                 * clicks over the time since the last ones, so a long main loop (a redraw)
                                                 * does not hide it (until 2026-11-12: clicks under 60 ms apart, rarely) */
{
    uint32_t now = fm1_ms, dt = now - ui.enc_t[e], an = (uint32_t)(n < 0 ? -n : n), span = r ? knob_span(r) : 0u, v, m;
    ui.enc_t[e] = now;
    if (dt > ACC_GAP) { ui.enc_rate[e] = 0; return n; }
    v = an * 1000u / (dt ? dt : 1u);            /* clicks a second, now */
    if (v > 200u) v = 200u;
    ui.enc_rate[e] = (ui.enc_rate[e] + v) / 2u; /* (smoothed) */
    if (span < 32u || ui.enc_rate[e] <= ACC_SLOW) return n;
    m = 1u + (ui.enc_rate[e] - ACC_SLOW) / 4u;  /* 16 a second x2, 24 x4, 32 x6 */
    if (m > span * 3u / 64u) m = span * 3u / 64u;   /* (128 values: x6; fewer, less) */
    return n * (int32_t)m;
}
static int32_t step_param(uint32_t p, int32_t v, int32_t e)   /* a patch value turned e clicks */
{
    if (p == P_NENV) {                          /* EXP, every % to LIN, then one click to CLAP */
        int32_t lo = NENV_V_EXP, hi = NENV_V_LIN;
        if (knob_mode((uint32_t)v) == NENV_CLAP) return e < 0 ? hi : NENV_V_CLAP;
        if (v >= hi && e > 0) return NENV_V_CLAP;
        v = (v < lo ? lo : v > hi ? hi : v) + e;
        return v < lo ? lo : v > hi ? hi : v;
    }
    if (is_mode(p)) v = (int32_t)knob_mode((uint32_t)v) * 43 + 21 + e * 43;
    else if (p == P_NSTEREO) v = e > 0 ? 127 : 0;
    else if (p == P_CHOKE) v = (v >> 5) * 32 + e * 32;
    else v += e;
    return v < 0 ? 0 : v > 127 ? 127 : v;
}
static void pref_set(const pref_t *r, int32_t e)
{
    uint32_t pat = cur_pat();
    int32_t v;
    lfo_t *l = &lfos[pat][ui.lfo_sel % NLFO];
    switch (r->kind) {
    case R_PARAM: case R_LEVEL: {
        uint32_t ch = knob_ch(r), prm = pref_param(r);
        if (ch >= DRUM_NCH) { say("CHOOSE A CHANNEL"); return; }
        if (ui.held >= 0 && ui.view == V_SOUND) {   /* a p-lock on the step held */
            uint32_t cur = mot_get(pat, ch, prm, (uint32_t)ui.held);
            v = step_param(prm, (int32_t)(cur != MOT_NONE ? cur : mot_base(ch, prm)), e);
            if (mot_set(pat, ch, prm, (uint32_t)ui.held, (uint32_t)v)) say("MOTION FULL");
            mot_preview(pat, ch, (uint32_t)ui.held);
            ui.held_used = 1;
            return;
        }
        v = step_param(prm, (int32_t)mot_base(ch, prm), e);
        if (prm < DRUM_NP) kit.pat[ch].p[prm] = (uint8_t)v;
        else kitx[X_SEND + ch * 2u + (prm - P_REV)] = (uint8_t)v;
        kit_edited = 1;
        mot_kit_changed(ch);
        if (mot_touch(ch, prm) < 0) say("MOTION FULL");
        return;
    }
    case R_FX:
        v = (int32_t)fx_get(kitx + X_FX, r->a);
        {
        const int32_t mid = r->a == FX_M_FILTER ? 64 : r->a == FX_M_GAIN ? (int32_t)FX_GAIN0 : -1;   /* (GAIN's 0 dB too) */
        if (mid >= 0 && v != mid && ((v < mid) != (v + e < mid) || v + e == mid) && fm1_ms - ui.djf_t > 350u) {
            v = mid;                            /* across: it stops at OFF (0 dB); a pause, then on to the other side */
            ui.djf_t = fm1_ms;
        } else if (mid >= 0 && v == mid && fm1_ms - ui.djf_t < 350u) {
            ui.djf_t = fm1_ms;
            return;
        } else {
            v += e;
        }
        }
        v = v < 0 ? 0 : v > FX_P[r->a].max ? FX_P[r->a].max : v;
        fx_set(kitx + X_FX, r->a, (uint32_t)v);
        if (r->a == FX_M_COMP) fx_comp_knob((uint32_t)v);   /* (one knob: the details follow) */
        kit_edited = 1;
        fx_apply();
        return;
    case R_TEMPO:
        if (set.ext) { say("EXT CLOCK SETS TEMPO"); return; }   /* (TEMPO stays as it was, for INT) */
        v = set.bpm + e;
        set.bpm = (uint8_t)(v < 40 ? 40 : v > 250 ? 250 : v);
        seq.bpm = set.bpm;
        if (song_on >= 0) { arr[song_on].bpm = set.bpm; arr_dirty = 1; }   /* (a song on: it is the song's tempo) */
        fx_apply();                             /* (the delay's time follows) */
        return;
    case R_SWING:
        v = seq_song.p[pat].swing + e;
        seq_song.p[pat].swing = (uint8_t)(v < 50 ? 50 : v > 75 ? 75 : v);
        return;
    case R_NREP: nr_set((int32_t)ui.nr_rate + (e > 0 ? 1 : -1)); return;
    case R_QUANT: quant_set(pat, (int32_t)quant_get(pat) + e); return;
    case R_RATE:
        v = (int32_t)seq_song.p[pat].rate + (e > 0 ? 1 : -1);
        seq_song.p[pat].rate = (uint8_t)(v < 0 ? 0 : v >= (int32_t)SEQ_NRATE ? SEQ_NRATE - 1u : (uint32_t)v);
        return;
    case R_MICRO:                               /* the step held's micro timing; it stops on the step (0) on its way
                                                 * across, a pause then on to the other side (as the master's FILTER) */
        if (ui.held < 0 || !one_ch()) { say("HOLD A STEP, TURN MICRO"); return; }
        v = pref_get(r);
        if (v != 0 && ((v < 0) != (v + e < 0) || v + e == 0)) {
            v = 0;                              /* (stopped at 0: turning on, within 0.35 s, stays there) */
            ui.micro_t = fm1_ms | 1u;
        } else if (v == 0 && ui.micro_t && fm1_ms - ui.micro_t < 350u) {
            ui.micro_t = fm1_ms | 1u;
            return;
        } else {
            ui.micro_t = 0;
            v += e;
        }
        micro_held_set(v);
        return;
    case R_RATCH:                               /* the step held's hits, one a click, 1..8 (no round: ARP's goes round);
                                                 * back to 1, its RAMP goes too (motion.c) */
        if (ui.held < 0 || !one_ch()) return;
        v = pref_get(r) + e;
        v = v < 1 ? 1 : v > (int32_t)RATCH_MAX ? (int32_t)RATCH_MAX : v;
        if (mot_set(pat, set.ch, P_RATCH, (uint32_t)ui.held, v > 1 ? (uint32_t)v : MOT_NONE)) say("MOTION FULL");
        ui.held_used = 1;
        return;
    case R_RAMP:                                /* its RAMP, 1 % a click (spun, faster: accel), DOWN 100 % .. FLAT ..
                                                 * UP 100 % (the user 2026-11-24: without steps, both ways; until then
                                                 * five); it stops at FLAT on its way across, as MICRO; one hit: none */
        if (ui.held < 0 || !one_ch()) return;
        ui.held_used = 1;
        if (ratch_of(mot_get(pat, set.ch, P_RATCH, (uint32_t)ui.held)) < 2u) { say("RATCH FIRST"); return; }
        v = pref_get(r);
        if (v != 0 && ((v < 0) != (v + e < 0) || v + e == 0)) {
            v = 0;                              /* (stopped at FLAT: turning on, within 0.35 s, stays there) */
            ui.ramp_t = fm1_ms | 1u;
        } else if (v == 0 && ui.ramp_t && fm1_ms - ui.ramp_t < 350u) {
            ui.ramp_t = fm1_ms | 1u;
            return;
        } else {
            ui.ramp_t = 0;
            v += e;
        }
        if (mot_set(pat, set.ch, P_RAMP, (uint32_t)ui.held, ramp_val(v))) say("MOTION FULL");
        return;
    case R_LFO:
        if (!l->used) { say("HOLD LFO, TURN A KNOB"); return; }
        if (r->a == 0) { v = l->rate + (e > 0 ? 1 : -1); l->rate = (uint8_t)(v < 0 ? 0 : v >= (int32_t)LFO_NRATE ? LFO_NRATE - 1u : (uint32_t)v); }
        else if (r->a == 1) { v = l->shape + (e > 0 ? 1 : -1); l->shape = (uint8_t)(v < 0 ? 0 : v >= LFO_NSHAPE ? LFO_NSHAPE - 1 : v); }
        else if (r->a == 2) { v = l->depth + e; l->depth = (int8_t)(v < -100 ? -100 : v > 100 ? 100 : v); }
        else { v = (int32_t)lfo_pos(l->sync) + (e > 0 ? 1 : -1); l->sync = LFO_POS[v < 0 ? 0 : v > 2 ? 2 : v]; }
        return;
    }
}

static void lfo_name(char *s, uint32_t pat, uint32_t k)   /* "BD PITCH" */
{
    const lfo_t *l = &lfos[pat][k];
    pref_t r = {R_PARAM, l->param};
    cat(cat(cat(s, kit.ch[l->ch % DRUM_NCH]), " "), pref_name(&r));
}

/* ---- note repeat (SEQ): ARP's tap turns it on; a black key held repeats its channel at the rate (knob 3, REPEAT; ARP
 * held + white 1-8 or a knob); with REC, each hit on the step nearest (one hit a step: until 2026-11-13 two or more on a
 * step made its ratchet, which a recording no longer does; a ratchet is set by hand, a step held + ARP) */
/* ---- beat repeat (HOME): a tap on ARP turns it on (on until the next tap on HOME, other pages too); on, whites 1-4
 * repeat the slice in progress (1/4 .. 1/32) while held, whites 5-16 do nothing (HOME + a white: still a pattern).
 * Stopped: PLAY FIRST. Leaving HOME or stopping ends a repeat; it changes nothing in the pattern (seq_fm1.c
 * seq_br_block). (Until 2026-11-11: ARP held + a white or a knob) */
#define BR_N 4u
static const uint16_t BR_LEN[BR_N] = {8192, 4096, 2048, 1024};   /* (in 4096ths of an eighth) */
static const char BR_NAME[BR_N][5] = {"1/4", "1/8", "1/16", "1/32"};
static void br_start(uint32_t k, uint32_t w)
{
    if (!seq.run) { big("PLAY", "FIRST", 1); return; }
    ui.br_k = (int8_t)k;
    ui.br_w = (uint8_t)w;
    seq_br_len = BR_LEN[k];
    RING_PUBLISH();
    seq_br_req++;
    big("REPEAT", BR_NAME[k], 0);
}
static void br_end(void)
{
    if (ui.br_k < 0) return;
    ui.br_k = -1;
    if (!memcmp(ui.big_l1, "REPEAT", 7)) ui.big_until = 0;   /* (its bubble goes with it; another one stays) */
    seq_br_len = 0;
    RING_PUBLISH();
    seq_br_req++;
}
static void br_keys(void)                       /* each loop: its key still held (let go, another of whites 1-4 still
                                                 * held: that one), on HOME, playing; the bubble */
{
    uint32_t k;
    if (ui.br_k < 0) return;
    if (ui.view != V_LIVE || !seq.run || !ui.br_mode) { br_end(); return; }
    if (!(ui.keys >> WHITE[ui.br_w % 16u] & 1u)) {
        for (k = 0; k < BR_N && !(ui.keys >> WHITE[k] & 1u); k++) {}
        if (k < BR_N) br_start(k, k); else br_end();
        return;
    }
    if (seq_br_done == seq_br_req && !seq_br_on) { seq_br_req++; return; }   /* (the ISR ended it, a START from a
                                                 * DAW: the slice in progress from there) */
    if ((int32_t)(fm1_ms - ui.big_until) >= 0 && (int32_t)(fm1_ms - ui.touch_until) >= 0) big("REPEAT", BR_NAME[ui.br_k], 0);
}

static void nr_pick(int32_t r)                  /* (a white key, ARP + a knob: the big bubble says it) */
{
    nr_set(r);
    big("RATE", NR_NAME[ui.nr_rate], 0);
}
static void rec_micro(uint32_t pat, uint32_t ch, uint32_t st, int32_t m)   /* a hit recorded, m 24ths from its step:
                                                 * REC FREE keeps it as the step's micro timing (0: on the step), over
                                                 * what it had; GRID leaves the step's as it was */
{
    if (!set.rec_free) return;
    m = m > MICRO_MAX ? MICRO_MAX : m < -MICRO_MAX ? -MICRO_MAX : m;
    if (mot_set(pat, ch, P_MICRO, st, m ? (uint32_t)((int32_t)MICRO0 + m) : MOT_NONE)) say("MOTION FULL");
}
static void nr_take(void)                       /* the repeats played: REC records them */
{
    int32_t e;
    while ((e = seq_nr_take()) >= 0) {
        uint32_t ch = (uint32_t)e & 15u, st = (uint32_t)e >> 4 & 63u, pat = (uint32_t)e >> 10 & 31u;
        if (ch >= DRUM_NCH) continue;
        hit_ms[ch] = fm1_ms;                    /* (its key's light, its meter) */
        if (!rec || !seq.run) continue;
        if (seq_get(pat, ch, st) == STEP_OFF) seq_set(pat, ch, st, STEP_ON);   /* (the next step's skip: the ISR's) */
        rec_micro(pat, ch, st, (int32_t)((uint32_t)e >> 16 & 31u) - 16);
    }
}
static void nr_keys(void)                       /* each loop: the channels repeating, the black keys held (not while a
                                                 * question waits); a key held when it is turned on: its first hit now */
{
    uint32_t k, m = 0;
    if (ui.view != V_STEPS) ui.nr_on = 0;       /* (off SEQ: off) */
    for (k = 0; ui.nr_on && !ui.ask && k < DRUM_NCH; k++) if (ui.keys >> BLACK[k] & 1u) m |= 1u << k;
    for (k = 0; k < DRUM_NCH; k++)
        if ((m & ~(uint32_t)ui.nr_held & ~(uint32_t)ui.nr_new) >> k & 1u) seq_nr_req[k]++;
    ui.nr_held = (uint16_t)m;
    ui.nr_new = 0;
    seq_nr_rec = (uint8_t)(rec && seq.run);
    seq_nr_mask = (uint16_t)m;
    nr_take();
}

static void knob_turn(uint32_t k, int32_t n)
{
    const pref_t *r = knob_pref(k);
    uint32_t pat = cur_pat();
    char s[32];
    if (ui.btn >> BTN_ARP & 1u) ui.btn_used |= 1u << BTN_ARP;   /* (a knob with ARP held: ARP's tap does nothing) */
    if (ui.view == V_STEPS && (ui.btn >> BTN_ARP & 1u) && ui.held < 0 && !ui.ask) {   /* ARP + a knob: note repeat's
                                                 * rate (not after a ratchet: the step's knobs) */
        ui.btn_used |= 1u << BTN_ARP;
        ui.turn_t = fm1_ms;
        nr_pick((int32_t)ui.nr_rate + (n > 0 ? 1 : -1));
        return;
    }
    if (ui.ask || r->kind == R_NONE) return;
    ui.turn_t = fm1_ms;
    ui.touched = (int8_t)k;
    ui.touched_kind = r->kind;
    ui.touch_until = fm1_ms + 1000u;            /* (the knob lit, and its bubble, until 1 s after the last click) */
    ui.big_until = 0;
    if (ui.btn >> BTN_GLO & 1u) {               /* GLO + a knob: its motion (on the step held: its lock) and LFO go */
        uint32_t ch = knob_ch(r), prm = pref_param(r);
        ui.btn_used |= 1u << BTN_GLO;
        undo_begin("CLEAR");
        if (r->kind == R_LFO) { lfo_clear(pat, ui.lfo_sel); big_n("CLEAR", "LFO ", ui.lfo_sel + 1); return; }
        if (r->kind == R_MICRO) { if (ui.held >= 0 && one_ch()) { micro_held_set(0); big("CLEAR", "MICRO", 0); } return; }
        if (r->kind == R_QUANT) { quant_set(pat, 0); big("CLEAR", "QUANT", 0); return; }
        if ((r->kind != R_PARAM && r->kind != R_LEVEL) || ch >= DRUM_NCH) return;
        if (ui.held >= 0) { mot_set(pat, ch, prm, (uint32_t)ui.held, MOT_NONE); ui.held_used = 1; big("CLEAR", "LOCK", 0); return; }
        if (mot_find(pat, ch, prm) >= 0) mot_free((uint32_t)mot_find(pat, ch, prm));
        if (lfo_find(pat, ch, prm) >= 0) lfo_clear(pat, (uint32_t)lfo_find(pat, ch, prm));
        big("CLEAR", pref_name(r), 0);
        return;
    }
    if (ui.btn >> BTN_LFO & 1u) {               /* LFO + a knob: an LFO on it, once a hold */
        int32_t i;
        if (ui.btn_used >> BTN_LFO & 1u) return;
        ui.btn_used |= 1u << BTN_LFO;
        if ((r->kind != R_PARAM && r->kind != R_LEVEL) || knob_ch(r) >= DRUM_NCH) { say("NO LFO HERE"); return; }
        if (lfo_find(pat, knob_ch(r), pref_param(r)) >= 0) {   /* it has one: its page */
            ui.lfo_sel = (uint8_t)lfo_find(pat, knob_ch(r), pref_param(r));
            ui.view = V_LFO;
            return;
        }
        i = lfo_assign(pat, knob_ch(r), pref_param(r));
        if (i == -1) { say("LFO FULL"); return; }
        if (i < 0) { say("NO LFO HERE"); return; }
        ui.lfo_sel = (uint8_t)i;
        lfo_name(cat(catn(cat(s, "LFO "), i + 1), ": "), pat, (uint32_t)i);
        say(s);
        return;
    }
    pref_set(r, accel(2u + k, n, r));
}

/* ---- the encoders on the left */
static void cond_text(char *s, uint32_t c)
{
    uint32_t k, b;
    if (c == MOT_NONE || c == 100u) { cat(s, "100%"); return; }
    if (c == COND_FILL) { cat(s, "FILL"); return; }
    if (c == COND_NFILL) { cat(s, "NOT FILL"); return; }
    if (c >= COND_CYC) {
        k = c - COND_CYC;
        for (b = 2; k >= b; b++) k -= b;
        catn(cat(catn(s, (int32_t)k + 1), ":"), (int32_t)b);
        return;
    }
    cat(catn(s, (int32_t)c), "%");
}
static char *micro_text(char *s, uint32_t v)    /* a step's micro timing: "+5/24", "-1/24"; none: nothing */
{
    int32_t m = micro_of(v);
    if (!m) return s;
    return cat(catn(cat(s, m > 0 ? "+" : "-"), m > 0 ? m : -m), "/24");
}

static void sel_channel(int32_t n)
{
    int32_t c = ((int32_t)set.ch + n) % (int32_t)(DRUM_NCH + 1u);   /* round: BD back to ALL, ALL on to BD (until
                                                 * 2026-11-13 it stopped at both ends) */
    if (c < 0) c += (int32_t)(DRUM_NCH + 1u);
    if ((uint32_t)c == set.ch) return;
    set.ch = (uint8_t)c;
    ui.held = -1;
    if (c < (int32_t)DRUM_NCH && !seq.run) hit((uint32_t)c, 100, 0, 0);   /* a channel chosen is heard, when stopped */
}

enum { ROW_CLOCK, ROW_REC, ROW_CLEAR, ROW_FACTORY, ROW_CPU, ROW_VER, NROW };   /* (CPU MODE until 2026-11-12: 2 x 320 MHz always) */
#if PERF_TEST                                   /* the timing build: SETTINGS > CPU, SEL opens the audio's times (perf.h) */
static uint8_t pf_on, pf_page;                  /* the page open; 0 the voices, 1 the effects (ALGORITHM) */
#endif
static void song_tempo_now(const arr_t *a);
static void list_value(int32_t d)               /* SETTINGS: ALGORITHM on the row */
{
    if (ui.row == ROW_CLOCK) {
        if (seq.run) transport(0);
        set.ext = !set.ext;
        seq.ext = set.ext;
        if (song_on >= 0) song_tempo_now(&arr[song_on]);   /* (back on INT, a song on: its tempo) */
    }
    if (ui.row == ROW_REC) set.rec_free = !set.rec_free;   /* GRID / FREE: a hit by hand with its micro timing */
    (void)d;
}

static void ask(uint32_t act, uint32_t a, uint32_t b, const char *q)
{
    ui.ask = (uint8_t)act; ui.ask_a = (uint8_t)a; ui.ask_b = (uint8_t)b;
    cat(ui.ask_q, q);
}
static void ask_yes(void);
static void bk_yes(void);                       /* (backup.c: YES to REPLACE ALL SAVES?) */
static void kit_follow(void);                   /* (below: each pattern's kit; PLAY calls it too) */

/* ---- SONG: writing a song (song mode step 6, docs/dev/SONG-MODE.md 10.3). The pattern keys do on the element chosen
 * what they do on LIVE, without launching: a tap, that pattern; a key held and others tapped, that chain (written as
 * the first is let go); on END, a new element x1 (END stays chosen: the next key adds another, the user, 2026-11-17).
 * ALGORITHM: its times, on END LOOP / STOP; knob 1: the song's tempo; GLO let go copies the element, GLO + SEL inserts
 * the copy here, GLO + REC deletes it, on END the whole song after CLEAR SONG 2? (the user, 2026-11-17). Not in undo
 * (the study, 4.5). 64 patterns a song: SONG FULL (a chain longer than what is left is cut there, and it says so) */
static struct { arr_slot_t s[ARR_ELMAX]; uint8_t n; } song_clip;   /* GLO's copy of an element */
static arr_t *song_now(void) { return &arr[ui.song % ARR_NSONG]; }
static void song_sync(void);
static void song_move(arr_slot_t *d, const arr_slot_t *src, uint32_t n)   /* (overlapping: the chip has no memmove) */
{
    uint32_t i;
    if (d < src) for (i = 0; i < n; i++) d[i] = src[i];
    else for (i = n; i-- > 0;) d[i] = src[i];
}
static void song_full(uint32_t cut)             /* SONG FULL (grey), and how many patterns did not go in */
{
    char s[10];
    if (cut) { cat(catn(s, (int32_t)cut), " CUT"); big("SONG FULL", s, 1); }
    else big("SONG", "FULL", 1);
}
static void song_put(uint32_t k, const arr_slot_t *e, uint32_t len, uint32_t insert)   /* element k (its elements: at
                                                 * the end) becomes / gets before it len slots e (its first: times,
                                                 * mutes); what does not fit is cut */
{
    arr_t *a = song_now();
    uint32_t nel = arr_nel(a), f = k < nel ? arr_first(a, k) : a->n, old = k < nel && !insert ? arr_len(a, k) : 0u, room, i;
    room = ARR_NSLOT - (a->n - old);
    if (!room) { song_full(0); return; }
    arr_dirty = 1;
    if (len > room) { song_full(len - room); len = room; }
    song_move(&a->s[f + len], &a->s[f + old], a->n - f - old);
    for (i = 0; i < len; i++) {
        a->s[f + i] = e[i];
        if (i) { a->s[f + i].pat &= (uint8_t)~SEQ_EL; a->s[f + i].rep = 0; a->s[f + i].mute = 0; }
    }
    a->s[f].pat |= SEQ_EL;
    a->n = (uint8_t)(a->n - old + len);
    if (!a->bpm) a->bpm = play_bpm();            /* (a song's tempo: the one playing as it gets its first element) */
    song_sync();
}
static void song_keys(const uint8_t *pl, uint32_t n)   /* the pattern keys' gesture: element chosen / a new one */
{
    arr_t *a = song_now();
    arr_slot_t e[ARR_ELMAX];
    uint32_t i, k = ui.el, nel = arr_nel(a);
    if (n > ARR_ELMAX) n = ARR_ELMAX;
    for (i = 0; i < n; i++) { e[i].pat = (uint8_t)(pl[i] % SEQ_NPAT); e[i].rep = 1; e[i].mute = 0; }
    if (k < nel) { uint32_t f = arr_first(a, k); e[0].rep = a->s[f].rep; e[0].mute = a->s[f].mute; }
    song_put(k, e, n, 0);
    if (k >= nel) ui.el = (uint8_t)arr_nel(a);  /* (a new one: END stays chosen) */
}
static void song_times(int32_t d)               /* ALGORITHM: the element's times; on END, LOOP / STOP */
{
    arr_t *a = song_now();
    uint8_t *v;
    uint32_t was;
    if (ui.el >= arr_nel(a)) { v = &a->end; was = *v; *v = d > 0 ? ARR_STOP : ARR_LOOP; }
    else {
        int32_t r;
        v = &a->s[arr_first(a, ui.el)].rep;
        was = *v;
        r = (int32_t)was + d;
        *v = (uint8_t)(r < 1 ? 1 : r > 64 ? 64 : r);
    }
    if (*v == was) return;
    arr_dirty = 1;
    song_sync();
}
static void song_tempo(int32_t d)               /* knob 1: the song's tempo */
{
    arr_t *a = song_now();
    int32_t v = (int32_t)(a->bpm ? a->bpm : play_bpm()) + d;
    uint8_t was = a->bpm;
    a->bpm = (uint8_t)(v < 40 ? 40 : v > 250 ? 250 : v);
    if (a->bpm == was) return;
    arr_dirty = 1;
    if (song_on == (int8_t)ui.song) song_tempo_now(a);   /* (the song on: TEMPO is its tempo) */
}
static void song_copy(void)                     /* GLO let go: the element chosen (END: nothing) */
{
    arr_t *a = song_now();
    uint32_t f, i;
    if (ui.el >= arr_nel(a)) return;
    f = arr_first(a, ui.el);
    song_clip.n = (uint8_t)arr_len(a, ui.el);
    for (i = 0; i < song_clip.n; i++) song_clip.s[i] = a->s[f + i];
    ui.clip_kind = CB_EL;
}
static void song_insert(void)                   /* GLO + SEL: the copy, here (the elements from here move down) */
{
    arr_t *a = song_now();
    uint32_t n0 = a->n;
    if (ui.clip_kind != CB_EL || !song_clip.n) { big("NOTHING", "TO PASTE", 1); return; }
    song_put(ui.el, song_clip.s, song_clip.n, 1);
    if (a->n == n0 + song_clip.n) big_n("PASTE", "ROW ", (int32_t)ui.el + 1);   /* (cut: SONG FULL n CUT stays) */
}
static void song_delete(void)                   /* GLO + REC: the element (the ones after it move up); on END the song */
{
    arr_t *a = song_now();
    uint32_t nel = arr_nel(a), f, len;
    char q[20];
    if (ui.el >= nel) {
        if (!nel) { big("EMPTY", "SONG", 1); return; }
        cat(catn(cat(q, "CLEAR SONG "), (int32_t)ui.song + 1), "?");
        ask(A_CLEAR_SONG, ui.song, 0, q);
        return;
    }
    arr_dirty = 1;
    f = arr_first(a, ui.el);
    len = arr_len(a, ui.el);
    song_move(&a->s[f], &a->s[f + len], a->n - f - len);
    a->n = (uint8_t)(a->n - len);
    big_n("DELETED", "ROW ", (int32_t)ui.el + 1);
    if (ui.el > arr_nel(a)) ui.el = (uint8_t)arr_nel(a);
    song_sync();
}
/* playing a song (song mode step 8): SEL on a row cues the song there (stopped: PLAY starts it there, its tempo now)
 * or, playing, goes there as the pattern playing ends (its tempo then). A pattern or a chain picked by hand leaves it
 * (another play list: song_tick). Its edits while it is on go into the play list, its place kept (song_sync) */
static uint32_t song_slots(const arr_t *a, seq_slot_t *s)
{
    uint32_t i;
    for (i = 0; i < a->n; i++) { s[i].pat = a->s[i].pat; s[i].rep = a->s[i].rep; s[i].mute = a->s[i].mute; }
    return a->n;
}
static void song_tempo_now(const arr_t *a)      /* the song's tempo (on a DAW's clock: nothing) */
{
    if (!a->bpm || set.ext) return;
    set.bpm = a->bpm;
    seq.bpm = set.bpm;
    fx_apply();
}
static void song_play_from(uint32_t k, uint32_t el)
{
    const arr_t *a = &arr[k % ARR_NSONG];
    seq_slot_t s[ARR_NSLOT];
    uint32_t n = song_slots(a, s), f = arr_first(a, el);
    if (!n || f >= n) return;
    if (!seq.run) {
        seq_list_set(s, n, a->end == ARR_STOP, f);
        song_tempo_now(a);
        kit_follow();                           /* (its first pattern's kit now) */
    } else {
        if (song_on != (int8_t)k || seq.list != song_list) seq_list_set(s, n, a->end == ARR_STOP, f);
        seq.jump_slot = (uint8_t)f;
        seq.jump_req++;
        song_bpm_wait = 1;
    }
    song_on = (int8_t)k;
    song_list = seq.list;
}
static void song_sync(void)                     /* the song shown was edited: if it is on, the play list follows */
{
    const arr_t *a = song_now();
    seq_slot_t s[ARR_NSLOT];
    uint32_t n;
    if (song_on != (int8_t)ui.song || seq.list != song_list) return;
    n = song_slots(a, s);
    if (!n) { song_on = -1; seq_pattern(seq.pat); return; }   /* (emptied: the pattern playing goes on alone) */
    seq_list_keep(s, n, a->end == ARR_STOP);
    song_list = seq.list;
}
static void song_tick(void)                     /* each loop: left? its tempo once a jump is taken; an element's mutes
                                                 * the player's as it starts (the ISR's until then) */
{
    uint8_t g = seq_elm_gen;
    if (g != seq.elm_ack) { seq.mute = seq_elm_mask; seq.elm_ack = g; }
    if (song_on >= 0 && seq.list != song_list) { song_on = -1; song_bpm_wait = 0; }
    if (song_bpm_wait && seq.jump_req == seq_jump_done) { song_bpm_wait = 0; if (song_on >= 0) song_tempo_now(&arr[song_on]); }
}
static uint32_t song_row(void)                  /* the row (element) the play list is on, 0..; its elements before it */
{
    const seq_slot_t *l = seq_list_l();
    uint32_t i, r = 0;
    for (i = 1; i <= seq.list_el && i < seq_list_n(); i++) r += (l[i].pat & SEQ_EL) != 0;
    return r;
}
static void song_sel(void)                      /* SEL on SONG: play from the row; on END of an empty song with a chain
                                                 * made by hand, the chain becomes its first row */
{
    arr_t *a = song_now();
    uint32_t nel = arr_nel(a);
    if (ui.el < nel) {
        song_play_from(ui.song, ui.el);
        big_n(seq.run ? "NEXT" : "FROM", "ROW ", (int32_t)ui.el + 1);
        return;
    }
    if (!nel && song_on < 0 && seq_list_n() >= 2u) {
        arr_slot_t e[ARR_ELMAX];
        uint32_t i, n = seq_list_n() < ARR_ELMAX ? seq_list_n() : ARR_ELMAX;
        for (i = 0; i < n; i++) { e[i].pat = (uint8_t)(seq_list_l()[i].pat & (SEQ_NPAT - 1u)); e[i].rep = 1; e[i].mute = 0; }
        song_put(0, e, n, 0);
        ui.el = 1;
        big("FROM", "THE CHAIN", 0);
        return;
    }
    say("SEL ON A ROW: PLAY FROM IT");
}
static void song_mute_key(uint32_t b)           /* a black key on SONG: the row chosen's mute; the state band says it
                                                 * (OH MUTED / OH ON) so a mute is never written blind */
{
    arr_t *a = song_now();
    arr_slot_t *e;
    char s[16];
    if (ui.el >= arr_nel(a) || b >= DRUM_NCH) return;
    e = &a->s[arr_first(a, ui.el)];
    e->mute ^= (uint16_t)(1u << b);
    arr_dirty = 1;
    if (song_on == (int8_t)ui.song && seq.list == song_list && seq_list_n() && song_row() == ui.el)   /* (it plays: now) */
        seq.mute = (uint16_t)((seq.mute & ~(1u << b)) | (e->mute & (1u << b)));
    song_sync();
    cat(cat(s, kit.ch[b]), e->mute >> b & 1u ? " MUTED" : " ON");
    say(s);
}

/* recording a song by playing it (song mode step 12, SONG-MODE.md 10.4 and 11.2). REC on SONG: the pattern keys launch
 * and the black keys mute, as on LIVE, and what is heard is written. The ISR tells each pattern's start and its last
 * quarter's mask (seq_ps). What was launched (a pattern, a chain: the "unit") is written as it plays: each time round
 * whole with one mask, its times go up (at 64: a new row); a round whose mask changes inside is cut where it changes
 * (the patterns before with the mask before, x1; the rest with the new one); a unit left mid-round leaves the patterns
 * played as a row x1. Each pattern takes the mask that sounds as its last quarter begins (a mute pressed in it counts
 * from the next pattern: the user, 2026-11-17). It ends with REC, STOP, SONG FULL (the music goes on) or a page other
 * than LIVE and SONG; the song's tempo is then the one playing */
static struct {
    uint8_t on, song, ran;                      /* recording; into which song; PLAY seen */
    uint8_t unit[ARR_ELMAX], un;                /* what was launched, its patterns (0: nothing yet) */
    uint16_t ulist;                             /* (its seq.list: 0, a pattern alone) */
    uint8_t base;                               /* the song's slots written for good */
    uint8_t rep;                                /* the unit's whole rounds not yet written for good, with mask */
    uint16_t mask;
    uint8_t bp[ARR_ELMAX], bn;                  /* the round so far: its patterns, their masks */
    uint16_t bm[ARR_ELMAX];
    uint8_t cur, cur_j, cur_on;                 /* the pattern playing: which, its place in the unit, its mask */
    uint16_t cur_m;
} sr;
static int sr_put(const uint8_t *p, uint32_t n, uint32_t rep, uint16_t mask)   /* a row at the song's end; -1 full */
{
    arr_t *a = &arr[sr.song];
    uint32_t i;
    if (!n) return 0;
    if (a->n + n > ARR_NSLOT) return -1;
    for (i = 0; i < n; i++) {
        a->s[a->n + i].pat = (uint8_t)(p[i] | (i ? 0u : SEQ_EL));
        a->s[a->n + i].rep = (uint8_t)(i ? 0u : rep);
        a->s[a->n + i].mute = (uint16_t)(i ? 0u : mask);
    }
    a->n = (uint8_t)(a->n + n);
    return 0;
}
static int sr_runs(const uint8_t *p, const uint16_t *m, uint32_t n)   /* patterns as rows x1, cut where the mask changes */
{
    uint32_t i = 0, k;
    while (i < n) {
        for (k = i + 1u; k < n && m[k] == m[i]; k++) {}
        if (sr_put(p + i, k - i, 1u, m[i])) return -1;
        i = k;
    }
    return 0;
}
static int sr_end(void);
static int sr_commit(uint32_t round_too)        /* the rounds pending (and the round so far) written for good; -1 full */
{
    arr_t *a = &arr[sr.song];
    a->n = sr.base;
    if (sr.rep && sr_put(sr.unit, sr.un, sr.rep, sr.mask)) return -1;
    sr.rep = 0;
    sr.base = a->n;                             /* (the rounds kept if the round so far does not fit) */
    if (round_too) {
        if (sr_runs(sr.bp, sr.bm, sr.bn)) return -1;
        sr.bn = 0;
    }
    sr.base = a->n;
    return 0;
}
static void sr_show(void)                       /* the song as written so far, with what plays now (as it starts) */
{
    arr_t *a = &arr[sr.song];
    uint8_t p[ARR_ELMAX];
    uint16_t m[ARR_ELMAX];
    uint32_t n = sr.bn, i, same = 1;
    a->n = sr.base;
    for (i = 0; i < n; i++) { p[i] = sr.bp[i]; m[i] = sr.bm[i]; }
    if (sr.cur_on && n < ARR_ELMAX) { p[n] = sr.cur; m[n] = sr.cur_m; n++; }
    for (i = 0; i < n; i++) same &= m[i] == sr.mask;
    if (sr.rep && same && sr.rep < 64u && n) { (void)sr_put(sr.unit, sr.un, sr.rep + 1u, sr.mask); return; }   /* (the round
                                                 * playing, counted as it will be) */
    if (sr.rep) (void)sr_put(sr.unit, sr.un, sr.rep, sr.mask);
    (void)sr_runs(p, m, n);
}
static int sr_done_pattern(void)                /* the pattern that played: into the round; a round whole: counted; -1 full */
{
    uint32_t i, same = 1;
    if (!sr.cur_on) return 0;
    sr.cur_on = 0;
    if (sr.cur_j == 0u && sr.bn && sr_commit(1)) return -1;   /* (a round begun again before it was whole) */
    if (sr.bn < ARR_ELMAX) { sr.bp[sr.bn] = sr.cur; sr.bm[sr.bn] = sr.cur_m; sr.bn++; }
    if (sr.bn < sr.un) return 0;
    for (i = 1; i < sr.bn; i++) same &= sr.bm[i] == sr.bm[0];
    if (same && sr.rep && sr.mask == sr.bm[0] && sr.rep < 64u) sr.rep++;
    else if (same) { if (sr_commit(0)) return -1; sr.rep = 1; sr.mask = sr.bm[0]; }
    else return sr_commit(1);
    sr.bn = 0;
    return 0;
}
static int sr_busy(void)                        /* the song shown is being recorded: its edits refused, so the
                                                 * recording stays whole (the user's choice, 2026-11-18) */
{
    if (!sr.on || ui.song != sr.song) return 0;
    big("END REC", "TO EDIT", 1);       /* (one line in SONG's band) */
    return 1;
}
static void sr_full(void) { if (!sr_end()) song_full(0); }   /* (SONG FULL: the recording ends, the music goes on) */
static void sr_event(uint32_t v)
{
    if (v & 0x80000000u) {                      /* a pattern starts */
        uint32_t pat = v & 31u, at = v >> 5 & 63u, list = v >> 12 & 0xFFFFu, n = list & 0xFFu, i;
        if (sr_done_pattern()) { sr_full(); return; }
        if (n > ARR_ELMAX) n = 0, at = 0;       /* (a song's list, longer than a chain: its patterns one by one) */
        if (!(n ? list == sr.ulist : !sr.ulist && sr.un == 1u && sr.unit[0] == pat)) {   /* something else launched */
            if (sr_commit(1)) { sr_full(); return; }
            sr.ulist = (uint16_t)(n ? list : 0u);
            sr.un = (uint8_t)(n ? n : 1u);
            if (n) for (i = 0; i < n; i++) sr.unit[i] = (uint8_t)(seq_list[list >> 8 & 1u][i].pat & (SEQ_NPAT - 1u));   /* (the
                                                 * event's list) */
            else sr.unit[0] = (uint8_t)pat;
        }
        sr.cur = (uint8_t)pat;
        sr.cur_j = (uint8_t)(n ? at : 0u);
        sr.cur_m = (uint16_t)(seq.mute | (seq.solo ? ~seq.solo & ((1u << DRUM_NCH) - 1u) : 0u));   /* (until its last quarter) */
        sr.cur_on = 1;
    } else if (v & 0x40000000u) {
        if (sr.cur_on) sr.cur_m = (uint16_t)(v & ((1u << DRUM_NCH) - 1u));
    }
    sr_show();
}
/* ---- the undo of a pattern picked (the user, 2026-11-27): a white key on LIVE or HOME + white puts what was playing
 * in the undo's second memory, so HOME + OCT- goes back to it: the pattern, a chain, or a song with its row and round
 * (newest first with the edits: undo.c, undo_n). Its own three copies, as the edits': OCT-'s, OCT+'s and the gesture's
 * (a chain: from its first key to the last let go). Not during REC SONG: a pick there is a row of the song (forgotten
 * as it starts). */
typedef struct {
    uint8_t pat, setpat, n, stop, cue, at, el, round;   /* the pattern asked for (seq.next), set.pat (the pattern SAVE
                                                 * keeps for power-on); the list: its slots (0: none), stops at its end,
                                                 * its place */
    uint8_t jump, ended;                        /* a song's row asked for with SEL (its slot + 1, 0: none); the list had
                                                 * stopped at its end (a DAW's clock: silent) */
    int8_t song;                                /* the song it is (its slots: arr), -1: a chain (below) */
    uint8_t chain[SEQ_NCHAIN];
} pick_st_t;
static pick_st_t pick_st[3];
static uint32_t pick_at[3];                     /* their stamps (undo_n) */
static struct { int8_t back, fwd, work; uint8_t open; } pick = {-1, -1, -1, 0};

static void pick_take(pick_st_t *d)
{
    uint32_t n = seq_list_n(), i;
    memset(d, 0, sizeof *d);
    d->pat = seq.next;
    d->setpat = set.pat;
    d->song = -1;
    if (!n) return;
    d->stop = (seq.list & SEQ_STOP) != 0;
    d->cue = seq.list_cue; d->at = seq.list_at; d->el = seq.list_el; d->round = seq.list_round;
    d->ended = seq.ended && seq_end_set == seq_set_n;
    if (song_on >= 0 && seq.list == song_list) {
        d->song = song_on; d->n = (uint8_t)n;
        if (seq.jump_req != seq_jump_done) d->jump = (uint8_t)(seq.jump_slot + 1u);
        return;
    }
    i = 0;
    if (n <= SEQ_NCHAIN && !d->stop) {          /* a chain made by hand: one element for ever */
        for (; i < n; i++) {
            const seq_slot_t *l = &seq_list_l()[i];
            if (l->rep || l->mute || (i && (l->pat & SEQ_EL))) break;
            d->chain[i] = (uint8_t)(l->pat & (SEQ_NPAT - 1u));
        }
    }
    if (i == n) { d->n = (uint8_t)n; return; }
    memset(d, 0, sizeof *d);                    /* (a song's list left playing by REC SONG: it is not kept, so the
                                                 * pattern playing comes back) */
    d->pat = seq.pat;
    d->setpat = set.pat;
    d->song = -1;
}
static void pick_put(const pick_st_t *d)
{
    seq_slot_t s[ARR_NSLOT];
    uint32_t n = 0, i;
    if (d->n && d->song >= 0) n = song_slots(&arr[d->song % ARR_NSONG], s);
    else {
        for (i = 0; i < d->n; i++) { s[i].pat = d->chain[i]; s[i].rep = 0; s[i].mute = 0; }
        n = d->n;
    }
    if (!n) seq_pattern(d->pat);                /* (a song emptied since: the pattern) */
    else {
        seq_list_put(s, n, d->song >= 0 ? arr[d->song % ARR_NSONG].end == ARR_STOP : 0u, d->cue, d->at, d->el, d->round,
                     d->pat, d->ended);   /* (ended, a pick still waiting: silent as it was; one playing already:
                                                 * the slot before plays once more, then the end) */
        if (d->song >= 0) { song_on = d->song; song_list = seq.list; }
        if (d->jump) { seq.jump_slot = (uint8_t)(d->jump - 1u); seq.jump_req++; song_bpm_wait = 1; }
    }
    set.pat = d->setpat;
}
static int8_t pick_spare(void)
{
    int8_t i;
    for (i = 0; i < 3; i++) if (i != pick.back && i != pick.fwd) return i;
    return 0;
}
static void pick_begin(void)                    /* a pick's first key, before it is made */
{
    if (sr.on) return;
    pick.work = pick_spare();
    pick_take(&pick_st[pick.work]);
    pick.open = 1;
}
static void pick_end(void)                      /* after it (and as a chain's keys are let go): changed, OCT-'s */
{
    pick_st_t now;
    if (!pick.open || sr.on) return;
    pick_take(&now);
    now.setpat = pick_st[pick.work].setpat;     /* (the one playing picked again: no step, whatever was edited) */
    if (!memcmp(&now, &pick_st[pick.work], sizeof now)) return;
    pick.back = pick.work;
    pick_at[pick.back] = ++undo_n;
    pick.open = 0;
}
static void pick_forget(void) { pick.back = pick.fwd = -1; pick.open = 0; }
static uint32_t pick_stamp(int32_t d)           /* as undo_stamp: the copy OCT- / OCT+ goes to; none during REC SONG */
{
    int8_t i = d < 0 ? pick.back : pick.fwd;
    return i < 0 || sr.on ? 0u : pick_at[i];
}
static void pick_go(int32_t d)                  /* HOME + OCT- / OCT+ to a pick's copy (pick_stamp said there is one) */
{
    int8_t *to = d < 0 ? &pick.back : &pick.fwd, *other = d < 0 ? &pick.fwd : &pick.back, w;
    pick.open = 0;
    w = pick_spare();
    pick_take(&pick_st[w]);
    pick_put(&pick_st[*to]);
    *other = w;
    pick_at[w] = ++undo_n;
    *to = -1;
}

static void sr_start(void)                      /* REC on SONG (after REPLACE SONG n? if it has rows) */
{
    pick_forget();                              /* (its picks are its rows) */
    memset(&sr, 0, sizeof sr);
    memset(&arr[ui.song % ARR_NSONG], 0, sizeof arr[0]);
    sr.song = ui.song % ARR_NSONG;
    sr.on = 1;
    sr.ran = seq.run;
    seq_ps_r = seq_ps_w;
    seq_ps_on = 1;
    if (song_on == (int8_t)sr.song) song_on = -1;   /* (what plays goes on, as a list of its own) */
    arr_dirty = 1;
    ui.el = 0;
}
static int sr_end(void)                         /* the pattern playing stays in the row it was in; the tempo playing;
                                                 * -1: full (SONG FULL said) */
{
    arr_t *a = &arr[sr.song];
    int full = 0;
    if (!sr.on) return 0;
    sr.on = 0;
    seq_ps_on = 0;
    if (sr_done_pattern() || sr_commit(1)) { a->n = sr.base; song_full(0); full = -1; }
    if (a->n) a->bpm = play_bpm();
    arr_dirty = 1;
    if (ui.el > arr_nel(song_now())) ui.el = (uint8_t)arr_nel(song_now());
    return full;
}
static void sr_tick(void)                       /* each loop: the ISR's events; the ways it ends */
{
    if (!sr.on) return;
    while (seq_ps_r != seq_ps_w && sr.on) { sr_event(seq_ps[seq_ps_r % SEQ_PS_N]); seq_ps_r++; }
    if (!sr.on) return;
    if (seq.run) sr.ran = 1;
    if ((sr.ran && !seq.run) || (ui.view != V_LIVE && ui.view != V_SONG)) { if (!sr_end()) say("REC SONG ENDED"); }
}
static void song_rec_key(void)                  /* REC on SONG: start (REPLACE SONG n? first if it has rows) / end */
{
    char q[24];
    if (sr.on) { if (!sr_end()) say("REC SONG ENDED"); return; }
    if (arr_nel(song_now())) {
        cat(catn(cat(q, "REPLACE SONG "), (int32_t)ui.song + 1), "?");
        ask(A_SONG_REC, ui.song, 0, q);
        return;
    }
    sr_start();
}

/* ---- the sound library: EDIT's last bank, a list. SELECT a row (ALGORITHM: 8 at a time), heard at once on the channel
 * chosen, in the pattern too (motion.c mot_prev) without changing it; SEL loads it there (with its name); GLO + SEL
 * saves the channel's sound into a user row (from a factory one: the first free); GLO + REC deletes a user row */
#define LIB_ROWS (SND_LIB_N + LIB_USER)
static uint32_t lib_on(void) { return ui.view == V_SOUND && ui.bank[V_SOUND] % NSOUND == B_LIB && one_ch(); }
static void ui_backup_done(uint32_t ok)          /* the computer took a backup (backup.c DONE): as a gesture's result */
{
    big("BACKUP", ok ? "SENT" : "FAILED", !ok);
}
static void big(const char *a, const char *b, uint32_t grey)   /* what a gesture did: two words, big, for 1 s (GLO, HOME) */
{
    uint32_t i;
    for (i = 0; i < 9u && a[i]; i++) ui.big_l1[i] = a[i];
    ui.big_l1[i] = 0;
    for (i = 0; i < 9u && b[i]; i++) ui.big_l2[i] = b[i];
    ui.big_l2[i] = 0;
    ui.big_grey = (uint8_t)grey;
    ui.touch_until = 0;
    ui.big_until = fm1_ms + 1000u;
    if (ui.view == V_SET || ui.view == V_SONG || lib_on()) {   /* (SETTINGS, SONG, the library: the list fills the
                                                 * screen; the state band says it) */
        char s[24];
        cat(cat(cat(s, ui.big_l1), " "), ui.big_l2);
        say(s);
        ui.big_until = 0;
    }
}
static void big_n(const char *a, const char *pre, int32_t n)   /* "PASTE" / "P5", "STEP 5" */
{
    char s[12];
    catn(cat(s, pre), n);
    big(a, s, 0);
}
static const lib_snd_t *lib_user_at(uint32_t r)  /* a user row's sound, 0: a factory row, or empty */
{
    uint32_t u = r - SND_LIB_N;
    return r >= SND_LIB_N && u < LIB_USER && (lib_user.used >> u & 1u) ? &lib_user.s[u] : 0;
}
static const drum_patch_t *lib_patch(uint32_t r, const char **name)
{
    const lib_snd_t *u = lib_user_at(r);
    if (r < SND_LIB_N) { *name = SND_LIB[r].name; return &SND_LIB[r].p; }
    if (u) { *name = u->name; return &u->p; }
    return 0;
}
static void lib_end(void)                       /* the channel's own sound again */
{
    uint32_t ch = mot_prev_ch;
    if (!mot_prev) return;
    mot_prev = 0;
    mot_kit_changed(ch);
}
static void lib_preview(void)
{
    const char *nm;
    const drum_patch_t *p = lib_patch(ui.lib_row, &nm);
    if (!p) { lib_end(); return; }
    if (mot_prev != p || mot_prev_ch != set.ch) {
        lib_end();
        mot_prev_ch = (uint8_t)set.ch;
        mot_prev = p;
        mot_kit_changed(set.ch);
    }
    if (!seq.run) hit(set.ch, 100, 0, 0);
}
static void lib_load_row(void)                  /* SEL */
{
    const char *nm;
    const drum_patch_t *p = lib_patch(ui.lib_row, &nm);
    char s[32];
    if (!p) { say("EMPTY ROW"); return; }
    undo_begin("SOUND");
    lib_end();
    kit.pat[set.ch] = *p;
    memset(kit.ch[set.ch], 0, sizeof kit.ch[set.ch]);
    { uint32_t i; for (i = 0; i < 3u && nm[i]; i++) kit.ch[set.ch][i] = nm[i]; }
    kit_edited = 1;
    mot_kit_changed(set.ch);
    if (!seq.run) hit(set.ch, 100, 0, 0);
    cat(catn(cat(cat(s, nm), " LOADED ON "), (int32_t)set.ch + 1), "");
    say(s);
}
static void lib_store(uint32_t u)               /* the channel's own sound into user row u, saved at once */
{
    lib_end();                                  /* (what is heard: the channel's own, the one saved) */
    lib_user.s[u].p = kit.pat[set.ch];
    memcpy(lib_user.s[u].name, kit.ch[set.ch], sizeof lib_user.s[u].name);
    lib_user.used |= (uint64_t)1 << u;
    ui.lib_row = (uint8_t)(SND_LIB_N + u);
    lib_save_req = 1;
    say("SAVING...");
}
static void lib_save(void)                      /* GLO + SEL */
{
    uint32_t u;
    if (ui.lib_row >= SND_LIB_N) {
        u = ui.lib_row - SND_LIB_N;
        if (lib_user.used >> u & 1u) { ask(A_LIB_SAVE, u, 0, "REPLACE THE SOUND?"); return; }
    } else {
        for (u = 0; u < LIB_USER && (lib_user.used >> u & 1u); u++) {}
        if (u >= LIB_USER) { say("LIBRARY FULL"); return; }
    }
    lib_store(u);
}
static void lib_delete(void)                    /* GLO + REC */
{
    char s[24];
    if (!lib_user_at(ui.lib_row)) { say(ui.lib_row < SND_LIB_N ? "FACTORY SOUND: STAYS" : "EMPTY ROW"); return; }
    lib_end();
    lib_user.used &= ~((uint64_t)1 << (ui.lib_row - SND_LIB_N));
    lib_save_req = 1;
    cat(catn(cat(s, "USER "), ui.lib_row - SND_LIB_N + 1), " DELETED");
    say(s);
}
static void ui_lib_saved(int rc)
{
    char s[24];
    if (rc) { say("SAVE FAILED"); return; }
    if (lib_user_at(ui.lib_row)) { cat(catn(cat(s, "SAVED: USER "), ui.lib_row - SND_LIB_N + 1), ""); say(s); }
}

static void enc_left(uint32_t e, int32_t n)
{
    uint32_t pat = cur_pat();
    if (ui.ask) return;
    ui.turn_t = fm1_ms;
    if (lib_on() && e != ENC_PRESETS) {         /* the library: SELECT a row, ALGORITHM 8 rows */
        int32_t row = (int32_t)ui.lib_row + (e == ENC_ALGORITHM ? 8 * n : n);
        ui.lib_row = (uint8_t)(row < 0 ? 0 : row >= (int32_t)LIB_ROWS ? (int32_t)LIB_ROWS - 1 : row);
        lib_preview();
        return;
    }
    if (ui.view == V_SONG) {                    /* SELECT: the element (after the last: END); PRESETS: the song */
        const arr_t *a = &arr[ui.song % ARR_NSONG];
        if (e == ENC_SELECT) {
            int32_t r = (int32_t)ui.el + n, m = (int32_t)arr_nel(a);
            ui.el = (uint8_t)(r < 0 ? 0 : r > m ? m : r);
        } else if (e == ENC_ALGORITHM) {
            if (!sr_busy()) song_times(n);
        } else if (e == ENC_PRESETS) {
            int32_t s = (int32_t)ui.song + (n > 0 ? 1 : -1);
            ui.song = (uint8_t)(s < 0 ? 0 : s >= (int32_t)ARR_NSONG ? ARR_NSONG - 1u : (uint32_t)s);
            if (ui.el > arr_nel(&arr[ui.song])) ui.el = (uint8_t)arr_nel(&arr[ui.song]);
        }
        return;
    }
#if PERF_TEST
    if (ui.view == V_SET && pf_on) {            /* (PRESETS: the late reverb on, off: A / B) */
        if (e == ENC_SELECT) pf_on = 0;
        else if (e == ENC_ALGORITHM) pf_page = n > 0;
        else if (e == ENC_PRESETS) fx_late_sw = n > 0;
        return;
    }
#endif
    if (e == ENC_SELECT) {
        if (ui.view == V_SET) { int32_t r = (int32_t)ui.row + n; ui.row = (uint8_t)(r < 0 ? 0 : r >= NROW ? NROW - 1 : r); }
        else if (ui.view == V_LFO) { int32_t r = (int32_t)ui.lfo_sel + n; ui.lfo_sel = (uint8_t)(r < 0 ? 0 : r >= (int32_t)NLFO ? NLFO - 1u : (uint32_t)r); }
        else sel_channel(n);
        return;
    }
    if (ui.view == V_SET) { if (e == ENC_ALGORITHM) list_value(n); return; }
    if (e == ENC_PRESETS) {
        int32_t i;
        if (ui.view == V_FX && ui.bank[V_FX] % NFXB == B_COMP) {   /* COMP: the detector's high-pass */
            int32_t v = (int32_t)kitx[X_FX + FX_M_SCHP] + (n > 0 ? 1 : -1);
            kitx[X_FX + FX_M_SCHP] = (uint8_t)(v < 0 ? 0 : v > 3 ? 3 : v);
            kit_edited = 1;
            fx_apply();
            return;
        }
        if (ui.view != V_STEPS) { say("LENGTH: ON SEQ"); return; }
        for (i = 0; i < (n < 0 ? -n : n); i++) part_set_len(pat, len_ch(), n);
        if (ui.spage * 16u >= pat_len(pat)) ui.spage = (uint8_t)((pat_len(pat) - 1u) / 16u);
        {
            char s[24];
            uint32_t o = orig_len(pat, len_ch());
            cat(catn(cat(s, "LEN "), (int32_t)len_now(pat)), o && o == len_now(pat) ? ": ORIGINAL" : "");
            say(s);
        }
        return;
    }
    if (e == ENC_ALGORITHM && ui.view == V_FX && ui.bank[V_FX] % NFXB <= B_REV2) {   /* REVERB, REVERB 2: TYPE */
        int32_t v = (int32_t)fx_get(kitx + X_FX, FX_RV_TYPE) + (n > 0 ? 1 : -1);
        fx_set(kitx + X_FX, FX_RV_TYPE, (uint32_t)(v < 0 ? 0 : v >= RV_NTYPE ? RV_NTYPE - 1 : v));
        kit_edited = 1;
        fx_apply();
        return;
    }
    if (e == ENC_ALGORITHM && ui.view == V_FX && ui.bank[V_FX] % NFXB == B_COMP) {   /* COMP: MIX, dry / wet */
        int32_t v = (int32_t)kitx[X_FX + FX_M_MIX] + 2 * n;
        kitx[X_FX + FX_M_MIX] = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
        kit_edited = 1;
        fx_apply();
        return;
    }
    if (e == ENC_ALGORITHM) {
        if (ui.held >= 0 && one_ch() && (ui.view == V_STEPS || ui.view == V_SOUND)) {   /* the step's condition */
            int32_t pos = cond_val_pos(mot_get(pat, set.ch, P_COND, (uint32_t)ui.held)) + (n > 0 ? 1 : -1);
            char s[24];
            pos = pos > COND_POS_MAX ? COND_POS_MAX : pos < COND_POS_MIN ? COND_POS_MIN : pos;   /* (the line:
                                                 * motion.h cond_pos_val) */
            if (mot_set(pat, set.ch, P_COND, (uint32_t)ui.held, cond_pos_val(pos))) say("MOTION FULL");
            cond_text(cat(catn(cat(s, "STEP "), ui.held + 1), ": "), cond_pos_val(pos));
            say(s);
            ui.held_used = 1;
            return;
        }
        if (ui.view == V_STEPS) {               /* the steps move on SEQ only (elsewhere it would move them unseen) */
            int32_t i;
            for (i = 0; i < (n < 0 ? -n : n); i++) track_rotate(pat, set.ch, n);
        }
    }
}

/* ---- copy, paste, clear (GLO): GLO let go, nothing else pressed with it, copies (the user's choice, 2026-11-25: until
 * then GLO held 250 ms copied, so holding it to paste a step on another channel copied that channel over the step) */
static void copy_label(char *s)                 /* what GLO let go copies here: "COPIED STEP 3" (nothing: "") */
{
    s[0] = 0;
    if (ui.view == V_SONG) { if (ui.el < arr_nel(song_now())) catn(cat(s, "COPIED ROW "), (int32_t)ui.el + 1); }
    else if (ui.view == V_LFO) catn(cat(s, "COPIED LFO "), ui.lfo_sel + 1);
    else if ((ui.view == V_STEPS || ui.view == V_SOUND) && one_ch() && ui.held >= 0) catn(cat(s, "COPIED STEP "), ui.held + 1);
    else if (ui.view == V_STEPS && one_ch()) cat(cat(s, "COPIED "), kit.ch[set.ch]);
    else if (ui.view == V_SOUND && one_ch()) cat(cat(cat(s, "COPIED "), kit.ch[set.ch]), " SOUND");
    else catn(cat(s, "COPIED P"), (int32_t)cur_pat() + 1);
}
static void copy_now(void)                      /* GLO let go: copy, and say it (COPIED / STEP 3) */
{
    uint32_t pat = cur_pat();
    copy_label(ui.copied);
    if (!ui.copied[0]) { big("NOTHING", "TO COPY", 1); return; }   /* (SONG's END) */
    if (ui.view == V_SONG) song_copy();
    else {
        ui.clip_pat = (uint8_t)pat; ui.clip_ch = set.ch;
        if (ui.view == V_LFO) { ui.clip_kind = CB_LFO; ui.clip_lfo = ui.lfo_sel; }
        else if ((ui.view == V_STEPS || ui.view == V_SOUND) && one_ch() && ui.held >= 0) {
            ui.clip_kind = CB_STEP; ui.clip_step = (uint8_t)ui.held;
            ui.held_used = 1;
        }
        else if (ui.view == V_STEPS && one_ch()) ui.clip_kind = CB_TRACK;
        else if (ui.view == V_SOUND && one_ch()) ui.clip_kind = CB_SOUND;
        else ui.clip_kind = CB_PAT;
    }
    memcpy(ui.clip_name, ui.copied + 7, sizeof ui.clip_name - 1u);   /* (the guide's PASTE says it) */
    big("COPIED", ui.copied + 7, 0);
}
static void paste_white(uint32_t w)
{
    uint32_t pat = cur_pat();
    undo_begin("PASTE");
    if (ui.view == V_MIX) {                     /* GLO + a kit's key: the sound saved there */
        if (w >= NKIT) return;
        if (kits_used >> w & 1u && w != kit_cur) { ask(A_KIT_SAVE, w, 0, "REPLACE KIT?"); return; }
        if (kit_store(w)) big("SAVE", "FAILED", 1);
        else big_n("SAVED", "KIT ", (int32_t)w + 1);
        return;
    }
    if (ui.clip_kind == CB_PAT) {
        uint32_t to = ui.pbank * 16u + w;
        if (to == ui.clip_pat) return;
        if (pat_used(to)) { ask(A_PASTE_PAT, ui.clip_pat, to, "PASTE OVER NOTES?"); return; }
        if (track_copy(ui.clip_pat, DRUM_NCH, to, 0)) big("MOTION", "FULL", 1);
        else big_n("PASTE", "P", (int32_t)to + 1);
        return;
    }
    if (ui.clip_kind == CB_STEP && (ui.view == V_STEPS || ui.view == V_SOUND) && one_ch()) {
        uint32_t st = ui.spage * 16u + w;
        seq_set(pat, set.ch, st, seq_get(ui.clip_pat, ui.clip_ch, ui.clip_step));
        if (mot_copy_step(ui.clip_pat, ui.clip_ch, ui.clip_step, pat, set.ch, st)) big("MOTION", "FULL", 1);
        else big_n("PASTE", "STEP ", (int32_t)st + 1);
        return;
    }
    if (ui.clip_kind == CB_LFO && ui.view == V_LFO && w < NLFO) {
        lfos[pat][w] = lfos[ui.clip_pat][ui.clip_lfo];
        ui.lfo_sel = (uint8_t)w;
        big_n("PASTE", "LFO ", (int32_t)w + 1);
        return;
    }
    big("NOTHING", "TO PASTE", 1);
}
static void paste_black(uint32_t c)
{
    uint32_t pat = cur_pat();
    undo_begin("PASTE");
    if (ui.clip_kind == CB_TRACK) {
        if (pat == ui.clip_pat && c == ui.clip_ch) return;
        if (ch_used(pat, c)) { ask(A_PASTE_TRACK, c, 0, "PASTE OVER NOTES?"); return; }
        if (track_copy(ui.clip_pat, ui.clip_ch, pat, c)) big("MOTION", "FULL", 1);
        else big("PASTE", kit.ch[c], 0);
        return;
    }
    if (ui.clip_kind == CB_SOUND) {             /* the channel's sound, its name and its sends */
        kit.pat[c] = kit.pat[ui.clip_ch];
        memcpy(kit.ch[c], kit.ch[ui.clip_ch], sizeof kit.ch[c]);   /* (a sound keeps its name: LT pasted on CY is LT) */
        kitx[X_SEND + c * 2u] = kitx[X_SEND + ui.clip_ch * 2u];
        kitx[X_SEND + c * 2u + 1u] = kitx[X_SEND + ui.clip_ch * 2u + 1u];
        kit_edited = 1;
        mot_kit_changed(c);
        big("PASTE", kit.ch[c], 0);
        return;
    }
    big("NOTHING", "TO PASTE", 1);
}
static void clear_now(void)                     /* GLO + REC */
{
    uint32_t pat = cur_pat();
    if (ui.view == V_SONG) { if (!sr_busy()) song_delete(); return; }   /* (songs: not in undo) */
    undo_begin("CLEAR");
    if (lib_on()) { lib_delete(); return; }
    if (ui.view == V_LFO) { lfo_clear(pat, ui.lfo_sel); big_n("CLEAR", "LFO ", ui.lfo_sel + 1); return; }
    if ((ui.view == V_STEPS || ui.view == V_SOUND) && one_ch() && ui.held >= 0) {
        if (ui.view == V_STEPS) seq_set(pat, set.ch, (uint32_t)ui.held, STEP_OFF);
        mot_clear_step(pat, set.ch, (uint32_t)ui.held);
        ui.held_used = 1;
        big_n("CLEAR", "STEP ", ui.held + 1);
        return;
    }
    if (ui.view == V_MIX) {                     /* MIX: the kit playing, not the pattern (the user, 2026-11-16) */
        char q[20];
        if (!(kits_used >> kit_cur & 1u)) { say("EMPTY KIT"); return; }
        cat(catn(cat(q, "ERASE KIT "), (int32_t)kit_cur + 1), "?");
        ask(A_KIT_ERASE, kit_cur, 0, q);
        return;
    }
    if (ui.view == V_SOUND && one_ch()) { mot_clear(pat, set.ch); lfo_clear_ch(pat, set.ch); big("CLEAR", "MOTION", 0); return; }
    if (ui.view == V_STEPS && one_ch()) {
        if (ch_used(pat, set.ch)) ask(A_CLEAR_TRACK, set.ch, 0, "CLEAR THE CHANNEL?");
        return;
    }
    if (pat_used(pat)) ask(A_CLEAR_PAT, pat, 0, "CLEAR THE PATTERN?");
    else { track_clear(pat, DRUM_NCH); big("CLEAR", "PATTERN", 0); }
}
static void ask_yes(void)
{
    uint32_t pat = cur_pat(), a = ui.ask_a, b = ui.ask_b, k;
    uint8_t act = ui.ask;
    ui.ask = 0;
    if (act == A_SONG_REC) { sr_start(); return; }   /* (REPLACE SONG n?: yes) */
    if (act == A_CLEAR_SONG) {                  /* (songs: not in undo) */
        memset(&arr[a % ARR_NSONG], 0, sizeof arr[0]);
        arr_dirty = 1;
        ui.el = 0;
        song_sync();
        big_n("CLEARED", "SONG ", (int32_t)a + 1);
        return;
    }
    undo_begin(act == A_PASTE_PAT || act == A_PASTE_TRACK ? "PASTE" : act == A_CLEAR_PAT || act == A_CLEAR_TRACK ? "CLEAR" : "EDIT");
    switch (act) {
    case A_PASTE_PAT: if (track_copy(a, DRUM_NCH, b, 0)) big("MOTION", "FULL", 1); else big_n("PASTE", "P", (int32_t)b + 1); break;
    case A_PASTE_TRACK: if (track_copy(ui.clip_pat, ui.clip_ch, pat, a)) big("MOTION", "FULL", 1); else big("PASTE", kit.ch[a], 0); break;
    case A_CLEAR_PAT: track_clear(a, DRUM_NCH); big("CLEAR", "PATTERN", 0); break;
    case A_CLEAR_TRACK: track_clear(pat, a); big("CLEAR", kit.ch[a], 0); break;
    case A_KIT_SAVE: if (kit_store(a)) big("SAVE", "FAILED", 1); else big_n("SAVED", "KIT ", (int32_t)a + 1); break;
    case A_RESTORE: bk_yes(); break;
    case A_KIT_ERASE: if (kit_erase(a)) big("ERASE", "FAILED", 1); else big_n("ERASED", "KIT ", (int32_t)a + 1); break;
    case A_LIB_SAVE: lib_store(a); break;
    case A_FACTORY:
        kit_stage_pat = 0xFFu;                  /* (a staged copy of one: not taken now) */
        for (k = 0; k < DRUM_NKITS; k++) { kit_from8(&kits[k].k, &DRUM_KITS[k]); snd_x_defaults(kits[k].x); }
        kits_used |= (uint16_t)((1u << DRUM_NKITS) - 1u);
        kw_on &= (uint16_t)~((1u << DRUM_NKITS) - 1u);   /* (their edits go; the one playing keeps its own, a *) */
        say(snd_save() ? "SAVE FAILED" : "FACTORY KITS BACK");
        break;
    }
}

/* ---- keys */
static void pattern_key(uint32_t w)
{
    uint32_t p = ui.pbank * 16u + w;
    if (ui.chain_key >= 0) {                    /* holding the first: the chain, in the order tapped */
        if (ui.chain_n < SEQ_NCHAIN) ui.chain[ui.chain_n++] = (uint8_t)p;
        return;
    }
    ui.chain_key = (int8_t)w;
    ui.chain_view = ui.view;
    ui.chain[0] = (uint8_t)p;
    ui.chain_n = 1;
    pick_begin();
    seq_pattern(p);
    set.pat = (uint8_t)p;
    pick_end();
}
static void white_down(uint32_t w)
{
    uint32_t pat = cur_pat(), st = ui.spage * 16u + w;
    if (ui.ask) return;
    if (ui.btn >> BTN_ARP & 1u) {
        if (ui.view == V_STEPS && ui.held < 0) {   /* ARP held + white 1-8: note repeat's rate (not after a ratchet) */
            ui.btn_used |= 1u << BTN_ARP;
            if (w < NR_N) nr_pick((int32_t)w);
            return;
        }
        if (ui.view == V_LIVE) { ui.btn_used |= 1u << BTN_ARP; return; }   /* (HOME: nothing; ARP's tap neither) */
    }
    if (ui.view == V_LIVE && ui.br_mode && !(ui.btn >> BTN_HOME & 1u)) {   /* beat repeat on: white 1-4, while held */
        if (w < BR_N) br_start(w, w);
        return;
    }
    if (rec && ui.view != V_LIVE && ui.view != V_SONG) {   /* REC: the channels on whites 1-10 (not on HOME's
                                                 * pages, LIVE and SONG: patterns there) */
        if (w < DRUM_NCH) hit(w, 100, 0, 0);
        return;
    }
    if (ui.btn >> BTN_HOME & 1u) {              /* HOME + a white key: that pattern, from anywhere */
        ui.btn_used |= 1u << BTN_HOME;
        pick_begin();
        seq_pattern(ui.pbank * 16u + w);
        set.pat = (uint8_t)(ui.pbank * 16u + w);
        pick_end();
        big_n("PATTERN", "P", (int32_t)(ui.pbank * 16u + w) + 1);
        return;
    }
    if (ui.btn >> BTN_GLO & 1u) { ui.btn_used |= 1u << BTN_GLO; paste_white(w); return; }
    switch (ui.view) {
    case V_LIVE: pattern_key(w); break;
    case V_SONG:                                /* the element chosen: a tap, a key held and others tapped (written as
                                                 * the first is let go); song REC: they launch, as on LIVE */
        if (sr.on) { pattern_key(w); break; }
        if (ui.chain_key >= 0) {
            char s[32], *q = cat(s, "CHAIN");
            uint32_t i;
            if (ui.chain_n < SEQ_NCHAIN) ui.chain[ui.chain_n++] = (uint8_t)(ui.pbank * 16u + w);
            for (i = 0; i < ui.chain_n && i < 8u; i++) q = catn(cat(q, " "), ui.chain[i] + 1);
            say(s);
            break;
        }
        ui.chain_key = (int8_t)w;
        ui.chain_view = ui.view;
        ui.chain[0] = (uint8_t)(ui.pbank * 16u + w);
        ui.chain_n = 1;
        break;
    case V_MIX:
        if (w < NKIT) {
            char s[16];
            if (!(kits_used >> w & 1u)) { say("EMPTY KIT: GLO + KEY SAVES"); break; }
            undo_begin("KIT");
            cat(catn(cat(s, "KIT "), (int32_t)w + 1), w == kit_cur ? " REVERTED" : " LOADED");   /* (the one playing:
                                                 * back to its saved one) */
            kit_load(w);
            say(s);
        }
        break;
    case V_STEPS: case V_SOUND:
        if (!one_ch()) { say("CHOOSE A CHANNEL"); break; }
        if (st >= track_len(pat, set.ch)) { say("PAST THE LENGTH (PRESETS)"); break; }
        if (ui.acc_hold) {                      /* black 11 held: the accent */
            seq_set(pat, set.ch, st, seq_get(pat, set.ch, st) == STEP_ACC ? STEP_ON : STEP_ACC);
            break;
        }
        if (ui.held >= 0) break;
        ui.held = (int8_t)st;
        ui.held_t = fm1_ms;
        ui.held_used = 0;
        ui.held_created = seq_get(pat, set.ch, st) == STEP_OFF;
        if (ui.held_created) seq_set(pat, set.ch, st, STEP_ON);
        mot_preview(pat, set.ch, st);
        break;
    }
}
static void white_up(uint32_t w)
{
    uint32_t pat = cur_pat(), st = ui.spage * 16u + w;
    if (ui.chain_key == (int8_t)w && ui.chain_view != ui.view) { ui.chain_key = -1; ui.chain_n = 0; }   /* (begun on
                                                 * another page, HOME tapped while held: nothing written or launched) */
    if (ui.view == V_SONG && ui.chain_key == (int8_t)w && !sr.on) {   /* SONG: the first key let go writes the element */
        song_keys(ui.chain, ui.chain_n);
        ui.chain_key = -1;
        ui.chain_n = 0;
    }
    if ((ui.view == V_LIVE || (ui.view == V_SONG && sr.on)) && ui.chain_key == (int8_t)w) {
        if (ui.chain_n >= 2u) {
            char s[32], *p = cat(s, "CHAIN");
            uint32_t i;
            for (i = 0; i < ui.chain_n && i < 6u; i++) p = catn(cat(p, " "), ui.chain[i] + 1);
            seq_chain(ui.chain, ui.chain_n);
            pick_end();
            say(s);
        }
        ui.chain_key = -1;
        ui.chain_n = 0;
    }
    if (ui.held >= 0 && (uint32_t)ui.held == st) {
        if (!ui.held_created && !ui.held_used && fm1_ms - ui.held_t < 300u) {   /* a tap: off */
            seq_set(pat, set.ch, st, STEP_OFF);
            mot_clear_step(pat, set.ch, st);
        }
        ui.held = -1;
        mot_preview_end();
    }
}
static void black_down(uint32_t b)
{
    if (ui.ask) return;
    if (b == BLACK_ACC) { ui.acc_hold = 1; return; }
    if (b >= DRUM_NCH) return;
    if (ui.nr_on) {                             /* note repeat (SEQ): every black key repeats its channel (HOME and GLO
                                                 * held: no solo, no paste); its first hit now, then while held */
        ui.btn_used |= (ui.btn & (1u << BTN_HOME | 1u << BTN_GLO));
        if (b != set.ch) { set.ch = (uint8_t)b; ui.held = -1; }
        ui.nr_new |= (uint16_t)(1u << b);
        seq_nr_req[b]++;
        return;
    }
    if (ui.btn >> BTN_GLO & 1u) { ui.btn_used |= 1u << BTN_GLO; paste_black(b); return; }
    if (ui.btn >> BTN_HOME & 1u) {              /* HOME + a black key: solo */
        ui.btn_used |= 1u << BTN_HOME;
        seq.solo ^= (uint16_t)(1u << b);
        big("SOLO", seq.solo >> b & 1u ? kit.ch[b] : "OFF", 0);
        return;
    }
    if (ui.view == V_SONG && !sr.on) {          /* SONG: the row chosen's mute (heard at once if it plays); on END
                                                 * nothing (song mode step 10, 11.2); song REC: the player's, as LIVE */
        song_mute_key(b);
        return;
    }
    if (ui.view == V_SONG) { seq.mute ^= (uint16_t)(1u << b); return; }
    if (ui.view != V_LIVE) {                    /* off LIVE: the channel, heard when stopped; playing, only with REC
                                                 * (then recorded); on LIVE (HOME): its mute */
        if (b != set.ch) { set.ch = (uint8_t)b; ui.held = -1; }
        if (!seq.run || rec) hit(b, 100, 0, 0);
        return;
    }
    seq.mute ^= (uint16_t)(1u << b);
}
static void black_up(uint32_t b)
{
    if (b == BLACK_ACC) ui.acc_hold = 0;
}

/* ---- buttons */
static void open_view(uint32_t v)
{
    if (ui.view == v) ui.bank[v] = (uint8_t)((ui.bank[v] + 1u) % VIEWS[v].n);
    else ui.view = (uint8_t)v;
    ui.held = -1;
    mot_preview_end();
}
static uint32_t undo_combo(uint32_t i)          /* OCT- / OCT+ with HOME held: undo / redo */
{
    return (i == BTN_OCT_DOWN || i == BTN_OCT_UP) && (ui.btn >> BTN_HOME & 1u) && !ui.ask;
}
static void undo_key(int32_t d)
{
    char l[UNDO_LBL];
    uint32_t te, tp;
    if (rec) rec = 0;                           /* (a REC pass ends: what it recorded is the change undone) */
    ui.held = -1;
    undo_close();
    te = undo_stamp(d);
    tp = pick_stamp(d);
    if (tp > te) { pick_go(d); big(d < 0 ? "UNDO" : "REDO", "PATTERN", 0); }   /* (the newer of the two memories) */
    else if (undo_go(d, l)) big("NOTHING", d < 0 ? "TO UNDO" : "TO REDO", 1);
    else big(d < 0 ? "UNDO" : "REDO", l, 0);
}
static void btn_down(uint32_t i)
{
    ui.btn |= 1u << i;
    ui.btn_used &= ~(1u << i);
    ui.down_t[i] = fm1_ms;
    ui.help = 0;
    ui.guide_seen &= ~(1u << i);
    if (undo_combo(i)) { ui.btn_used |= 1u << i | 1u << BTN_HOME; undo_key(i == BTN_OCT_UP ? 1 : -1); return; }
    if (i == BTN_ARP && ui.held >= 0 && (ui.view == V_STEPS || ui.view == V_SOUND) && one_ch() && !ui.ask) {
        uint32_t pat = cur_pat(), n = ratch_of(mot_get(pat, set.ch, P_RATCH, (uint32_t)ui.held)) % RATCH_MAX + 1u;
        ui.btn_used |= 1u << i;                 /* a step held + ARP: its ratchet, 1 2 .. 8 1 .. hits in the step (1..4
                                                 * until 2026-11-23) */
        ui.held_used = 1;
        if (mot_set(pat, set.ch, P_RATCH, (uint32_t)ui.held, n > 1u ? n : MOT_NONE)) big("MOTION", "FULL", 1);
        else big_n("RATCHET", "", (int32_t)n);
        return;
    }
    if (i == BTN_PLAY) {
        if (ui.ask) return;
        ui.btn_used |= 1u << i;
        if (seq.ext) say("EXT CLOCK: THE DAW PLAYS");
        else {
            if (!seq.run) { seq_top(); kit_follow(); }   /* (a chain's first pattern: its kit before its first hits) */
            transport(!seq.run);
        }
        return;
    }
    if (i == BTN_REC) {
        ui.btn_used |= 1u << i;
        if (ui.ask) return;
        if (ui.btn >> BTN_HOME & 1u) {          /* HOME + REC: the pattern as last saved */
            int rc;
            undo_begin("REVERT");
            rc = pat_revert(cur_pat());
            ui.btn_used |= 1u << BTN_HOME;
            if (rc == -1) big("NOTHING", "SAVED", 1);
            else if (rc == -2) big("MOTION", "FULL", 1);
            else big_n("REVERT", "P", (int32_t)cur_pat() + 1);
            return;
        }
        if (ui.btn >> BTN_GLO & 1u) { ui.btn_used |= 1u << BTN_GLO; clear_now(); return; }
        if (ui.view == V_SONG || sr.on) { song_rec_key(); return; }   /* SONG: the song's REC (on LIVE too, to end it) */
        rec = !rec;
        return;
    }
    if (i == BTN_SEL) {
        if (ui.ask) { ui.btn_used |= 1u << i; ask_yes(); return; }
        if (ui.view == V_SONG && (ui.btn >> BTN_GLO & 1u)) {   /* GLO + SEL: the copy, here */
            ui.btn_used |= 1u << i | 1u << BTN_GLO;
            if (!sr_busy()) song_insert();
            return;
        }
        if (ui.view == V_SONG) { ui.btn_used |= 1u << i; if (!sr_busy()) song_sel(); return; }   /* SEL: play from the row (no FILL) */
        if (lib_on()) {
            ui.btn_used |= 1u << i;
            if (ui.btn >> BTN_GLO & 1u) { ui.btn_used |= 1u << BTN_GLO; lib_save(); }
            else lib_load_row();
            return;
        }
        if (ui.view == V_SET) {
            ui.btn_used |= 1u << i;
#if PERF_TEST
            if (ui.row == ROW_CPU) { pf_on = !pf_on; return; }
#endif
            if (ui.row == ROW_CLEAR) { if (pat_used(cur_pat())) ask(A_CLEAR_PAT, cur_pat(), 0, "CLEAR THE PATTERN?"); }
            else if (ui.row == ROW_FACTORY) ask(A_FACTORY, 0, 0, "FACTORY KITS IN 1-3?");
            else list_value(1);
            return;
        }
        ui.fill = mot_fill = 1;                 /* FILL while held */
    }
}
static void btn_up(uint32_t i)
{
    uint32_t used = ui.btn_used >> i & 1u;
    ui.btn &= ~(1u << i);
    if (i == BTN_SEL) ui.fill = mot_fill = 0;
    if (ui.help == i + 1u) { ui.help = 0; return; }
    if (used) return;
    if (ui.guide_seen >> i & 1u && i != BTN_GLO) return;   /* (its guide was read: letting go does nothing else; GLO
                                                 * still copies, as its guide says) */
    if (ui.ask) {
        if (i == BTN_HOME) { ui.ask = 0; say("NO"); }
        return;
    }
    switch (i) {
    case BTN_HOME:
        ui.view = ui.view == V_LIVE ? V_SONG : ui.view == V_SONG ? V_SET : V_LIVE; ui.held = -1;   /* LIVE, SONG,
                                                 * SETTINGS (2026-11-17); from another page: LIVE */
        break;
    case BTN_ENV: open_view(V_MIX); break;
    case BTN_SEQ: open_view(V_STEPS); break;
    case BTN_EDIT: open_view(V_SOUND); break;
    case BTN_LFO: open_view(V_LFO); break;
    case BTN_FX: open_view(V_FX); break;
    case BTN_GLO: copy_now(); break;            /* (nothing else pressed with it) */
    case BTN_SAVE:
        save_req = 1;
        say("SAVING...");
        break;
    case BTN_ARP:
        if (ui.view == V_STEPS) { ui.nr_on = !ui.nr_on; big("REPEAT", ui.nr_on ? NR_NAME[ui.nr_rate] : "OFF", !ui.nr_on); }
        else if (ui.view == V_SOUND && one_ch()) say("HOLD A STEP + ARP: RATCHET");
        else if (ui.view == V_LIVE) { ui.br_mode = !ui.br_mode; br_end(); big("REPEAT", ui.br_mode ? "ON" : "OFF", !ui.br_mode); }
        else say("ARP: NOTHING HERE");
        break;
    case BTN_OCT_DOWN: case BTN_OCT_UP: {
        int32_t d = i == BTN_OCT_UP ? 1 : -1;
        if (ui.view == V_LIVE || ui.view == V_SONG) ui.pbank = (uint8_t)(d > 0 ? 1 : 0);
        else if (ui.view == V_SOUND || ui.view == V_FX) {   /* EDIT, FX: the bank before / after (steps' page: on SEQ) */
            uint32_t nb = VIEWS[ui.view].n;
            ui.bank[ui.view] = (uint8_t)((ui.bank[ui.view] + nb + (uint32_t)d) % nb);
            ui.held = -1;
            mot_preview_end();
        } else if (ui.view == V_STEPS && ui.held >= 0 && one_ch()) {   /* a step held: its micro timing, 1/24 of a step */
            uint32_t pat = cur_pat();
            int32_t m = micro_of(mot_get(pat, set.ch, P_MICRO, (uint32_t)ui.held)) + d;
            char s[24], *p;
            micro_held_set(m);
            m = micro_of(mot_get(pat, set.ch, P_MICRO, (uint32_t)ui.held));
            p = cat(catn(cat(s, "STEP "), ui.held + 1), ": ");
            if (m) micro_text(p, (uint32_t)((int32_t)MICRO0 + m)); else cat(p, "ON THE STEP");
            say(s);
        } else if (ui.view == V_STEPS) {
            int32_t pg = (int32_t)ui.spage + d, last = (int32_t)(pat_len(cur_pat()) - 1u) / 16;
            ui.spage = (uint8_t)(pg < 0 ? 0 : pg > last ? last : pg);
            ui.held = -1;
        }
        break;
    }
    }
}
static void ui_saved(int rc) { say(rc ? "SAVE FAILED" : "SAVED"); }   /* (QUANT always fits since SNG4, app_fm1.c) */

/* ---- the help cards: a button held alone for 0.9 s */
/* ---- input, once a loop */
/* ---- each pattern's kit (app_fm1.c): which has which, the switch the ISR made, the one to make, the next to stage */
static void kit_say(void) { char s[12]; catn(cat(s, "KIT "), (int32_t)kit_cur + 1); say(s); }
static void kit_changed(void)                   /* the kit changed by itself: said; not an undo step; no question on it */
{
    undo_rebase();
    if (ui.ask == A_KIT_SAVE || ui.ask == A_KIT_ERASE) ui.ask = 0;   /* ("REPLACE KIT?", "ERASE KIT 3?": about the kit before) */
    kit_say();
}
static void kit_follow(void)                    /* each loop, before the input */
{
    uint32_t p, c, up, want, pat;
    if (kit_take_over()) kit_changed();         /* the ISR swapped the next pattern's kit in as it started */
    for (p = 0; p < SEQ_NPAT; p++) {            /* steps and no kit: the one playing; no steps: none */
        seq_pat_t *q = &seq_song.p[p];
        uint32_t any = 0;
        for (c = 0; c < DRUM_NCH && !any; c++) any = q->t[c].hit[0] | q->t[c].hit[1];
        if (!any) q->kit = 0;
        else if (!q->kit || q->kit > NKIT) q->kit = (uint8_t)(kit_cur + 1u);
    }
    pat = seq.pat;                              /* the pattern playing's kit plays: stopped, one chosen; playing, one the
                                                 * ISR did not take; a kit changed by a paste, an undo, a revert */
    want = seq_song.p[pat % SEQ_NPAT].kit;
    if (want && want - 1u != kit_cur) {
        kit_stage_pat = 0xFFu;                  /* (then the ISR swaps no more: checked again) */
        __asm__ volatile("" ::: "memory");
        if (kit_swaps != kit_swaps_seen) return;   /* (it just did: next time) */
        kit_switch(want - 1u);
        kit_changed();
    }
    up = seq_after(pat).pat;                    /* the pattern after this one: staged for the ISR */
    want = seq.run && up != pat ? seq_song.p[up % SEQ_NPAT].kit : 0u;
    if (kit_swaps != kit_swaps_seen) return;    /* (a swap not taken over yet: the stage is the ISR's) */
    if (!want || want - 1u == kit_cur) { kit_stage_pat = 0xFFu; return; }
    if (kit_stage_pat == up && kit_stage_k == want - 1u && !memcmp(&kit_stage, kit_src(want - 1u), sizeof kit_stage)) return;
    kit_stage_pat = 0xFFu;
    __asm__ volatile("" ::: "memory");
    kit_stage = *kit_src(want - 1u);
    kit_stage_k = (uint8_t)(want - 1u);
    __asm__ volatile("" ::: "memory");
    kit_stage_pat = (uint8_t)up;
}

static void ui_input(void)
{
    uint32_t rel, b = fm1_input_edges(&rel), keys = fm1_in.notes, kp, kr, i, n1 = 0, first = 0, ev;
    int32_t n;
    kit_follow();                               /* (each pattern's kit: before the input, so kit_cur is right) */
    song_tick();
    sr_tick();
    kp = fm1_input_note_edges() | (keys & ~ui.keys);
    kr = (ui.keys & ~keys) | (kp & ~keys);      /* (a tap quicker than a loop: down and up now) */
    ui.keys = keys;
    if (ui.splash && (b || kp)) {               /* the opening, until a key or a button: that press only closes it */
        ui.splash = 0; lcd_fill(0, 0, 240, 240, B_BG); ui.h_top = ui.h_mid = ui.h_bot = ~0u;
        ui.eat_b |= b; ui.eat_k |= kp;
    }
    if (song_lost && !ui.splash && !ui.ask) { song_lost = 0; big("MOTION", "FULL", 1); }   /* (the patterns loaded
                                                 * without all their motion: said once the opening closes, or a
                                                 * restore's question, before a SAVE makes it final) */
    b &= ~ui.eat_b; kp &= ~ui.eat_k;
    i = rel & ui.eat_b; rel &= ~ui.eat_b; ui.eat_b &= ~i;
    i = kr & ui.eat_k; kr &= ~ui.eat_k; ui.eat_k &= ~i;
    ev = b | rel | kp | kr;                     /* (undo.c: each event goes on a gesture, or starts one, before it is handled) */
    for (i = 0; i < PANEL_NBTN; i++)
        if (b >> i & 1u) {
            if (!undo_combo(i)) undo_event(i == BTN_REC ? UK_REC : UK_BTN + i, 0, i == BTN_REC ? "REC" : (i == BTN_OCT_DOWN || i == BTN_OCT_UP) ? "MICRO" : "EDIT");
            btn_down(i);
        }
    for (i = 0; i < UI_NKEY; i++) {
        if ((kp | kr) >> i & 1u) undo_event(UK_KEYS, 2000u, "STEPS");
        if (kp >> i & 1u) {
            hit_t = key_down_t[i];              /* (REC: the hit where it was heard when the key went down) */
            hit_t_on = 1;
            hit_pre = live_did[i] != live_took[i];   /* (the key scan started its hit: live_down) */
            live_took[i] = live_did[i];
            if (key_role[i] & 0x10u) white_down(key_role[i] & 15u); else black_down(key_role[i] & 15u);
            hit_t_on = 0;
            hit_pre = 0;
        }
        if (kr >> i & 1u) { if (key_role[i] & 0x10u) white_up(key_role[i] & 15u); else black_up(key_role[i] & 15u); }
    }
    for (i = 0; i < 7u; i++)
        if ((n = fm1_enc_take(i)) != 0) {
            ev = 1;
            if (i == ENC_SELECT || i == ENC_ALGORITHM || i == ENC_PRESETS) {
                undo_event(UK_ENC + i, 1000u, i == ENC_PRESETS ? (ui.view == V_FX ? "SC HPF" : "LENGTH") :
                           i == ENC_ALGORITHM ? (ui.view == V_FX ? (ui.bank[V_FX] % NFXB <= B_REV2 ? "TYPE" : "MIX") :
                                                 ui.held >= 0 ? "COND" : "SHIFT") : "EDIT");
                enc_left(i, n);
            } else {
                const pref_t *r = knob_pref(i - ENC_KNOB1);
                if (ui.view == V_SONG) {        /* SONG: knob 1 the song's tempo (one a click, as TEMPO), the others
                                                 * nothing; not in undo */
                    if (i == ENC_KNOB1 && !ui.ask && !sr_busy()) song_tempo(n);
                    continue;
                }
                undo_event(UK_KNOB + i, 1000u, r->kind == R_NONE ? "EDIT" : pref_name(r));
                knob_turn(i - ENC_KNOB1, n);
            }
        }
    for (i = 0; i < PANEL_NBTN; i++)
        if (rel >> i & 1u) {
            if (!(ui.btn_used >> i & 1u)) undo_event(i == BTN_REC ? UK_REC : UK_BTN + i, UNDO_PRESS, (i == BTN_OCT_DOWN || i == BTN_OCT_UP) ? "MICRO" : "EDIT");
            btn_up(i);
        }
    /* GLO held, nothing else pressed with it: its guide says what letting it go copies (with a step held: that step) */
    for (i = 0; i < PANEL_NBTN; i++) if (ui.btn >> i & 1u) { n1++; first = i; }
    if (n1 == 1u && first == BTN_GLO && !(ui.btn_used >> BTN_GLO & 1u)) copy_label(ui.copied);
    if (mot_prev && (!lib_on() || mot_prev_ch != set.ch)) lib_end();   /* the library left, another channel: its own sound */
    undo_check(ev);                             /* (also: GLO held 250 ms copies, nothing changed) */
    nr_keys();
    br_keys();
    {
        int32_t g = guide_btn();
        if (g >= 0) ui.guide_seen |= 1u << g;   /* (shown: letting go does nothing else) */
    }
    {   /* the keys the key scan may start now (live_down): those white_down / black_down send straight to hit(c, 100):
         * REC's whites 1-10, the blacks 1-10 off LIVE and SONG (stopped, or with REC); never with a button held, a
         * question, the opening, note repeat */
        uint32_t m = 0, r, c;
        if (!ui.splash && !ui.ask && !ui.btn && !ui.nr_on && ui.view != V_LIVE && ui.view != V_SONG)
            for (i = 0; i < UI_NKEY; i++) {
                r = key_role[i];
                c = r & 15u;
                if (c >= DRUM_NCH || !((r & 0x10u) ? rec : (!seq.run || rec))) continue;
                live_ch[i] = (uint8_t)c;
                m |= 1u << i;
            }
        RING_PUBLISH();
        live_ok = m;
    }
}

/* ---- the screen */
static uint32_t hsh(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
/* SETTINGS and the library: no knobs there, so the list takes the top and middle bands (y 0..207), in two strips */
static char *cat_v(char *p, uint32_t mv, uint32_t two)   /* 1260: "1.26"; 3200, one figure: "3.2" */
{
    uint32_t c = mv / 10u % 100u;
    p = cat(catn(p, (int32_t)(mv / 1000u)), ".");
    if (!two) return catn(p, (int32_t)(c / 10u));
    if (c < 10u) p = cat(p, "0");
    return catn(p, (int32_t)c);
}
static uint32_t list_view(void) { return ui.view == V_SET || ui.view == V_SONG || lib_on(); }   /* SETTINGS, SONG, the
                                                 * library: no knobs */
#define GUIDE_MS 400u                           /* a button held alone this long: its guide, and letting go is no tap
                                                 * (2026-11-25, the user: 250 came too soon) */
static int32_t guide_btn(void)                  /* a button held alone for GUIDE_MS, no knob turned since: its guide over
                                                 * the page; -1 none (SEL, PLAY, REC: none, they act as they are held /
                                                 * pressed) */
{
    uint32_t b;
    if (ui.ask || (ui.keys && !(ui.held >= 0 && ui.btn == 1u << BTN_GLO)) || fm1_ms < ui.big_until ||
        fm1_ms < ui.touch_until) return -1;     /* (GLO with a step held: its guide too, COPIED STEP 3, 2026-11-25) */
    for (b = 0; b < PANEL_NBTN; b++)
        if (ui.btn == 1u << b) {
            if (b == BTN_SEL || b == BTN_PLAY || b == BTN_REC) return -1;
            if (fm1_ms - ui.down_t[b] < GUIDE_MS || (int32_t)(ui.turn_t - ui.down_t[b]) > 0) return -1;
            return (int32_t)b;
        }
    return -1;
}
typedef struct { const char *k, *a; } grow_t;
static const char *paste_txt(char *d, uint32_t kind)   /* GLO's guide: "PASTE STEP 3" when the copy is of that kind */
{
    if (ui.clip_kind != kind || !ui.clip_name[0]) return "PASTE";
    cat(cat(d, "PASTE "), ui.clip_name);
    return d;
}
static uint32_t guide_rows(uint32_t b, grow_t *r)   /* with the button held, here: the key, what it does; most used first */
{
    static char rec_a[16], pw[24], pb[24];
    uint32_t n = 0;
    switch (b) {                                /* TAP: what a press does; the rest, what goes with it */
    case BTN_HOME:
        r[n++] = (grow_t){"WHITE", "PATTERN"}; r[n++] = (grow_t){"BLACK", "SOLO"};
        r[n++] = (grow_t){"OCT-/+", "UNDO"}; r[n++] = (grow_t){"REC", "SAVED"};
        return n;
    case BTN_SEQ:
        r[n++] = (grow_t){"TAP", "STEPS"}; r[n++] = (grow_t){"BLACK", "CHANNEL"};
        r[n++] = (grow_t){"WHITE", "STEP ON/OFF"}; r[n++] = (grow_t){"OCT-/+", "STEPS 17-64"};
        return n;
    case BTN_EDIT:
        r[n++] = (grow_t){"TAP", "SOUND"}; r[n++] = (grow_t){"AGAIN", "NEXT BANK"};
        r[n++] = (grow_t){"BLACK", "CHANNEL"}; r[n++] = (grow_t){"STEP", "+ KNOB: LOCK"};
        return n;
    case BTN_ENV:
        r[n++] = (grow_t){"TAP", "MIX"}; r[n++] = (grow_t){"BLACK", "CHANNEL"};
        r[n++] = (grow_t){"WHITE", "LOAD A KIT"}; r[n++] = (grow_t){"KNOBS", "LEVEL, SENDS"};
        return n;
    case BTN_LFO:
        r[n++] = (grow_t){"TAP", "8 LFOS"}; r[n++] = (grow_t){"KNOB", "ADD AN LFO"}; r[n++] = (grow_t){"SELECT", "PICK AN LFO"};
        return n;
    case BTN_FX:
        r[n++] = (grow_t){"TAP", "EFFECTS"}; r[n++] = (grow_t){"AGAIN", "NEXT BANK"};
        r[n++] = (grow_t){"OCT-/+", "BANK -/+"}; r[n++] = (grow_t){"SENDS", "EDIT, MIX"};
        return n;
    case BTN_SAVE: r[n++] = (grow_t){"TAP", "SAVE ALL"}; r[n++] = (grow_t){"LIT", "UNSAVED"}; return n;
    case BTN_ARP:
        if (ui.view == V_STEPS) {
            r[n++] = (grow_t){"TAP", ui.nr_on ? "REPEAT OFF" : "NOTE REPEAT"}; r[n++] = (grow_t){"WHITE 1-8", "RATE"};
            r[n++] = (grow_t){"KNOB", "RATE"}; r[n++] = (grow_t){"STEP+ARP", "RATCHET"};
            return n;
        }
        if (ui.view == V_SOUND && one_ch()) { r[n++] = (grow_t){"STEP+ARP", "RATCHET"}; return n; }
        if (ui.view == V_LIVE) { r[n++] = (grow_t){"TAP", ui.br_mode ? "REPEAT OFF" : "BEAT REPEAT"}; r[n++] = (grow_t){"WHITE 1-4", "REPEAT"}; return n; }
        r[n++] = (grow_t){"TAP", "NOTHING"}; return n;
    case BTN_OCT_DOWN: case BTN_OCT_UP: {
        uint32_t up = b == BTN_OCT_UP;
        r[n++] = (grow_t){"SEQ", up ? "STEPS +16" : "STEPS -16"}; r[n++] = (grow_t){"LIVE", up ? "P17-32" : "P1-16"};
        r[n++] = (grow_t){"EDIT, FX", up ? "BANK +" : "BANK -"}; r[n++] = (grow_t){"HOME", up ? "REDO" : "UNDO"};
        return n;
    }
    }
    if (lib_on()) { r[n++] = (grow_t){"SEL", "SAVE"}; r[n++] = (grow_t){"REC", "DELETE"}; return n; }
    if (ui.view == V_SONG) {                    /* GLO on SONG: the element's copy, insert, delete; on END the song */
        if (ui.el >= arr_nel(song_now())) { r[n++] = (grow_t){"SEL", "INSERT"}; r[n++] = (grow_t){"REC", "CLEAR SONG"}; }
        else { r[n++] = (grow_t){"SEL", "INSERT"}; r[n++] = (grow_t){"REC", "DELETE ROW"}; }
        return n;
    }
    if (ui.view == V_LFO) {
        r[n++] = (grow_t){"WHITE", paste_txt(pw, CB_LFO)}; r[n++] = (grow_t){"REC", "CLEAR"}; r[n++] = (grow_t){"KNOB", "LFO OFF"};
    } else if ((ui.view == V_STEPS || ui.view == V_SOUND) && one_ch() && ui.held >= 0) {
        r[n++] = (grow_t){"WHITE", paste_txt(pw, CB_STEP)}; r[n++] = (grow_t){"REC", "CLEAR"};
        r[n++] = (grow_t){"KNOB", "ITS LOCK"};
    } else if ((ui.view == V_STEPS || ui.view == V_SOUND) && one_ch()) {   /* (a step copied: WHITE pastes it here too) */
        if (ui.clip_kind == CB_STEP) r[n++] = (grow_t){"WHITE", paste_txt(pw, CB_STEP)};
        if (ui.view == V_STEPS) cat(cat(rec_a, "CLEAR "), kit.ch[set.ch]);
        r[n++] = (grow_t){"BLACK", paste_txt(pb, ui.view == V_STEPS ? CB_TRACK : CB_SOUND)};
        r[n++] = (grow_t){"REC", ui.view == V_STEPS ? rec_a : "ALL MOTION"};
        if (ui.clip_kind != CB_STEP) r[n++] = (grow_t){"KNOB", "ITS MOTION"};
    } else {
        if (ui.view == V_MIX) catn(cat(rec_a, "ERASE KIT "), (int32_t)kit_cur + 1);
        else catn(cat(rec_a, "CLEAR P"), (int32_t)cur_pat() + 1);
        r[n++] = (grow_t){"WHITE", ui.view == V_MIX ? "SAVE KIT" : paste_txt(pw, CB_PAT)}; r[n++] = (grow_t){"REC", rec_a};
    }
    return n;
}
static void draw_guide(uint32_t b)              /* the bubble's frame; a row a gesture, 24 px: the key (grey), what it does
                                                 * (white); GLO: first what it copied (amber); 4 rows at most */
{
    grow_t r[6];
    const felucca_font_t *f = &FONT_ST;
    uint32_t n = 0, k, max = 4u, lh = 30u;
    int32_t kw = 0, y;
    if (b == BTN_GLO && ui.copied[0]) r[n++] = (grow_t){"COPY", ui.copied + 7};
    n += guide_rows(b, r + n);
    if (n > max) n = max;
    for (k = 0; k < n; k++) { int32_t w = text_w(f, r[k].k); if (w > kw) kw = w; }
    box(2, 0, 236, MID_C, B_TXT);
    box(4, 2, 232, MID_C - 4, B_ACT);
    y = 2 + (int32_t)(124u - n * lh) / 2;       /* (the font's own space above the capitals: 2) */
    for (k = 0; k < n; k++, y += (int32_t)lh) {
        uint16_t c = b == BTN_GLO && ui.copied[0] && !k ? B_LOCK : B_TXT;
        const felucca_font_t *fa = 12 + kw + 14 + text_w(f, r[k].a) <= 230 ? f : &FONT_SB;
        tx(12, y, f, r[k].k, k == 0 && c == B_LOCK ? B_LOCK : B_SEC, B_ACT);
        tx(12 + kw + 14, y + (fa == f ? 0 : 6), fa, r[k].a, c, B_ACT);
    }
}
static uint32_t list_full(void) { return list_view() && !ui.help && !ui.ask && guide_btn() < 0; }   /* the list over both bands */
#if PERF_TEST
/* the timing page (the user's choice, 2026-11-23: two pages in the list's font, microseconds; ALGORITHM turns, SEL or
 * SELECT closes): a part a line, its mean over a second and its value in that second's longest render; at the foot
 * what the effects run, so a photo says which reverb it was */
static void draw_pf(void)
{
    static const char *const NM[2][7] = {{"SEQ+MOTION", "HITS", "VOICES C0", "WAIT C1", "VOICES C1", "BLOCK LIM", "TOTAL"},
                                         {"FX IN", "DELAY", "WAIT REV", "REVERB C1", "MASTER", "LIMITER", "OTHER"}};
    static const uint8_t PK[2][7] = {{PF_SEQ, PF_HITS, PF_V0, PF_VW, PF_V1, PF_BLIM, PF_TOT},
                                     {PF_FXIN, PF_DLY, PF_RVW, PF_RV1, PF_MAST, PF_LIM, PF_OTHER}};
    volatile uint32_t (*b)[PF_N];
    uint32_t k, half, pg = pf_page & 1u;
    char s[48], *p;
#ifdef PERF_DEMO
    pf_demo();
#endif
    b = pf_pub[pf_seq & 1u];
    p = cat(cat(s, fx_late_sw ? "LATE " : "NOW "), FX_RVT_N[rv_p.type % RV_NTYPE]);   /* (round 2: short, all of it fits:
                                                 * R TO REV %, T tape, P ping, D drive, C comp, F filter) */
    if (fx_p.dl_rv > 0.0f) p = catn(cat(p, " R"), (int32_t)(fx_p.dl_rv * 100.0f + 0.5f));
    if (fx_p.tape | fx_p.ping | (fx_p.drive > 0.0f) | fx_p.c_on | fx_p.f_mode) p = cat(p, " ");
    if (fx_p.tape) p = cat(p, "T");
    if (fx_p.ping) p = cat(p, "P");
    if (fx_p.drive > 0.0f) p = cat(p, "D");
    if (fx_p.c_on) p = cat(p, "C");
    if (fx_p.f_mode) p = cat(p, "F");
    for (half = 0; half < 2u; half++) {
        cv_begin(240, LIST_STRIP, B_BG);
        cv_oy = -(int32_t)(half * LIST_STRIP);
        tx(8, 4, &FONT_S, pg ? "EFFECTS 2/2" : "VOICES 1/2", B_SEC, B_BG);
        txr(166, 4, &FONT_S, "MEAN us", B_SEC, B_BG);
        txr(230, 4, &FONT_S, "PEAK", B_SEC, B_BG);
        for (k = 0; k < 7u; k++) {
            int32_t y = 22 + (int32_t)k * 24;
            uint16_t bg = PK[pg][k] == PF_TOT ? B_ACT : B_BOX;
            char v[12];
            box(2, y, 236, 23, bg);
            tx(8, y + 1, &FONT_SB, NM[pg][k], B_TXT, bg);
            catn(v, (int32_t)b[0][PK[pg][k]]);
            txr(166, y + 1, &FONT_SB, v, B_TXT, bg);
            catn(v, (int32_t)b[1][PK[pg][k]]);
            txr(230, y + 1, &FONT_SB, v, B_TXT, bg);
        }
        tx(8, 22 + 7 * 24 + 4, &FONT_S, s, B_SEC, B_BG);
        cv_oy = 0;
        cv_blit(0, half * LIST_STRIP);
    }
}
#endif
static void draw_set(void)
{
    static const char *const RN[NROW] = {"CLOCK", "REC", "CLEAR PATTERN", "FACTORY KITS", "CPU", "VERSION"};
    uint32_t k, half;
    char s[24];
#if PERF_TEST
    if (pf_on) { draw_pf(); return; }
#endif
    for (half = 0; half < 2u; half++) {
        cv_begin(240, LIST_STRIP, B_BG);
        cv_oy = -(int32_t)(half * LIST_STRIP);
        for (k = 0; k < NROW; k++) {
            int32_t y = 2 + (int32_t)k * 29;
            uint16_t bg = k == ui.row ? B_ACT : B_BOX;
            box(2, y, 236, 27, bg);
            tx(12, y + 5, &FONT_SB, RN[k], k == ui.row ? B_TXT : B_SEC, bg);
            s[0] = 0;
            if (k == ROW_CLOCK) cat(s, set.ext ? "EXT" : "INT");
            else if (k == ROW_REC) cat(s, set.rec_free ? "FREE" : "GRID");
            else if (k == ROW_CPU) {            /* the load, and what runs now: cores x MHz */
                char *p = cat(catn(s, (int32_t)ui.cpu), "%  ");
                p = cat(catn(p, (int32_t)cpu_cores()), "x");
                catn(p, (int32_t)cpu_mhz());
            }
            else if (k == ROW_VER) cat(s, APP_VER);
            else cat(s, ">");
            txr(228, y + 5, &FONT_SB, s, k == ui.row ? B_TXT : B_SEC, bg);
        }
        {                                       /* the supplies as set at power-on: to read, not a row to select */
            const uint32_t *v = cpu_power();
            int32_t y = 2 + (int32_t)NROW * 29;
            char *p = cat_v(s, v[0], 1u);
            p = cat_v(cat(p, "  "), v[1], 1u);
            p = cat(p, v[2] ? " DC  " : " LDO  ");
            cat(cat_v(p, v[3], 0u), "V");
            box(2, y, 236, 27, B_BOX);
            tx(12, y + 5, &FONT_SB, "POWER", B_SEC, B_BOX);
            txr(228, y + 5, &FONT_SB, s, B_SEC, B_BOX);
        }
        cv_oy = 0;
        cv_blit(0, half * LIST_STRIP);
    }
}
/* SONG (HOME's second page): the song's list over both bands, as the user chose it (docs/dev/SONG-MODE.md 10.5, 11.1;
 * build/song-mode/song_page_chosen.png): a header (the song, its tempo, the element chosen of how many, a strip of its
 * elements as long as each lasts), then an element a box: its number, its patterns as boxes of 22 x 20, six a line
 * (a longer chain wraps), its times, and ten cells for its mutes (full: plays; a red line: muted); then END and LOOP /
 * STOP. The element chosen is always whole; the one after the last whole one may be cut by the state band */
#define SONG_TOP 34                             /* (the first element's top; the list ends at 212) */
static int32_t song_el_h(const arr_t *a, uint32_t k)   /* an element's box (END: one line, no cells) */
{
    uint32_t n = arr_nel(a);
    return k >= n ? 28 : 4 + (int32_t)((arr_len(a, k) + 5u) / 6u) * 24 + 9;
}
static void song_end_line(const arr_t *a, int32_t y, uint32_t on)
{
    uint16_t bg = on ? B_ACT : B_BOX, c = on ? B_TXT : B_SEC;
    box(2, y, 236, 28, bg);
    tx(34, y + 5, &FONT_SB, "END", c, bg);
    txr(228, y + 5, &FONT_SB, a->end == ARR_STOP ? "STOP" : "LOOP", c, bg);
}
static void draw_song(void)
{
    const arr_t *a = &arr[ui.song % ARR_NSONG];
    uint32_t n = arr_nel(a), sel = ui.el > n ? n : ui.el, k, half, tot = 0, top;
    int32_t pk = -1, pat_at = 0;                /* the row playing (cued, stopped), its pattern playing */
    char s[24];
    if (song_on == (int8_t)ui.song && seq_list_n() && seq.list == song_list) {
        pk = (int32_t)song_row();
        pat_at = (int32_t)seq.list_at - (int32_t)seq.list_el;
    }
    for (k = 0; k < n; k++) tot += arr_len(a, k) * a->s[arr_first(a, k)].rep;
    top = sel < 2u ? 0u : sel - 2u;             /* (two elements above the one chosen, if it then fits whole) */
    for (;;) {
        int32_t y = SONG_TOP;
        for (k = top; k <= sel; k++) y += song_el_h(a, k) + 2;
        if (y - 2 <= 212 || top == sel) break;
        top++;
    }
    for (;;) {                                  /* (near the end: more above rather than empty space below) */
        int32_t y = SONG_TOP;
        if (!top) break;
        for (k = top - 1u; k <= n; k++) y += song_el_h(a, k) + 2;
        if (y - 2 > 212) break;
        top--;
    }
    for (half = 0; half < 2u; half++) {         /* two strips */
        cv_begin(240, LIST_STRIP, B_BG);
        cv_oy = -(int32_t)(half * LIST_STRIP);
        catn(cat(s, "SONG "), (int32_t)ui.song + 1);
        tx(8, 4, &FONT_SB, s, B_TXT, B_BG);
        cat(catn(s, a->bpm ? a->bpm : play_bpm()), " BPM");
        tx(84, 6, &FONT_LB, s, B_SEC, B_BG);
        if (sel < n) catn(cat(catn(s, (int32_t)sel + 1), " / "), (int32_t)n);
        else cat(catn(s, (int32_t)n), " ROWS");
        txr(232, 6, &FONT_LB, s, B_SEC, B_BG);
        if (tot) {                              /* the strip: each element as long as it lasts, the one chosen white */
            uint32_t x = 0;
            for (k = 0; k < n; k++) {
                uint32_t w = arr_len(a, k) * a->s[arr_first(a, k)].rep, x0 = 6u + x * 228u / tot, x1 = 6u + (x + w) * 228u / tot;
                cv_rect((int32_t)x0, 25, x1 - x0 > 3u ? (int32_t)(x1 - x0) - 1 : 2, 4, k == sel ? B_TXT : (int32_t)k == pk ? B_SEC : B_EMPTY);
                x += w;
            }
        }
        if (!n) {                               /* empty: what it is and how to fill it, then END (chosen) */
            txc(120, 66, &FONT_SB, "EMPTY SONG", B_SEC, B_BG);
            txc(120, 91, &FONT_LB, song_on < 0 && seq_list_n() >= 2u ? "SEL: FROM THE CHAIN" : "PRESS A PATTERN KEY", B_SEC, B_BG);
            song_end_line(a, 124, 1);
        } else {
            int32_t y = SONG_TOP;
            for (k = top; k <= n; k++) {
                int32_t h = song_el_h(a, k);
                uint32_t on = k == sel;
                if (y > 196 || (on && y + h > 214)) break;
                if (k == n) { song_end_line(a, y, on); break; }
                {
                    uint32_t f = arr_first(a, k), len = arr_len(a, k), i, c;
                    uint16_t bg = on ? B_ACT : B_BOX;
                    const arr_slot_t *e = &a->s[f];
                    box(2, y, 236, h, bg);
                    catn(s, (int32_t)k + 1);
                    txr(26, y + 7, &FONT_LB, s, on ? B_TXT : B_SEC, bg);
                    for (i = 0; i < len; i++) {   /* its patterns: a box each; one with no steps, hollow */
                        uint32_t p = arr_pat(a, f + i);
                        int32_t bx = 34 + (int32_t)(i % 6u) * 24, by = y + 4 + (int32_t)(i / 6u) * 24;
                        uint16_t fill = on ? B_BEAT : B_ACT, ink = on ? B_TXT : B_SEC;
                        if ((int32_t)k == pk && (int32_t)i == pat_at) { box(bx, by, 22, 20, B_TXT); fill = B_TXT; ink = B_INK; }   /* (playing) */
                        else if (pat_used(p)) box(bx, by, 22, 20, fill);
                        else { box(bx, by, 22, 20, B_SEC); box(bx + 1, by + 1, 20, 18, bg); fill = bg; }
                        catn(s, (int32_t)p + 1);
                        txc(bx + 11, by + 3, &FONT_LB, s, ink, fill);
                    }
                    if ((int32_t)k == pk) cat(catn(cat(catn(s, (int32_t)seq.list_round + 1), "/"), e->rep), "");   /* (its count) */
                    else cat(catn(cat(s, "x"), e->rep), "");
                    txr(228, y + 5, &FONT_SB, s, on || (int32_t)k == pk ? B_TXT : B_SEC, bg);
                    for (c = 0; c < DRUM_NCH; c++) {   /* its mutes: ten cells in the black keys' order */
                        int32_t cx = 34 + (int32_t)c * 18, cy = y + 2 + (int32_t)((len + 5u) / 6u) * 24;
                        if (e->mute >> c & 1u) cv_rect(cx, cy + 3, 16, 2, B_REC);
                        else cv_rect(cx, cy, 16, 5, B_SEC);
                    }
                }
                y += h + 2;
            }
        }
        cv_rect(0, 212, 240, 4, B_BG);
        cv_oy = 0;
        cv_blit(0, half * LIST_STRIP);
    }
}
static uint16_t bar_col(const pref_t *r)        /* a knob's bar: its channel's colour, an LFO's, else white */
{
    return r->kind == R_LEVEL ? chc(r->a) : r->kind == R_PARAM ? chc(set.ch) : r->kind == R_LFO ? B_LFO : B_TXT;
}
static const pref_t *bubble_knob(void)          /* the knob turned less than 1 s ago, for the bubble; 0: none */
{
    const pref_t *r;
    if (fm1_ms >= ui.touch_until || ui.touched < 0 || ui.help || ui.ask || list_view()) return 0;
    r = knob_pref((uint32_t)ui.touched);
    return r->kind == R_NONE || !knob_touched(r) ? 0 : r;
}
static const felucca_font_t *huge_f(char c) { return c >= '@' ? &FONT_HUGEL : &FONT_HUGE; }   /* (88 px in two halves) */
static int32_t huge_w(const char *s)
{
    int32_t w = 0;
    for (; *s; s++) { char one[2] = {*s, 0}; w += text_w(huge_f(*s), one); }
    return w;
}
static uint32_t big_bubble(void) { return fm1_ms < ui.big_until && !ui.help && !ui.ask && !list_view(); }
static void draw_big_bubble(void)               /* big(): two words, big (as the knob's bubble) */
{
    box(2, 0, 236, MID_C, B_TXT);
    box(4, 2, 232, MID_C - 4, B_ACT);
    txc(120, 9, &FONT_BIG, ui.big_l1, ui.big_grey ? B_SEC : B_TXT, B_ACT);
    txc(120, 67, &FONT_BIG, ui.big_l2, B_TXT, B_ACT);
}
static void bar_draw(int32_t x, int32_t y, int32_t w, int32_t h, int32_t lo, const pref_t *r)   /* a knob's bar: its
                                                 * track, its value from the left (lo px at least); RAMP's from the
                                                 * middle, left DOWN, right UP (lo px at least), FLAT a mark in the
                                                 * middle (the user 2026-11-24) */
{
    int32_t f = (int32_t)(pref_bar(r) * (uint32_t)w / 127u), m = w / 2, d, v;
    cv_rect(x, y, w, h, B_TRACK);
    if (r->kind != R_RAMP) { cv_rect(x, y, f < lo ? lo : f, h, bar_col(r)); return; }
    v = pref_get(r);
    d = v * m / RAMP_MAX;
    if (v && d > -lo && d < lo) d = v < 0 ? -lo : lo;
    if (d < 0) cv_rect(x + m + d, y, -d, h, bar_col(r));
    else if (d > 0) cv_rect(x + m, y, d, h, bar_col(r));
    else cv_rect(x + m - 1, y, 2, h, bar_col(r));
}
/* The meters (the user, 2026-11-26): the master's level into the limiter and its cut (MASTER, MIX, COMP, the bubble of
 * a MASTER knob), and each channel's level after its LEVEL and PAN (MIX, LIVE); until then MIX and LIVE showed a hit
 * fading in 300 ms. COMP's LEVEL is the compressor's input, THRESH marked on it. The master's scale -24 to +3 dB, the
 * channels' -72 to +3 (the user, 2026-11-26; first one scale, -36 to +12, then -24 to +3 for all, then -48 for the
 * channels), with the limiter's ceiling; a peak shows at once and falls 60 dB/s (first 20), its highest of 2 s as a tick. The ISR's peaks are taken every
 * 10 ms, whatever the page. */
#define M_LO (-24.0f)
#define M_HI 3.0f
#define T_LO (-72.0f)                           /* the channels' (-48 until the user's next try) */
#define M_CEIL (-0.18f)                         /* FX_CEIL, 0.98 */
static float lin_db(float x) { return x > 1e-6f ? 6.0206f * fx_log2(x) : -120.0f; }
static int32_t m_pxs(float db, int32_t len, float lo)   /* a level's place on a meter len long, lo to M_HI */
{
    float f = (db - lo) * (float)len / (M_HI - lo);
    return f <= 0.0f ? 0 : f >= (float)len ? len : (int32_t)f;
}
static int32_t m_px(float db, int32_t len) { return m_pxs(db, len, M_LO); }   /* the master's */
static int32_t t_px(float db, int32_t len) { return m_pxs(db, len, T_LO); }   /* a channel's */
static void m_take(float *v, float *hold, uint32_t *t, float now, float fall)
{
    *v -= fall;
    if (*v < -120.0f) *v = -120.0f;
    if (now > *v) *v = now;
    if (hold && (*v >= *hold || fm1_ms - *t >= 2000u || !*t)) { *hold = *v; *t = fm1_ms | 1u; }   /* (!t: not yet taken) */
}
static void meters_tick(void)
{
    float fall = (float)(fm1_ms - ui.gr_t) * 0.06f, p;   /* 60 dB/s, every meter (COMP's reduction 20 until 2026-11-26) */
    uint32_t c;
    if (!ui.gr_t) {                             /* (the first: all silent) */
        ui.mpk = ui.mhold = ui.cin = ui.cinh = -120.0f;
        for (c = 0; c < DRUM_NCH; c++) ui.cpk[c] = ui.chold[c] = -120.0f;
        ui.gr_t = fm1_ms | 1u;
        return;
    }
    if (fm1_ms - ui.gr_t < 10u) return;
    p = -fx_gr; fx_gr = 0.0f;                   /* (taken, then reset: the ISR keeps the most until then) */
    ui.gr -= fall;
    if (ui.gr < 0.0f) ui.gr = 0.0f;
    if (p > ui.gr) ui.gr = p;
    p = -lin_db(fx_lg); fx_lg = 1.0f;
    ui.lim -= fall;
    if (ui.lim < 0.0f) ui.lim = 0.0f;
    if (p > ui.lim) ui.lim = p;
    p = lin_db(fx_pk); fx_pk = 0.0f;
    m_take(&ui.mpk, &ui.mhold, &ui.mhold_t, p, fall);
    p = lin_db(fx_cpk); fx_cpk = 0.0f;
    m_take(&ui.cin, &ui.cinh, &ui.cin_t, p, fall);
    for (c = 0; c < DRUM_NCH; c++) {
        int32_t k = drum_pk[c];
        drum_pk[c] = 0;
        m_take(&ui.cpk[c], &ui.chold[c], &ui.chold_t[c], lin_db((float)k * (1.0f / 32768.0f)), fall);
    }
    ui.gr_t = fm1_ms;
}
static char *cat_db(char *s, float db)          /* "-3.2 dB", "+1.4 dB"; under -60: "-" */
{
    int32_t v = (int32_t)(db * 10.0f + (db < 0.0f ? -0.5f : 0.5f));
    if (db < -60.0f) return cat(s, "-");
    s = cat(s, v > 0 ? "+" : v < 0 ? "-" : "");
    if (v < 0) v = -v;
    return cat(catn(cat(catn(s, v / 10), "."), v % 10), " dB");
}
static void hmeter(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t bg)   /* the master's level, across: white to the
                                                 * ceiling, red past it, the 2 s peak a tick, the ceiling a line */
{
    int32_t xc = m_px(M_CEIL, w), xp = m_px(ui.mpk, w);
    cv_rect(x, y, w, h, bg);
    if (xp > 0) cv_rect(x, y, xp < xc ? xp : xc, h, B_TXT);
    if (xp > xc) cv_rect(x + xc, y, xp - xc, h, B_REC);
    if (m_px(ui.mhold, w) > 0) cv_rect(x + m_px(ui.mhold, w) - 1, y, 2, h, ui.mhold > M_CEIL ? B_REC : B_TXT);
    cv_rect(x + xc, y - 3, 1, h + 6, B_SEC);
}
static void cmeter(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t bg)   /* COMP's input, across: white, the 2 s
                                                 * peak a tick, THRESH an amber line (at the left end when under the
                                                 * scale); no ceiling: the limiter is after it */
{
    int32_t xp = m_px(ui.cin, w), xt = m_px((float)((int32_t)fx_get(kitx + X_FX, FX_M_THRESH) * 48 + 63) / 127.0f - 48.0f, w);
    cv_rect(x, y, w, h, bg);
    if (xp > 0) cv_rect(x, y, xp, h, B_TXT);
    if (m_px(ui.cinh, w) > 0) cv_rect(x + m_px(ui.cinh, w) - 1, y, 2, h, B_TXT);
    cv_rect(x + (xt > 1 ? xt - 1 : 0), y - 3, 2, h + 6, B_LOCK);
}
static void vmeter(int32_t x, int32_t top, int32_t w, int32_t h, float pk, float hold, uint16_t col, float lo)   /* upward,
                                                 * lo to +3 dB: col to the ceiling, red past it, the 2 s peak a tick */
{
    int32_t yc = top + h - m_pxs(M_CEIL, h, lo), yp = top + h - m_pxs(pk, h, lo), hp = m_pxs(hold, h, lo);
    cv_rect(x, top, w, h, B_TRACK);
    if (yp < top + h) cv_rect(x, yp > yc ? yp : yc, w, top + h - (yp > yc ? yp : yc), col);
    if (yp < yc) cv_rect(x, yp, w, yc - yp, B_REC);
    if (hp > 0) cv_rect(x, top + h - hp - 1, w, 2, hold > M_CEIL ? B_REC : col);
}
static uint32_t meters_hash(uint32_t h, uint32_t master, uint32_t chans, int32_t len)   /* the meters as drawn, len long */
{
    uint32_t c;
    if (master) {                               /* (and the numbers as printed: tenths, "-" under -60) */
        h = hsh(hsh(h, (uint32_t)m_px(ui.mpk, len) << 16 | (uint32_t)m_px(ui.mhold, len)), (uint32_t)(ui.lim * 10.0f));
        h = hsh(h, ui.mpk < -60.0f ? 0u : (uint32_t)(int32_t)(ui.mpk * 10.0f + 700.0f));
    }
    for (c = 0; chans && c < DRUM_NCH; c++) h = hsh(h, (uint32_t)t_px(ui.cpk[c], len) << 16 | (uint32_t)t_px(ui.chold[c], len));
    return h;
}
static void draw_bubble(const pref_t *r)        /* over the page: the knob's name and its value, as big as it fits, its bar */
{
    char s[16];
    int32_t w, x;
    box(2, 0, 236, MID_C, B_TXT);
    box(4, 2, 232, MID_C - 4, B_ACT);
    pref_text(s, r);
    if (r->kind == R_RAMP && pref_get(r) && s[1])   /* DOWN 40 %: "RAMP DOWN" over a big "-40%", pref_text's (the
                                                 * sign too, the user 2026-11-25; "DOWN 100%" big is wider than the
                                                 * bubble; one hit: "-") */
        txc(120, 7, &FONT_LB, pref_get(r) < 0 ? "RAMP DOWN" : "RAMP UP", B_TXT, B_ACT);
    else txc(120, 7, &FONT_LB, pref_name(r), B_SEC, B_ACT);
    if (ui.view == V_FX && ui.bank[V_FX] % NFXB == B_COMP) {   /* COMP: the value smaller, and the reduction as you turn */
        int32_t g10 = (int32_t)(ui.gr * 10.0f + 0.5f), gw = (int32_t)(ui.gr * 200.0f / 24.0f);   /* (the meter's 24 dB) */
        txc(120, 23, &FONT_BIG, s, B_TXT, B_ACT);
        cv_rect(20, 78, 200, 6, B_TRACK);
        w = (int32_t)(pref_bar(r) * 200u / 127u);
        cv_rect(20, 78, w < 4 ? 4 : w, 6, bar_col(r));
        tx(20, 87, &FONT_LB, "GAIN REDUCTION", B_SEC, B_ACT);
        cat(catn(cat(catn(cat(s, g10 ? "-" : ""), g10 / 10), "."), g10 % 10), " dB");
        txr(220, 87, &FONT_LB, s, B_TXT, B_ACT);
        cv_rect(20, 110, 200, 12, B_TRACK);
        if (gw > 0) cv_rect(20, 110, gw > 200 ? 200 : gw, 12, B_LOCK);
        return;
    }
    if (ui.view == V_FX && ui.bank[V_FX] % NFXB == B_MASTER) {   /* MASTER: the same, with the level into the limiter */
        txc(120, 23, &FONT_BIG, s, B_TXT, B_ACT);
        cv_rect(20, 78, 200, 6, B_TRACK);
        w = (int32_t)(pref_bar(r) * 200u / 127u);
        cv_rect(20, 78, w < 4 ? 4 : w, 6, bar_col(r));
        tx(20, 87, &FONT_LB, "LEVEL", B_SEC, B_ACT);
        cat_db(s, ui.mpk);
        txr(220, 87, &FONT_LB, s, ui.mpk > M_CEIL ? B_REC : B_TXT, B_ACT);
        hmeter(20, 110, 200, 12, B_TRACK);
        return;
    }
    if ((w = huge_w(s)) <= 224) {               /* 88 px, a glyph at a time from its half; its digits midway between the
                                                 * name and the bar, 16 px from each (until 2026-11-11 at 16: a slash or a T
                                                 * touched the name, 22 px left under it) */
        const char *p;
        for (x = 120 - w / 2, p = s; *p; p++) { char one[2] = {*p, 0}; x = tx(x, 30, huge_f(*p), one, B_TXT, B_ACT); }
    } else {
        txc(120, 43, &FONT_BIG, s, B_TXT, B_ACT);
    }
    bar_draw(20, 110, 200, 6, 4, r);
}
#define SP_X 40                                 /* STEPS: which 16 steps are shown, over the grid's columns */
#define SP_W 199
static void steps_pages(uint32_t pat)           /* (a pattern longer than 16 steps) a segment for each 16 steps: the ones
                                                 * shown white, the playhead's grey (playing), the others dark; the user's
                                                 * choice of two, 2026-11-13 (the other: the whole pattern, a window) */
{
    uint32_t len = pat_len(pat), n = (len + 15u) / 16u, i, ph = seq.step / 16u;
    for (i = 0; i < n; i++) {
        int32_t x0 = SP_X + (int32_t)(SP_W * i / n), x1 = SP_X + (int32_t)(SP_W * (i + 1u) / n) - 3;
        cv_rect(x0, 67, x1 - x0, 4, i == ui.spage ? B_TXT : seq.run && i == ph ? B_SEC : B_EMPTY);
    }
}
static void draw_top(void)                      /* the 4 knobs, then the bank's dots */
{
    uint32_t k, pat = cur_pat(), nb = VIEWS[ui.view].n, touched_on = fm1_ms < ui.touch_until;
    if (list_full()) return;                    /* (draw_set / draw_lib have it) */
    cv_begin(240, TOP_H, B_BG);                 /* (down to the middle band: clears what SETTINGS left there) */
    if (list_view()) { cv_blit(0, 0); return; }   /* (its question or help card: no knobs above) */
    for (k = 0; k < 4u; k++) {
        const pref_t *r = knob_pref(k);
        int32_t x = 2 + (int32_t)k * 60;
        uint16_t bg = touched_on && ui.touched == (int8_t)k && knob_touched(r) ? B_ACT : B_BOX;
        char s[16];
        box(x, 2, 58, 64, bg);
        if (r->kind == R_NONE) continue;
        tx(x + 4, 2, &FONT_LB, pref_name(r), B_SEC, bg);
        pref_text(s, r);
        if (text_w(&FONT_V, s) > 53) tx(x + 4, 28, &FONT_V20, s, B_TXT, bg);   /* (too wide for 30 px: 20, low) */
        else tx(x + 4, 20, &FONT_V, s, B_TXT, bg);
        bar_draw(x + 4, 58, 50, 3, 2, r);
        if ((r->kind == R_PARAM || r->kind == R_LEVEL) && knob_ch(r) < DRUM_NCH) {   /* the marks: lock, LFO, motion */
            uint32_t ch = knob_ch(r), prm = pref_param(r);
            if (ui.held >= 0 && ui.view == V_SOUND && mot_get(pat, ch, prm, (uint32_t)ui.held) != MOT_NONE) cv_rect(x + 49, 6, 4, 4, B_LOCK);
            else if (lfo_find(pat, ch, prm) >= 0) cv_rect(x + 49, 6, 4, 4, B_LFO);
            else if (mot_has_motion(pat, ch, prm)) cv_rect(x + 49, 6, 4, 4, B_TXT);
        }
    }
    if (nb > 1u)
        for (k = 0; k < nb; k++) cv_rect(120 - (int32_t)(nb - 1u) * 5 + (int32_t)k * 10 - 2, 68, 4, 3, k == ui.bank[ui.view] % nb ? B_TXT : B_USED);
    if (ui.view == V_STEPS && pat_len(pat) > 16u) steps_pages(pat);
    cv_blit(0, 0);
}
static uint32_t top_hash(void)
{
    uint32_t h = hsh(ui.view * 16u + ui.bank[ui.view], set.ch), k, pat = cur_pat();
    h = hsh(h, fm1_ms < ui.touch_until ? (uint32_t)ui.touched + 1u : 0u);
    h = hsh(h, (uint32_t)ui.held + 1u);
    h = hsh(h, ui.lfo_sel * 2u + list_full());
    h = hsh(h, (uint32_t)guide_btn() + 1u);
    if (ui.view == V_STEPS)                     /* (which 16 steps: steps_pages) */
        h = hsh(hsh(h, pat_len(pat) * 64u + ui.spage), seq.run ? seq.step / 16u + 1u : 0u);
    for (k = 0; k < 4u; k++) {
        const pref_t *r = knob_pref(k);
        h = hsh(h, (uint32_t)pref_get(r) + (uint32_t)r->kind * 1000u);
        if ((r->kind == R_PARAM || r->kind == R_LEVEL) && knob_ch(r) < DRUM_NCH)
            h = hsh(h, (uint32_t)(lfo_find(pat, knob_ch(r), pref_param(r)) + 2) * 3u + mot_has_motion(pat, knob_ch(r), pref_param(r)));
    }
    return h;
}

/* solo (the user, 2026-11-27: "solo must be evident"; it was a bubble, then the other keys dark as if muted and no mark
 * on screen): the channels it silences have their names dark grey (red stays for a mute, the user's own), the one in
 * solo a white S on LIVE, the state band SOLO BD on every page, its black key blinking slow */
static uint32_t solo_out(uint32_t c) { return seq.solo && !(seq.solo >> c & 1u); }
static uint32_t solo_in(uint32_t c) { return seq.solo >> c & 1u; }
static void draw_mid_steps(void)
{
    uint32_t c, s, pat = cur_pat(), base = ui.spage * 16u;
    for (c = 0; c < DRUM_NCH; c++) {
        int32_t y = (int32_t)c * SR;              /* (10 rows of SR in the middle band, a gap under them) */
        uint32_t sel = set.ch == c;
        uint16_t bg = sel ? B_ACT : B_BG;
        if (sel) box(0, y, 240, SR, B_ACT);
        tx(4, y + 1 + (SCH - 11) / 2 - 2, &FONT_LB, kit.ch[c], (seq.mute >> c & 1u) && !sel ? B_REC : solo_out(c) ? B_BEAT : sel ? chc(c) : B_SEC, bg);   /* (its
                                                 * capitals, 11 px from 2 under y, level with the cells) */
        for (s = 0; s < 16u; s++) {
            uint32_t st = base + s, tl = track_len(pat, c), v = st < tl ? seq_get(pat, c, st) : 0u;   /* (past its length: dark) */
            int32_t x = 40 + (int32_t)s * 25 / 2;
            uint16_t col = v == STEP_ACC ? B_TXT : v ? chc(c) : st >= tl ? B_OUT : s % 4u == 0u ? B_BEAT : B_EMPTY;
            if (seq.run && st == seq_pos[c] && !v && st < tl) col = B_HEAD;   /* (the playhead on an empty step) */
            box(x, y + 1, 11, SCH, col);
            if (v) {                            /* the marks, black (7..18:1 on every channel's colour and on an accent;
                                                 * white was 1.3..2.6:1): a lock or a condition, the top right half; micro
                                                 * timing, a bar at the bottom, left early, right late, and the step
                                                 * itself moved that way, 1..3 px */
                int32_t q, m = mot_micro(pat, c, st);   /* (as played: QUANT applied) */
                int32_t mx = m ? m * 2 / MICRO_MAX + (m > 0 ? 1 : -1) : 0;
                if (mx) {                       /* (redrawn moved: its place back to the empty step's) */
                    box(x, y + 1, 11, SCH, B_BG);
                    x += mx;
                    box(x, y + 1, 11, SCH, col);
                    cv_rect(x + (m < 0 ? 0 : 4), y + SCH - 2, 7, 3, B_BG);
                }
                if (mot_lock_mark(pat, c, st))
                    for (q = 0; q < 7; q++) cv_rect(x + 4 + q, y + 1 + q, 7 - q, 1, B_BG);
                if (mot_get(pat, c, P_RATCH, st) != MOT_NONE)   /* a ratchet: a black dot in the middle (how many: the
                                                 * bottom band with the step held; slices 1 px were not seen on the unit) */
                    cv_rect(x + 4, y + 1 + (SCH - 3) / 2, 3, 3, B_BG);
            }
            if (sel && ui.held == (int8_t)st) {
                cv_rect(x - 1, y, 13, 1, B_TXT); cv_rect(x - 1, y + SCH + 1, 13, 1, B_TXT);
                cv_rect(x - 1, y, 1, SCH + 2, B_TXT); cv_rect(x + 11, y, 1, SCH + 2, B_TXT);
            }
        }
    }
}
static void draw_lib(void)                      /* the library's list over both bands: the channel, 9 rows around the one chosen */
{
    uint32_t k, half, top = ui.lib_row < 4u ? 0u : ui.lib_row - 4u;
    char s[24];
    if (top + 9u > LIB_ROWS) top = LIB_ROWS - 9u;
    for (half = 0; half < 2u; half++) {         /* two strips */
        cv_begin(240, LIST_STRIP, B_BG);
        cv_oy = -(int32_t)(half * LIST_STRIP);
        cat(cat(catn(s, (int32_t)set.ch + 1), " "), kit.ch[set.ch]);
        tx(8, 0, &FONT_SB, s, chc(set.ch), B_BG);
        catn(cat(catn(s, (int32_t)ui.lib_row + 1), " / "), (int32_t)LIB_ROWS);
        txr(232, 2, &FONT_LB, s, B_SEC, B_BG);
        for (k = top; k < top + 9u; k++) {
            int32_t y = 30 + (int32_t)(k - top) * 20;   /* (9 rows: down to 210; the text centred, y + 2) */
            uint32_t on = k == ui.lib_row;
            uint16_t bg = on ? B_ACT : B_BG;
            const lib_snd_t *u = lib_user_at(k);
            if (on) box(0, y, 240, 20, B_ACT);
            if (k < SND_LIB_N) {
                tx(8, y + 2, &FONT_LB, SND_LIB[k].name, on ? B_TXT : B_SEC, bg);
                tx(44, y + 2, &FONT_LB, SND_LIB[k].label, on ? B_TXT : B_SEC, bg);
            } else {
                tx(8, y + 2, &FONT_LB, u ? u->name : "-", u && on ? B_TXT : B_SEC, bg);   /* (text: B_SEC at least, 4.5:1) */
                cat(catn(cat(s, "USER "), (int32_t)(k - SND_LIB_N) + 1), u ? "" : "  EMPTY");
                tx(44, y + 2, &FONT_LB, s, u ? B_LFO : B_SEC, bg);
            }
        }
        cv_oy = 0;
        cv_blit(0, half * LIST_STRIP);
    }
}
static void draw_ask(void)                      /* a question to confirm: on one line (31 px), under it NO and YES big
                                                 * (38 px), each under its button's name (31 px, grey) in the panel's
                                                 * order: HOME on the left of SEL (the user, 2026-11-16: 22 px was small) */
{
    box(4, 2, 232, 132, B_ACT);
    txc(120, 8, &FONT_ST, ui.ask_q, B_TXT, B_ACT);
    txc(64, 46, &FONT_ST, "HOME", B_SEC, B_ACT);
    txc(64, 80, &FONT_V, "NO", B_TXT, B_ACT);
    txc(176, 46, &FONT_ST, "SEL", B_SEC, B_ACT);
    txc(176, 80, &FONT_V, "YES", B_TXT, B_ACT);
}
static uint32_t chain_making(void) { return ui.view == V_LIVE && ui.chain_key >= 0 && ui.chain_n >= 2u; }
static void draw_mid(uint32_t meters_only)      /* meters_only: send just the meters' rows (LIVE 70.., MIX ..109) */
{
    uint32_t c, k, pat = cur_pat();
    char s[40];
    if (list_full()) { if (ui.view == V_SET) draw_set(); else if (ui.view == V_SONG) draw_song(); else draw_lib(); return; }
    cv_begin(240, MID_H, B_BG);
    if ((c = (uint32_t)guide_btn()) != ~0u) {   /* a button held: its guide */
        draw_guide(c);
    } else if (ui.ask) {
        draw_ask();
    } else switch (ui.view) {
    case V_LIVE:                                /* the pattern once, big: playing, next (blinking), the chain */
#define LIVE_MY 55                              /* (the meters' top: under the next pattern's bar) */
#define LIVE_CY 46                              /* (the chain being made: over the meters) */
#define LIVE_BX 6                               /* where the pattern is: its bar, the screen's width */
#define LIVE_BW 228
        catn(cat(s, "P"), (int32_t)seq.pat + 1);
        tx(6, -4, &FONT_P, s, B_TXT, B_BG);
        if (song_on >= 0 && seq_list_n()) {     /* a song (mockup A, the user's choice): the row's count beside the
                                                 * pattern, its last pattern's next row's pattern instead (2026-11-18) */
            seq_after_t a = seq_after(seq.pat);
            const seq_slot_t *l = seq_list_l();
            int32_t x = 6 + text_w(&FONT_P, s) + 12;
            if (a.el != seq.list_el || a.jump) catn(cat(s, ">P"), (int32_t)a.pat + 1);
            else if (a.none) s[0] = 0;
            else cat(catn(cat(catn(s, (int32_t)seq.list_round + 1), "/"), l[seq.list_el].rep), "");
            if (s[0]) tx(x, -4, &FONT_P, s, B_SEC, B_BG);
        } else if (seq.next != seq.pat) {       /* the next one, grey, steady (2026-11-12: it blinked) */
            catn(cat(s, ">P"), (int32_t)seq.next + 1);
            tx(76, -4, &FONT_P, s, B_SEC, B_BG);
        }
        if (seq.run && !chain_making()) {       /* where the pattern is (its longest part), the screen's width, cut every
                                                 * 4 steps: grey, white with a next pattern waiting (it changes at the
                                                 * end); stopped, none (until 2026-11-13: only with a next one waiting,
                                                 * under it) */
            uint32_t len = pat_len(seq.pat) ? pat_len(seq.pat) : 16u, st = seq.step + 1u < len ? seq.step + 1u : len, q;
            uint16_t col = seq.next != seq.pat ? B_TXT : B_SEC;
            if (song_on >= 0 && seq_list_n()) {  /* (a song: white on its row's last pattern) */
                seq_after_t a = seq_after(seq.pat);
                col = a.el != seq.list_el || a.jump || a.none ? B_TXT : B_SEC;
            }
            box(LIVE_BX, 47, LIVE_BW, 4, B_BOX);
            cv_rect(LIVE_BX, 47, (int32_t)((uint32_t)LIVE_BW * st / len), 4, col);
            for (q = 4; q < len; q += 4)        /* (cut every 4 steps, wider every 16: the user's choice of two, 2026-11-13) */
                cv_rect(LIVE_BX + (int32_t)((uint32_t)LIVE_BW * q / len), 47, q % 16u ? 1 : 2, 4, B_BG);
        }
        if (chain_making()) {                   /* (the second key held on: how the chain is growing, below) */
            cat(catn(cat(s, "CHAIN "), (int32_t)ui.chain_n), "/16");
            txr(236, 8, &FONT_SB, s, B_TXT, B_BG);
        } else if (song_on >= 0 && seq_list_n()) {   /* a song: which, and its row of how many (the kit: the band) */
            catn(cat(s, "SONG "), song_on + 1);
            txr(234, -1, &FONT_LB, s, B_SEC, B_BG);
            catn(cat(catn(cat(s, "ROW "), (int32_t)song_row() + 1), "/"), (int32_t)arr_nel(&arr[song_on]));
            txr(234, 18, &FONT_V20, s, B_TXT, B_BG);
        } else if (seq_list_n() < 2u) {         /* the pattern's kit, 38 px, white (read standing; * edits not saved);
                                                 * a next pattern with another kit: that one, grey, instead (2026-11-12);
                                                 * with a chain: the chain there, the state band says the kit */
            uint32_t nk = seq_song.p[seq.next % SEQ_NPAT].kit;
            if (seq.next != seq.pat && nk && nk - 1u != kit_cur) {   /* (the next one's instead, steady) */
                catn(cat(s, ">KIT "), (int32_t)nk);
                txr(236, 4, &FONT_V, s, B_SEC, B_BG);
            } else {
                char *q = catn(cat(s, "KIT "), (int32_t)kit_cur + 1);
                if (kit_differs(kit_cur)) cat(q, "*");
                txr(236, 4, &FONT_V, s, B_TXT, B_BG);
            }
        } else {                                /* the chain from the one playing: 3 of it, that one lit */
            tx(170, -2, &FONT_LB, "CHAIN", B_SEC, B_BG);
            const seq_slot_t *l = seq_list_l();
            uint32_t n = seq_list_n(), at = seq.list_at;
            for (k = 0; k < 3u && k < n; k++) {
                uint32_t i = (at + k) % n, on = k == 0u;
                int32_t x = 170 + (int32_t)k * 23;
                box(x, 18, 20, 20, on ? B_TXT : B_BOX);
                catn(s, (int32_t)(l[i].pat & (SEQ_NPAT - 1u)) + 1);
                txc(x + 10, 17, &FONT_LB, s, on ? B_INK : B_SEC, on ? B_TXT : B_BOX);
            }
        }
        if (chain_making()) {                   /* over the meters: up to 16, in the order tapped, the last one lit */
            for (k = 0; k < SEQ_NCHAIN; k++) {
                int32_t x = 4 + (int32_t)(k % 8u) * 29, y = LIVE_CY + (int32_t)(k / 8u) * 41;
                uint32_t on = k < ui.chain_n, last = k + 1u == ui.chain_n;
                uint16_t bg = last ? B_TXT : on ? B_ACT : B_BOX;
                box(x, y, 27, 39, bg);
                if (on) { catn(s, (int32_t)ui.chain[k] + 1); txc(x + 13, y + 4, &FONT_ST, s, last ? B_INK : B_TXT, bg); }
            }
            break;
        }
        for (c = 0; c < DRUM_NCH; c++) {
            int32_t x = 5 + (int32_t)c * 23;          /* (10 columns of 23) */
            uint32_t muted = seq.mute >> c & 1u;
            uint16_t bg = c == set.ch ? B_ACT : B_BOX;
            box(x, LIVE_MY, 21, MID_C - LIVE_MY, bg);
            vmeter(x + 3, LIVE_MY + 22, 15, MID_C - 4 - LIVE_MY - 22, ui.cpk[c], ui.chold[c], chc(c), T_LO);   /* (until
                                                 * 2026-11-26: the hit, fading in 300 ms) */
            if (muted) { cv_rect(x + 3, MID_C - 7, 15, 3, B_REC); txc(x + 10, 97, &FONT_LB, "M", B_REC, bg); }   /* (the name stays) */
            else if (solo_in(c)) {              /* (a white tag, its S dark: read over the meter too) */
                cv_rect(x + 3, MID_C - 7, 15, 3, B_TXT);
                box(x + 3, 97, 15, 15, B_TXT);
                txc(x + 10, 97, &FONT_LB, "S", B_INK, B_TXT);
            }
            txc(x + 10, LIVE_MY, &FONT_LB, kit.ch[c], muted ? B_REC : solo_out(c) ? B_BEAT : c == set.ch || solo_in(c) ? chc(c) : B_SEC, bg);
        }
        break;
    case V_MIX:
        for (c = 0; c < DRUM_NCH; c++) {
            int32_t x = 4 + (int32_t)c * 20, lv = kit.pat[c].p[P_LEVEL] * 76 / 127;   /* (10 columns of 20, then MST;
                                                 * of 23 until 2026-11-26) */
            uint32_t cur = c == set.ch;         /* (the knobs: the channel chosen: framed in its colour, */
            uint16_t bg = cur ? B_ACT : B_BOX;  /* its name dark on it) */
            if (cur) box(x - 2, -2, 22, 106, chc(c));
            box(x, 0, 18, 102, bg);
            if (cur) box(x, 0, 18, 18, chc(c));
            cv_rect(x + 2, 98 - lv, 5, lv, (seq.mute >> c & 1u) ? B_TRACK : chc(c));   /* LEVEL */
            vmeter(x + 10, 20, 6, 78, ui.cpk[c], ui.chold[c], B_TXT, T_LO);   /* what it plays */
            txc(x + 9, 0, &FONT_LB, kit.ch[c], cur ? B_INK : (seq.mute >> c & 1u) ? B_REC : solo_out(c) ? B_BEAT : B_SEC, cur ? chc(c) : bg);
        }
        box(206, 0, 30, 102, B_BOX);            /* MST: the level into the limiter up, its cut down from the top */
        txc(221, 0, &FONT_LB, "MST", B_TXT, B_BOX);
        vmeter(210, 20, 12, 78, ui.mpk, ui.mhold, B_TXT, M_LO);   /* (the master's scale) */
        cv_rect(208, 98 - m_px(M_CEIL, 78), 16, 1, B_SEC);
        cv_rect(225, 20, 7, 78, B_TRACK);
        if (ui.lim >= 0.05f) { int32_t gh = (int32_t)(ui.lim * 78.0f / 24.0f); cv_rect(225, 20, 7, gh > 78 ? 78 : gh, B_LOCK); }
        tx(6, 113, &FONT_LB, "KIT", B_SEC, B_BG);
        for (k = 0; k < NKIT; k++)              /* (one a white key, in their order: 10 x 20, 12 apart) */
            box(40 + (int32_t)k * 12, 110, 10, 20, k == kit_cur ? B_TXT : kits_used >> k & 1u ? B_USED : B_EMPTY);
        break;
    case V_STEPS:
        draw_mid_steps();
        break;
    case V_SOUND:
        if (one_ch()) {
            cat(cat(catn(s, (int32_t)set.ch + 1), " "), kit.ch[set.ch]);
            tx(8, -4, &FONT_P, s, chc(set.ch), B_BG);
        } else {
            tx(8, -4, &FONT_P, "ALL", B_TXT, B_BG);
        }
        for (k = 0; k < NSOUND; k++) {
            int32_t x = 8 + (int32_t)(k % 4u) * 57, y = 60 + (int32_t)(k / 4u) * 38;
            uint32_t on = k == ui.bank[V_SOUND] % NSOUND;
            box(x, y, 53, 32, on ? B_ACT : B_BOX);
            txc(x + 26, y + 8, on ? &FONT_SB : &FONT_LB, BANK_SOUND[k].name, on ? B_TXT : B_SEC, on ? B_ACT : B_BOX);
        }
        break;
    case V_LFO:
        for (k = 0; k < NLFO; k++) {
            const lfo_t *l = &lfos[pat][k];
            int32_t y = (int32_t)k * 17;              /* (8 rows of 17; the text centred, y + 1) */
            uint16_t bg = k == ui.lfo_sel ? B_ACT : B_BG;
            if (k == ui.lfo_sel) box(0, y, 240, 17, B_ACT);
            catn(s, (int32_t)k + 1);
            tx(6, y + 1, &FONT_LB, s, l->used ? B_LFO : B_SEC, bg);
            if (!l->used) { tx(24, y + 1, &FONT_LB, k == ui.lfo_sel ? "EMPTY: HOLD LFO, TURN A KNOB" : "-", B_SEC, bg); continue; }
            s[0] = 0; lfo_name(s, pat, k);
            tx(24, y + 1, &FONT_LB, s, B_TXT, bg);
            catn(cat(cat(cat(cat(cat(s, (l->sync ? LFO_SYNC_N : LFO_HZ_N)[l->rate % LFO_NRATE]),   /* "1/16 TRIG S&H +20" */
                                     l->sync == LFO_TRIG ? " TRIG " : " "), LFO_SHAPE_N[l->shape & 3u]), " "),
                     l->depth > 0 ? "+" : ""), l->depth);
            txr(234, y + 1, &FONT_LB, s, B_SEC, bg);
        }
        break;
    case V_FX:
        if (ui.bank[V_FX] % NFXB == B_COMP) {     /* the level into the limiter, the reduction now, then MIX (ALGORITHM);
                                                 * four rows: the bars 8 and 12 high (16 until 2026-11-26) */
            int32_t gw = (int32_t)(ui.gr * 224.0f / 24.0f), mix = kitx[X_FX + FX_M_MIX];
            tx(8, 4, &FONT_LB, "LEVEL (COMP IN)", B_SEC, B_BG);
            cat_db(s, ui.cin);
            txr(232, 0, &FONT_V20, s, B_TXT, B_BG);
            cmeter(8, 26, 224, 8, B_BOX);
            tx(8, 40, &FONT_LB, "GAIN REDUCTION", B_SEC, B_BG);
            {
                int32_t g10 = (int32_t)(ui.gr * 10.0f + 0.5f);
                cat(catn(cat(catn(cat(s, g10 ? "-" : ""), g10 / 10), "."), g10 % 10), " dB");
            }
            txr(232, 36, &FONT_V20, s, B_TXT, B_BG);
            cv_rect(8, 62, 224, 12, B_BOX);
            if (gw > 0) cv_rect(8, 62, gw > 224 ? 224 : gw, 12, B_LOCK);
            for (k = 1; k < 4u; k++) cv_rect(8 + (int32_t)k * 56, 75, 1, 4, B_SEC);   /* 6, 12, 18 dB */
            tx(8, 84, &FONT_LB, "DRY/WET (ALGORITHM)", B_SEC, B_BG);
            cat(catn(s, mix * 100 / 127), "%");
            txr(232, 80, &FONT_V20, s, B_TXT, B_BG);
            cv_rect(8, 106, 224, 8, B_BOX);
            if (mix) cv_rect(8, 106, mix * 224 / 127, 8, B_TXT);
            tx(8, 118, &FONT_LB, "SC HPF (PRESETS)", B_SEC, B_BG);
            txr(232, 114, &FONT_V20, FX_SCHP_N[kitx[X_FX + FX_M_SCHP] & 3u], kitx[X_FX + FX_M_SCHP] ? B_TXT : B_SEC, B_BG);
            break;
        }
        if (ui.bank[V_FX] % NFXB == B_MASTER) {   /* the level into the limiter, its scale; the limiter's cut (24 dB, as
                                                 * COMP's); in place of the bank's name and the six banks, as COMP */
            static const int8_t TK[4] = {-18, -12, -6, 0};
            int32_t gw = (int32_t)(ui.lim * 224.0f / 24.0f);
            tx(8, 4, &FONT_LB, "LEVEL (PRE LIMITER)", B_SEC, B_BG);
            cat_db(s, ui.mpk);
            txr(232, 0, &FONT_V20, s, ui.mpk > M_CEIL ? B_REC : B_TXT, B_BG);
            hmeter(8, 30, 224, 16, B_BOX);
            for (k = 0; k < 4u; k++) {
                int32_t x = 8 + m_px((float)TK[k], 224);
                if (TK[k]) cv_rect(x, 47, 1, 4, B_SEC);   /* (0: the ceiling's line) */
                catn(s, TK[k]);
                txc(x, 51, &FONT_LB, s, B_SEC, B_BG);
            }
            tx(8, 80, &FONT_LB, "LIMITER", B_SEC, B_BG);
            if (ui.lim >= 0.05f) cat_db(s, -ui.lim); else cat(s, "0.0 dB");
            txr(232, 76, &FONT_V20, s, ui.lim >= 0.05f ? B_LOCK : B_SEC, B_BG);
            cv_rect(8, 104, 224, 16, B_BOX);
            if (gw > 0) cv_rect(8, 104, gw > 224 ? 224 : gw, 16, B_LOCK);
            for (k = 1; k < 4u; k++) cv_rect(8 + (int32_t)k * 56, 121, 1, 4, B_SEC);   /* 6, 12, 18 dB */
            break;
        }
        if (ui.bank[V_FX] % NFXB <= B_REV2) {   /* the reverb's pages: its type, large (ALGORITHM) */
            tx(8, -4, &FONT_P, FX_RVT_N[fx_get(kitx + X_FX, FX_RV_TYPE)], B_TXT, B_BG);
            txr(232, 8, &FONT_LB, "ALGORITHM", B_SEC, B_BG);
        } else
            tx(8, -4, &FONT_P, bank_now()->name, B_TXT, B_BG);   /* the bank, then all six (the sends: MIX, EDIT) */
        for (k = 0; k < NFXB; k++) {
            int32_t x = 2 + (int32_t)(k % 3u) * 79, y = 60 + (int32_t)(k / 3u) * 38;
            uint32_t on = k == ui.bank[V_FX] % NFXB;
            box(x, y, 77, 34, on ? B_ACT : B_BOX);
            txc(x + 38, y + 9, on ? &FONT_SB : &FONT_LB, BANK_FX[k].name, on ? B_TXT : B_SEC, on ? B_ACT : B_BOX);
        }
        break;
    }
    if (big_bubble()) { draw_big_bubble(); meters_only = 0; }
    else {   /* (asked once: the 1 s can end between two calls, and the second would answer 0: the crashes of November 2026) */
        const pref_t *bk = bubble_knob();
        if (bk) { draw_bubble(bk); meters_only = 0; }
    }
    if (meters_only && !ui.help && !ui.ask && ui.view == V_LIVE) cv_blit_from(0, MID_Y, LIVE_MY);
    else if (meters_only && !ui.help && !ui.ask && ui.view == V_MIX) lcd_blit(0, MID_Y, 240, 98, cv_px);
    else if (meters_only && !ui.help && !ui.ask && ui.view == V_FX)   /* (COMP's meters, MASTER's) */
        lcd_blit(0, MID_Y, 240, ui.bank[V_FX] % NFXB == B_MASTER ? 126 : 80, cv_px);
    else cv_blit(0, MID_Y);
}
static uint32_t mid_hash(uint32_t meters)      /* meters: the hits' meters too (LIVE, MIX), apart: ui_draw paces them */
{
    uint32_t h = hsh(ui.view * 64u + ui.help * 4u + ui.ask, ui.bank[ui.view]), c, k, pat = cur_pat();
    h = hsh(hsh(h, (uint32_t)guide_btn() + 1u), (uint32_t)ui.copied[8] * 256u + (uint32_t)ui.copied[11] + (uint32_t)(ui.held + 1) * 65536u);
    h = hsh(h, set.ch); h = hsh(h, pat); h = hsh(h, seq.mute * 65536u + seq.solo); h = hsh(h, kit_cur); h = hsh(h, kit_differs(kit_cur)); h = hsh(h, seq_song.p[seq.next % SEQ_NPAT].kit);
    if (big_bubble()) h = hsh(hsh(h, 77u), (uint32_t)ui.big_l1[0] * 256u + (uint32_t)ui.big_l2[1] + ui.big_until);
    else {
        const pref_t *bk = bubble_knob();       /* (once: see above) */
        if (bk) h = hsh(hsh(h, (uint32_t)ui.touched + 1000u), (uint32_t)pref_get(bk) * 131u + pref_bar(bk));
    }
    switch (ui.view) {
    case V_FX:
        h = hsh(hsh(hsh(h, kitx[X_FX + FX_M_MIX]), kitx[X_FX + FX_M_SCHP]), kitx[X_FX + FX_RV_TYPE]);
        if (ui.bank[V_FX] % NFXB == B_COMP) h = hsh(h, kitx[X_FX + FX_M_THRESH]);
        if (meters && ui.bank[V_FX] % NFXB == B_COMP)   /* (its input, as drawn and as printed; the reduction) */
            h = hsh(hsh(hsh(h, (uint32_t)(ui.gr * 10.0f)), (uint32_t)m_px(ui.cin, 224) << 16 | (uint32_t)m_px(ui.cinh, 224)),
                    ui.cin < -60.0f ? 0u : (uint32_t)(int32_t)(ui.cin * 10.0f + 700.0f));
        if (meters && ui.bank[V_FX] % NFXB == B_MASTER) h = meters_hash(h, 1, 0, 224);
        break;
    case V_LIVE:
        h = hsh(h, seq.next * 64u + (seq.run ? seq.step + 1u : 0u));   /* (where the pattern is: its bar) */
        h = hsh(h, seq_list_n() * 64u + seq.list_at);
        if (song_on >= 0) {                     /* (a song: its row, its count, its next) */
            seq_after_t a = seq_after(seq.pat);
            h = hsh(h, (uint32_t)song_on << 24 | (uint32_t)seq.list_el << 16 | (uint32_t)seq.list_round << 8 | a.pat);
            h = hsh(h, a.el * 4u + a.jump * 2u + a.none);
        }
        h = hsh(h, chain_making() ? ui.chain_n : 0u);
        for (k = 0; chain_making() && k < ui.chain_n; k++) h = hsh(h, ui.chain[k]);
        if (meters) h = meters_hash(h, 0, 1, MID_C - 4 - LIVE_MY - 22);
        break;
    case V_SET: h = hsh(h, ui.row * 16u + set.ext * 4u + set.rec_free * 2u); h = hsh(h, ui.cpu * 4u + cpu_cores());
#if PERF_TEST
        h = hsh(h, pf_on * 4u + pf_page * 2u + fx_late_sw); if (pf_on) h = hsh(h, pf_seq);
#endif
        break;
    case V_SONG: {                              /* the song shown, its element chosen, its slots, the patterns' steps */
        const arr_t *a = &arr[ui.song % ARR_NSONG];
        h = hsh(h, ui.song * 256u + ui.el); h = hsh(h, a->n * 4u + a->end); h = hsh(h, a->bpm ? a->bpm : play_bpm());
        h = hsh(h, (uint32_t)(song_on + 1) << 24 | (uint32_t)seq.list_at << 16 | (uint32_t)seq.list_el << 8 | seq.list_round);
        h = hsh(h, seq_list_n() * 2u + seq.run);
        for (c = 0; c < a->n; c++) h = hsh(h, (uint32_t)a->s[c].pat << 24 | (uint32_t)a->s[c].rep << 16 | a->s[c].mute);
        for (c = 0; c < SEQ_NPAT; c++) h = hsh(h, pat_used(c) != 0);
        break;
    }
    case V_SOUND:
        h = hsh(h, ui.lib_row); h = hsh(h, (uint32_t)lib_user.used); h = hsh(h, (uint32_t)(lib_user.used >> 32));
        h = hsh(h, (uint32_t)kit.ch[set.ch % DRUM_NCH][0] << 8 | kit.ch[set.ch % DRUM_NCH][1]);
        break;
    case V_MIX:
        for (c = 0; c < DRUM_NCH; c++) h = hsh(h, kit.pat[c].p[P_LEVEL]);
        if (meters) h = meters_hash(h, 1, 1, 78);
        h = hsh(h, kits_used);
        break;
    case V_STEPS:
        { uint32_t c; for (c = 0; c < DRUM_NCH; c++) h = hsh(h, track_len(pat, c)); }
        h = hsh(h, ui.spage * 256u + pat_len(pat)); h = hsh(h, seq.run ? seq.step + 1u : 0u); h = hsh(h, (uint32_t)ui.held + 1u);
        for (c = 0; c < DRUM_NCH; c++) {
            const seq_track_t *t = &seq_song.p[pat].t[c];
            h = hsh(hsh(hsh(hsh(h, t->hit[0]), t->hit[1]), t->acc[0]), t->acc[1]);
        }
        for (k = 0; k < NLANE; k++) if (lanes[k].used && lanes[k].pat == pat) h = hsh(h, k * 7u + lanes[k].ch);
        h = hsh(h, mark_hash(pat, DRUM_NCH));   /* (the steps' marks; the cells moved) */
        for (c = 0; c < DRUM_NCH; c++) h = hsh(h, mot_quant[pat][c]);
        break;
    case V_LFO: for (k = 0; k < NLFO; k++) { const lfo_t *l = &lfos[pat][k]; h = hsh(hsh(h, l->ch), l->used | l->param << 4 | l->rate << 10 | l->shape << 14 | l->sync << 16 | (uint32_t)(uint8_t)l->depth << 20); } h = hsh(h, ui.lfo_sel); break;
    }
    return h;
}
static void play_icon(int32_t x, int32_t y, uint16_t c)   /* a triangle, 8 x 15 */
{
    int32_t r;
    for (r = 0; r < 15; r++) cv_rect(x, y + r, (r < 8 ? r : 14 - r) + 1, 1, c);
}
static uint8_t bot_drop, bot_ok;                /* (the band's right side: what it left out, no overlap; host tests) */
static void draw_bot(void)                      /* the state band */
{
    uint32_t pat = cur_pat(), o = orig_len(pat, len_ch());
    uint16_t band = rec || sr.on ? B_REC : chc(set.ch);
    char l[40], r[48], rp[16], *p;
    const char *pg = 0;
    int32_t x;
    l[0] = r[0] = 0;
    if (fm1_ms < msg_until) { band = B_TXT; cat(l, msg); }
    else if (ui.held >= 0) {                    /* the step held: its condition, its micro timing */
        p = cat(catn(cat(l, "STEP "), ui.held + 1), "  ");
        cond_text(p, mot_get(pat, set.ch, P_COND, (uint32_t)ui.held));
        if (mot_get(pat, set.ch, P_MICRO, (uint32_t)ui.held) != MOT_NONE)
            { while (*p) p++; micro_text(cat(p, "  "), mot_get(pat, set.ch, P_MICRO, (uint32_t)ui.held)); }
        if (mot_get(pat, set.ch, P_RATCH, (uint32_t)ui.held) != MOT_NONE)
            { while (*p) p++; catn(cat(p, "  X"), (int32_t)ratch_of(mot_get(pat, set.ch, P_RATCH, (uint32_t)ui.held))); }
    }
    else if (sr.on) catn(cat(l, "REC SONG "), sr.song + 1);   /* (song REC: red, on LIVE too) */
    else if (ui.fill) cat(l, rec ? "REC FILL" : "FILL");
    else if (one_ch()) cat(cat(catn(l, (int32_t)set.ch + 1), " "), kit.ch[set.ch]);
    else cat(l, "ALL");
    cv_begin(240, BOT_H, B_BG);
    box(0, 0, 240, BOT_H, band);
    x = tx(6, BOT_TY, &FONT_ST, l, B_INK, band);
    if (fm1_ms >= msg_until && ui.held < 0 && !ui.fill && !sr.on) {
        pg = ui.view == V_SOUND || ui.view == V_FX || ui.view == V_MIX ? bank_now()->name : VIEWS[ui.view].name;
        if (ui.nr_on) { cat(cat(rp, "RPT "), NR_NAME[ui.nr_rate]); pg = rp; }
        if (ui.view == V_LIVE && ui.br_mode) pg = "REPEAT";
    }
    if (fm1_ms < msg_until) { if (pg) x = tx(x + 10, BOT_TY, &FONT_ST, pg, B_INK, band); }
    else {
        uint32_t drop, c, ns = 0;
        int32_t xl, xp = pg ? x + 10 + text_w(&FONT_ST, pg) : x;
        const felucca_font_t *f = &FONT_ST;
        char so[16], *q = so;
        so[0] = 0;
        for (c = 0; c < DRUM_NCH; c++) if (solo_in(c) && !ns++) q = cat(cat(q, "SOLO "), kit.ch[c]);   /* (SOLO BD, SOLO BD+2) */
        if (ns > 1u) catn(cat(q, "+"), (int32_t)ns - 1);
        for (drop = 0; drop < 5u; drop++) {     /* (no room even at 18 px: LEN unchanged goes, then EXT, then LEN changed,
                                                 * then the steps shown, 17-32: the segments over the grid show them too,
                                                 * then the page's name on the left: the screen and its button show it) */
            xl = drop < 4u ? xp : x;
            p = r; *p = 0;
            if (ui.view == V_STEPS && o && o != len_now(pat)) { if (drop < 2u) p = cat(catn(cat(catn(cat(p, "LEN "), (int32_t)len_now(pat)), " / "), (int32_t)o), "  "); }
            else if (ui.view == V_STEPS && one_ch() && !ui.spage) { if (drop < 1u) p = cat(catn(cat(p, "LEN "), (int32_t)len_now(pat)), "  "); }
            else if ((ui.view == V_STEPS || ui.view == V_SOUND) && ui.spage) { if (drop < 3u) p = cat(catn(cat(catn(p, ui.spage * 16 + 1), "-"), ui.spage * 16 + 16), "  "); }
            if (ns) p = cat(cat(p, so), "  ");    /* (solo: before the pattern, always) */
            if (ui.view != V_LIVE) {
                p = catn(cat(p, "P"), (int32_t)seq.pat + 1);
                if (seq.run && seq.next != seq.pat) p = catn(cat(p, ">"), (int32_t)seq.next + 1);
            } else p = cat(p, seq.run ? "PLAY" : "STOP");
            if (set.ext && drop < 1u + (o && o != len_now(pat) ? 0u : 1u)) cat(p, p == r ? "EXT" : " EXT");
            f = xl + 24 + text_w(&FONT_ST, r) <= 234 ? &FONT_ST : &FONT_SB;
            if (xl + 24 + text_w(&FONT_SB, r) <= 234) break;
        }
        if (pg && drop < 4u) x = tx(x + 10, BOT_TY, &FONT_ST, pg, B_INK, band);
        {
            int32_t w = text_w(f, r);
            bot_drop = (uint8_t)drop; bot_ok = x + 10 + (seq.run && ui.view != V_LIVE ? 14 : 0) + w <= 234;
            txr(234, (f == &FONT_ST ? 0 : 3) + BOT_TY, f, r, B_INK, band);
            if (seq.run && ui.view != V_LIVE) play_icon(w ? 222 - w : 224, (BOT_H - 15) / 2, B_INK);   /* (15 px: centred) */
        }
    }
    cv_blit(0, BOT_Y);
}
static uint32_t bot_hash(void)
{
    uint32_t pat = cur_pat(), h = hsh(rec * 2u + ui.fill, set.ch);
    h = hsh(h, fm1_ms < msg_until ? msg_until : 0u);
    h = hsh(h, (uint32_t)ui.held + 1u + ui.nr_on * 256u + ui.nr_rate * 1024u + ui.br_mode * 65536u);
    if (ui.held >= 0) h = hsh(hsh(hsh(h, mot_get(pat, set.ch, P_COND, (uint32_t)ui.held)), mot_get(pat, set.ch, P_MICRO, (uint32_t)ui.held)),
                              mot_get(pat, set.ch, P_RATCH, (uint32_t)ui.held));
    h = hsh(h, ui.view * 16u + ui.bank[ui.view]); h = hsh(h, seq.pat * 64u + seq.next); h = hsh(h, seq.run * 2u + set.ext);
    h = hsh(h, sr.on * 16u + sr.song);         /* (song REC: the band red, its song) */
    h = hsh(h, seq.solo);
    h = hsh(h, len_now(pat) * 128u + orig_len(pat, len_ch())); h = hsh(h, ui.spage);
    return h;
}
/* ---- the opening (mockup 1e, "it scrolls away"): pattern 1's steps under a playhead at a step every 62 ms, the
 * accents flashing as it passes; from 1.1 s the grid scrolls up and away, a red line grows along the bottom and the
 * logo rises to the middle; it stays until a key or a button */
static uint32_t ease_q10(int32_t x)             /* 1 - (1 - x)^3, x and the result 0..1024 */
{
    uint32_t r;
    if (x <= 0) return 0;
    if (x >= 1024) return 1024;
    r = 1024u - (uint32_t)x;
    return 1024u - r * r / 1024u * r / 1024u;
}
static uint16_t mix565(uint16_t c, uint16_t bg, uint32_t a)   /* a 0..256: bg .. c */
{
    int32_t r0 = bg >> 11, g0 = bg >> 5 & 63, b0 = bg & 31, r1 = c >> 11, g1 = c >> 5 & 63, b1 = c & 31, k = (int32_t)a;
    return (uint16_t)(((r0 + (r1 - r0) * k / 256) << 11) | ((g0 + (g1 - g0) * k / 256) << 5) | (b0 + (b1 - b0) * k / 256));
}
#define OPEN_BG   RGB(0, 0, 0)                  /* the opening's ground: black, from its first frame */
#define LOGO_INK  RGB(245, 242, 250)
#define LOGO_STEP RGB(255, 95, 69)
static void open_logo(int32_t top, uint32_t a, uint16_t bg)     /* 29 x 16 cells of 6 px, a pitch of 7 */
{
    static const uint32_t ROW[16] = {           /* bit x: column x */
        0x04513CFu, 0x06D1451u, 0x0551451u, 0x05513D1u, 0x0451151u, 0x0451251u, 0x044E44Fu, 0x0000000u,
        0x0000000u, 0xE7D139Fu, 0x11113444u, 0x1115444u, 0x1119444u, 0x1111444u, 0x11111444u, 0xE7D1384u};
    uint16_t ink = mix565(LOGO_INK, bg, a);
    uint32_t x, y;
    for (y = 0; y < 16u; y++)
        for (x = 0; x < 29u; x++)
            if (ROW[y] >> x & 1u) cv_rect(19 + (int32_t)x * 7, top + (int32_t)y * 7, 6, 6, ink);
    cv_rect(19 + 24 * 7, top, 34, 48, mix565(LOGO_STEP, bg, a));   /* the lit step, in a letter's place */
}
static void open_frame(uint32_t t)
{
    static const char *const DEMO[DRUM_NCH] = {   /* (pattern 1 empty: the demo groove) */
        "X---x-----x-x---", "----X-------X---", "------------x---", "x-x-x-x-x-x-x---",
        "--------------X-", "----------------", "----------------", "----------------", "---x------x-----", "X---------------"};
    uint32_t up = ease_q10((int32_t)(t - 1100u) * 2253 / 1000) * 170u / 1024u, a, c, s, half, demo = !pat_used(0);
    int32_t name_y = 250 - (int32_t)(up * 62u / 100u);
    uint16_t bg;
    char pw[40];
    a = t < 1100u ? 0u : (t - 1100u) * 3u * 256u / 1000u;
    if (a > 256u) a = 256u;
    {
        const uint32_t *v = cpu_power();
        char *p = cat_v(cat(pw, "CORE "), v[0], 1u);
        p = cat_v(cat(p, "  VDC14 "), v[1], 1u);
        p = cat(p, v[2] ? " DC  IO " : " LDO  IO ");
        cat_v(p, v[3], 0u);
    }
    bg = OPEN_BG;
    for (half = 0; half < 2u; half++) {         /* two strips of 120 rows */
        cv_begin(240, 120, bg);
        cv_oy = -(int32_t)(half * 120u);
        for (c = 0; c < DRUM_NCH; c++)
            for (s = 0; s < 16u; s++) {
                uint32_t v = demo ? (DEMO[c][s] == 'X' ? STEP_ACC : DEMO[c][s] == 'x' ? STEP_ON : STEP_OFF) : seq_get(0, c, s);
                uint32_t past = t * 16u >= s * 1000u, here = t * 16u / 1000u == s;
                uint16_t col = s % 4u == 0u ? B_BEAT : B_EMPTY;
                if (v && past) col = v == STEP_ACC ? B_TXT : chc(c);
                if (here) col = v ? B_TXT : B_HEAD;
                if (v == STEP_ACC && past && t * 16u < s * 1000u + 1500u) col = B_TXT;
                box(24 + (int32_t)(s * 124u / 10u), 40 + (int32_t)c * 13 - (int32_t)up, 10, 11, col);
            }
        cv_rect(0, BOT_Y, (int32_t)(ease_q10((int32_t)(t - 1100u) * 2253 / 1000) * 240u / 1024u), 3, chc(0));
        if (a) {
            open_logo(name_y - 97, a, bg);
            txc(120, name_y + 23, &FONT_LB, APP_VER "   " FELUCCA_ID, mix565(B_SEC, bg, a), bg);
            txc(120, name_y + 42, &FONT_LB, pw, mix565(B_SEC, bg, a), bg);
        }
        cv_oy = 0;
        cv_blit(0, half * 120u);
    }
}

static void ui_draw(void)
{
    uint32_t h;
    if (ui.splash) {
        uint32_t t = fm1_ms - ui.splash;
        if (t < 1900u || !ui.splash_t) {        /* a frame every 25 ms while it moves, then it holds */
            if (!ui.splash_t || fm1_ms - ui.splash_t >= 25u) { ui.splash_t = fm1_ms | 1u; open_frame(t > 1900u ? 1900u : t); }
        }
        return;
    }
    if ((h = top_hash()) != ui.h_top) { ui.h_top = h; draw_top(); }
    meters_tick();                              /* (every page: none shows an old peak when it opens) */
    h = mid_hash(0);                            /* a change: at once; the meters alone: 25 frames a second at most */
    if (h != ui.h_mid || (mid_hash(1) != ui.h_midm && fm1_ms - ui.mid_t >= 40u)) {
        draw_mid(h == ui.h_mid);
        ui.h_mid = h; ui.h_midm = mid_hash(1); ui.mid_t = fm1_ms;
    }
    if ((h = bot_hash()) != ui.h_bot) { ui.h_bot = h; draw_bot(); }
}

/* ---- the LEDs */
/* the LEDs wanted this loop, then only the changes written: the scan (in the timer ISR) never sees one switched
 * off and on again mid-loop, a blink or a dropout */
static uint64_t led_on, led_glow, led_on_was, led_glow_was;
static uint8_t leds_shown;
static void want(uint32_t id, int on) { if (on) led_on |= (uint64_t)1 << id; else led_on &= ~((uint64_t)1 << id); }
static void want_glow(uint32_t id, int on) { if (on) led_glow |= (uint64_t)1 << id; else led_glow &= ~((uint64_t)1 << id); }
static void leds_write(void)
{
    uint32_t id;
    for (id = 0; id < 14u + UI_NKEY; id++) {
        uint64_t m = (uint64_t)1 << id;
        if (!leds_shown || ((led_on ^ led_on_was) & m)) fm1_led_key(id, (led_on & m) != 0);
        if (!leds_shown || ((led_glow ^ led_glow_was) & m)) fm1_led_key_glow(id, (led_glow & m) != 0);
    }
    led_on_was = led_on; led_glow_was = led_glow; leds_shown = 1;
}
static void led(uint32_t key, int full, int dim)
{
    want(KEY_LED(key), full);
    want_glow(KEY_LED(key), dim && !full);
}
static void ui_leds(void)
{
    uint32_t k, pat = cur_pat(), blink = (fm1_ms >> 7) & 1u, len = len_now(pat), st, home = ui.btn >> BTN_HOME & 1u;
    static const uint8_t VBTN[NVIEW] = {BTN_HOME, BTN_HOME, BTN_ENV, BTN_SEQ, BTN_EDIT, BTN_LFO, BTN_FX, BTN_HOME};
    static const uint8_t OPENS[] = {BTN_HOME, BTN_ENV, BTN_SEQ, BTN_EDIT, BTN_LFO, BTN_FX, BTN_GLO, BTN_SAVE, BTN_SEL,
                                    BTN_PLAY, BTN_REC};   /* (PLAY, REC: dim when off, to find them) */
    for (k = 0; k < PANEL_NBTN; k++) { want(k, 0); want_glow(k, 0); }
    for (k = 0; k < sizeof OPENS; k++) want_glow(OPENS[k], 1);
    want(VBTN[ui.view], 1);
    want(BTN_PLAY, seq.run && (seq.step % 4u == 0u || seq.ext));
    want(BTN_REC, rec);
    want(BTN_SEL, ui.fill || ui.ask || ui.view == V_SET || lib_on());
    want(BTN_GLO, ui.btn >> BTN_GLO & 1u);
    want(BTN_SAVE, kits_dirty() ? (fm1_ms >> 8) & 1u : kit_edited || arr_dirty || memcmp(set_saved, &set, sizeof set) != 0);   /* (lit:
                                                 * something SAVE would write; blinking: a kit's edits, any kit) */
    if (ui.view == V_STEPS || (ui.view == V_SOUND && one_ch()) || ui.view == V_LIVE) want_glow(BTN_ARP, 1);   /* ARP: dim where it does
                                                 * something, lit: note repeat on, a beat repeat */
    want(BTN_ARP, ui.nr_on || (ui.view == V_LIVE && ui.br_mode) || (ui.btn >> BTN_ARP & 1u));
    if (ui.view == V_LIVE || ui.view == V_SONG || ui.view == V_SOUND || ui.view == V_FX) { want_glow(BTN_OCT_DOWN, 1); want_glow(BTN_OCT_UP, 1); }
    want(BTN_OCT_UP, ((ui.view == V_LIVE || ui.view == V_SONG) && ui.pbank) ||   /* STEPS: OCT+ lit with steps after the 16 shown, OCT- with steps
                                                 * before, off otherwise (until 2026-11-13: both dim always) */
                     (ui.view == V_STEPS && (ui.spage + 1u) * 16u < pat_len(cur_pat())));
    if (ui.view == V_STEPS) want(BTN_OCT_DOWN, ui.spage > 0u);
    if (home && !ui.ask) {                      /* HOME held: lit; OCT- / OCT+ dim if there is something to undo / redo */
        want(BTN_HOME, 1);
        want(BTN_OCT_DOWN, 0); want_glow(BTN_OCT_DOWN, undo.back >= 0 || pick_stamp(-1));   /* (either memory) */
        want(BTN_OCT_UP, 0); want_glow(BTN_OCT_UP, undo.fwd >= 0 || pick_stamp(1));
    }
    uint32_t nx = song_on >= 0 ? seq_after(seq.pat).pat : seq.next, chain = 0;   /* the next pattern (a song: its
                                                 * list's), the patterns in the play list (bit p): once, for the 16 keys */
    if (seq_list_n() >= 2u || song_on >= 0) for (k = 0; k < seq_list_n(); k++) chain |= 1u << (seq_list_l()[k].pat & (SEQ_NPAT - 1u));
    for (k = 0; k < 16u; k++) {                 /* the white keys */
        int full = 0, dim = 0;
        if (ui.view == V_STEPS && (ui.btn >> BTN_ARP & 1u)) { dim = k < NR_N; full = k == ui.nr_rate; }   /* ARP held: the rates */
        else if (ui.view == V_LIVE && !home && ui.br_mode) { dim = k < BR_N; full = (int8_t)k == ui.br_k; }   /* (beat repeat: its lengths) */
        else if (rec && !home && ui.view != V_LIVE && ui.view != V_SONG) { dim = k < DRUM_NCH; full = k < DRUM_NCH && fm1_ms - hit_ms[k] < 80u; }
        else if (ui.view == V_LIVE || ui.view == V_SONG || home) {   /* (SONG: its keys are patterns too) */   /* (HOME held, on any page: the patterns its white keys pick) */
            uint32_t p = ui.pbank * 16u + k;    /* playing: full; next: full, blinking fast; in the chain: dim,
                                                 * blinking slow; with notes: dim; empty: off */
            if (p == seq.pat) full = 1;
            else if (p == nx) { full = (int)blink; dim = !blink; }
            else if (chain >> p & 1u) dim = (int)(fm1_ms >> 9 & 1u);
            else dim = pat_used(p) != 0;
        } else if (ui.view == V_MIX) { full = k == kit_cur; dim = k < NKIT && (kits_used >> k & 1u); }
        else if ((ui.view == V_STEPS || ui.view == V_SOUND) && one_ch()) {
            st = ui.spage * 16u + k;
            if (st < len) {
                uint32_t v = seq_get(pat, set.ch, st);
                full = ui.acc_hold ? v == STEP_ACC : v != STEP_OFF;
                dim = st % 4u == 0u;
                if (seq.run && seq_pos[set.ch] == st) full = !full;
                if (ui.held == (int8_t)st) full = 1;
            }
        } else if (ui.view == V_LFO) { full = k == ui.lfo_sel; dim = k < NLFO && lfos[pat][k].used; }
        if (ui.keys >> WHITE[k] & 1u) full = 1;
        led(WHITE[k], full, dim);
    }
    for (k = 0; k < 11u; k++) {                 /* the black keys: 1-10 the channels, 11 the accents */
        int full = 0, dim = 0;
        if (k < DRUM_NCH && ui.view == V_SONG && !sr.on && ui.el < arr_nel(song_now())) {   /* SONG: the row chosen's mutes (dark:
                                                 * muted), bright as the channel plays */
            const arr_t *a = song_now();
            uint32_t silent = a->s[arr_first(a, ui.el)].mute >> k & 1u;
            full = !silent && fm1_ms - hit_ms[k] < 80u;
            dim = !silent;
        } else if (k < DRUM_NCH) {
            uint32_t silent = (seq.mute >> k & 1u) || (seq.solo && !(seq.solo >> k & 1u));
            full = !silent && fm1_ms - hit_ms[k] < 80u;   /* on every page as on HOME: bright as it plays, dim */
            dim = !silent;                                /* when silent, dark when muted; the one chosen blinks, stopped; */
            if (solo_in(k) && !(seq.mute >> k & 1u)) full |= (int)(fm1_ms >> 9 & 1u);   /* in solo: blinking slow */
            else if (k == set.ch && !silent) {            /* playing, on the pages its key chooses (not LIVE): lit, off as it plays */
                if (!seq.run) full |= (int)blink;
                else if (ui.view != V_LIVE) full = !full;
            }
        } else if (k == BLACK_ACC) { full = ui.acc_hold; dim = 1; }
        led(BLACK[k], full, dim);
    }
    leds_write();
}

static void ui_init(void)
{
    uint32_t k;
    for (k = 0; k < 16u; k++) key_role[WHITE[k]] = (uint8_t)(0x10u | k);
    for (k = 0; k < 11u; k++) key_role[BLACK[k]] = (uint8_t)(0x20u | k);
    ui.view = V_LIVE;
    ui.nr_rate = 0;                             /* (note repeat at 1/4: seq_nr_div's 2) */
    ui.br_k = -1;
    ui.h_top = ui.h_mid = ui.h_bot = ~0u;
}

/* ---- the crash screen (platform.c fm1_fault): what it was, each value named, and the time left to photograph it */
static const char *crash_dbg_name(uint32_t dbg)
{
    static const char N[][15] = {"WATCHDOG", "PRP RD MMU", "PRP WR LIMIT", "PRP WR MMU", "AXI RD INVALID", "AXI WR INVALID", "C1 RD MMU", "C0 RD MMU",
                                      "C1 WR MMU", "C0 WR MMU", "C1 PC LIMIT", "C1 WR LIMIT", "C0 PC LIMIT", "C0 WR LIMIT", "DMC", "DBG",
                                      "C1 FETCH BUS", "C1 RD BUS", "C1 WR BUS", "C0 FETCH BUS", "C0 RD BUS", "C0 WR BUS", "RESERVED", "RESERVED"};
    uint32_t i;
    for (i = 0; i < 24u; i++) if (dbg >> i & 1u) return N[i];
    return "DBG";
}
static char *hex8(char *p, uint32_t v)
{
    uint32_t k;
    for (k = 0; k < 8u; k++) *p++ = "0123456789ABCDEF"[(v >> (28u - 4u * k)) & 15u];
    *p = 0;
    return p;
}
static const char *crash_cause(uint32_t emu, uint32_t dbg)   /* the AC79 SDK's names (cpu/wl82/debug.c), the likely ones first */
{
    static const struct { uint8_t bit; char name[15]; } E[] = {{1, "ILLEGAL INSTR"}, {0, "MISALIGN"}, {3, "STACK OVERFLOW"}, {2, "DIV BY 0"}, {8, "WATCHPOINT"}};
    uint32_t i;
    for (i = 0; i < sizeof E / sizeof E[0]; i++) if (emu >> E[i].bit & 1u) return E[i].name;
    if (dbg) return crash_dbg_name(dbg);
    if (emu >> 16 & 31u) return "FPU";
    return "UNKNOWN";
}
static void crash_row(int32_t y, const char *k, const char *v)
{
    tx(8, y, &FONT_LB, k, B_SEC, B_BG);
    tx(84, y - 1, &FONT_SB, v, B_TXT, B_BG);
}
static void crash_foot(uint32_t left)           /* the time left, on its own strip */
{
    char s[20];
    cv_begin(240, 28, B_BG);
    tx(8, 4, &FONT_LB, "PHOTOGRAPH THIS", B_SEC, B_BG);
    cat(catn(cat(s, "RESTART "), (int32_t)left), " s");
    txr(232, 3, &FONT_SB, s, B_TXT, B_BG);
    cv_blit(0, 212);
}
static void crash_draw(uint32_t pc, uint32_t rets, uint32_t emu, uint32_t dbg, uint32_t sp, uint32_t core, uint32_t up_ms, uint32_t count, uint32_t vec)
{
    static const char C1[][15] = {"CORE 1", "CORE 1 BAD JOB", "CORE 1 LATE", "CORE 1 NO START", "CLOCK NOT 320"};   /* (platform.c fm1_c1_fail) */
    uint32_t half;
    char s[32], *p;
    idle_ok = 0;                                /* (no MIDI from the screen's waits now) */
    for (half = 0; half < 2u; half++) {
        cv_begin(240, 106, B_BG);
        cv_oy = -(int32_t)(half * 106u);
        cv_rect(0, 0, 240, 32, B_REC);
        tx(8, -1, &FONT_ST, APP_NAME " CRASH", B_INK, B_REC);
        crash_row(36, "CAUSE", (vec & 0xFF00u) == 0xC100u ? C1[(vec & 0xFFu) < 5u ? vec & 0xFFu : 0u] : crash_cause(emu, dbg));
        hex8(s, pc); crash_row(58, "PC", s);
        hex8(s, rets); crash_row(80, "CALLER", s);
        hex8(cat(hex8(s, emu), "/"), dbg); crash_row(102, "EMU/DBG", s);
        hex8(s, sp); crash_row(124, "SP", s);
        cat(catn(cat(catn(cat(catn(s, (int32_t)cpu_cores()), " x "), (int32_t)cpu_mhz()), " MHz  CORE "), (int32_t)core), "");
        crash_row(146, "CPU", s);
        p = cat(catn(s, (int32_t)(up_ms / 60000u)), " m ");
        cat(catn(p, (int32_t)(up_ms / 1000u % 60u)), " s");
        crash_row(168, "UP", s);
        catn(s, (int32_t)count); crash_row(190, "CRASHES", s);
        cv_oy = 0;
        cv_blit(0, half * 106u);
    }
}
