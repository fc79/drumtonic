/* SPDX-License-Identifier: GPL-3.0-only */
/* A fake FM-1 (or SMK-37) on a computer: the app (firmware/src/dinghy.c) runs unchanged on it. platform.c includes
 * this file instead of the hardware when DINGHY_HOST is set. A script presses keys over time; out come
 * the screen (PPM, at the times SHOT asks) and the sound (WAV, as the FM-1 sends it over USB).
 *
 *   mkdir -p build/host
 *   cc -O2 -Wall -DDINGHY_HOST -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -o build/host/dinghy firmware/src/dinghy.c
 *   build/host/dinghy build/host/dinghy        (-> build/host/dinghy.wav, build/host/dinghy-<ms>.ppm)
 *   build/host/dinghy OUT script.txt [FPS]    (your own script; with FPS: OUT-NNNNN.ppm, a frame every 1/FPS s:
 *                                             a film of your firmware, e.g. ffmpeg -r 30 -i OUT-%05d.ppm ...)
 *   tests/run_host.sh [script] does it all (BOARD=smk37: the SMK-37 build); DINGHY_PERF=1: instructions per sample
 *
 * Change SCRIPT below to try your own app. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __linux__
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <linux/perf_event.h>
#endif

#ifndef APP_NAME
#define APP_NAME "DINGHY"
#endif
#ifndef APP_VER
#define APP_VER "0.0"
#endif
#define FS 44100u
#define HALF_FRAMES 256u

static volatile uint32_t fm1_ms;
#define FM1_TICKS_PER_US 24u                    /* (as the FM-1's TIMER4) */
static uint32_t fm1_ticks(void) { return fm1_ms * 1000u * FM1_TICKS_PER_US; }   /* (to the millisecond) */
#define RT_N 32u                                /* the clock and transport in, as they arrive (platform.c) */
static volatile uint32_t rt_t[RT_N], rt_w;
static volatile uint8_t rt_b[RT_N];
#if BOARD_SMK37
/* the SMK-37 (hal/smk_input.h's API): keys with velocity, pads as events, 4 faders, 2 wheels, the outer keys, the
 * pad LEDs; 8 encoders (K1 = MASTER) */
#define FM1_NKEY 37u
#define SMK_KEY_F3 5u
#define HOST_NENC 8
static struct {
    uint32_t notes, buttons, frames, adc_ok, adc_miss;
    uint64_t keys;
    uint8_t key_vel[FM1_NKEY], fader[4];
    uint16_t wheel[2], batt, pad_raw[16], pad_base[16];
} fm1_in = {.wheel = {535, 620}};               /* (the wheels at rest, as a unit reads them) */
static uint8_t smk_store_cleared, smk_trim_ok;
static uint32_t smk_jedec;
static uint8_t smk_pad_events;
static int32_t host_q[2][64];                   /* 0: pad events, 1: outer keys (key << 8 | velocity, 0 = release) */
static uint32_t host_qw[2], host_qr[2];
static void host_qput(int i, int32_t v) { host_q[i][host_qw[i]++ % 64u] = v; }
static int32_t host_qtake(int i) { return host_qr[i] == host_qw[i] ? -1 : host_q[i][host_qr[i]++ % 64u]; }
static int32_t smk_pad_take(void) { return host_qtake(0); }
static int32_t smk_extkey_take(void) { return host_qtake(1); }
static uint32_t padled_rgb[16];                 /* as lcd.c: g << 16 | r << 8 | b */
static void padled_set(uint32_t pad, uint8_t r, uint8_t g, uint8_t b) { if (pad < 16u) padled_rgb[pad] = (uint32_t)g << 16 | (uint32_t)r << 8 | b; }
static void padled_flush(void) {}
#else
#define HOST_NENC 7
static struct { uint32_t notes, buttons; } fm1_in;
#endif
static uint32_t host_edges, host_rel, host_rel_next;   /* press edges, release edges (a tap's release: the call after) */
static uint32_t fm1_input_edges(uint32_t *released)
{
    uint32_t b = host_edges;
    host_edges = 0;
    *released = host_rel;
    host_rel = host_rel_next;
    host_rel_next = 0;
    return b;
}
static uint32_t fm1_input_note_edges(void) { return 0; }   /* (the script sets fm1_in.notes) */
static int32_t host_enc[HOST_NENC], host_enc_pos[HOST_NENC];   /* detents owed to the app; the position so far (the film's log) */
static int32_t fm1_enc_take(uint32_t e) { int32_t v = host_enc[e % HOST_NENC]; host_enc[e % HOST_NENC] = 0; return v; }
static uint64_t host_leds;                      /* bit id: LED id lit (0..13 buttons, 14..40 keys) */
static void fm1_irq_off(void) {}                 /* (the host's audio runs between the main loop's passes) */
static void fm1_irq_on(void) {}
static void fm1_led_key(uint32_t id, int on) { if (on) host_leds |= (uint64_t)1 << id; else host_leds &= ~((uint64_t)1 << id); }
static uint64_t host_glow;                      /* the dim layer (not in the film log) */
static void fm1_led_key_glow(uint32_t id, int on) { if (on) host_glow |= (uint64_t)1 << id; else host_glow &= ~((uint64_t)1 << id); }

/* the screen: 240 x 240 RGB565, as the ST7789 gets it (gfx.c sends the bytes swapped) */
static uint16_t fb[240 * 240];
static void lcd_sync(void) {}
static unsigned long long host_px;               /* the pixels sent to the panel (lcd_fill, lcd_blit): HOST_PX prints them */
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    host_px += (unsigned long long)w * h;
    for (j = y; j < y + h && j < 240u; j++)
        for (i = x; i < x + w && i < 240u; i++)
            fb[j * 240u + i] = c;
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    uint32_t i, j;
    host_px += (unsigned long long)w * h;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            if (x + i < 240u && y + j < 240u) {
                uint16_t c = px[j * w + i];
                fb[(y + j) * 240u + x + i] = (uint16_t)(c >> 8 | c << 8);
            }
}
#ifndef CV_MAX
#define CV_MAX (240u * 64u)
#endif
#include "gfx.c"

/* storage in RAM (lost at exit, unless HOST_FLASH names a file: read at the start, written at the end, so a build
 * can load what another one saved), store.h's sizes */
static uint8_t store_sliced;                    /* (as platform.c: a save while playing) */
static uint32_t store_gen;                      /* (as platform.c: +1 a save written) */
#include "store.h"
static uint8_t host_set[SECTOR_MAX + 4], host_blob[NBLOB][SECTOR_MAX + 4], host_slot[NSLOT][SLOT_MAX + 4];
static int host_load(uint8_t *a, uint32_t max, void *p, uint32_t n)   /* a[0] used, a[1..3] the length */
{
    if (!a[0] || n > max || (uint32_t)(a[1] | a[2] << 8 | a[3] << 16) != n) return -1;
    memcpy(p, a + 4, n);
    return 0;
}
static int host_save(uint8_t *a, uint32_t max, const void *p, uint32_t n, const char *what, uint32_t i)
{
    if (n > max) return -1;
    a[0] = 1; a[1] = (uint8_t)n; a[2] = (uint8_t)(n >> 8); a[3] = (uint8_t)(n >> 16);
    memcpy(a + 4, p, n);
    store_gen++;
    printf("%6u ms  %s %u saved (%u B)\n", fm1_ms, what, i, n);
    return 0;
}
static int settings_load(void *p, uint32_t n) { return host_load(host_set, SECTOR_MAX, p, n); }
static int settings_save(const void *p, uint32_t n) { return host_save(host_set, SECTOR_MAX, p, n, "settings", 0); }
static int blob_load(uint32_t i, void *p, uint32_t n) { return i < NBLOB ? host_load(host_blob[i], SECTOR_MAX, p, n) : -1; }
static int blob_save(uint32_t i, const void *p, uint32_t n) { return i < NBLOB ? host_save(host_blob[i], SECTOR_MAX, p, n, "blob", i) : -1; }
static int slot_load(uint32_t i, void *p, uint32_t n) { return i < NSLOT ? host_load(host_slot[i], SLOT_MAX, p, n) : -1; }
static int slot_save(uint32_t i, const void *p, uint32_t n) { return i < NSLOT ? host_save(host_slot[i], SLOT_MAX, p, n, "slot", i) : -1; }
static uint8_t host_blobs[NBLOB][NBLOB * 0x1000u + 4];   /* (blobs_*: a record over blobs i .. i + k - 1) */
static int blobs_load(uint32_t i, uint32_t k, void *p, uint32_t max, uint32_t *n)
{
    uint8_t *a;
    if (i + k > NBLOB || !host_blobs[i][0]) return -1;
    a = host_blobs[i];
    *n = (uint32_t)(a[1] | a[2] << 8 | a[3] << 16);
    return host_load(a, max < k * 0x1000u - 12u ? max : k * 0x1000u - 12u, p, *n);
}
static int blobs_save(uint32_t i, uint32_t k, const void *p, uint32_t n) { return i + k <= NBLOB ? host_save(host_blobs[i], k * 0x1000u - 12u, p, n, "blobs", i) : -1; }
/* store_raw_clear, plat_restart (platform.c): an area emptied; a restart (here: counted, the run goes on) */
static uint32_t host_restarts;
static int store_raw_clear(uint32_t kind, uint32_t i, uint32_t k)
{
    uint8_t *a;
    if (kind == STORE_SET && i == 0u && k == 1u) a = host_set;
    else if (kind == STORE_BLOB && i < NBLOB && k == 1u) a = host_blob[i];
    else if (kind == STORE_BLOBS && k && i + k <= NBLOB) a = host_blobs[i];
    else if (kind == STORE_SLOT && i < NSLOT && k == 1u) a = host_slot[i];
    else return -1;
    a[0] = 0;
    store_gen++;
    return 0;
}
static void plat_restart(void) { host_restarts++; }
/* store_raw_read (platform.c): an area's bytes as the flash holds them, made from the record kept here: [magic]
 * [length][crc32] then its bytes, 0xFF after it and in an area never saved (a backup over MIDI: backup.c) */
static int store_raw_read(uint32_t kind, uint32_t i, uint32_t k, uint32_t off, void *p, uint32_t n)
{
    const uint8_t *a;
    uint8_t *d = p;
    uint32_t cap, magic, len, c = 0xFFFFFFFFu, h[3], j, b;
    if (kind == STORE_SET && i == 0u && k == 1u) { a = host_set; cap = 0x1000u; magic = STORE_MAGIC; }
    else if (kind == STORE_BLOB && i < NBLOB && k == 1u) { a = host_blob[i]; cap = 0x1000u; magic = STORE_MAGIC; }
    else if (kind == STORE_BLOBS && k && i + k <= NBLOB) { a = host_blobs[i]; cap = k * 0x1000u; magic = BLOBS_MAGIC ^ STORE_MAGIC; }
    else if (kind == STORE_SLOT && i < NSLOT && k == 1u) { a = host_slot[i]; cap = SLOT_SECT * 0x1000u; magic = SLOT_MAGIC ^ STORE_MAGIC; }
    else return -1;
    if (off > cap || n > cap - off) return -1;
    len = a[0] ? (uint32_t)(a[1] | a[2] << 8 | a[3] << 16) : 0u;
    if (len > cap - 12u) len = 0u;
    for (j = 0; j < len; j++) {
        c ^= a[4 + j];
        for (b = 0; b < 8u; b++) c = c & 1u ? (c >> 1) ^ 0xEDB88320u : c >> 1;
    }
    h[0] = magic; h[1] = len; h[2] = ~c;
    for (j = 0; j < n; j++) {
        uint32_t at = off + j;
        d[j] = !a[0] ? 0xFFu : at < 12u ? (uint8_t)(h[at / 4u] >> (8u * (at % 4u))) : at < 12u + len ? a[4 + at - 12u] : 0xFFu;
    }
    return 0;
}
static void host_flash(int out)                 /* HOST_FLASH: the storage from / to that file */
{
    const char *path = getenv("HOST_FLASH");
    FILE *f;
    if (!path || !(f = fopen(path, out ? "wb" : "rb"))) return;
#define HOST_IO(a) (void)(out ? fwrite(a, 1, sizeof a, f) : fread(a, 1, sizeof a, f))
    HOST_IO(host_set); HOST_IO(host_blob); HOST_IO(host_slot); HOST_IO(host_blobs);
#undef HOST_IO
    fclose(f);
}

static uint8_t mq[64][4];                       /* status, data 1, data 2, source (1 USB, 2 TRS) */
static uint32_t mq_w, mq_r;
static int midi_get(uint8_t *st, uint8_t *d1, uint8_t *d2)
{
    int src;
    if (mq_r == mq_w) return 0;
    *st = mq[mq_r % 64u][0]; *d1 = mq[mq_r % 64u][1]; *d2 = mq[mq_r % 64u][2]; src = mq[mq_r % 64u][3] ? mq[mq_r % 64u][3] : 1;
    mq_r++;
    return src;
}
static void midi_send(uint32_t st, uint32_t d1, uint32_t d2) { printf("%6u ms  MIDI out %02X %u %u\n", fm1_ms, st, d1, d2); }

static void app_audio(int32_t *out, uint32_t n);
static void app_main(void);
/* the FM-1's second core (platform.c cpu2_*): here the job runs when it is waited for, so the split render runs as on the
 * device, in order (HOST_CPU2=0: one core; the sound must be the same bit for bit) */
static void (*host_c1_fn)(uint32_t);
static uint32_t host_c1_arg;
static int host_c1 = -1;
static int cpu2_run(void (*fn)(uint32_t), uint32_t a)
{
    if (host_c1 < 0) { const char *e = getenv("HOST_CPU2"); host_c1 = !e || *e != '0'; }
    if (!host_c1) return 0;
    host_c1_fn = fn; host_c1_arg = a;
    return 1;
}
static int cpu2_wait(void) { host_c1_fn(host_c1_arg); return 0; }
static const uint32_t *cpu_power(void) { static const uint32_t v[4] = {1260u, 1400u, 1u, 3200u}; return v; }
static uint32_t cpu_cores(void) { return host_c1 == 0 ? 1u : 2u; }
static uint32_t cpu_mhz(void) { return 360u; }
/* "T expect V NAME [A B C D]": the app's state NAME (with its arguments) must be V at T. The app answers (host_probe:
 * 0 known, -1 not a name it knows); a run with a wrong one exits 1 */
static int host_probe(const char *name, const int *a, int n, int *got);
/* (the FM-1) "T list E E ...": a play list, as a song will make it (song mode): each E an element, its patterns 1..32
 * joined by commas, then x and its times (x0: for ever), e.g. "list 1x2 1,2x2", and "stop" last for a list that
 * stops at its end; "T list" alone: none; "T song N E E ... [stop]": song N (1..8) instead, an element's mutes as
 * "m" and the channels after its times (1x4m1.5). host_list */
static int host_list(const char *spec);
static char host_lspec[64][256];
static int host_ln;
static char host_xname[4096][16];
static int host_xarg[4096][5], host_xn, host_fails;

/* the script: at t ms, keys down (bit k = key k, 0 = F3), a button edge, a MIDI message. A script file (the second
 * argument) replaces it, a line each: "T keys MASK" (hex or decimal), "T btn ID", "T midi ST D1 D2" (USB),
 * "T trs ST D1 D2" (the TRS jack), "T clock BPM N" (N MIDI clocks at BPM over USB, from T on; tclock: the
 * TRS jack), "T enc ID N" (encoder ID turned N detents, + = clockwise), "T btndown ID" / "T btnup ID" (a button held, let go), "T end" */
typedef struct { uint32_t t, keys; int btn; uint8_t st, d1, d2; int8_t enc, encn; uint8_t smk, sa; uint16_t sb; uint8_t src; } host_ev_t;
/* SMK-37 builds (BOARD_SMK37) also: "T vel V" (the velocity of the keys pressed from now), "T pad P V" (hardware pad
 * P hit at velocity V, V 0 = let go), "T fader F V" (0..127), "T wheel W RAW" (0 pitch, 1 mod; raw ADC 0..1023),
 * "T xkey K V" (keybed key K 0..36 at V, 0 = let go: the outer keys 0..4, 32..36); any build: "T shot" (the screen
 * at T -> OUT-T.ppm) */
enum { HS_NONE, HS_VEL, HS_PAD, HS_FADER, HS_WHEEL, HS_XKEY, HS_SHOT, HS_EXPECT, HS_BACKUP, HS_BK, HS_LIST };
static const host_ev_t SCRIPT0[] = {
    {200, 1u << 7, -1, 0, 0, 0, -1, 0},                         /* C4 */
    {700, 1u << 7 | 1u << 11 | 1u << 14, -1, 0, 0, 0, -1, 0},   /* + E4 G4: a chord */
    {1500, 0, -1, 0, 0, 0, -1, 0},
    {1700, 0, -1, 0x90, 81, 120, -1, 0, 0, 0, 0, 1},             /* MIDI in (USB): A5 */
    {2300, 0, -1, 0x80, 81, 0, -1, 0, 0, 0, 0, 1},
    {2500, 0, BTN_OCT_UP, 0, 0, 0, -1, 0},
    {2700, 1u << 2 | 1u << 9, -1, 0, 0, 0, -1, 0},              /* G4 + D5, an octave up */
    {3400, 0, -1, 0, 0, 0, -1, 0},
};
static const host_ev_t *script = SCRIPT0;
static uint32_t script_n = sizeof SCRIPT0 / sizeof SCRIPT0[0], end_ms = 6500, frame_fps;
static const uint32_t SHOT[] = {1000, 3000};

static void read_script(const char *path)
{
    static host_ev_t ev[65536];
    unsigned bpm = 0, nclk = 0;
    char line[256], what[16];
    FILE *f = fopen(path, "r");
    uint32_t n = 0, i;
    if (!f) { perror(path); exit(1); }
    while (fgets(line, sizeof line, f) && n < 65536u) {
        host_ev_t e = {0, 0, -1, 0, 0, 0, -1, 0, 0, 0, 0, 0};
        unsigned a = 0, b = 0, c = 0;
        int ea = 0, eb = 0;
        if (line[0] == '#' || sscanf(line, "%u %15s", &e.t, what) != 2) continue;
        if (!strcmp(what, "end")) { end_ms = e.t; continue; }
        if (!strcmp(what, "keys")) { sscanf(line, "%*u %*s %i", (int *)&e.keys); }
        else if (!strcmp(what, "btn")) { sscanf(line, "%*u %*s %d", &e.btn); }          /* a tap */
        else if (!strcmp(what, "btndown")) { sscanf(line, "%*u %*s %d", &e.btn); e.btn += 100; }   /* held ... */
        else if (!strcmp(what, "btnup")) { sscanf(line, "%*u %*s %d", &e.btn); e.btn += 200; }     /* ... let go */
        else if (!strcmp(what, "enc")) { sscanf(line, "%*u %*s %d %d", &ea, &eb); e.enc = (int8_t)ea; e.encn = (int8_t)eb; }
        else if (!strcmp(what, "vel")) { sscanf(line, "%*u %*s %u", &a); e.smk = HS_VEL; e.sb = (uint16_t)a; }
        else if (!strcmp(what, "pad")) { sscanf(line, "%*u %*s %u %u", &a, &b); e.smk = HS_PAD; e.sa = (uint8_t)a; e.sb = (uint16_t)b; }
        else if (!strcmp(what, "fader")) { sscanf(line, "%*u %*s %u %u", &a, &b); e.smk = HS_FADER; e.sa = (uint8_t)a; e.sb = (uint16_t)b; }
        else if (!strcmp(what, "wheel")) { sscanf(line, "%*u %*s %u %u", &a, &b); e.smk = HS_WHEEL; e.sa = (uint8_t)a; e.sb = (uint16_t)b; }
        else if (!strcmp(what, "xkey")) { sscanf(line, "%*u %*s %u %u", &a, &b); e.smk = HS_XKEY; e.sa = (uint8_t)a; e.sb = (uint16_t)b; }
        else if (!strcmp(what, "shot")) e.smk = HS_SHOT;   /* (any board: the screen now -> OUT-<ms>.ppm) */
        else if ((!strcmp(what, "list") || !strcmp(what, "song")) && host_ln < 64) {   /* (the FM-1: host_list) */
            const char *sp = strstr(line, what) + 4;
            while (*sp == ' ') sp++;
            snprintf(host_lspec[host_ln], sizeof host_lspec[0], "%s%s", what[0] == 's' ? "song " : "", sp);
            host_lspec[host_ln][strcspn(host_lspec[host_ln], "\r\n#")] = 0;
            e.smk = HS_LIST; e.sb = (uint16_t)host_ln++;
        }
        else if (!strcmp(what, "backup")) e.smk = HS_BACKUP;   /* (the FM-1: a backup over MIDI, checked: host_backup) */
        else if (!strncmp(what, "bk", 2) && strlen(what) < 12u) {   /* (the restore's steps: host_bk) */
            char w2[16] = "";
            int v1 = 0, v2 = 0;
            sscanf(line, "%*u %*s %15s %d", w2, &v2);
            if (!strcmp(w2, "bad")) v1 = 1; else v1 = atoi(w2);
            e.smk = HS_BK; e.sb = (uint16_t)host_xn; e.sa = 0;
            snprintf(host_xname[host_xn], sizeof host_xname[0], "%s", what);
            host_xarg[host_xn][0] = v1; host_xarg[host_xn][1] = v2;
            host_xn++;
        }
        else if (!strcmp(what, "expect") && host_xn < 4096) {   /* expect V NAME [A B C D] */
            int *x = host_xarg[host_xn], k;
            char nm[16] = "";
            k = sscanf(line, "%*u %*s %i %15s %i %i %i %i", &x[0], nm, &x[1], &x[2], &x[3], &x[4]);
            if (k < 2) continue;
            memcpy(host_xname[host_xn], nm, 16);
            e.smk = HS_EXPECT; e.sb = (uint16_t)host_xn; e.sa = (uint8_t)(k - 2);
            host_xn++;
        }
        else if (!strcmp(what, "midi") || !strcmp(what, "trs")) {
            sscanf(line, "%*u %*s %i %u %u", (int *)&a, &b, &c);
            e.st = (uint8_t)a; e.d1 = (uint8_t)b; e.d2 = (uint8_t)c; e.src = what[0] == 't' ? 2 : 1;
        } else if (!strcmp(what, "clock") || !strcmp(what, "tclock")) {   /* 24 a quarter: one every 2500 / BPM ms (tclock: TRS) */
            uint32_t k;
            sscanf(line, "%*u %*s %u %u", &bpm, &nclk);
            for (k = 0; k < nclk && n < 65536u && bpm; k++) {
                host_ev_t c0 = {e.t + k * 2500u / bpm, 0, -1, 0xF8, 0, 0, -1, 0, 0, 0, 0, what[0] == 't' ? 2 : 1};
                ev[n++] = c0;
            }
            continue;
        }
        else continue;
        ev[n++] = e;
    }
    if (!feof(f)) fprintf(stderr, "%s: more than 65536 events, the rest (and the end line) ignored\n", path);
    fclose(f);
    for (i = 1; i < n; i++) {                   /* in time order, stable (a clock line adds its own events later on) */
        host_ev_t x = ev[i];
        uint32_t j = i;
        while (j && ev[j - 1u].t > x.t) { ev[j] = ev[j - 1u]; j--; }
        ev[j] = x;
    }
    script = ev;
    script_n = n;
}

static const char *host_out = "build/host/dinghy";
static int16_t *wav;
static uint32_t wav_n;

static void write_ppm_as(const char *name)
{
    FILE *f;
    uint32_t i;
    if (!(f = fopen(name, "wb"))) { perror(name); exit(1); }
    fprintf(f, "P6 240 240 255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = fb[i];
        fputc((c >> 11) * 255 / 31, f);
        fputc((c >> 5 & 63) * 255 / 63, f);
        fputc((c & 31) * 255 / 31, f);
    }
    fclose(f);
}
#if !BOARD_SMK37
/* "T backup": the computer's side of a backup over MIDI (backup.c), with every check: INFO, each record pulled a chunk at
 * a time and compared with what was saved here, the refusals, a save seen in gen, DONE; and every area saved here must be
 * in the record table (a new kind of save not in the backup fails here) */
static uint32_t app_sysex(const uint8_t *m, uint32_t n, uint8_t *out, uint32_t max);
static int bk_area(uint32_t id, uint32_t *kind, uint32_t *i, uint32_t *k);
static uint32_t hb_rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t host_ask(uint32_t cmd, const uint8_t *body, uint32_t n, uint8_t *a)   /* a: the ask, then the answer (as
                                                 * on the FM-1: ota_dec); the answer's body length, 0 if none or bad */
{
    uint32_t s = 0, i, r, len;
    a[0] = 0; a[1] = 0x59; a[2] = (uint8_t)cmd; a[3] = (uint8_t)n; a[4] = (uint8_t)(n >> 8); a[5] = 0;
    for (i = 0; i < n; i++) { a[6 + i] = body[i]; s += body[i]; }
    a[6 + n] = (uint8_t)~s;
    if (!(r = app_sysex(a, 7u + n, a, 640u))) return 0;
    len = (uint32_t)a[3] | (uint32_t)a[4] << 8 | (uint32_t)a[5] << 16;
    for (s = 0, i = 0; i < len && 6u + i < r; i++) s += a[6 + i];
    if (r < 9u || a[0] || a[1] != 0x59 || a[2] != cmd || len + 7u != r || (uint8_t)~s != a[r - 1u] || a[6] != 'D' || a[7] != 'B')
        { printf("backup: cmd %02X: a bad answer\n", cmd); return 0; }
    return len;
}
static int hb_used(uint32_t kind, uint32_t i)
{
    return kind == STORE_SET ? host_set[0] : kind == STORE_BLOB ? host_blob[i][0] : kind == STORE_BLOBS ? host_blobs[i][0] : host_slot[i][0];
}
static const uint8_t *hb_rec(uint32_t kind, uint32_t i)
{
    return kind == STORE_SET ? host_set : kind == STORE_BLOB ? host_blob[i] : kind == STORE_BLOBS ? host_blobs[i] : host_slot[i];
}
static uint8_t hb_bak[8][NBLOB * 0x1000u];
static uint32_t hb_len[8], hb_n;
static void bk_poll(void);
static void host_backup(void)
{
    static uint8_t a[640], rec[NBLOB * 0x1000u], info[640];
    uint8_t q[16];
    uint32_t n, cnt, chunk, gen, r, bad = 0, total = 0, kind, i, k, missing = 0, id, j, b;
    q[0] = 'D'; q[1] = 'B';
    n = host_ask(0x60, q, 2, a);
    if (n < 10u || a[8] != 2u) { printf("backup: INFO FAILED\n"); host_fails++; return; }
    memcpy(info, a, sizeof info);
    hb_n = a[15] < 8u ? a[15] : 8u;
    chunk = (uint32_t)a[9] | (uint32_t)a[10] << 8; gen = hb_rd32(a + 11); cnt = a[15];
    if (n != 10u + 16u * cnt || chunk == 0u || chunk > 256u) bad++;
    for (r = 0; r < cnt; r++) {
        const uint8_t *e = info + 16 + 16u * r;
        uint32_t cap = hb_rd32(e + 6), len = hb_rd32(e + 10), off, c = 0xFFFFFFFFu;
        id = e[0];
        if (id != r || bk_area(id, &kind, &i, &k)) { bad++; continue; }
        if (!hb_used(kind, i) != !len || (e[1] & 1u) != (len != 0u) || len > cap || len > sizeof rec) { printf("backup: %.4s: used %d, len %u\n", (const char *)e + 2, hb_used(kind, i), len); bad++; continue; }
        for (off = 0; off < len; off += chunk) {
            uint32_t m = len - off < chunk ? len - off : chunk;
            q[2] = (uint8_t)id; q[3] = (uint8_t)off; q[4] = (uint8_t)(off >> 8); q[5] = (uint8_t)(off >> 16); q[6] = (uint8_t)(off >> 24);
            q[7] = (uint8_t)m; q[8] = (uint8_t)(m >> 8);
            if (host_ask(0x61, q, 9, a) != 14u + m || a[8] != id || hb_rd32(a + 9) != off || a[15] != 0u || hb_rd32(a + 16) != gen) { bad++; break; }
            memcpy(rec + off, a + 20, m);
        }
        hb_len[r] = len; if (len) memcpy(hb_bak[r], rec, len);
        if (!len) continue;
        for (j = 12; j < len; j++) { c ^= rec[j]; for (b = 0; b < 8u; b++) c = c & 1u ? (c >> 1) ^ 0xEDB88320u : c >> 1; }
        if (hb_rd32(rec + 4) + 12u != len || ~c != hb_rd32(rec + 8) || memcmp(rec + 12, hb_rec(kind, i) + 4, len - 12u))
            { printf("backup: %.4s: the bytes differ from the save\n", (const char *)e + 2); bad++; }
        total += len;
    }
    for (kind = STORE_SET; kind <= STORE_SLOT; kind++)   /* every area saved here: in the table */
        for (i = 0; i < (kind == STORE_SET ? 1u : kind == STORE_SLOT ? NSLOT : NBLOB); i++) {
            uint32_t found = 0, kk, ii, kn;
            if (!hb_used(kind, i)) continue;
            for (id = 0; id < cnt; id++) if (!bk_area(id, &kk, &ii, &kn) && kk == kind && ii == i) found = 1;
            if (!found) { printf("backup: area %u %u saved, not in the backup\n", kind, i); missing++; }
        }
    q[2] = 99; q[3] = q[4] = q[5] = q[6] = 0; q[7] = 1; q[8] = 0;   /* the refusals: no such id, past the end, n 0 */
    if (host_ask(0x61, q, 9, a) != 14u || a[15] != 1u) bad++;
    q[2] = 0; q[3] = 0xFF; q[4] = 0x7F;
    if (host_ask(0x61, q, 9, a) != 14u || a[15] != 2u) bad++;
    q[3] = q[4] = 0; q[7] = 0;
    if (host_ask(0x61, q, 9, a) != 14u || a[15] != 4u) bad++;
    if (host_set[0]) {                          /* a save after INFO: gen says so */
        settings_save(host_set + 4, (uint32_t)(host_set[1] | host_set[2] << 8 | host_set[3] << 16));
        q[7] = 12; q[8] = 0;
        if (host_ask(0x61, q, 9, a) != 26u || hb_rd32(a + 16) == gen) bad++;
    }
    q[2] = 0;
    if (host_ask(0x62, q, 3, a) != 3u || a[8] != 0u) bad++;
    printf("%6u ms  backup: %u records, %u B, %u bad, %u saved areas not in it: %s\n", fm1_ms, cnt, total, bad, missing,
           bad || missing ? "FAIL" : "ok");
    if (bad || missing) host_fails++;
}
#endif
#if !BOARD_SMK37
/* the restore's computer side, a step a verb, so the script presses SEL / HOME and lets time pass between them:
 * "bkbegin S" (BEGIN with the last backup's list: status S), "bkwrite S" (one WRITE of its first record: status S),
 * "bksend" (every record and COMMIT: all 0, then a restart), "bksend bad" (record 2 sent with a byte changed: 7, then
 * nothing more, no restart), "bkcheck" (every area as the backup: the empty ones empty), "bkhas ID V" (that record's area
 * holds a valid record: V) */
static uint32_t hb_fmt(uint32_t r) { return hb_len[r] >= 16u ? hb_rd32(hb_bak[r] + 12) : 0u; }
static void host_bk(const char *verb, int v, int w)
{
    static uint8_t a[640];
    uint8_t q[16 + 16u * 8u];
    uint32_t r, ok = 1, n, kind, i, k, off;
    q[0] = 'D'; q[1] = 'B';
    if (!strcmp(verb, "bkbegin")) {
        q[2] = (uint8_t)hb_n;
        for (r = 0; r < hb_n; r++) {
            uint8_t *e = q + 3 + 16u * r;
            memset(e, 0, 16);
            e[0] = (uint8_t)r;
            memcpy(e + 4, &hb_len[r], 4);
            if (hb_len[r]) memcpy(e + 8, hb_bak[r] + 8, 4);
            n = hb_fmt(r); memcpy(e + 12, &n, 4);
        }
        n = host_ask(0x63, q, 3u + 16u * hb_n, a);
        ok = n == 4u && a[8] == (uint8_t)v;
    } else if (!strcmp(verb, "bkwrite") || !strcmp(verb, "bksend")) {
        int bad = !strcmp(verb, "bksend") && v == 1;
        for (r = 0; r < hb_n && ok; r++)
            for (off = 0; off < hb_len[r] && ok; off += 256u) {
                uint8_t d[16 + 256];
                uint32_t m = hb_len[r] - off < 256u ? hb_len[r] - off : 256u, last = off + m == hb_len[r];
                d[0] = 'D'; d[1] = 'B'; d[2] = (uint8_t)r; memcpy(d + 3, &off, 4); d[7] = (uint8_t)m; d[8] = (uint8_t)(m >> 8);
                memcpy(d + 9, hb_bak[r] + off, m);
                if (bad && r == 2u && off == 0u) d[9 + 20] ^= 0x55u;
                n = host_ask(0x65, d, 9u + m, a);
                if (!strcmp(verb, "bkwrite")) { ok = n == 11u && a[15] == (uint8_t)v; goto done; }
                if (bad && r == 2u && last) { ok = n == 11u && a[15] == 7u && a[16] == 4u; goto done; }
                if (n != 11u || a[15] != 0u) { printf("bksend: record %u at %u: status %u\n", r, off, n == 11u ? a[15] : 255u); ok = 0; }
            }
        if (ok && !bad) {
            uint32_t before = host_restarts;
            n = host_ask(0x66, q, 2, a);
            ok = n == 3u && a[8] == 0u;
            if (ok) { uint32_t t; for (t = 0; t < 1000u && host_restarts == before; t++) { fm1_ms++; bk_poll(); } ok = host_restarts == before + 1u; }
        }
    } else if (!strcmp(verb, "bkcheck")) {
        for (r = 0; r < hb_n; r++) {
            uint8_t raw[NBLOB * 0x1000u];
            bk_area(r, &kind, &i, &k);
            if (!hb_len[r]) { if (hb_used(kind, i)) { printf("bkcheck: record %u not emptied\n", r); ok = 0; } continue; }
            if (store_raw_read(kind, i, k, 0, raw, hb_len[r]) || memcmp(raw, hb_bak[r], hb_len[r])) { printf("bkcheck: record %u differs\n", r); ok = 0; }
        }
    } else if (!strcmp(verb, "bkhas")) {
        bk_area((uint32_t)v, &kind, &i, &k);
        ok = !!hb_used(kind, i) == !!w;
    }
done:
    printf("%6u ms  %s %d: %s\n", fm1_ms, verb, v, ok ? "ok" : "FAIL");
    if (!ok) host_fails++;
}
#endif
static void write_ppm(uint32_t t)
{
    char name[512];
    snprintf(name, sizeof name, "%s-%u.ppm", host_out, t);
    write_ppm_as(name);
    printf("%6u ms  screen -> %s\n", t, name);
}

static void write_wav(void)
{
    char name[512];
    FILE *f;
    uint32_t bytes = wav_n * 4u, v[] = {16, 0x00020001u, FS, FS * 4u, 0x00100004u};
    snprintf(name, sizeof name, "%s.wav", host_out);
    if (!(f = fopen(name, "wb"))) { perror(name); exit(1); }
    fwrite("RIFF", 1, 4, f); bytes += 36; fwrite(&bytes, 4, 1, f); bytes -= 36;
    fwrite("WAVEfmt ", 1, 8, f); fwrite(v, 4, 5, f);
    fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f);
    fwrite(wav, 4, wav_n, f);
    fclose(f);
    printf("sound  -> %s (%u frames)\n", name, wav_n);
}

/* DINGHY_PERF=1: the instructions the renders take, per sample (Linux perf counter; the chip runs other code, but
 * sloopDX's engines sit at ~1000-1500 here and fit the ISR, so this is the yardstick); on any computer, their time as a
 * share of the sound's (the same script before and after a change: faster or not) */
static long perf_fd = -1;
static uint64_t perf_insns, perf_frames, perf_ns, perf_blocks;
static int perf_on;
static uint64_t perf_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec; }
static void perf_open(void)
{
#ifdef __linux__
    struct perf_event_attr a;
#endif
    perf_on = getenv("DINGHY_PERF") != NULL;
#ifdef __linux__
    if (!perf_on) return;
    memset(&a, 0, sizeof a);
    a.type = PERF_TYPE_HARDWARE; a.size = sizeof a; a.config = PERF_COUNT_HW_INSTRUCTIONS;
    a.exclude_kernel = 1; a.exclude_hv = 1; a.disabled = 1;
    perf_fd = syscall(SYS_perf_event_open, &a, 0, -1, -1, 0);
#endif
}
static void perf_report(void)
{
    if (perf_on && perf_blocks)                 /* (a render: 256 frames, 5805 us of sound) */
        printf("perf   %.2f us a render, %.3f %% of real time (this computer)\n", (double)perf_ns / 1e3 / (double)perf_blocks,
               (double)perf_ns / 1e3 / (double)perf_blocks * 100.0 / (HALF_FRAMES * 1e6 / FS));
    if (perf_fd >= 0 && perf_frames)
        printf("perf   %llu instructions / sample over %llu frames (sloopDX engines: ~1000-1500)\n",
               (unsigned long long)(perf_insns / perf_frames), (unsigned long long)perf_frames);
}

static void platform_poll(void)                 /* one call = one millisecond */
{
    static uint32_t step, shot, owed, frame;
    static int32_t blk[2u * HALF_FRAMES];
    fm1_ms++;
    if (fm1_ms % 1000u == 0u && getenv("HOST_PX"))  /* the pixels sent to the panel in the last second */
        { static unsigned long long last; printf("%6u ms  px %llu\n", fm1_ms, host_px - last); last = host_px; }
#if BOARD_SMK37
    fm1_in.frames++;                            /* (the SMK scans ~625 frames a second; enough for "settled") */
#endif
    while (step < script_n && script[step].t <= fm1_ms) {
        if (script[step].smk == HS_EXPECT) {
            const int *x = host_xarg[script[step].sb];
            int got = 0, rc = host_probe(host_xname[script[step].sb], x + 1, script[step].sa, &got);
            int ok = rc == 0 && got == x[0];
            printf("%6u ms  expect %s", fm1_ms, host_xname[script[step].sb]);
            for (rc = 0; rc < script[step].sa; rc++) printf(" %d", x[1 + rc]);
            printf(" = %d: %s%d\n", x[0], ok ? "ok, " : "FAIL, got ", got);
            if (!ok) host_fails++;
        } else if (script[step].smk == HS_SHOT) {
            write_ppm(fm1_ms);
        } else if (script[step].smk == HS_BACKUP) {
#if !BOARD_SMK37
            host_backup();
#endif
        } else if (script[step].smk == HS_LIST) {
#if !BOARD_SMK37
            if (host_list(host_lspec[script[step].sb])) { printf("%6u ms  list %s: FAIL, not a list\n", fm1_ms, host_lspec[script[step].sb]); host_fails++; }
#endif
        } else if (script[step].smk == HS_BK) {
#if !BOARD_SMK37
            host_bk(host_xname[script[step].sb], host_xarg[script[step].sb][0], host_xarg[script[step].sb][1]);
#endif
        } else if (script[step].smk) {
#if BOARD_SMK37
            static uint32_t vel = 100;
            const host_ev_t *e = &script[step];
            uint32_t k;
            switch (e->smk) {
            case HS_VEL: vel = e->sb ? e->sb : 1u; for (k = 0; k < FM1_NKEY; k++) fm1_in.key_vel[k] = (uint8_t)vel; break;
            case HS_PAD: host_qput(0, (int32_t)((e->sa & 15u) << 8 | (e->sb & 0x7Fu))); break;
            case HS_FADER: fm1_in.fader[e->sa & 3u] = (uint8_t)(e->sb > 127u ? 127u : e->sb); break;
            case HS_WHEEL: fm1_in.wheel[e->sa & 1u] = e->sb; break;
            case HS_XKEY: if (e->sb) fm1_in.key_vel[e->sa % FM1_NKEY] = (uint8_t)e->sb; host_qput(1, (int32_t)((e->sa % FM1_NKEY) << 8 | (e->sb & 0x7Fu))); break;
            }
#else
            fprintf(stderr, "script: an SMK-37 event in an FM-1 build (BOARD_SMK37=0), ignored\n");
#endif
        } else if (script[step].st) {
            mq[mq_w % 64u][0] = script[step].st; mq[mq_w % 64u][1] = script[step].d1; mq[mq_w % 64u][2] = script[step].d2;
            mq[mq_w % 64u][3] = script[step].src;
            mq_w++;
            if (script[step].st == 0xF8 || script[step].st == 0xFA || script[step].st == 0xFB || script[step].st == 0xFC)
                { rt_t[rt_w % RT_N] = fm1_ticks(); rt_b[rt_w % RT_N] = (uint8_t)(script[step].src == 2 ? script[step].st & 0x7F : script[step].st); rt_w++; }
        } else if (script[step].btn >= 200) {
            host_rel |= 1u << (script[step].btn - 200);
            fm1_in.buttons &= ~(1u << (script[step].btn - 200));
        } else if (script[step].btn >= 100) {
            host_edges |= 1u << (script[step].btn - 100);
            fm1_in.buttons |= 1u << (script[step].btn - 100);
        } else if (script[step].btn >= 0) {
            host_edges |= 1u << script[step].btn;
            host_rel_next |= 1u << script[step].btn;
        }
        else if (script[step].enc >= 0)
            host_enc[script[step].enc % HOST_NENC] += script[step].encn, host_enc_pos[script[step].enc % HOST_NENC] += script[step].encn;
        else
            fm1_in.notes = script[step].keys;
            KEY_STAMP(fm1_in.notes, fm1_ticks());
        step++;
    }
    owed += FS;                                 /* the frames this millisecond is worth, in blocks as the ISR renders */
    while (owed >= 1000u * HALF_FRAMES) {
        uint32_t i;
        owed -= 1000u * HALF_FRAMES;
        memset(blk, 0, sizeof blk);
#ifdef __linux__
        if (perf_fd >= 0) { ioctl(perf_fd, PERF_EVENT_IOC_RESET, 0); ioctl(perf_fd, PERF_EVENT_IOC_ENABLE, 0); }
#endif
        if (perf_on) {
            uint64_t t0 = perf_now();
            app_audio(blk, HALF_FRAMES);
            perf_ns += perf_now() - t0;
            perf_blocks++;
        } else {
            app_audio(blk, HALF_FRAMES);
        }
#ifdef __linux__
        if (perf_fd >= 0) {
            long long c = 0;
            ioctl(perf_fd, PERF_EVENT_IOC_DISABLE, 0);
            if (read(perf_fd, &c, sizeof c) == sizeof c && fm1_ms > 1000u) { perf_insns += (uint64_t)c; perf_frames += HALF_FRAMES; }
        }
#endif
        wav = realloc(wav, (wav_n + HALF_FRAMES) * 4u);
        for (i = 0; i < 2u * HALF_FRAMES; i++) {
            int32_t v = APP_AUDIO_Q23 ? audio_q15(blk[i]) : blk[i];   /* (USB audio at the MASTER knob all the way up) */
            wav[2u * wav_n + i] = (int16_t)(v > 32767 ? 32767 : v < -32767 ? -32767 : v);
        }
        wav_n += HALF_FRAMES;
    }
    if (frame_fps) {                            /* a film: a frame every 1/fps s, as the screen is then, and a log line:
                                                   keys held, key LEDs, button LEDs, the 7 encoder positions */
        if ((uint64_t)frame * 1000u <= (uint64_t)fm1_ms * frame_fps) {
            static FILE *log;
            char name[512];
            uint32_t e;
            snprintf(name, sizeof name, "%s-%05u.ppm", host_out, frame++);
            write_ppm_as(name);
            if (!log) { snprintf(name, sizeof name, "%s-log.txt", host_out); log = fopen(name, "w"); }
            if (log) {
                fprintf(log, "%u %u %u %u", fm1_ms, fm1_in.notes, (uint32_t)(host_leds >> 14), (uint32_t)(host_leds & 0x3FFFu));
                for (e = 0; e < (uint32_t)HOST_NENC; e++) fprintf(log, " %d", host_enc_pos[e]);
                fprintf(log, "\n");
                fflush(log);
            }
        }
    } else if (shot < sizeof SHOT / sizeof SHOT[0] && fm1_ms == SHOT[shot])
        write_ppm(SHOT[shot++]);
    if (fm1_ms >= end_ms) {
        write_wav();
        host_flash(1);
        perf_report();
        if (host_fails) printf("%d expectation(s) FAILED\n", host_fails);
        exit(host_fails ? 1 : 0);
    }
}

int main(int argc, char **argv)
{
    if (argc > 1) host_out = argv[1];
    if (argc > 2) read_script(argv[2]);
    if (argc > 3) frame_fps = (uint32_t)atoi(argv[3]);
    perf_open();
    host_flash(0);
    app_main();
    return 0;
}
