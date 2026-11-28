/* The chord loop: the lane's CHORD field played by the tape, chords and bass on their own tracks and channels, and
 * MIDI-only tracks. On the core alone. Run by tests/run_tests.sh.
 *
 *   empty_tape   a tape with only lane entries has a length, plays and comes round, saves and loads, and overdubs
 *   chord_field  the lane's CHORD (a pad, REST, none): set, inherited, saved, loaded, refused when full; the degree
 *                a chord gives its bar, which KEY-on tracks follow, a DEG on the bar winning
 *   loop_plays   the chords and the bass on their tracks and channels, a bar each, every on with its off whatever ends
 *                or moves the tape; CHORDS and BASS tracks and OFF, mute, a drum engine, MONO, VOICING, a live key on
 *                a pitch the loop holds; nothing of it recorded
 *   midi_only    MIX OUT's MIDI: the keys, the arpeggiator, STEP, the tape and the loop send on such a track and
 *                start no voice, the others sound; the column, the state, HOME's tag, MIDI ONLY: NO USB said once
 *   loop_page    CHORD LOOP: BAR and CHORD, EDIT + a chord key writes the bar and moves on; PLAY's CHORDS and BASS;
 *                the cells; TAPE LANE's chord mark; the key line names the chord sounding
 */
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

static void loop_plays(void)
{
    static const uint8_t CH1[12] = {48, 52, 55, 53, 57, 60, 55, 59, 62, 57, 60, 64}, CH2[4] = {36, 41, 43, 45};
    static const char *const WHAT[11] = {
        "STOP: every on has its off", "IN jumped to: every on has its off", "BARS down under bar 3's chord: every on has its off",
        "METER changed: every on has its off", "REV: every on has its off", "0.5X: every on has its off",
        "2X: every on has its off", "a project loaded: every on has its off", "a state loaded: every on has its off",
        "HOLD HOME: every on has its off", "swapped to STEP: every on has its off"};
    static uint8_t sb[4096], lb[256];
    uint8_t got[64];
    uint32_t sn, ln;
    const void *p;
    int n, t0, pc = -1, type = -1, i;
    ChUser u;

    chords4();
    CHECK(eng_loop_track(0) == 0 && eng_loop_track(1) == 1, "CHORDS on T1, BASS on T2, as a new unit has them");
    tap(H1_BTN_PLAY); go(1500);
    eng_pad_get(3, &u);
    CHECK(eng_loop_sounding(&pc, &type) && pc == 5 && type == u.type, "bar 2 sounds PAD 4, F");
    go(2250);
    n = ons_of(1, got);
    CHECK(n == 12 && !memcmp(got, CH1, 12), "channel 1: C, F, G and A MIN");
    n = ons_of(2, got);
    CHECK(n == 4 && !memcmp(got, CH2, 4), "channel 2: their roots, an octave down");
    t0 = on_ms(1, 48, 0);
    CHECK(t0 >= 0 && on_ms(1, 53, 0) - t0 > 940 && on_ms(1, 53, 0) - t0 < 1060 &&
          on_ms(1, 57, 1) - t0 > 2940 && on_ms(1, 57, 1) - t0 < 3060, "a bar each");
    CHECK(open_before(1, 53) == 0 && open_before(1, 59) == 1 && open_before(1, 64) == 2, "each chord's offs before the next");
    CHECK(open_before(2, 41) == 0 && open_before(2, 43) == 0 && open_before(2, 45) == 0, "and each bass note's");
    go(500);
    CHECK(mo_n(0x90, 48) == 2 && mo_n(0x91, 36) == 2, "round the loop, bar 1 strikes again");
    tap(H1_BTN_PLAY);
    CHECK(!eng_loop_sounding(&pc, &type), "stopped: nothing sounds");
    CHECK(exact() && gated() == 0, WHAT[0]);

    fresh();                                     /* a 1-bar loop, its one chord */
    st.seq[1] = 0;
    lane(0, 3, 0);
    nmo = 0;
    tap(H1_BTN_PLAY); go(3450); tap(H1_BTN_PLAY);
    CHECK(mo_n(0x90, 48) == 4 && exact(), "a 1-bar loop: its chord once a pass");

    fresh();                                     /* a chord from bar 2, REST on bar 4 */
    lane(1, 3, 0); lane(3, 3, 8);
    nmo = 0;
    tap(H1_BTN_PLAY); go(850);
    CHECK(ons_of(1, got) == 0 && ons_of(2, got) == 0, "bar 1, before the first chord: silent");
    go(1000);
    CHECK(ons_of(1, got) == 3 && ons_of(2, got) == 1, "bar 2: the chord");
    go(1300);
    CHECK(exact() && ons_of(1, got) == 3 && voices_on(0, -1) == 0 && voices_on(1, -1) == 0 && !eng_loop_sounding(&pc, &type),
          "REST on bar 4: the chord ends and nothing plays");
    tap(H1_BTN_PLAY);

    for (i = 0; i < 11; i++) {                   /* what ends or moves the tape under a chord */
        chords4();
        tap(H1_BTN_PLAY); go(i == 2 ? 2500 : 500);
        switch (i) {
        case 0: tap(H1_BTN_PLAY); break;
        case 1: st.tape[1] = 2; break;           /* (IN at bar 3: the playhead in bar 1 jumps there) */
        case 2: st.seq[1] = 1; break;            /* (2 bars, the playhead in bar 3) */
        case 3: st.seq[2] = 1; break;
        case 4: st.tape[0] = TAPE_SPD_REV; break;
        case 5: st.tape[0] = TAPE_SPD_HALF; break;
        case 6: st.tape[0] = TAPE_SPD_2X; break;
        case 7:
            p = h1_state(&sn); memcpy(sb, p, sn);
            p = h1_loop(&ln); memcpy(lb, p, ln);
            CHECK(h1_project_load(sb, sn, lb, ln) == 0, "the project loads");
            break;
        case 8: p = h1_state(&sn); memcpy(sb, p, sn); CHECK(h1_state_load(sb, sn) == 0, "the state loads"); break;
        case 9: h1_button(H1_BTN_HOME, 1); go(900); h1_button(H1_BTN_HOME, 0); break;
        default: st.seq[0] = SEQ_STEP; break;
        }
        go(1500);
        if (i != 10 && playing()) tap(H1_BTN_PLAY);
        go(100);
        CHECK(exact() && gated() == 0, WHAT[i]);
    }

    for (i = 0; i < 3; i++) {                    /* the chord's makings changed under it */
        static const char *const EDIT[3] = {"PAD 1 edited under it", "SET turned under it", "ROOT turned under it"};
        static const ChUser DMIN = {2, 1, 0, 3, {0, 3, 7, 0, 0, 0}};
        chords4();
        tap(H1_BTN_PLAY); go(500);
        if (i == 0) { st.pad[0] = DMIN; st.pad_mask = 1; }
        else if (i == 1) st.rsv[1] = 1;
        else st.keys[0] = 2;
        go(700);
        eng_pad_get(3, &u);
        CHECK(open_n(1) == u.n && open_n(2) == 1, EDIT[i]);
        tap(H1_BTN_PLAY);
        CHECK(exact(), EDIT[i]);
    }

    fresh();                                     /* PAD 1 on bar 1, the lane's ROOT G on bar 3 */
    lane(0, 3, 0); lane(2, 0, 7);
    nmo = 0;
    tap(H1_BTN_PLAY); go(2500);
    n = ons_of(1, got);
    CHECK(n == 6 && got[3] == 55 && got[4] == 59 && got[5] == 62 && mo_n(0x91, 43) == 1,
          "bar 3's ROOT G moves the chord from bar 1 to G");
    tap(H1_BTN_PLAY);
    CHECK(exact(), "and its offs");
    fresh();                                     /* GLO's ROOT turned under it waits for the next chord */
    lane(0, 3, 0);
    nmo = 0;
    tap(H1_BTN_PLAY); go(500);
    st.keys[0] = 7; go(2000);
    CHECK(ons_of(1, got) == 3 && got[0] == 48, "GLO's ROOT turned: the chord from bar 1 is not struck again");
    tap(H1_BTN_PLAY);
    CHECK(exact(), "and its offs");

    chords4(); st.spare[1] = 4;
    tap(H1_BTN_PLAY); go(1500); tap(H1_BTN_PLAY);
    CHECK(eng_loop_track(0) == -1 && ons_of(1, got) == 0 && ons_of(2, got) == 2 && exact(), "CHORDS OFF: the bass alone");
    chords4(); st.spare[2] = 3;
    tap(H1_BTN_PLAY); go(1500); tap(H1_BTN_PLAY);
    CHECK(eng_loop_track(1) == -1 && ons_of(2, got) == 0 && ons_of(1, got) == 6 && exact(), "BASS OFF: the chords alone");
    chords4(); st.spare[1] = 2;
    tap(H1_BTN_PLAY); go(1500); tap(H1_BTN_PLAY);
    CHECK(eng_loop_track(0) == 2 && ons_of(3, got) == 6 && ons_of(1, got) == 0 && exact(), "CHORDS on T3: channel 3");
    chords4(); st.spare[2] = 4;
    tap(H1_BTN_PLAY); go(1500); tap(H1_BTN_PLAY);
    CHECK(eng_loop_track(1) == 0 && ons_of(1, got) == 8 && mo_n(0x90, 36) == 1 && ons_of(2, got) == 0 && exact(),
          "both on T1: chord and bass on channel 1");

    chords4(); st.spare[2] = 4; st.chord[2] = 3;
    tap(H1_BTN_PLAY); go(500); tap(H1_BTN_PLAY);
    CHECK(mo_n(0x90, 36) == 1 && exact(), "both on T1, VOICING +BASS: the bass's pitch once");

    chords4(); st.trk[0].mute = 1;
    tap(H1_BTN_PLAY); go(1500);
    CHECK(ons_of(1, got) == 0 && voices_on(0, -1) == 0 && ons_of(2, got) == 2, "T1 muted: no chord, the bass plays on");
    tap(H1_BTN_PLAY);
    chords4(); st.trk[1].inst = INST_KIT; st.trk[1].algo = 0;
    tap(H1_BTN_PLAY); go(500);
    CHECK(mo_n(0x91, 36) == 1 && voices_on(1, -1) == 0 && voices_on(0, -1) == 3, "T2 on KIT: the bass over MIDI, no voice");
    tap(H1_BTN_PLAY);
    CHECK(exact(), "and its off");

    chords4(); eng_post(EV_INST, 7); go(20); nmo = 0;
    tap(H1_BTN_PLAY); go(500);
    CHECK(ons_of(1, got) == 1 && mo_n(0x90, 48) == 1 && voices_on(0, -1) == 1, "MONO on T1: the root alone");
    tap(H1_BTN_PLAY);
    chords4(); st.chord[2] = 1;
    tap(H1_BTN_PLAY); go(500);
    n = ons_of(1, got);
    CHECK(n == 3 && got[0] == 48 && got[1] == 55 && got[2] == 64, "VOICING OPEN: the chord voiced, 48 55 64");
    tap(H1_BTN_PLAY);

    {                                            /* the keys' last chord, which the screen shows, stays theirs */
        uint8_t was[CHORD_MAX], now[CHORD_MAX];
        int wn, wpc = -1, wty = -1;
        chords4();
        eng_post(EV_PAD_ON, 6); go(60); eng_post(EV_PAD_OFF, 6); go(60);
        wn = eng_chord_last(was);
        CHECK(eng_chord_pad(&wpc, &wty) && wn >= 3, "PAD 7 played by hand");
        tap(H1_BTN_PLAY); go(1500);
        n = eng_chord_last(now);
        CHECK(n == wn && !memcmp(now, was, (size_t)n) && eng_chord_pad(&pc, &type) && pc == wpc && type == wty,
              "under the loop's chords: still PAD 7's");
        tap(H1_BTN_PLAY);
    }

    chords4();                                   /* T1's tape cleared under it */
    tap(H1_BTN_PLAY); go(400);
    eng_post(EV_CLEAR, 1); go(60);
    CHECK(voices_on(0, -1) == 3 && eng_lane_get(1, 3) == 3, "CLEAR T1: the loop's chord sounds on, the lane kept");
    tap(H1_BTN_PLAY);

    chords4();                                   /* a key at G, which the loop holds on T1 */
    tap(H1_BTN_PLAY); go(400);
    h1_key(2, 1); go(100); h1_key(2, 0); go(100);
    CHECK(voices_on(0, 55) == 1, "the key let go: the loop's G sounds on");
    tap(H1_BTN_PLAY);

    chords4();                                   /* REC over the loop */
    tap(H1_BTN_PLAY); go(300);
    tap(H1_BTN_REC); h1_key(7, 1); go(150); h1_key(7, 0); go(100); tap(H1_BTN_REC);
    tap(H1_BTN_PLAY);
    (void)h1_loop(&ln);
    CHECK(ln == 12 + 8 * 6, "REC over the loop: the tape holds its four entries and the key's on and off, no chord");
}

/* ---- MIX OUT: a track that sends MIDI and stays silent ---- */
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
static void midi_only(void)
{
    uint32_t n, a;
    const uint8_t *s;
    fresh(); st.spare[0] = 1;                    /* T1 MIDI only */
    h1_key(7, 1); go(100);
    CHECK(mo_n(0x90, 60) == 1 && gated() == 0, "a key on T1: its MIDI, no voice");
    h1_key(7, 0); go(60);
    CHECK(exact(), "and its off");

    fresh(); st.spare[0] = 1; st.ip[st.inst].arp[0] = ARP_UP;
    h1_key(7, 1); h1_key(11, 1); go(600);
    CHECK(mo_n(0x90, -1) >= 3 && gated() == 0, "the arpeggiator on T1: its MIDI, no voice");
    h1_key(7, 0); h1_key(11, 0); go(300);
    st.ip[st.inst].arp[0] = ARP_OFF;

    fresh(); st.spare[0] = 1; st.seq[0] = SEQ_STEP;
    st.glo[0] = 40;                              /* (a step of 319 ms: it still sounds after the tap) */
    st.steps[0][0] = 61; st.step_trk[0][0] = 0;
    tap(H1_BTN_PLAY);
    CHECK(mo_n(0x90, 60) >= 1 && gated() == 0, "STEP on T1: its MIDI, no voice");
    tap(H1_BTN_PLAY);

    fresh(); st.spare[0] = 1; nbl = 0;           /* the tape: T1's note and T2's */
    b_ev(0, 60, 1, 100, C_MAJ, 0, PART(0, 0)); b_ev(0, 62, 1, 100, C_MAJ, 1, PART(1, 0));
    b_ev(300, 60, 0, 0, C_MAJ, 0, PART(0, 0)); b_ev(300, 62, 0, 0, C_MAJ, 1, PART(1, 0));
    CHECK(b_load() == 0, "a tape with a note on T1 and T2");
    tap(H1_BTN_PLAY); go(150);
    CHECK(mo_n(0x90, 60) == 1 && mo_n(0x91, 62) == 1 && voices_on(0, -1) == 0 && voices_on(1, 62) == 1,
          "the tape: T1 sends, T2 sounds and sends");
    tap(H1_BTN_PLAY);

    chords4(); st.spare[0] = 1;
    tap(H1_BTN_PLAY); go(500);
    CHECK(mo_n(0x90, -1) == 3 && voices_on(0, -1) == 0 && voices_on(1, 36) == 1, "the loop: T1's chord over MIDI, T2's bass sounds");
    tap(H1_BTN_PLAY);
    CHECK(exact(), "and their offs");

    fresh();                                     /* turned to MIDI while a key sounds */
    h1_key(7, 1); go(100);
    CHECK(gated() == 1, "a key sounds");
    st.spare[0] = 1; h1_key(7, 0); go(60);
    CHECK(gated() == 0 && exact(), "OUT turned to MIDI: it ends at its off");

    fresh();                                     /* MIX OUT */
    tap(H1_BTN_SEL);
    h1_encoder(H1_ENC_SELECT, -1); go(60);
    CHECK(col_is(H1_ENC_SELECT, "SUBPAGE", "6 MIX OUT") && col_is(H1_ENC_K1, "T1", "SOUND"), "MIX OUT: T1 SOUND");
    h1_encoder(H1_ENC_K1, 1); go(60);
    s = (const uint8_t *)h1_state(&n);
    CHECK(col_is(H1_ENC_K1, "T1", "MIDI") && st.spare[0] == 1 && (s[offsetof(H1State, spare)] & 1),
          "turned: T1 MIDI, saved in the state");
    h1_encoder(H1_ENC_K2, 1); go(60); h1_encoder(H1_ENC_K2, -1); go(60);
    CHECK(st.spare[0] == 1 && col_is(H1_ENC_K2, "T2", "SOUND"), "T2 there and back: SOUND");

    fresh();                                     /* nothing listening */
    tap(H1_BTN_HOME); go(100);
    a = drawn(150, 3, 76, 18);
    CHECK(gold(150, 3, 76, 18) == 0, "HOME: the tempo, not in gold");
    st.spare[0] = 1; go(100);
    CHECK(drawn(150, 3, 76, 18) != a && gold(150, 3, 76, 18) > 20, "HOME: MIDI in gold where the tempo was");
    (void)h1_proj_said();
    h1_midi_listening(0);
    h1_key(7, 1); go(60); h1_key(7, 0); go(60);
    CHECK(!strcmp(h1_toast_now(), "MIDI ONLY: NO USB") && !strcmp(h1_proj_said(), "MIDI ONLY: NO USB"),
          "a key with nothing listening: MIDI ONLY: NO USB, said");
    go(3000);
    h1_key(7, 1); go(60); h1_key(7, 0); go(60);
    CHECK(!h1_toast_now()[0] && !h1_proj_said()[0], "said once");
    tap(H1_BTN_SEL); h1_encoder(H1_ENC_SELECT, -1); go(60);
    h1_encoder(H1_ENC_K1, -1); go(60); h1_encoder(H1_ENC_K1, 1); go(60);
    h1_key(7, 1); go(60); h1_key(7, 0); go(60);
    CHECK(!strcmp(h1_toast_now(), "MIDI ONLY: NO USB"), "its OUT turned: said again");
    fresh(); st.spare[0] = 1; go(1500);          /* (a new start, nothing said, the last toast gone) */
    h1_midi_listening(1);
    h1_key(7, 1); go(60); h1_key(7, 0); go(60);
    CHECK(!h1_toast_now()[0], "listening: no toast");
    fresh(); go(1500);
    h1_midi_listening(0);
    h1_key(7, 1); go(60); h1_key(7, 0); go(60);
    CHECK(strcmp(h1_toast_now(), "MIDI ONLY: NO USB") != 0, "a SOUND track: no toast");
    h1_midi_listening(1);
}

/* ---- CHORD LOOP, PLAY's CHORDS and BASS, the lane's cells, the key line ---- */
static void hold(int b) { h1_button(b, 1); go(700); h1_button(b, 0); go(60); }
static int inked(int x, int y, int w, int h)
{
    int i, j, n = 0;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++) n += h1_framebuffer()[j * H1_W + i] != 0;
    return n;
}
static void loop_page(void)
{
    int hud, i, lit = 1;
    uint32_t a;
    fresh();
    hold(H1_BTN_ARP);
    CHECK(h1_page() == PG_CHORD, "ARP held: CHORDS");
    h1_encoder(H1_ENC_SELECT, 1); go(60);
    CHECK(col_is(H1_ENC_SELECT, "SUBPAGE", "2 LOOP") && col_is(H1_ENC_K1, "BAR", "1") && col_is(H1_ENC_K2, "CHORD", "-"),
          "CHORD LOOP: BAR 1, CHORD -");
    h1_encoder(H1_ENC_K2, 3); go(60);
    CHECK(col_is(H1_ENC_K2, "CHORD", "PAD 3") && eng_lane_get(0, 3) == 2, "K2: PAD 3 on bar 1");
    h1_encoder(H1_ENC_K2, 9); go(60);
    CHECK(col_is(H1_ENC_K2, "CHORD", "REST") && eng_lane_get(0, 3) == 8, "and REST past PAD 8");
    h1_encoder(H1_ENC_K2, -6); go(60);
    CHECK(eng_lane_get(0, 3) == 2, "back to PAD 3");
    h1_encoder(H1_ENC_K1, 1); go(60);
    CHECK(col_is(H1_ENC_K1, "BAR", "2") && col_is(H1_ENC_K2, "CHORD", "-"), "BAR 2: none yet");

    hud = st.hud; nmo = 0;
    h1_button(H1_BTN_EDIT, 1); go(30);
    h1_key(4, 1); go(100);
    CHECK(eng_lane_get(1, 3) == 2 && col_is(H1_ENC_K1, "BAR", "3") && mo_n(0x90, -1) >= 3,
          "EDIT + key 4 (pad 3): bar 2 gets PAD 3, BAR moves on to 3, and the pad sounds");
    h1_key(4, 0); go(100);
    h1_button(H1_BTN_EDIT, 0); go(100);
    CHECK(exact() && st.hud == hud && h1_volume_ring() == 0, "it ends, and EDIT let go does nothing else");
    h1_button(H1_BTN_EDIT, 1); go(30);
    h1_key(0, 1); go(60); h1_key(0, 0); go(60);
    h1_key(2, 1); go(60); h1_key(2, 0); go(60);
    h1_button(H1_BTN_EDIT, 0); go(60);
    CHECK(eng_lane_get(2, 3) == 0 && eng_lane_get(3, 3) == 1 && col_is(H1_ENC_K1, "BAR", "1"),
          "PAD 1 on bar 3, PAD 2 on bar 4, and round to bar 1");
    for (i = 0; i < 4; i++) lit &= inked(6 + i * 58, 50, 50, 54) > 60;
    CHECK(lit, "four cells with their chords");
    a = drawn(122, 50, 50, 54);
    lane(2, 3, 3); go(100);
    CHECK(drawn(122, 50, 50, 54) != a, "bar 3 from PAD 1 to PAD 4 (C MAJ to F MAJ): its cell's root redrawn");
    CHECK(inked(6, 112, 230, 54) < 400, "four bars: one row");

    h1_encoder(H1_ENC_SELECT, 1); go(60);
    CHECK(col_is(H1_ENC_SELECT, "SUBPAGE", "3 PLAY") && col_is(H1_ENC_K1, "VOICING", 0) && col_is(H1_ENC_K2, "STRUM", 0) &&
          col_is(H1_ENC_K3, "CHORDS", "T1") && col_is(H1_ENC_K4, "BASS", "T2"), "PLAY: VOICING, STRUM, CHORDS T1, BASS T2");
    h1_encoder(H1_ENC_K3, -1); go(60);
    CHECK(col_is(H1_ENC_K3, "CHORDS", "OFF") && st.spare[1] == 4, "K3 down: CHORDS OFF");
    h1_encoder(H1_ENC_K3, 3); go(60);
    CHECK(col_is(H1_ENC_K3, "CHORDS", "T3") && eng_loop_track(0) == 2, "and T3");
    h1_encoder(H1_ENC_K4, 2); go(60);
    CHECK(col_is(H1_ENC_K4, "BASS", "T4") && eng_loop_track(1) == 3, "BASS T4");
    h1_encoder(H1_ENC_K4, 1); go(60);
    CHECK(col_is(H1_ENC_K4, "BASS", "T4"), "T4 is the last");
    h1_encoder(H1_ENC_K4, -4); go(60);
    CHECK(col_is(H1_ENC_K4, "BASS", "OFF") && eng_loop_track(1) == -1, "BASS OFF");
    h1_encoder(H1_ENC_SELECT, 1); go(60);
    CHECK(col_is(H1_ENC_SELECT, "SUBPAGE", "1 PADS"), "and round to PADS");

    tap(H1_BTN_SEQ); h1_encoder(H1_ENC_SELECT, 1); go(60); h1_encoder(H1_ENC_SELECT, 1); go(200);
    CHECK(col_is(H1_ENC_SELECT, "SUBPAGE", "3 LANE"), "TAPE LANE");
    a = drawn(66, 112, 52, 6);
    lane(1, 3, NONE); go(200);
    CHECK(drawn(66, 112, 52, 6) != a, "TAPE LANE: bar 2's PAD 3 marked under its numeral");

    st.spare[1] = 0;
    tap(H1_BTN_PLAY); go(300);
    CHECK(!strncmp(ui_lane_head(), "A MIN . ", 8), "the key line names the chord sounding, A MIN, then its numeral");
    tap(H1_BTN_PLAY);

    for (i = 0; i < 2; i++) {                    /* a bar written while REC is armed, or while overdubbing */
        uint32_t ln;
        fresh();
        lane(0, 3, 0);
        hold(H1_BTN_ARP); h1_encoder(H1_ENC_SELECT, 1); go(60);
        h1_encoder(H1_ENC_K1, -1); go(60);
        CHECK(col_is(H1_ENC_K1, "BAR", "1"), "BAR 1");
        nmo = 0;
        if (i) { tap(H1_BTN_PLAY); go(200); }
        tap(H1_BTN_REC); go(60);
        h1_button(H1_BTN_EDIT, 1); go(30);
        h1_key(4, 1); go(200); h1_key(4, 0); go(100);
        h1_button(H1_BTN_EDIT, 0); go(60);
        CHECK(eng_lane_get(0, 3) == 2 && mo_n(0x90, -1) == (i ? 6 : 0),
              i ? "overdubbing: EDIT + key writes the bar, the loop plays it, no pad besides"
                : "armed: EDIT + key writes the bar, unheard");
        CHECK(seq().loop_state == (i ? LOOP_DUB : LOOP_ARMED), "and the take neither starts nor ends");
        if (i) tap(H1_BTN_REC);
        tap(H1_BTN_PLAY);
        (void)h1_loop(&ln);
        CHECK(ln == 12 + 8 && exact(), "the tape holds the lane entry, no pad notes");
    }
}

int main(void)
{
    empty_tape();
    chord_field();
    loop_plays();
    midi_only();
    loop_page();
    printf("loop: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
