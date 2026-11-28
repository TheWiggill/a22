/* The chord loop's test harness, shared by tests/loop.c and tests/feel.c: the core run in time, what went out
 * over MIDI with its time, the voices held, a fresh unit, the lane and a tape's blob, the screen's pixels. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"

static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static uint32_t ms;
static void go(int msec)
{
    static int32_t out[512];
    int blocks = msec * 441 / 2560 + 1, i;
    for (i = 0; i < blocks; i++) {
        h1_render(out, 256);
        if (i % 3 == 0)
            h1_frame(ms += 17);
    }
}
static void tap(int b) { h1_button(b, 1); go(40); h1_button(b, 0); go(40); }

/* ---- what went out, with its time ---- */
static uint8_t mo[8192][3];
static uint32_t mo_ms[8192];
static int nmo;
static void mo_fn(uint8_t s, uint8_t a, uint8_t b)
{
    if (s >= 0xF8) return;                       /* (the clock) */
    if (nmo < 8192) {
        mo[nmo][0] = s; mo[nmo][1] = a; mo[nmo][2] = b;
        mo_ms[nmo] = ms;
        nmo++;
    }
}
static int mo_n(uint8_t s, int d1)               /* (d1 < 0: any) */
{
    int i, n = 0;
    for (i = 0; i < nmo; i++)
        if (mo[i][0] == s && (d1 < 0 || mo[i][1] == d1) && ((s & 0xF0) != 0x90 || mo[i][2]))
            n++;
    return n;
}
static int exact(void)                           /* every channel's every note: as many offs as ons */
{
    static int open[16][128];
    int i, c, k;
    memset(open, 0, sizeof open);
    for (i = 0; i < nmo; i++) {
        int t = mo[i][0] & 0xF0, ch = mo[i][0] & 15, n = mo[i][1] & 127;
        if (t == 0x90 && mo[i][2]) open[ch][n]++;
        else if (t == 0x80 || t == 0x90) open[ch][n]--;
    }
    for (c = 0; c < 16; c++)
        for (k = 0; k < 128; k++)
            if (open[c][k]) {
                printf("  channel %d note %d: %+d ons over offs\n", c + 1, k, open[c][k]);
                return 0;
            }
    return 1;
}
static int gated(void)                           /* voices held open */
{
    int v, n = 0;
    for (v = 0; v < NVOICE; v++)
        n += voices[v].stage && voices[v].gate;
    return n;
}
static SeqInfo seq(void) { SeqInfo si; eng_seq_info(&si); return si; }
static void fresh(void)
{
    int k;
    for (k = 0; k < H1_NKEYS; k++)
        h1_key(k, 0);
    h1_init(44100);
    h1_two_cores(0, 0);
    ms = 0;
    nmo = 0;
    h1_midi_out(mo_fn);
    st.glo[0] = 240;                             /* (a 4/4 bar: 1 s) */
    st.keys[0] = 0;                              /* GLO: C major */
    st.keys[1] = 1;
    go(100);
    nmo = 0;
}
static void lane(int bar, int field, int value) { eng_post_lane(bar, field, value); go(10); }
#define NONE 31

/* ---- a tape's blob, built ---- */
#define C_MAJ 0x90                               /* key_byte(0, 1) */
static uint8_t bl[12 + 8 * 2048];
static int nbl;
static void b_ev(int tick, int d1, int kind, int d2, int key, int trk, int part)
{
    uint8_t *e = bl + 12 + 8 * nbl++;
    memset(e, 0, 8);
    e[0] = (uint8_t)tick; e[1] = (uint8_t)(tick >> 8); e[2] = (uint8_t)d1; e[3] = (uint8_t)kind;
    e[4] = (uint8_t)trk; e[5] = (uint8_t)part; e[6] = (uint8_t)d2; e[7] = (uint8_t)key;
}
static int b_load(void)                          /* the events in bl, in tick order, as a 4-bar 4/4 tape */
{
    memset(bl, 0, 12);
    bl[0] = 0x41; bl[1] = 0x32; bl[2] = 0x32; bl[3] = 0x54;   /* "A22T" */
    bl[4] = 1; bl[5] = 1;
    bl[6] = (uint8_t)nbl; bl[7] = (uint8_t)(nbl >> 8);
    bl[8] = 0x00; bl[9] = 0x06;                  /* 1536 ticks */
    return h1_loop_load(bl, 12u + 8u * (uint32_t)nbl);
}
static int note_ev(int on, int *d1)              /* the saved tape's first note-on (or off): its note */
{
    uint32_t size = 0, i;
    const uint8_t *b = (const uint8_t *)h1_loop(&size);
    for (i = 0; 12u + 8u * (i + 1u) <= size; i++)
        if ((b[12 + 8 * i + 3] & 7) == (on ? 1 : 0)) { *d1 = b[12 + 8 * i + 2]; return 1; }
    return 0;
}
#define TAIL 15360

/* ---- the loop's notes ---- */
static int ons_of(int ch, uint8_t *out)          /* channel CH's note-ons, in order (out: room for 64) */
{
    int i, n = 0;
    for (i = 0; i < nmo; i++)
        if (mo[i][0] == (uint8_t)(0x90 | (ch - 1)) && mo[i][2] && n < 64) out[n++] = mo[i][1];
    return n;
}
static int open_before(int ch, int note)         /* notes open on CH when NOTE first goes on there (-1: never) */
{
    int i, k, n = 0, open[128];
    memset(open, 0, sizeof open);
    for (i = 0; i < nmo; i++) {
        int t = mo[i][0] & 0xF0, d = mo[i][1];
        if ((mo[i][0] & 15) != ch - 1) continue;
        if (t == 0x90 && mo[i][2]) {
            if (d == note) {
                for (k = 0; k < 128; k++) n += open[k] > 0;
                return n;
            }
            open[d]++;
        } else if (t == 0x80 || t == 0x90) open[d]--;
    }
    return -1;
}
static int open_n(int ch)                        /* notes open on CH now (-1: an off with no on) */
{
    int i, k, n = 0, open[128];
    memset(open, 0, sizeof open);
    for (i = 0; i < nmo; i++) {
        int t = mo[i][0] & 0xF0, d = mo[i][1];
        if ((mo[i][0] & 15) != ch - 1) continue;
        if (t == 0x90 && mo[i][2]) open[d]++;
        else if (t == 0x80 || t == 0x90) open[d]--;
    }
    for (k = 0; k < 128; k++) {
        if (open[k] < 0) return -1;
        n += open[k] > 0;
    }
    return n;
}
static int on_ms(int ch, int note, int nth)      /* when NOTE went on CH the NTH time (from 0), -1 never */
{
    int i;
    for (i = 0; i < nmo; i++)
        if (mo[i][0] == (uint8_t)(0x90 | (ch - 1)) && mo[i][1] == note && mo[i][2] && nth-- == 0) return (int)mo_ms[i];
    return -1;
}
static int voices_on(int trk, int note)          /* voices held on TRK at NOTE (< 0: any) */
{
    int v, n = 0;
    for (v = 0; v < NVOICE; v++)
        n += voices[v].stage && voices[v].gate && voices[v].trk == trk && (note < 0 || voices[v].note == note);
    return n;
}
static void chords4(void)                        /* CHORD pads 1, 4, 2, 3 on bars 1 to 4: C, F, G, A MIN */
{
    fresh();
    lane(0, 3, 0); lane(1, 3, 3); lane(2, 3, 1); lane(3, 3, 2);
    nmo = 0;
}
static int playing(void) { int s = seq().loop_state; return s == LOOP_PLAY || s == LOOP_DUB || s == LOOP_REC; }

static uint32_t drawn(int x, int y, int w, int h)      /* the pixels there, as one number */
{
    int i, j;
    uint32_t sum = 2166136261u;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++) sum = (sum ^ (uint32_t)h1_framebuffer()[j * H1_W + i]) * 16777619u;
    return sum;
}
static int gold(int x, int y, int w, int h)      /* pixels there inked in gold (a pixel: its colour << 5 | ink) */
{
    int i, j, n = 0;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++) {
            uint8_t p = h1_framebuffer()[j * H1_W + i];
            n += (p >> 5) == GC_GOLD && (p & 31);
        }
    return n;
}
static int col_is(int enc, const char *name, const char *text)
{
    const char *n = "", *t = "";
    h1_control(enc, 0, 0, &n, &t);
    return !strcmp(n, name) && (!text || !strcmp(t, text));
}

static void hold(int b) { h1_button(b, 1); go(700); h1_button(b, 0); go(60); }
static int inked(int x, int y, int w, int h)
{
    int i, j, n = 0;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++) n += h1_framebuffer()[j * H1_W + i] != 0;
    return n;
}
