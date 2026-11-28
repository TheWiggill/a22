/* The chord loop: the lane's CHORD field played by the tape, chords and bass on their own tracks and channels, and
 * MIDI-only tracks. On the core alone. Run by tests/run_tests.sh.
 *
 *   empty_tape   a tape with only lane entries has a length, plays and comes round, saves and loads, and overdubs
 *   chord_field  the lane's CHORD (a pad, REST, none): set, inherited, saved, loaded, refused when full; the degree
 *                a chord gives its bar, which KEY-on tracks follow, a DEG on the bar winning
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

static void chord_field(void)
{
    static uint8_t copy[256];
    const uint8_t *p;
    uint32_t n, m;
    int f = 0, d1 = -1;
    fresh();
    lane(1, 3, 2);
    CHECK(eng_lane_get(1, 3) == 2 && eng_lane_get(1, 0) == -1 && eng_lane_get(0, 3) == -1, "bar 2: CHORD PAD 3, no ROOT");
    CHECK(eng_chord_at(3, &f) == 2 && f == 1, "bar 4 plays it, from bar 2");
    CHECK(eng_chord_at(0, &f) == -1 && f == -1, "bar 1: none");
    lane(1, 3, 8); CHECK(eng_lane_get(1, 3) == 8 && eng_chord_at(2, &f) == 8, "REST");
    lane(1, 3, NONE);
    h1_loop(&n); CHECK(n == 12 && eng_chord_at(3, &f) == -1, "none: the entry goes");
    lane(2, 3, 5);
    p = (const uint8_t *)h1_loop(&n); memcpy(copy, p, n);
    fresh(); CHECK(h1_loop_load(copy, n) == 0 && eng_lane_get(2, 3) == 5, "a CHORD-only entry is saved and loads");
    p = (const uint8_t *)h1_loop(&m); CHECK(m == n && !memcmp(p, copy, n), "saved again: the same bytes");

    fresh(); nbl = 0;                            /* a lane entry with a CHORD past REST: none, the entry kept */
    b_ev(TAIL + 384, 5, 4, 15 | 7 << 4, 0, 0, 10);
    CHECK(b_load() == 0 && eng_lane_get(1, 0) == 5 && eng_lane_get(1, 3) == -1, "part 10: CHORD none, ROOT kept");
    fresh(); nbl = 0;                            /* saved before this sprint: part 0 */
    b_ev(TAIL + 384, 5, 4, 15 | 7 << 4, 0, 0, 0);
    CHECK(b_load() == 0 && eng_lane_get(1, 3) == -1, "an older tape: no CHORD");
    p = (const uint8_t *)h1_loop(&n);
    CHECK(n == 20 && p[12 + 2] == 5 && p[12 + 5] == 0 && p[12 + 6] == bl[12 + 6], "saved again as it was: ROOT F, part 0");

    /* degrees: POP 1 is C G AMIN F DMIN EMIN FADD9 GSUS4, in C major */
    fresh();
    lane(1, 3, 3); CHECK(eng_deg_at(1) == 3 && eng_deg_at(2) == 3 && eng_deg_at(0) == 0, "PAD 4 (F): DEG IV, held on");
    lane(1, 2, 4); CHECK(eng_deg_at(1) == 4, "a DEG on the same bar wins");
    lane(1, 2, NONE);
    st.rsv[1] = 1; lane(1, 3, 7); CHECK(eng_deg_at(1) == 0, "POP 2's A#: off the scale, the degree as before");
    lane(1, 3, 8); CHECK(eng_deg_at(1) == 0, "REST: as before");
    st.rsv[1] = 0; lane(1, 3, 1); CHECK(eng_deg_at(1) == 4, "POP 1 PAD 2 (G): V");
    st.rsv[1] = 1; go(30); CHECK(eng_deg_at(1) == 2, "SET to POP 2 (E MIN7 there): III, with no lane change");
    st.pad[1].off = 9; st.pad[1].type = 1; st.pad[1].inv = 0; st.pad[1].n = 3;
    st.pad[1].iv[0] = 0; st.pad[1].iv[1] = 3; st.pad[1].iv[2] = 7; st.pad_mask = 2; go(30);
    CHECK(eng_deg_at(1) == 5, "the pad edited to A MIN: VI");
    st.keys[1] = 0; go(30); CHECK(eng_deg_at(1) == 0, "CHROM: no degree from a chord");

    fresh();                                     /* a KEY-on track follows a chord bar */
    nbl = 0;
    b_ev(384, 60, 1, 100, C_MAJ, 2, PART(0, 0)); b_ev(600, 60, 0, 0, C_MAJ, 2, PART(0, 0));
    CHECK(b_load() == 0, "a C4 on T3, bar 2");
    st.trk[2].rsv = 1;                           /* KEY on */
    lane(1, 3, 3);
    tap(H1_BTN_PLAY); go(1500); tap(H1_BTN_PLAY);
    CHECK(mo_n(0x92, 65) == 1 && mo_n(0x92, 60) == 0, "over bar 2's PAD 4 it plays F4");
    lane(1, 2, 4); nmo = 0;
    tap(H1_BTN_PLAY); go(1500); tap(H1_BTN_PLAY);
    CHECK(mo_n(0x92, 67) == 1, "with DEG V on that bar too: G4");
    fresh();                                     /* recorded over a chord bar: stored down, played back as played */
    st.trk[0].rsv = 1;
    lane(0, 3, 3);
    tap(H1_BTN_REC); h1_key(12, 1); go(200); h1_key(12, 0); go(60); tap(H1_BTN_REC);
    CHECK(note_ev(1, &d1) && d1 == 60, "F played over PAD 4 (IV) is stored as C");
    nmo = 0; tap(H1_BTN_PLAY); go(1000); tap(H1_BTN_PLAY);
    CHECK(mo_n(0x90, 65) == 1, "and plays back as F");

    fresh();                                     /* the lane full */
    nbl = 0;
    for (n = 0; n < 1024; n++) { b_ev((int)n, 40 + (int)(n % 40), 1, 100, C_MAJ, 0, PART(0, 0)); }
    for (n = 0; n < 1024; n++) { b_ev(1100 + (int)(n % 400), 40 + (int)(n % 40), 0, 0, C_MAJ, 0, PART(0, 0)); }
    CHECK(b_load() == 0, "a full tape loads");
    m = eng_loop_full();
    lane(1, 3, 0);
    p = (const uint8_t *)h1_loop(&n);
    CHECK(eng_lane_get(1, 3) == -1 && eng_loop_full() == m + 1 && (p[6] | p[7] << 8) == 2048, "full: CHORD refused, nothing lost");
}

int main(void)
{
    empty_tape();
    chord_field();
    printf("loop: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
