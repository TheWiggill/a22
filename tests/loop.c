/* The chord loop: the lane's CHORD field played by the tape, chords and bass on their own tracks and channels, and
 * MIDI-only tracks. On the core alone. Run by tests/run_tests.sh.
 *
 *   empty_tape   a tape with only lane entries has a length, plays and comes round, saves and loads, and overdubs
 */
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

static void empty_tape(void)
{
    static uint8_t copy[256];
    const uint8_t *p;
    uint32_t n;
    int came_round = 0, past2 = 0, i;
    float last = 0.0f;
    fresh();
    lane(2, 0, 5);                               /* ROOT F on bar 3 only */
    p = (const uint8_t *)h1_loop(&n);
    CHECK(n == 20 && (p[6] | p[7] << 8) == 1, "the blob holds the one entry");
    tap(H1_BTN_PLAY);
    CHECK(seq().loop_state == LOOP_PLAY, "PLAY plays it");
    for (i = 0; i < 90; i++) {                   /* (4.5 s: a 4-bar tape at 240 is 4 s) */
        float pos = seq().loop_pos;
        if (pos > 0.55f) past2 = 1;
        if (pos < last - 0.5f) came_round = 1;
        last = pos;
        go(50);
    }
    CHECK(past2 && came_round, "past bar 3 and round to the start");
    tap(H1_BTN_PLAY);
    CHECK(seq().loop_state == LOOP_IDLE, "stopped");
    p = (const uint8_t *)h1_loop(&n);
    memcpy(copy, p, n);
    fresh();
    CHECK(h1_loop_load(copy, n) == 0 && eng_lane_get(2, 0) == 5, "saved and loaded: the entry is back");
    tap(H1_BTN_PLAY);
    CHECK(seq().loop_state == LOOP_PLAY, "and plays again");
    tap(H1_BTN_PLAY);
    tap(H1_BTN_REC);
    h1_key(7, 1); go(100); h1_key(7, 0); go(60);
    tap(H1_BTN_REC);
    p = (const uint8_t *)h1_loop(&n);
    CHECK((p[6] | p[7] << 8) == 3 && eng_lane_get(2, 0) == 5, "a take overdubs it: the note and the entry");
}

int main(void)
{
    empty_tape();
    printf("loop: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
