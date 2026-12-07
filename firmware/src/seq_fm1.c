/* SPDX-License-Identifier: GPL-3.0-only */
/* Drumtonic's step sequencer on the FM-1 (seq_fm1.h). Needs drum.c's drum_hit_isr. */
#include "seq_fm1.h"

#define PAIR_PER_BPM 51952u                     /* an eighth as 2^32, per block of 16 frames, per BPM:
                                                 * 2^32 * 16 * 2 / (60 * 44100) */
#define PCT 42949673u                           /* 1 % of 2^32 */
#ifndef SEQ_STEP_HOOK
#define SEQ_STEP_HOOK(pat, st) ((void)0)
#endif
#ifndef SEQ_COND
#define SEQ_COND(pat, ch, st) 1
#endif
#ifndef SEQ_MICRO                               /* micro timing: a step's hit late (+) or early (-), in 24ths of a step */
#define SEQ_MICRO(pat, ch, st) 0
#define SEQ_COND_AT(pat, ch, st) 1
#define SEQ_LOCK_CH(pat, st, ch) ((void)0)
#endif
#ifndef SEQ_REC_MICRO                           /* a hit recorded (main, or note repeat's in main): its step and how far
                                                 * from it it came, in 24ths (+ late, - early; -12..12) */
#define SEQ_REC_MICRO(pat, ch, st, m) ((void)0)
#endif
#ifndef SEQ_RATCH                               /* ratchets: a step's hits, 1..8, evenly through it | its RAMP << 8, a
                                                 * signed byte, -100 (DOWN 100 %) .. +100 (UP 100 %), 0 FLAT (motion.h
                                                 * RAMP_MAX: their velocities) */
#define SEQ_RATCH(pat, ch, st) 1u
#endif
static const uint8_t SEQ_TPS[SEQ_NRATE] = {6, 4, 3, 8};    /* MIDI clocks a step: 1/16, 1/16T, 1/32, 1/8T */

/* The latency. A hit starts at a 16-frame block of a render; the render fills the I2S half that plays after the one
 * playing now (256 frames), and fx.c's limiter looks 64 frames ahead: a hit made at frame f of the time line (seq_fr,
 * the frames rendered) is heard when the DAC reaches f + 64, and the DAC is at aud_F - 256 when the render of the
 * frames from aud_F starts (aud_t, TIMER4). So:
 *   clock and notes out (internal clock): each goes out when its sound is heard, not when it is made (~7 ms early);
 *   clock in: the clocks' arrival (rt_t, the timer ISR) on the DAC's time line, filtered (the tempo, the phase), and
 *   the steps made ahead so they are heard on the clock; until the filter has locked (4 clocks), as they come. */
#ifndef RING_PUBLISH
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#endif
#define SEQ_HALF 256                            /* platform.c's HALF_FRAMES */
#define SEQ_LA 64                               /* fx.c's FX_LA, the limiter's look-ahead */
#define SEQ_FPT (44100.0f / (1e6f * (float)FM1_TICKS_PER_US))   /* frames a TIMER4 tick */
#define SEQ_TPF (1e6f * (float)FM1_TICKS_PER_US / 44100.0f)     /* TIMER4 ticks a frame */
static uint32_t seq_fr;                         /* ISR: the time line, frames (16 a block) */
static volatile uint32_t aud_F, aud_t;          /* ISR: seq_fr and the time when this render started */
static void seq_at_render(void) { aud_F = seq_fr; aud_t = fm1_ticks(); }
static uint32_t seq_due(void)                   /* ISR: the time this block is heard (TIMER4) */
{
    return aud_t + (uint32_t)(int32_t)((float)(int32_t)(seq_fr - aud_F + SEQ_HALF + SEQ_LA) * SEQ_TPF);
}
#define SEQ_NCO 32u
static volatile uint32_t seq_co_t[SEQ_NCO], seq_co_w;   /* ISR -> main: the clocks out, when each is due */
static uint32_t seq_co_r;                       /* (main) */
static uint32_t ck_seen, ck_r, ck_q, ck_d, ck_lock;   /* ISR, the clock in: rt_ entries taken, clocks in, the next
                                                 * clock to play (as a count of clocks in), the downbeat's, lock */
static float ck_a, ck_e, ck_T = 919.0f;         /* (the last clock in, its filtered time, both from this block's
                                                 * frame on the DAC's time line; a clock, frames) */
static uint8_t ck_ext;                          /* (following the clock at the last block) */
static uint8_t ck_cold = 1;                     /* (no downbeat since power-on, the switch to EXT or START: CONTINUE is
                                                 * START) */
static int32_t ck_over;                         /* (at STOP, the clocks played ahead and not in yet: CONTINUE's first ones) */
static volatile float ck_Tq;                    /* ISR -> main: a clock, frames, over the last quarters (0: none yet). The
                                                 * delay's time (fx_bpm): ck_T moves at each clock, the echoes would waver */
static float ck_qs, ck_as, ck_an;               /* (the quarter being measured, its filtered time so far; the quarters
                                                 * before it at this tempo, their time and how many) */
static uint32_t ck_qn;                          /* (its clocks) */
#define CK_QUIET 22050.0f                       /* frames (0.5 s; a clock at 20 BPM is 0.125 s): the clock is gone */
static uint8_t ck_trs, ck_lead;                 /* the one followed, the last one to START or CONTINUE: 0 USB, 1 the
                                                 * TRS jack (ck_from) */
static float ck_h = -1e6f;                      /* (its last clock or transport in, as ck_a) */
static volatile uint8_t ck_on;                  /* ISR -> main: a clock is coming in, and ck_Tq is its tempo */

static seq_song_t seq_song;
static volatile struct {
    uint8_t run, ext;                           /* main: playing; following a MIDI clock */
    uint8_t pat, next;                          /* ISR: the pattern playing / main: the one asked for */
    uint8_t step, frac;                         /* ISR: the step playing, how far into it (0..255) */
    uint8_t bpm;                                /* main: 40..250 */
    uint16_t mute, solo;                        /* main: bit = channel */
    uint8_t restart;                            /* main sets, ISR clears: start at step 1 */
    uint16_t list;                              /* main: the play list (below): its length (0: none) | its buffer << 8 |
                                                 * SEQ_STOP: it stops at its end (else it loops) | SEQ_MUTES | a count
                                                 * of the lists published (SEQ_GEN: two lists alike are not the same) */
    uint8_t ended;                              /* ISR: a list stopped at its end: nothing plays (main: transport(0); on
                                                 * a DAW's clock, silent until its START or a pattern picked) */
    uint8_t elm_ack;                            /* main: the element mutes taken into mute (as seq_elm_gen) */
    uint8_t list_cue, jump_slot, jump_req;      /* main: where PLAY starts the list (an element's first slot: a song's
                                                 * row cued with SEL); a jump to slot jump_slot as this pattern ends
                                                 * (jump_req + 1: SEL on a song's row, playing) */
    uint8_t list_at, list_el, list_round;       /* ISR (main as it starts a list): the slot playing, its element's first
                                                 * slot, the times that element has gone round */
    uint16_t pass;                              /* ISR: times round the pattern since PLAY or it changed (cycles) */
    uint32_t clk_in;                            /* main: MIDI clocks received */
    uint32_t clk_out;                           /* ISR: MIDI clocks due (internal clock) */
    uint32_t eighths;                           /* ISR: eighths since PLAY (the LFOs' time) */
} seq = {.bpm = 120};
/* The play list (song mode, docs/dev/SONG-MODE.md 9-10, 2026-11-17): slots of patterns in elements. An element (bit
 * SEQ_EL on its first slot) is a chain of 1..16 patterns played rep times, rep on its first slot (0: for ever, the
 * chain made by hand on LIVE). Main fills the buffer the ISR is not reading and publishes it with one write of
 * seq.list; the ISR keeps its place by slot. */
#define SEQ_NSLOT 64u
#define SEQ_EL 0x80u
#define SEQ_STOP 0x200u
#define SEQ_MUTES 0x400u                        /* (seq.list: some element has mutes: each element's start sets them) */
#define SEQ_GEN 0x800u                          /* (seq.list, bits 11-15: one more each list published) */
typedef struct { uint8_t pat, rep; uint16_t mute; } seq_slot_t;   /* pat: the pattern (bits 0-4) | SEQ_EL; rep, mute on
                                                 * an element's first slot (mute: bit c, channel c; song mode step 10) */
static seq_slot_t seq_list[2][SEQ_NSLOT];
static volatile uint8_t seq_jump_done;          /* ISR: the jumps taken, as seq.jump_req */
static uint16_t seq_list_gen;                   /* (main's: the count in seq.list) */
static volatile uint8_t seq_set_n, seq_end_set;   /* main: the lists set (seq_list_set, not an edit's seq_list_keep);
                                                 * ISR: seq_set_n as a list ended (one set since: it starts afresh) */
static volatile uint16_t seq_elm_mask;          /* ISR: an element's mutes as it starts (a song with mutes: 11.2), heard
                                                 * until main has made them the player's (seq.elm_ack = seq_elm_gen) */
static volatile uint8_t seq_elm_gen;
#define SEQ_PS_N 32u
static volatile uint32_t seq_ps[SEQ_PS_N], seq_ps_w;   /* ISR -> main (song REC): each pattern as it starts (bit 31 |
                                                 * seq.list << 12 | its slot << 5 | the pattern) and as its last quarter
                                                 * begins (bit 30 | the mask that sounds: mutes, a solo as the others' mutes)
                                                 * (SONG-MODE.md 10.4, 11.2: a short pattern lasts less than a slow loop) */
static volatile uint32_t seq_ps_r;              /* (main's) */
static volatile uint8_t seq_ps_on;              /* main: song REC listening */
static void seq_ps_push(uint32_t v) { if (seq_ps_w - seq_ps_r < SEQ_PS_N) { seq_ps[seq_ps_w % SEQ_PS_N] = v; RING_PUBLISH(); seq_ps_w++; } }
static uint32_t seq_mute_now(void) { return seq_elm_gen != seq.elm_ack ? seq_elm_mask : seq.mute; }   /* (ISR) */
static void seq_elm_start(uint16_t m) { seq_elm_mask = m; seq_elm_gen++; }
static uint32_t seq_list_n(void) { return seq.list & 0xFFu; }
static const seq_slot_t *seq_list_l(void) { return seq_list[seq.list >> 8 & 1u]; }
static volatile uint8_t seq_skip[DRUM_NCH];     /* step + 1 not to play once (a hit recorded ahead: main by hand, the ISR
                                                 * a note repeat's): the next step only, then cleared */
static volatile uint8_t seq_realign_req[DRUM_NCH];   /* main: + 1 when a part's length changed (PRESETS) */
static uint8_t seq_realign_done[DRUM_NCH];      /* ISR: the requests done: the part back in step with the pattern */
/* micro timing (ISR): a hit late plays in its step once frac reaches its 24ths; a hit early plays in the step before,
 * once frac is that many 24ths from its end (its condition and its locks then), and its step then skips it */
#define SEQ_FRAC24(k) (((k) * 255u + 12u) / 24u)   /* k 24ths of a step, as frac (0..255) */
static uint8_t seq_late[DRUM_NCH], seq_late_vel[DRUM_NCH];   /* this step's hit waiting: its 24ths (0: none) */
static uint8_t seq_early[DRUM_NCH];             /* the next step's hit, early: its 24ths (0: none) */
static uint8_t seq_early_done[DRUM_NCH], seq_early_pat[DRUM_NCH];   /* step + 1 (and pattern) whose hit went early */
static uint8_t seq_nx_pat, seq_nx_st;           /* the next step, and its pattern */
static uint8_t seq_nx_none;                     /* (none: a list stops after this step; a hit near its end stays on it) */
static uint8_t seq_nx_mask_on;                  /* (the next step starts an element with mutes: its early hits follow them) */
static uint16_t seq_nx_mask;
static uint16_t seq_late_n[DRUM_NCH];           /* (its ratchet: SEQ_RATCH's hits | RAMP << 8, all of it; a byte lost
                                                 * the RAMP until 2026-11-25) */
/* ratchets (ISR): a hit's next ones, hit k of n at k/n of a step after the first. Their places are counted in 840ths
 * of a step (SEQ_RAT1: 840 = lcm(1..8), so every n of 1..8 divides it and k/n is exact, 5 and 7 too); a hit plays at
 * the first block whose frac (0..255) has reached its place, rounded to the nearest 255th (SEQ_FRAC840). Until
 * 2026-11-23 they were counted in 24ths (24 / n, hits 1..4): 840 is 35 x 24, so a place k/24 is 35k/840 and
 * (35k * 255 + 420) / 840 = (k * 255 + 12) / 24, SEQ_FRAC24's: for 1, 2, 3, 4, 6 and 8 hits (24 / n exact) every hit
 * plays at the same block as it did. Where the next is due, in 840ths of the step playing: SEQ_RAT1 and on is in the
 * next step (a late or an early hit's ratchet runs over a step's end); a late or an early hit's own place stays in
 * 24ths (micro timing), x 35 here */
#define SEQ_RAT1 840u
#define SEQ_FRAC840(u) (((u) * 255u + SEQ_RAT1 / 2u) / SEQ_RAT1)   /* u 840ths of a step, as frac (0..255) */
_Static_assert(SEQ_RAT1 % 24u == 0u && SEQ_RAT1 % 5u == 0u && SEQ_RAT1 % 7u == 0u && SEQ_RAT1 % 8u == 0u,
               "the ratchets' 840ths: every n of 1..8, and the 24ths, exact");
static uint8_t seq_rat_left[DRUM_NCH], seq_rat_vel[DRUM_NCH];   /* (the hits to come; the step's velocity) */
static uint8_t seq_rat_n[DRUM_NCH];             /* (its hits) */
static int8_t seq_rat_ramp[DRUM_NCH];           /* (its RAMP: each hit's velocity) */
static uint16_t seq_rat_at[DRUM_NCH], seq_rat_d[DRUM_NCH];   /* (840ths: up to two steps' worth) */
static uint8_t seq_pos[DRUM_NCH], seq_nx_pos[DRUM_NCH];   /* the step each part is on, and its next (parts loop on their own lengths) */
/* what was heard when (ISR; 2026-11-25, the user: REC by hand, the hit where it was heard): each block's step (a count
 * of the steps played, a byte) and frac, the last SEQ_HB blocks; the step played and the one before it (each part's
 * place, the pattern). seq_rec looks a hand's hit up there, 7 to 13 ms back from where the sequencer is (the sound's
 * way out, the wait for the main loop) */
#define SEQ_HB 64u                              /* (blocks: 1024 frames, 23 ms) */
static uint8_t seq_hb_step[SEQ_HB], seq_hb_frac[SEQ_HB];
static uint8_t seq_stepc;                       /* (steps played: seq_fire) */
static uint8_t seq_cur_pos[DRUM_NCH], seq_prev_pos[DRUM_NCH], seq_cur_pat, seq_prev_pat, seq_cur_ok, seq_prev_ok;
static uint32_t seq_run_fr;                     /* (the frame the run started on) */
static volatile uint16_t seq_ev[32];            /* ISR -> main: the hits played, ch << 8 | vel */
static volatile uint32_t seq_ev_t[32];          /* (when each is heard, TIMER4) */
static volatile uint32_t seq_ev_w;
static uint32_t seq_ev_r;                       /* (main) */
static uint32_t seq_pp, seq_bp, seq_ticks;   /* (ISR) the step pair's phase, the eighth's (tempo); a MIDI clock: the
                                                 * clocks since the pair's start */
static uint8_t seq_half, seq_clkph;

static uint32_t seq_bit(const uint32_t *w, uint32_t st) { return w[st >> 5 & 1u] >> (st & 31u) & 1u; }
static uint32_t seq_get(uint32_t pat, uint32_t ch, uint32_t st)
{
    const seq_track_t *t = &seq_song.p[pat % SEQ_NPAT].t[ch % DRUM_NCH];
    st %= SEQ_NSTEP;
    return seq_bit(t->hit, st) ? seq_bit(t->acc, st) ? STEP_ACC : STEP_ON : STEP_OFF;
}
static void seq_set(uint32_t pat, uint32_t ch, uint32_t st, uint32_t v)
{
    seq_track_t *t = &seq_song.p[pat % SEQ_NPAT].t[ch % DRUM_NCH];
    uint32_t w, b;
    st %= SEQ_NSTEP;
    w = st >> 5;
    b = 1u << (st & 31u);
    t->acc[w] = v == STEP_ACC ? t->acc[w] | b : t->acc[w] & ~b;
    t->hit[w] = v ? t->hit[w] | b : t->hit[w] & ~b;
}

/* ---- the ISR side */
static uint32_t seq_hit_ms[DRUM_NCH], seq_hits[DRUM_NCH];   /* (the host tests: when each channel's last hit was made, how many) */
static uint8_t seq_hit_frac[DRUM_NCH];          /* (the host tests: where in its step, frac, each one's last hit was) */
static void seq_out(uint32_t ch, uint32_t vel)  /* a hit now, and out on MIDI when it is heard */
{
    seq_hit_ms[ch] = fm1_ms;
    seq_hit_frac[ch] = seq.frac;
    seq_hits[ch]++;
    drum_hit_isr(ch, vel, 0);
    seq_ev[seq_ev_w % 32u] = (uint16_t)(ch << 8 | vel);
    seq_ev_t[seq_ev_w % 32u] = seq_due();
    seq_ev_w++;
}

/* beat repeat (ISR; HOME, ARP on + a white key): the sequencer's hits of the slice in progress (1/4, 1/8, 1/16, 1/32,
 * on the beat's grid from PLAY) again and again; with no hit in it so far, the slice of the last hit (within a bar): what
 * was just heard, never silence (until 2026-11-11 an empty step's 16th or 32nd repeated silence). A slice already over
 * loops from the next of its hits on the grid, not at once. Another length while it loops (a second white held, or the
 * first one's again): a piece of the loop being heard, not of the pattern going on unheard (until 2026-11-12 the jump):
 * shorter, the loop's first piece (no hit there: the piece of its first hit); longer, up to the loop's first length, the
 * piece holding it; on the grid, from where the new piece would be. Longer than that: a new slice, as at first.
 * The time is musical, from PLAY (seq_now: an eighth is 4096);
 * every hit the sequencer makes goes in a history. The slice plays once as it is; from its end on the sequencer's own
 * hits are not heard (it goes on: when the repeat ends the pattern is where it would have been) and the slice's hits,
 * from the history, are, each at its place in the slice, as the channels' mutes are now (a channel muted: silent; one
 * unmuted while it loops: only if it was heard in the slice, as only what is heard goes in the history) */
#define SEQ_BR_E8 4096u
#define SEQ_BH_N 512u                           /* (a 1/4 slice: 10 channels at 1/32 with ratchet 4 are 320 hits; with
                                                 * ratchet 8, 640: its first ones are then not in the loop) */
static volatile uint16_t seq_br_len;            /* main: the slice, in 4096ths of an eighth (0: off) */
static volatile uint8_t seq_br_req;             /* main: + 1 after seq_br_len: start (again) / stop */
static volatile uint8_t seq_br_done, seq_br_on;   /* (ISR: the requests done; on) */
static uint8_t seq_br_loop;                     /* (past the slice's first time: looping) */
static uint32_t seq_br_g, seq_br_L, seq_br_tl, seq_br_cur, seq_br_n;   /* (the slice's start and length; the last block's
                                                 * time from the start; the loop's next hit; its hits' end) */
static uint32_t seq_br_L0, seq_br_n0, seq_br_b, seq_br_i0;   /* (the loop as first made: its length, its hits; the piece
                                                 * of it playing: where in it, its first hit) */
static uint32_t seq_bh_t[SEQ_BH_N], seq_bh_w;   /* (the history: each hit's time, ch << 8 | vel) */
static uint16_t seq_bh_cv[SEQ_BH_N];
static uint16_t seq_bl_o[SEQ_BH_N], seq_bl_cv[SEQ_BH_N];   /* (the loop: each hit's place in the slice, ch << 8 | vel) */
static uint32_t seq_clk_n;                      /* (a MIDI clock: clocks since the downbeat; the time since the last, in */
static float seq_sub;                           /*  clocks, from the filter; */
static uint32_t seq_now_x;                      /*  the last time made of them) */
static uint32_t seq_now(void)                   /* (never back: on a MIDI clock the filter's corrections, a clock late or
                                                 * a tempo changed, would take it back up to a clock; it waits instead) */
{
    if (seq.ext) {
        uint32_t v = seq_clk_n / 3u * 1024u + seq_clk_n % 3u * 1024u / 3u + (uint32_t)(seq_sub * (SEQ_BR_E8 / 12.0f));
        if ((int32_t)(v - seq_now_x) > 0) seq_now_x = v;
        return seq_now_x;
    }
    return seq.eighths * SEQ_BR_E8 + (seq_bp >> 20);
}
static void seq_hit(uint32_t ch, uint32_t vel)  /* the sequencer's hit: in the history; heard unless a repeat loops */
{
    uint32_t t = seq_now();
    seq_bh_t[seq_bh_w % SEQ_BH_N] = t;
    seq_bh_cv[seq_bh_w % SEQ_BH_N] = (uint16_t)(ch << 8 | vel);
    seq_bh_w++;
    if (seq_br_on && (seq_br_loop || t - seq_br_g >= seq_br_L)) return;
    seq_out(ch, vel);
}
static void seq_br_play(uint32_t cv)
{
    uint32_t ch = cv >> 8, mute = seq_mute_now(), solo = seq.solo;
    if (ch >= DRUM_NCH || (mute >> ch & 1u) || (solo && !(solo >> ch & 1u))) return;
    seq_out(ch, cv & 0xFFu);
}
static void seq_br_block(void)                  /* every block, after the sequencer's */
{
    uint32_t t, p, i;
    if (seq_br_done != seq_br_req) {
        seq_br_done = seq_br_req;
        t = seq_now();
        if (seq_br_on && seq_br_loop && seq.run && seq_br_len && seq_br_len <= seq_br_L0 && t - seq_br_g < 0x80000000u) {
            uint32_t L = seq_br_len, hp = seq_br_b + (t - seq_br_g) % seq_br_L, b = hp - hp % L;   /* (where in the loop) */
            if (L < seq_br_L) {                 /* (shorter: the loop's start; no hit there, its first hit's piece) */
                b = seq_br_b;
                if (seq_br_i0 < seq_br_n && seq_bl_o[seq_br_i0] >= b + L) b = seq_bl_o[seq_br_i0] - seq_bl_o[seq_br_i0] % L;
            }
            seq_br_b = b;
            seq_br_L = L;
            seq_br_g = t - t % L;
            p = t % L;
            for (i = 0; i < seq_br_n0 && seq_bl_o[i] < b; i++) {}
            seq_br_i0 = i;
            for (; i < seq_br_n0 && seq_bl_o[i] < b + L; i++) {}
            seq_br_n = i;
            for (i = seq_br_i0; i < seq_br_n && seq_bl_o[i] - b <= p; i++) {}
            seq_br_cur = i;
            seq_br_tl = p;
            return;
        }
        seq_br_on = 0;
        if (seq.run && seq_br_len) {
            t = seq_now();
            seq_br_L = seq_br_len;
            seq_br_g = t - t % seq_br_L;
            if (seq_bh_w) {                     /* (no hit in it so far: the last hit's) */
                uint32_t tl = seq_bh_t[(seq_bh_w - 1u) % SEQ_BH_N];
                if ((int32_t)(tl - seq_br_g) < 0 && t - tl < 8u * SEQ_BR_E8) seq_br_g = tl - tl % seq_br_L;
            }
            seq_br_on = 1;
            seq_br_loop = 0;
        }
    }
    if (!seq_br_on) return;
    if (!seq.run) { seq_br_on = 0; return; }
    t = seq_now() - seq_br_g;
    if (t >= 0x80000000u) { seq_br_on = 0; return; }   /* (the time went back: PLAY again) */
    if (!seq_br_loop && t < seq_br_L) return;   /* (the slice's first time: as it is) */
    if (!seq_br_loop) {                         /* its end: the loop, its hits from the history */
        seq_br_loop = 1;
        seq_br_n = seq_br_cur = 0;
        p = t % seq_br_L;
        for (i = seq_bh_w > SEQ_BH_N ? seq_bh_w - SEQ_BH_N : 0u; i != seq_bh_w; i++) {
            uint32_t o = seq_bh_t[i % SEQ_BH_N] - seq_br_g;
            if (o >= seq_br_L) continue;
            seq_bl_o[seq_br_n] = (uint16_t)o;
            seq_bl_cv[seq_br_n++] = seq_bh_cv[i % SEQ_BH_N];
        }
        if (t - seq_br_L > 32u)                 /* (a slice already over: on the grid, from its next hit) */
            while (seq_br_cur < seq_br_n && seq_bl_o[seq_br_cur] <= p) seq_br_cur++;
        seq_br_tl = t - p;
        seq_br_L0 = seq_br_L; seq_br_n0 = seq_br_n; seq_br_b = seq_br_i0 = 0;
    }
    p = t % seq_br_L;
    if (t / seq_br_L != seq_br_tl / seq_br_L) {  /* round again (the time never goes back): the end's, then on */
        while (seq_br_cur < seq_br_n) seq_br_play(seq_bl_cv[seq_br_cur++]);
        seq_br_cur = seq_br_i0;
    }
    while (seq_br_cur < seq_br_n && seq_bl_o[seq_br_cur] - seq_br_b <= p) seq_br_play(seq_bl_cv[seq_br_cur++]);
    seq_br_tl = t;
}

/* a ratchet's RAMP (2026-11-23; without steps since 2026-11-24, the user): hit k of n at the step's velocity v (FLAT,
 * 0); DOWN r % (r -1 .. -100) from v (hit 0) to v - (v - 1) r / 100 (the last: DOWN 100 % to 1), in a straight line,
 * v - (v - 1) r k / (100 (n - 1)), rounded to the nearest; UP r % the reverse, from the lowest to v. Until 2026-11-24
 * five: DOWN and UP to and from about half (now 50 %), DOWN+ and UP+ to and from 1 (100 %). The sound follows as with
 * an accent (a channel's VEL: drum.c vel_gain, at VEL 100 a velocity of 1 66 dB down), and the velocity sent on MIDI
 * (seq_out) */
static uint32_t seq_ramp_vel(uint32_t v, uint32_t k, uint32_t n, int32_t r)
{
    uint32_t d;
    if (n < 2u || !r || v < 2u) return v;
    if (r > 0) k = n - 1u - k; else r = -r;
    if (r > 100) r = 100;
    d = 100u * (n - 1u);
    return v - ((v - 1u) * (uint32_t)r * k * 2u + d) / (2u * d);   /* (rounded to the nearest) */
}
static void seq_hit_n(uint32_t ch, uint32_t vel, uint32_t at, uint32_t r)   /* a hit at 24ths at of the step, with its
                                                 * ratchet r (SEQ_RATCH: hits | RAMP << 8); while the channel's ratchet
                                                 * still has hits to come, none: the ratchet goes first (an early hit,
                                                 * the next step's) */
{
    uint32_t n = r & 15u;
    if (seq_rat_left[ch]) return;
    if (n < 1u || n > 8u) n = 1u;
    seq_hit(ch, seq_ramp_vel(vel, 0u, n, (int8_t)(r >> 8 & 0xFFu)));
    seq_rat_n[ch] = (uint8_t)n;
    seq_rat_ramp[ch] = (int8_t)(r >> 8 & 0xFFu);
    seq_rat_left[ch] = (uint8_t)(n - 1u);
    seq_rat_d[ch] = (uint16_t)(SEQ_RAT1 / n);
    seq_rat_at[ch] = (uint16_t)(at * (SEQ_RAT1 / 24u) + SEQ_RAT1 / n);
    seq_rat_vel[ch] = (uint8_t)vel;
}

static uint32_t seq_tlen(const seq_pat_t *p, uint32_t ch) { return p->tlen[ch] ? p->tlen[ch] : p->len ? p->len : 16u; }
static uint32_t seq_pos_after(uint32_t pat, uint32_t ch)
{
    uint32_t s = seq_pos[ch] + 1u;
    return s >= seq_tlen(&seq_song.p[pat], ch) ? 0u : s;
}
typedef struct { uint8_t pat, at, el, round, fresh, none, jump, mask_on; uint16_t mask; } seq_after_t;
static seq_after_t seq_after(uint32_t pat)      /* what plays when pat, the pattern playing, ends: the one asked for, or
                                                 * the list's next (at, el, round: where in it, as seq.list_*); fresh:
                                                 * its parts start at step 1 and its passes at 0 (another pattern, or a
                                                 * list come round to its top: it sounds as PLAY starts it), or each part
                                                 * goes on (the same one again, also from one element to the next). The
                                                 * one answer for seq_peek, seq_take_next and kit_follow (main reads it
                                                 * too: the ISR may move on under it, as before). none: a list that
                                                 * stops at its end has come to it, nothing plays (pat: the one playing) */
{
    seq_after_t a;
    uint32_t L = seq.list, n = L & 0xFFu, nx = seq.next, at = seq.list_at, el = seq.list_el, rd = seq.list_round, top = 0;
    a.none = a.jump = a.mask_on = 0;
    a.mask = 0;
    if (n && seq.jump_req != seq_jump_done) {   /* a jump asked for: that slot (a song's row), whatever plays now */
        const seq_slot_t *l = seq_list[L >> 8 & 1u];
        at = seq.jump_slot < n ? seq.jump_slot : 0u;
        while (at && !(l[at].pat & SEQ_EL)) at--;   /* (its element's first: the list may have been edited since) */
        el = at;
        rd = 0;
        nx = l[at].pat & (SEQ_NPAT - 1u);
        a.jump = 1;
    } else if (n && nx == pat && !(seq.ended && seq_set_n != seq_end_set)) {   /* (a list picked after the end, on a DAW's
                                                 * clock: the silent pattern is not its first slot played) */
        const seq_slot_t *l = seq_list[L >> 8 & 1u];
        uint32_t rep, e = at;
        if (at >= n) { at = el = rd = 0; top = 1; }   /* (a list shorter than where it was: its top next) */
        else {
            while (e && !(l[e].pat & SEQ_EL)) e--;   /* (slot at's element: rows edited before it move it) */
            if (e != el) { el = e; rd = 0; }
            rep = l[el].rep;
            if (at + 1u < n && !(l[at + 1u].pat & SEQ_EL)) at++;   /* the element's next */
            else if (!rep || rd + 1u < rep) { at = el; if (rep) rd++; }   /* the element again */
            else if (at + 1u >= n && (L & SEQ_STOP)) a.none = 1;   /* the end: nothing more */
            else {                              /* the next element; after the last, the first */
                if (++at >= n) { at = 0; top = 1; }
                el = at;
                rd = 0;
            }
        }
        if (!a.none) nx = l[at].pat & (SEQ_NPAT - 1u);
    }
    if (n && (L & SEQ_MUTES) && !a.none && (a.jump || el != seq.list_el || top)) {   /* an element starts: its mutes */
        a.mask_on = 1;
        a.mask = seq_list[L >> 8 & 1u][el].mute;
    }
    a.pat = (uint8_t)nx;
    a.at = (uint8_t)at;
    a.el = (uint8_t)el;
    a.round = (uint8_t)rd;
    a.fresh = nx != pat || top;
    return a;
}
static void seq_peek(uint32_t pat, uint32_t st)  /* the step after st: seq_nx_pat / seq_nx_st (as seq_take_next will) */
{
    uint32_t len = seq_song.p[pat].len, fresh = 0, ch;
    seq_nx_pat = (uint8_t)pat;
    seq_nx_st = (uint8_t)(st + 1u);
    seq_nx_none = 0;
    seq_nx_mask_on = 0;
    if (st + 1u >= (len ? len : 16u)) {
        seq_after_t a = seq_after(pat);
        seq_nx_st = 0;
        seq_nx_pat = a.pat;
        fresh = a.fresh;
        seq_nx_none = a.none;
        seq_nx_mask_on = a.mask_on;
        seq_nx_mask = a.mask;
    }
    for (ch = 0; ch < DRUM_NCH; ch++)           /* (a length changed, its realign still to come: as seq_next will) */
        seq_nx_pos[ch] = (uint8_t)(fresh ? 0u : seq_realign_done[ch] != seq_realign_req[ch]
                                   ? seq_nx_st % seq_tlen(&seq_song.p[pat], ch) : seq_pos_after(pat, ch));
}

static void seq_late_out(void)                  /* a step's end: a late hit not out yet, now */
{
    uint32_t ch;
    for (ch = 0; ch < DRUM_NCH; ch++) {
        if (seq_late[ch]) { seq_late[ch] = 0; seq_hit_n(ch, seq_late_vel[ch], 24u, seq_late_n[ch]); }
        if (seq_rat_left[ch])                   /* (on into this step) */
            seq_rat_at[ch] = (uint16_t)(seq_rat_at[ch] >= SEQ_RAT1 ? seq_rat_at[ch] - SEQ_RAT1 : 0u);
    }
}
static void seq_fire(uint32_t st)
{
    uint32_t ch, pat = seq.pat, mute = seq_mute_now(), solo = seq.solo;
    const seq_pat_t *p = &seq_song.p[pat];
    seq_late_out();                             /* (before the next step's hits) */
    seq.step = (uint8_t)st;
    memcpy(seq_prev_pos, seq_cur_pos, sizeof seq_prev_pos);   /* (what was heard: the step before, this one) */
    seq_prev_pat = seq_cur_pat;
    seq_prev_ok = seq_cur_ok;
    memcpy(seq_cur_pos, seq_pos, sizeof seq_cur_pos);
    seq_cur_pat = (uint8_t)pat;
    seq_cur_ok = 1;
    seq_stepc++;
    if (seq_ps_on) {                            /* (song REC: a pattern's start, its last quarter's mask) */
        uint32_t len = p->len ? p->len : 16u;
        if (!st) seq_ps_push(0x80000000u | (uint32_t)seq.list << 12 | (uint32_t)(seq.list_at & 63u) << 5 | pat);
        if (st == len * 3u / 4u) seq_ps_push(0x40000000u | ((mute | (solo ? ~solo : 0u)) & ((1u << DRUM_NCH) - 1u)));
    }
    SEQ_STEP_HOOK(pat, st);
    for (ch = 0; ch < DRUM_NCH; ch++) {
        uint32_t vel, s = seq_pos[ch], early = seq_early_done[ch] == s + 1u && seq_early_pat[ch] == pat;
        int32_t m;
        seq_early_done[ch] = 0;
        seq_early[ch] = 0;
        {                                       /* (for this step or none: one set late is not kept for a pass on) */
            uint32_t sk = seq_skip[ch];
            seq_skip[ch] = 0;
            if (sk == s + 1u) continue;
        }
        if (early) continue;                    /* (it went early, in the step before) */
        if (!seq_bit(p->t[ch].hit, s) || (mute >> ch & 1u) || (solo && !(solo >> ch & 1u))) continue;
        if (!SEQ_COND(pat, ch, s)) continue;
        vel = seq_bit(p->t[ch].acc, s) ? SEQ_VEL_ACC : SEQ_VEL;
        m = SEQ_MICRO(pat, ch, s);
        if (m > 0) { seq_late[ch] = (uint8_t)m; seq_late_vel[ch] = (uint8_t)vel; seq_late_n[ch] = (uint16_t)SEQ_RATCH(pat, ch, s); continue; }
        seq_hit_n(ch, vel, 0u, SEQ_RATCH(pat, ch, s));   /* (on the step; early but not sent early: the first step, a jump) */
    }
    seq_peek(pat, st);                          /* the next step's early hits */
    for (ch = 0; ch < DRUM_NCH && !seq_nx_none; ch++) {
        int32_t m;
        if (!seq_bit(seq_song.p[seq_nx_pat].t[ch].hit, seq_nx_pos[ch])) continue;
        m = SEQ_MICRO(seq_nx_pat, ch, seq_nx_pos[ch]);
        if (m < 0) seq_early[ch] = (uint8_t)-m;
    }
}

static void seq_micro_block(void)               /* every block, frac set: the late hits, the ratchets, the next step's early hits */
{
    uint32_t ch, f = seq.frac, mute = seq_mute_now(), solo = seq.solo;
    for (ch = 0; ch < DRUM_NCH; ch++) {
        if (seq_rat_left[ch] && seq_rat_at[ch] < SEQ_RAT1 && f >= SEQ_FRAC840(seq_rat_at[ch])) {
            uint32_t k = seq_rat_n[ch] - seq_rat_left[ch];   /* (hit k of n; one muted still counts) */
            if (!(mute >> ch & 1u) && !(solo && !(solo >> ch & 1u)))
                seq_hit(ch, seq_ramp_vel(seq_rat_vel[ch], k, seq_rat_n[ch], seq_rat_ramp[ch]));
            seq_rat_left[ch]--;
            seq_rat_at[ch] = (uint16_t)(seq_rat_at[ch] + seq_rat_d[ch]);
        }
        if (seq_late[ch] && f >= SEQ_FRAC24(seq_late[ch])) {   /* (muted since its step: not heard, nor its ratchet) */
            uint32_t at = seq_late[ch];
            seq_late[ch] = 0;
            if (!(mute >> ch & 1u) && !(solo && !(solo >> ch & 1u))) seq_hit_n(ch, seq_late_vel[ch], at, seq_late_n[ch]);
        }
        if (seq_early[ch] && f >= 255u - SEQ_FRAC24(seq_early[ch])) {
            uint32_t pat = seq_nx_pat, st = seq_nx_pos[ch], at = 24u - seq_early[ch];
            const seq_pat_t *p = &seq_song.p[pat];
            seq_early[ch] = 0;
            if (seq_skip[ch] == st + 1u) continue;   /* (a hit by hand recorded there: the step will skip it) */
            seq_early_done[ch] = (uint8_t)(st + 1u);
            seq_early_pat[ch] = (uint8_t)pat;
            if (!seq_bit(p->t[ch].hit, st) || ((seq_nx_mask_on ? seq_nx_mask : mute) >> ch & 1u) || (solo && !(solo >> ch & 1u))) continue;
            if (!SEQ_COND_AT(pat, ch, st)) continue;
            SEQ_LOCK_CH(pat, st, ch);
            seq_hit_n(ch, seq_bit(p->t[ch].acc, st) ? SEQ_VEL_ACC : SEQ_VEL, at, SEQ_RATCH(pat, ch, st));
        }
    }
}

static uint32_t seq_take_next(void)             /* the pattern's end: seq_after's; its fresh (none: seq.ended) */
{
    seq_after_t a = seq_after(seq.pat);
    if (a.none) { seq.ended = 1; seq_end_set = seq_set_n; return 0; }
    seq.ended = 0;                              /* (a DAW's clock: a pattern picked after the end plays) */
    if (a.jump) seq_jump_done = seq.jump_req;
    if (a.mask_on) seq_elm_start(a.mask);
    seq.list_at = a.at;
    seq.list_el = a.el;
    seq.list_round = a.round;
    seq.next = a.pat;
    if (a.fresh) seq.pass = 0;
    else seq.pass++;
    seq.pat = a.pat;
    return a.fresh;
}

static void seq_next(void)
{
    uint32_t st = seq.step + 1u, len = seq_song.p[seq.pat].len, from = seq.pat, fresh = 0, ch;
    if (st >= (len ? len : 16u)) {
        uint32_t was = seq.ended;
        st = 0;
        fresh = seq_take_next();
        if (was && !seq.ended) { fresh = 1; seq.pass = 0; }   /* (after the end: its parts from step 1, as PLAY) */
    }
    if (seq.ended) {                            /* the list's end: the last step's late hits, then nothing; on a DAW's
                                                 * clock the steps go on, silent, so that a pattern or a chain picked
                                                 * plays in time as the silent pattern ends (the user's choice,
                                                 * 2026-11-18) */
        seq_late_out();
        memset(seq_rat_left, 0, sizeof seq_rat_left);
        seq.step = (uint8_t)st;
        return;
    }
    for (ch = 0; ch < DRUM_NCH; ch++) {         /* (the same pattern again: each part just goes on) */
        seq_pos[ch] = (uint8_t)(fresh ? 0u : seq_pos_after(from, ch));
        if (seq_realign_done[ch] != seq_realign_req[ch]) {   /* its length changed: in step with the pattern again */
            seq_realign_done[ch] = seq_realign_req[ch];
            seq_pos[ch] = (uint8_t)(st % seq_tlen(&seq_song.p[seq.pat], ch));
        }
    }
    seq_fire(st);
}

static void seq_clk_out(uint32_t n)             /* n MIDI clocks out, due when this block is heard */
{
    uint32_t t = seq_due();
    while (n--) { seq_co_t[seq_co_w % SEQ_NCO] = t; RING_PUBLISH(); seq_co_w++; }
}

static uint32_t seq_off(float a, float b, float by) { return a > b * (1.0f + by) || a < b * (1.0f - by); }
static void seq_ck_quarter(void)                /* a quarter of clocks measured: the delay's tempo. Near the ones before
                                                 * (1.5 %: the jitter), their mean, 8 or so; else a new tempo, at once.
                                                 * Given only when 0.15 % off (under 1 ms in an echo of 500) */
{
    if (seq_off(ck_qs * ck_an, ck_as, 0.015f)) ck_as = ck_an = 0.0f;
    if (ck_an >= 8.0f) { ck_as *= 0.875f; ck_an *= 0.875f; }
    ck_as += ck_qs;
    ck_an += 1.0f;
    if (seq_off(ck_as, ck_Tq * 24.0f * ck_an, 0.0015f)) ck_Tq = ck_as / (24.0f * ck_an);
    ck_qn = 0;
    ck_qs = 0.0f;
    ck_on = 1;
}
static void ck_fresh(void) { ck_on = 0; ck_as = ck_an = 0.0f; }   /* (its tempo: from its next quarter alone) */
static uint32_t ck_from(uint32_t trs, uint32_t b, float a)   /* USB and the TRS jack: is this one's b (at a) followed?
                                                 * One at a time: until it is silent for 0.5 s or, while nothing plays
                                                 * on a MIDI clock, until the other one's START or CONTINUE. Playing on
                                                 * after the one that started it went silent: that one's transport too */
{
    uint32_t play = seq.ext && seq.run && (!seq.ended || seq.restart);
    if (trs != ck_trs) {
        if (a - ck_h < CK_QUIET && (b == 0xF8u || (play ? trs != ck_lead : b == 0xFCu))) return 0;
        ck_trs = (uint8_t)trs;
        ck_lock = 0;
        ck_a = -1e6f;                           /* (its first clock: no gap to measure) */
        ck_fresh();
    }
    if (b == 0xFAu || b == 0xFBu) ck_lead = (uint8_t)trs;
    ck_h = a;
    return 1;
}
static void seq_top(void);
static void seq_rx(void)                        /* the clock and transport in since the last block: the filter */
{
    while (ck_seen != rt_w) {
        uint32_t i = ck_seen++ % RT_N, b = rt_b[i] | 0x80u;
        float a, d, e;
        a = (float)(int32_t)(aud_F - seq_fr) - (float)SEQ_HALF + (float)(int32_t)(rt_t[i] - aud_t) * SEQ_FPT;
        if (!ck_from(!(rt_b[i] & 0x80u), b, a)) continue;
        if (b == 0xFAu || (b == 0xFBu && seq.ext && ck_cold)) {   /* START (or CONTINUE with nothing to go on from):
                                                 * the next clock is the downbeat. Following a clock, START,
                                                 * CONTINUE and STOP act here, in the render they are first seen in and
                                                 * in their order (2026-11-25: until then the main loop did, often a
                                                 * render later) */
            ck_d = ck_r + 1u;
            if (seq.ext) { seq_top(); seq.restart = 1; seq.run = 1; ck_cold = 1; }
            continue;
        }
        if (b == 0xFBu) {                       /* CONTINUE: on from the next clock not played */
            if (seq.ext && !seq.run) { ck_q = ck_r + 1u + (uint32_t)ck_over; seq.run = 1; }
            continue;
        }
        if (b == 0xFCu) {
            if (seq.ext && seq.run) {
                ck_over = (int32_t)(ck_q - ck_r) - 1;
                ck_over = ck_over < 0 ? 0 : ck_over > 2 ? 2 : ck_over;
                seq.run = 0;
            }
            continue;
        }
        if (b != 0xF8u) continue;
        d = a - ck_a;                           /* (the gap since the last; e: against the filter's guess) */
        e = a - (ck_e + ck_T);
        ck_r++;
        ck_a = a;
        if (d < 150.0f || d > 12000.0f) {       /* (300 BPM is 367 frames a clock, 20 BPM 5512): a gap, start over */
            ck_lock = 0;
            ck_e = a;
            ck_qn = 0;
            ck_qs = 0.0f;
        } else if (ck_lock < 4u || e > 0.5f * ck_T || e < -0.5f * ck_T) {   /* locking (again): the tempo, the gaps */
            ck_T = ck_lock && ck_lock < 4u ? ck_T + (d - ck_T) * 0.5f : d;
            ck_lock = ck_lock < 4u ? ck_lock + 1u : 1u;
            ck_e = a;
            ck_qn = 0;
            ck_qs = 0.0f;
        } else {                                /* locked: the jitter (USB frames, the timer) smoothed out */
            ck_e += ck_T + e * 0.2f;
            ck_qs += ck_T + e * 0.2f;
            ck_T += e * 0.02f;
            if (++ck_qn >= 24u) seq_ck_quarter();
        }
    }
}

static uint32_t seq_swing(void)                 /* the pattern's swing, %: the pair's second step (triplets never swung) */
{
    uint32_t rate = seq_song.p[seq.pat].rate % SEQ_NRATE;
    return rate == RATE_16 || rate == RATE_32 ? seq_song.p[seq.pat].swing : 50u;
}
static uint32_t seq_tps(void) { return SEQ_TPS[seq_song.p[seq.pat].rate % SEQ_NRATE]; }
static uint32_t seq_ticks_tps;                  /* (the tps seq_ticks was counted with) */
static float seq_half_at;                       /* (where in the pair its second step began, clocks) */
static uint32_t seq_ext_tps(void)               /* a MIDI clock: the pattern's tps. The RATE knob turned in a step: as far
                                                 * into it as it was; past the new step's end, it ends on the next clock */
{
    uint32_t tps = seq_tps(), at = seq_half ? seq_ticks_tps : 0u, t = seq_ticks - at;
    if (tps == seq_ticks_tps) return tps;
    if (t >= tps) t = tps - 1u;
    if (seq_half) seq_half_at += (float)tps - (float)at;
    seq_ticks = t + (seq_half ? tps : 0u);      /* (in the second half seq_ticks >= the old tps: swing is 50 % or more) */
    seq_ticks_tps = tps;
    return tps;
}
static void seq_ext_half(void)                  /* a MIDI clock: the pair's second step, at swing % of its 2 * tps clocks
                                                 * (between two clocks by seq_sub, the filter's; not locked: on a clock) */
{
    uint32_t tps = seq_ext_tps(), sw = seq_swing() * tps, to;
    if (seq_half || ((float)seq_ticks + seq_sub) * 50.0f < (float)sw) return;
    seq_half = 1;
    seq_half_at = (float)sw / 50.0f;
    seq_next();
    to = seq_tps();                             /* (a pattern of another rate begins here, after an odd length: as far from
                                                 * the straight step as this one, so its pair ends on the grid) */
    seq_ticks += to - tps;
    seq_half_at += (float)to - (float)tps;
    seq_ticks_tps = to;
}
static void seq_ext(void)                       /* following the clock: the clocks that are due, heard on time */
{
    uint32_t n, tps;
    for (n = 0; n < 8u; n++) {                  /* (behind: catching up, 8 a block at most) */
        int32_t ahead = (int32_t)(ck_q - ck_r); /* (1: the clock still to come) */
        if (ahead > 0 && (ck_lock < 4u || (float)(ahead - 1) * ck_T > 800.0f ||
                          ck_e + (float)ahead * ck_T > (float)(SEQ_LA + 8)))
            break;                              /* (not locked: as they come; else when it is heard on time) */
        seq_sub = 0.0f;
        if (ck_q == ck_d) {                     /* the downbeat */
            ck_d = ck_q - 1u;
            ck_cold = 0;
            seq_half = 0;
            seq_clk_n = 0;
            seq_now_x = 0;
            seq_br_on = 0;
            seq_bh_w = 0;
            seq_ticks = 0;
            seq_clkph = 0;
            memset(seq_pos, 0, sizeof seq_pos);
            seq_cur_ok = 0;                     /* (no step before the downbeat) */
            seq_run_fr = seq_fr;
            seq_fire(0);
        } else {
            seq_clk_n++;
            tps = seq_ext_tps();
            seq_ticks++;
            if (seq_half && seq_ticks >= 2u * tps) {   /* the next pair */
                seq_ticks -= 2u * tps;          /* (0; 1 when that pattern's first step had no room: on the grid) */
                seq_half = 0;
                seq_next();
            } else seq_ext_half();
            if (++seq_clkph >= 12u) { seq_clkph = 0; seq.eighths++; }
        }
        ck_q++;
    }
    {                                           /* frac: between the clocks too, from the filter (micro timing) */
        float sub = 0.0f;
        if (ck_lock >= 4u) {
            sub = 1.0f - (ck_e + (float)(int32_t)(ck_q - ck_r) * ck_T - (float)(SEQ_LA + 8)) / ck_T;
            sub = sub < 0.0f ? 0.0f : sub > 0.99f ? 0.99f : sub;
        }
        seq_sub = sub;
        seq_ext_half();
        tps = seq_ext_tps();
        {                                       /* (each step from 0 to 255, long or short, as on the internal clock) */
            float w = seq_half ? seq_half_at : 0.0f, f = (seq_half ? 2.0f * (float)tps : (float)(seq_swing() * tps) / 50.0f) - w;
            f = ((float)seq_ticks - w + sub) * 255.0f / (f < 1.0f ? 1.0f : f);
            seq.frac = (uint8_t)(f < 0.0f ? 0.0f : f > 255.0f ? 255.0f : f);
        }
    }
}

static void seq_run(void)
{
    uint32_t old, thr, k, tps = seq_tps();
    if (seq.ext != ck_ext) { ck_ext = seq.ext; ck_q = ck_r + 1u; ck_cold = 1; }   /* (switched over: on from the next clock) */
    if (!seq.run) {                             /* (stopped: no late hit, ratchet or early hit waiting; a CONTINUE from
                                                 * a DAW goes on clean) */
        memset(seq_late, 0, sizeof seq_late);
        memset(seq_early, 0, sizeof seq_early);
        memset(seq_rat_left, 0, sizeof seq_rat_left);
        return;
    }
    if (seq.restart) {
        seq.restart = 0;
        seq_pp = seq_bp = 0;
        seq_half = 0;
        seq_clkph = 0;
        seq_ticks = 0;
        seq.pat = seq.next;
        seq.list_at = seq.list_el = seq.list_cue;   /* (the list's cued row, or its top) */
        seq.list_round = 0;
        seq_jump_done = seq.jump_req;
        if ((seq.list & SEQ_MUTES) && seq_list_n()) seq_elm_start(seq_list_l()[seq.list_el].mute);   /* (the cued row's) */
        seq.ended = 0;
        seq.pass = 0;
        seq.eighths = 0;
        seq.step = 0;
        memset(seq_late, 0, sizeof seq_late);
        memset(seq_early, 0, sizeof seq_early);
        memset(seq_early_done, 0, sizeof seq_early_done);
        memset(seq_rat_left, 0, sizeof seq_rat_left);
        memset((void *)seq_skip, 0, sizeof seq_skip);
        seq_br_on = 0;
        seq_bh_w = 0;                           /* (the history: this run's times only) */
        seq.frac = 0;
        if (seq.ext) { ck_q = ck_d; seq_ext(); return; }   /* (the downbeat: the first clock after START) */
        seq.clk_out++;                          /* the first clock is the downbeat */
        seq_clk_out(1);
        memset(seq_pos, 0, sizeof seq_pos);
        seq_cur_ok = 0;                         /* (no step before the first) */
        seq_run_fr = seq_fr;
        seq_fire(0);
        return;
    }
    if (seq.ended && !seq.ext) {                /* (a list stopped at its end: silent, no clock out, until main stops
                                                 * it; a DAW's clock: seq_next counts its steps, silent) */
        memset(seq_late, 0, sizeof seq_late);
        memset(seq_early, 0, sizeof seq_early);
        memset(seq_rat_left, 0, sizeof seq_rat_left);
        return;
    }
    if (seq.ext) { seq_ext(); return; }
    old = seq_bp;                               /* the tempo: MIDI clocks out (24 a quarter), the eighths */
    seq_bp += (uint32_t)seq.bpm * PAIR_PER_BPM;
    if (seq_bp < old) seq.eighths++;
    k = (uint32_t)(((uint64_t)seq_bp * 12u) >> 32);
    if (k != seq_clkph) {
        seq.clk_out += (k + 12u - seq_clkph) % 12u;
        seq_clk_out((k + 12u - seq_clkph) % 12u);
        seq_clkph = (uint8_t)k;
    }
    thr = seq_swing() * PCT;
    old = seq_pp;                               /* the steps: a pair as 2^32 */
    seq_pp += (uint32_t)((uint64_t)seq.bpm * PAIR_PER_BPM * 6u / tps);
    if (seq_pp < old) { seq_half = 0; seq_next(); }
    else if (!seq_half && seq_pp >= thr) { seq_half = 1; seq_next(); }
    seq.frac = (uint8_t)(seq_half ? ((seq_pp - thr) >> 16) * 255u / ((0u - thr) >> 16)
                                  : (seq_pp >> 16) * 255u / ((thr >> 16) | 1u));
}

/* note repeat (ISR): the channels held repeat at the tempo, div hits a half note (2, 3, 4, 6, 8, 12, 16, 24: 1/4, 1/4T,
 * 1/8, 1/8T, 1/16, 1/16T, 1/32, 1/32T), straight, counted from the key: a key pressed plays at once, then every 1/div
 * of a half note from there (stopped or playing: until 2026-11-11 playing kept the sequencer's grid, so the second hit
 * came anywhere from half a grid step to one later). Each hit goes to main too (seq_nr_take: REC records it on the step
 * nearest, the next step's in the pattern that will play it; that step then skips it, set here, at once) */
static volatile uint16_t seq_nr_mask;           /* main: the channels repeating (held) */
static volatile uint8_t seq_nr_req[DRUM_NCH];   /* main: + 1 a key pressed (its first hit, now) */
static volatile uint8_t seq_nr_div = 2u, seq_nr_vel = 100u;
static uint8_t seq_nr_done[DRUM_NCH];
static uint32_t seq_nr_ph[DRUM_NCH];            /* (each one's phase since its last hit: a grid step as 2^32) */
static volatile uint8_t seq_nr_rec;             /* main: REC on, playing (the next step's hit: that step skips it) */
#define SEQ_NR_N 64u
static volatile uint32_t seq_nr_ev[SEQ_NR_N];   /* ISR -> main: ch | the step nearest << 4 | its pattern << 10 | 0x8000
                                                 * if it is the next step | its 24ths from that step + 16 << 16
                                                 * (seq_frac_micro; until 2026-11-13 its time round, for the ratchets a
                                                 * recording made then) */
static volatile uint32_t seq_nr_w, seq_nr_r;    /* (r: main's; full: the ISR drops the hit's record, not main's place) */
static int32_t seq_frac_micro(uint32_t f)       /* where in the step (frac) as 24ths from the step nearest: 0..12 after
                                                 * this one (frac under 128), -12..-1 before the next one */
{
    return f < 128u ? (int32_t)((f * 24u + 127u) / 255u) : -(int32_t)(((255u - f) * 24u + 127u) / 255u);
}
static void seq_nr_hit(uint32_t ch)
{
    uint32_t pat = seq.pat, st = seq_pos[ch], f = seq.frac, nx = seq.run && f >= 128u && !seq_nx_none;
    int32_t m = seq.run ? seq_frac_micro(f) : 0;
    seq_out(ch, seq_nr_vel);                    /* (not the sequencer's: not in the beat repeat's history) */
    if (nx) {                                   /* (as seq_peek saw it at the step: the pattern after, a part's loop) */
        pat = seq_nx_pat;
        st = seq_nx_pos[ch];
        if (seq_nr_rec) seq_skip[ch] = (uint8_t)(st + 1u);   /* (heard now, not again) */
    }
    if (seq_nr_w - seq_nr_r >= SEQ_NR_N) return;
    seq_nr_ev[seq_nr_w % SEQ_NR_N] = ch | st << 4 | pat % SEQ_NPAT << 10 | (nx ? 0x8000u : 0u) | (uint32_t)(m + 16) << 16;
    RING_PUBLISH();
    seq_nr_w++;
}
static void seq_nr_block(void)
{
    uint32_t ch, div = seq_nr_div ? seq_nr_div : 1u, mask = seq_nr_mask, old;
    /* a block's share of a grid step (an eighth is PAIR_PER_BPM * BPM a block; a grid step, 4 / div eighths; on a MIDI
     * clock, 48 / div clocks of ck_T frames: 2^32 * 16 * div / (48 * ck_T)) */
    uint32_t add = seq.ext && ck_T > 100.0f ? (uint32_t)(4294967296.0f * (float)div / (3.0f * ck_T))
                                            : (uint32_t)((uint64_t)seq.bpm * PAIR_PER_BPM * div >> 2);
    for (ch = 0; ch < DRUM_NCH; ch++) {
        if (seq_nr_done[ch] != seq_nr_req[ch]) { seq_nr_done[ch] = seq_nr_req[ch]; seq_nr_ph[ch] = 0; seq_nr_hit(ch); continue; }
        if (!(mask >> ch & 1u)) continue;
        old = seq_nr_ph[ch];
        seq_nr_ph[ch] += add;
        if (seq_nr_ph[ch] < old) seq_nr_hit(ch);
    }
}

static void seq_block(void)                     /* DRUM_BLOCK_HOOK: every 16 frames */
{
    seq_rx();
    seq_run();
    seq_hb_step[(seq_fr >> 4) % SEQ_HB] = seq_stepc;   /* (what this block is: seq_rec) */
    seq_hb_frac[(seq_fr >> 4) % SEQ_HB] = seq.frac;
    if (seq.run) seq_micro_block();
    seq_br_block();
    seq_nr_block();
    if (ck_a > -1e6f) ck_a -= 16.0f;            /* (from the next block's frame on) */
    if (ck_e > -1e6f) ck_e -= 16.0f;
    if (ck_h > -1e6f) ck_h -= 16.0f;
    if (ck_a < -CK_QUIET) ck_fresh();
    seq_fr += 16u;
}

/* ---- the main loop side */
static void seq_top(void)                       /* main (a DAW's START: the ISR, seq_rx): a chain back to its cued
                                                 * entry (its first, or a song's row cued with SEL), where PLAY and a
                                                 * DAW's START begin it (not where it
                                                 * stopped: 2026-11-17, song mode step 2); stopped, that pattern is the
                                                 * one playing (its kit follows). CONTINUE goes on */
{
    if (!seq_list_n()) return;
    if (seq.list_cue >= seq_list_n()) seq.list_cue = 0;
    seq.next = (uint8_t)(seq_list_l()[seq.list_cue].pat & (SEQ_NPAT - 1u));
    if (!seq.run) seq.pat = seq.next;
}
static void seq_play(void)
{
    seq_top();                                  /* (the ISR's restart: next playing, the list at its top) */
    seq.restart = 1;
    seq.run = 1;
}
static void seq_stop(void) { seq.run = 0; }

static void seq_jump_off(void) { seq.jump_req = seq_jump_done; }   /* main: a jump asked for, not taken: forgotten */
static void seq_pattern(uint32_t p)
{
    seq.list = 0;                               /* (no list: the pattern asked for) */
    seq_jump_off();
    seq.next = (uint8_t)(p % SEQ_NPAT);
    if (!seq.run) seq.pat = seq.next;
}

static uint32_t seq_list_mutes(const seq_slot_t *l, uint32_t n)   /* SEQ_MUTES if an element has mutes */
{
    uint32_t i;
    for (i = 0; i < n; i++) if ((l[i].pat & SEQ_EL) && l[i].mute) return SEQ_MUTES;
    return 0;
}
static void seq_list_pub(uint32_t b, uint32_t n, uint32_t stop)   /* main: buffer b, filled, made the list */
{
    uint32_t m = seq_list_mutes(seq_list[b], n);
    seq_list_gen = (uint16_t)(seq_list_gen + SEQ_GEN);
    RING_PUBLISH();                             /* (the slots written before the list says where they are) */
    seq.list = (uint16_t)(n | b << 8 | (stop ? SEQ_STOP : 0u) | m | seq_list_gen);
}
static void seq_list_put(const seq_slot_t *s, uint32_t n, uint32_t stop, uint32_t cue, uint32_t at, uint32_t el,
                         uint32_t round, uint32_t next, uint32_t ended)   /* main: a new list with its place: PLAY's slot
                                                 * cue, the slot at playing in element el, its round, the pattern asked
                                                 * for next (an undone pick puts back the list it left, its place as it
                                                 * was); ended: it had stopped at its end (a DAW's clock: still silent,
                                                 * set before the list is) */
{
    uint32_t b = (seq.list >> 8 & 1u) ^ 1u, i;
    if (n > SEQ_NSLOT) n = SEQ_NSLOT;
    seq.list = 0;                               /* (no list while its place is set, as the chain before) */
    seq_jump_off();
    seq_set_n++;
    if (ended) seq_end_set = seq_set_n;
    if (!n) return;
    for (i = 0; i < n; i++) seq_list[b][i] = s[i];
    seq_list[b][0].pat |= SEQ_EL;
    if (at >= n) at = el = round = 0;
    i = at;
    while (i && !(seq_list[b][i].pat & SEQ_EL)) i--;   /* (slot at's element: a song edited since moves it) */
    if (i != el) { el = i; round = 0; }
    if (cue >= n || !(seq_list[b][cue].pat & SEQ_EL)) cue = 0;   /* (PLAY: an element's first slot, as seq_list_keep) */
    seq.list_cue = (uint8_t)cue;
    seq.list_at = (uint8_t)at;
    seq.list_el = (uint8_t)el;
    seq.list_round = (uint8_t)round;
    seq.next = (uint8_t)(next % SEQ_NPAT);
    if (!seq.run) seq.pat = seq.next;
    seq_list_pub(b, n, stop);
}
static void seq_list_set(const seq_slot_t *s, uint32_t n, uint32_t stop, uint32_t first)   /* main: a new list, from
                                                 * slot first (an element's: PLAY starts there too; the pattern playing goes
                                                 * on to its end; if it is that slot's, it counts as it); stop: it stops at
                                                 * its end, else it loops */
{
    if (n > SEQ_NSLOT) n = SEQ_NSLOT;
    if (first >= n) first = 0;
    seq_list_put(s, n, stop, first, first, first, 0, n ? s[first].pat & (SEQ_NPAT - 1u) : seq.next, 0);
}
static void seq_list_keep(const seq_slot_t *s, uint32_t n, uint32_t stop)   /* main: the list edited while it plays: its
                                                 * place kept by slot (past its end: its top), published in one write */
{
    uint32_t b = (seq.list >> 8 & 1u) ^ 1u, i;
    if (!n || n > SEQ_NSLOT) return;
    for (i = 0; i < n; i++) seq_list[b][i] = s[i];
    seq_list[b][0].pat |= SEQ_EL;
    if (seq.list_cue >= n || !(seq_list[b][seq.list_cue].pat & SEQ_EL)) seq.list_cue = 0;
    seq_list_pub(b, n, stop);
}
static void seq_chain(const uint8_t *list, uint32_t n)   /* main: a chain made by hand, one element for ever */
{
    seq_slot_t s[SEQ_NCHAIN];
    uint32_t i;
    if (n > SEQ_NCHAIN) n = SEQ_NCHAIN;
    if (n < 2u) { if (n) seq_pattern(list[0]); return; }
    for (i = 0; i < n; i++) { s[i].pat = (uint8_t)(list[i] % SEQ_NPAT); s[i].rep = 0; s[i].mute = 0; }
    seq_list_set(s, n, 0, 0);
}

static void seq_rec(uint32_t ch, uint32_t vel, uint32_t t)   /* main: a hit by hand made at t (TIMER4: its key's press),
                                                 * recorded where the pattern was heard then (2026-11-25: until then
                                                 * where the sequencer was when the main loop took it, 7 to 13 ms
                                                 * later, as much as the sound takes to come out and more) */
{
    uint32_t st, pat, f, g, skip;
    ch %= DRUM_NCH;
    do {
        int32_t rel;                            /* (the frame heard at t, from now: aud_F and aud_t as seq_due's) */
        uint32_t back;
        RING_PUBLISH();
        g = *(volatile uint32_t *)&seq_fr;
        rel = (int32_t)(aud_F - g) + (int32_t)((float)(int32_t)(t - aud_t) * SEQ_FPT) - (int32_t)(SEQ_HALF + SEQ_LA);
        if (rel < -(int32_t)((SEQ_HB - 2u) * 16u)) rel = -(int32_t)((SEQ_HB - 2u) * 16u);   /* (older: the oldest) */
        if ((int32_t)(g + (uint32_t)rel - seq_run_fr) < 0) rel = (int32_t)(seq_run_fr - g);   /* (before the run: its start) */
        skip = 0;
        if (rel >= -16) {                       /* (this block or later: where the sequencer is) */
            f = seq.frac;
            back = 0;
        } else {
            uint32_t i = ((g + (uint32_t)rel) >> 4) % SEQ_HB;
            f = seq_hb_frac[i];
            back = (uint8_t)(seq_stepc - seq_hb_step[i]);
        }
        if (back >= 2u || (back == 1u && !seq_prev_ok)) { back = seq_prev_ok ? 1u : 0u; f = 0; }   /* (further: its start) */
        if (!back) {                            /* the step playing */
            pat = seq.pat;
            st = seq_pos[ch];
            if (f >= 128u && !seq_nx_none) {    /* nearer the next step: that one (in the pattern after, a part's loop:
                                                 * seq_peek's), and it must not sound again; none after: on this one */
                pat = seq_nx_pat;
                st = seq_nx_pos[ch];
                skip = 1;
            }
        } else if (f >= 128u) {                 /* the step before, near its end: the step playing (already heard) */
            pat = seq_cur_pat;
            st = seq_cur_pos[ch];
        } else {                                /* the step before */
            pat = seq_prev_pat;
            st = seq_prev_pos[ch];
        }
        RING_PUBLISH();
    } while (g != *(volatile uint32_t *)&seq_fr);   /* (a render in between: again, on what it left) */
    if (skip) seq_skip[ch] = (uint8_t)(st + 1u);
    seq_set(pat, ch, st, vel > 110u ? STEP_ACC : STEP_ON);
    SEQ_REC_MICRO(pat, ch, st, seq_frac_micro(f));
}

static int32_t seq_nr_take(void)                /* main: the next note repeat hit, as seq_nr_ev; -1: none */
{
    int32_t e;
    if (seq_nr_r == seq_nr_w) return -1;
    e = seq_nr_ev[seq_nr_r % SEQ_NR_N];
    RING_PUBLISH();
    seq_nr_r++;
    return e;
}

static int32_t seq_out_take(void)               /* the next hit played, when it is heard */
{
    if (seq_ev_w - seq_ev_r > 32u) seq_ev_r = seq_ev_w - 32u;   /* (fell behind: the newest 32) */
    if (seq_ev_r == seq_ev_w || ((int32_t)(fm1_ticks() - seq_ev_t[seq_ev_r % 32u]) < 0 && seq_ev_w - seq_ev_r < 24u))
        return -1;
    return seq_ev[seq_ev_r++ % 32u];
}

static uint32_t seq_clocks_due(void)            /* the MIDI clocks to send now: each when its sound is heard */
{
    uint32_t n = 0;
    if (seq_co_w - seq_co_r > SEQ_NCO) seq_co_r = seq_co_w - SEQ_NCO;
    while (seq_co_r != seq_co_w && ((int32_t)(fm1_ticks() - seq_co_t[seq_co_r % SEQ_NCO]) >= 0 ||
                                    seq_co_w - seq_co_r >= 24u)) {
        seq_co_r++;
        n++;
    }
    return n;
}
