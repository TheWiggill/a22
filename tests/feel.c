/* The chord loop's feel: CHORDS' FEEL subpage, STYLE and HUMAN on the loop, HUMAN on pads, SUGGEST. On the core
 * alone. Run by tests/run_tests.sh.
 *
 *   feel_page    FEEL: STYLE, HUMAN and SUGGEST, kept in the saved state's spare bytes; its body drawn by the style
 *   golden       STYLE BLOCK at HUMAN 0 sends sprint 3's MIDI out, to the byte and the millisecond
 *   styles       PULSE strikes every eighth, UP rolls the chord up after the bass, OFFBEAT plays between the beats
 *                (7/8 too); in every style each off before the next on of its pitch, and every tape change ends it all
 *   human        HUMAN: the loop's notes a little late and soft, each off still matched, at a fast PULSE too; a pad's
 *                lowest note on time, the rest late and soft, a pad let go at once ends clean; chord memory untouched
 *   suggest      SUGGEST: the pads that follow the one in hand (POP 1), outlined gold on PADS, their keys blinking;
 *                none off, on a drum track or outside MODE PADS; EDIT + a key on CHORD LOOP moves the hand
 */
#include "loop_harness.h"

static void feel_page(void)
{
    uint32_t block;
    fresh();
    hold(H1_BTN_ARP);
    h1_encoder(H1_ENC_SELECT, -1); go(60);
    CHECK(col_is(H1_ENC_SELECT, "SUBPAGE", "4 FEEL") && col_is(H1_ENC_K1, "STYLE", "BLOCK") &&
          col_is(H1_ENC_K2, "HUMAN", "0") && col_is(H1_ENC_K3, "SUGGEST", "OFF"), "FEEL: STYLE BLOCK, HUMAN 0, SUGGEST OFF");
    block = drawn(6, 45, 228, 130);
    h1_encoder(H1_ENC_K1, 1); go(60);
    CHECK(col_is(H1_ENC_K1, "STYLE", "PULSE") && st.spare[3] == 1, "K1: PULSE");
    h1_encoder(H1_ENC_K1, 5); go(60);
    CHECK(col_is(H1_ENC_K1, "STYLE", "OFFBEAT") && st.spare[3] == 3, "OFFBEAT is the last");
    CHECK(drawn(6, 45, 228, 130) != block, "the body drawn by the style");
    h1_encoder(H1_ENC_K2, 1); go(60);
    {
        char v[8];
        snprintf(v, sizeof v, "%d", st.spare[4]);
        CHECK(st.spare[4] > 0 && col_is(H1_ENC_K2, "HUMAN", v), "K2: HUMAN up");
    }
    st.spare[4] = 40; go(60);
    CHECK(col_is(H1_ENC_K2, "HUMAN", "40"), "HUMAN 40");
    h1_encoder(H1_ENC_K3, 1); go(60);
    CHECK(col_is(H1_ENC_K3, "SUGGEST", "ON") && st.spare[5] == 1, "K3: SUGGEST ON");
    h1_encoder(H1_ENC_SELECT, 1); go(60);
    CHECK(col_is(H1_ENC_SELECT, "SUBPAGE", "1 PADS"), "and round to PADS");
}

static uint32_t log_hash(void)                   /* every message that went out, with its time */
{
    uint32_t h = 2166136261u;
    int i;
    for (i = 0; i < nmo; i++) {
        h = (h ^ mo_ms[i]) * 16777619u;
        h = (h ^ (uint32_t)(mo[i][0] | mo[i][1] << 8 | mo[i][2] << 16)) * 16777619u;
    }
    return h;
}
static int golden_ok(void)                       /* chords4, two passes and a bit, against sprint 3's log (cc10079) */
{
    uint32_t h;
    chords4();
    tap(H1_BTN_PLAY); go(8200); tap(H1_BTN_PLAY);
    h = log_hash();
    if (h != 0x0ada5375u || nmo != 72) printf("  golden %08x %d, sprint 3 sent 0ada5375 72\n", h, nmo);
    return h == 0x0ada5375u && nmo == 72;
}
static void golden(void)
{
    CHECK(golden_ok(), "STYLE BLOCK, HUMAN 0: sprint 3's MIDI out to the byte");
}

/* ---- STYLE: at 240 BPM a bar is 1,000 ms, an eighth 125, a sixteenth 62. The times here are the frames' (17 ms a
 * step, after MIDI out's queue), so they are checked within 30 ms; the tape's first eighth runs a little long. ---- */
static int near(int t, int want) { return t >= want - 30 && t <= want + 30; }
static int restruck_clean(void)                  /* no note goes on where it is already on */
{
    static int open[16][128];
    int i;
    memset(open, 0, sizeof open);
    for (i = 0; i < nmo; i++) {
        int t = mo[i][0] & 0xF0, ch = mo[i][0] & 15, n = mo[i][1] & 127;
        if (t == 0x90 && mo[i][2]) {
            if (open[ch][n]++) { printf("  channel %d note %d on twice\n", ch + 1, n); return 0; }
        } else if (t == 0x80 || t == 0x90) open[ch][n]--;
    }
    return 1;
}
static void styles(void)
{
    static const char *const STY[4] = {"BLOCK", "PULSE", "UP", "OFFBEAT"};
    static uint8_t sb[4096], lb[256];
    uint32_t sn, ln;
    const void *p;
    uint8_t got[64];
    int k, ok, t0, s, i;

    chords4(); st.spare[3] = 1;                  /* PULSE */
    tap(H1_BTN_PLAY); go(1900); tap(H1_BTN_PLAY);
    for (ok = 1, k = 1; k < 7; k++) ok &= near(on_ms(1, 48, k + 1) - on_ms(1, 48, k), 122);
    CHECK(mo_n(0x90, 48) == 8 && mo_n(0x91, 36) == 8 && ok, "PULSE: bar 1's chord and bass eight times, an eighth apart");
    CHECK(restruck_clean() && exact(), "PULSE: each off before its next on");

    chords4(); st.spare[3] = 2;                  /* UP */
    tap(H1_BTN_PLAY); go(900);
    t0 = on_ms(2, 36, 0);
    CHECK(t0 >= 0 && near(on_ms(1, 48, 0) - t0, 61) && near(on_ms(1, 52, 0) - on_ms(1, 48, 0), 61) &&
          near(on_ms(1, 55, 0) - on_ms(1, 52, 0), 61) && near(on_ms(1, 55, 0) - t0, 183), "UP: the bass, then 48 52 55 a sixteenth apart");
    CHECK(mo_n(0x90, 48) == 1 && mo_n(0x91, 36) == 1, "UP: held to the bar's end");
    tap(H1_BTN_PLAY);
    CHECK(exact(), "UP: and its offs");
    chords4(); st.spare[3] = 2; st.spare[2] = 4; st.chord[2] = 3;   /* both on T1, VOICING +BASS: the roll still a */
    tap(H1_BTN_PLAY); go(400); tap(H1_BTN_PLAY);                   /* sixteenth after the bass */
    CHECK(near(on_ms(1, 48, 0) - on_ms(1, 36, 0), 61) && exact(), "UP, +BASS on one track: the chord a sixteenth after the bass");
    chords4(); st.spare[3] = 2; st.glo[0] = 40;  /* muted in the middle of the roll (a sixteenth 375 ms) */
    tap(H1_BTN_PLAY); go(200);
    st.trk[0].mute = 1; go(1600); tap(H1_BTN_PLAY);
    CHECK(mo_n(0x90, -1) == 0 && mo_n(0x91, 36) == 1 && exact(), "UP, T1 muted after the bass: the rest of the roll never goes out");
    chords4(); st.spare[3] = 2;                  /* stopped in the middle of the roll */
    tap(H1_BTN_PLAY); go(20); tap(H1_BTN_PLAY); go(400);
    CHECK(mo_n(0x91, 36) == 1 && mo_n(0x90, 55) == 0 && exact() && gated() == 0,
          "UP stopped mid-roll: what went out ends, the rest never goes out");

    chords4(); st.spare[3] = 3;                  /* OFFBEAT */
    tap(H1_BTN_SEQ);
    t0 = (int)ms;
    tap(H1_BTN_PLAY); go(20);
    CHECK(!strncmp(ui_lane_head(), "C MAJ . ", 8) && mo_n(0x90, 48) == 0, "OFFBEAT: on the beat silent, the key line names C MAJ");
    go(900);
    CHECK(mo_n(0x90, 48) == 4 && mo_n(0x91, 36) == 4 && near(on_ms(1, 48, 0) - t0, 150) &&
          near(on_ms(1, 48, 1) - on_ms(1, 48, 0), 244) && near(on_ms(1, 48, 2) - on_ms(1, 48, 1), 244) &&
          near(on_ms(1, 48, 3) - on_ms(1, 48, 2), 244), "OFFBEAT: bar 1's chord on the four ands");
    tap(H1_BTN_PLAY);
    CHECK(restruck_clean() && exact(), "OFFBEAT: and its offs");

    chords4(); st.spare[3] = 3; st.seq[2] = 4;   /* 7/8 (2+2+3): beats on eighths 1, 3, 5; off-beats 2, 4, 6, 7 */
    go(30); lane(0, 3, 0); lane(1, 3, 3); nmo = 0;
    tap(H1_BTN_PLAY); go(800); tap(H1_BTN_PLAY);
    CHECK(mo_n(0x90, 48) == 4 && exact(), "OFFBEAT in 7/8: four a bar, the last eighth one of them");
    chords4(); st.spare[3] = 3; st.seq[2] = 3;   /* 6/8: beats on eighths 1 and 4; off-beats 2, 3, 5, 6 */
    go(30); lane(0, 3, 0); lane(1, 3, 3); nmo = 0;
    t0 = (int)ms;
    tap(H1_BTN_PLAY); go(680); tap(H1_BTN_PLAY);
    CHECK(mo_n(0x90, 48) == 4 && near(on_ms(1, 48, 2) - on_ms(1, 48, 1), 244) && exact(),
          "OFFBEAT in 6/8: four a bar, none on its second beat");

    chords4(); st.spare[3] = 3; st.tape[0] = TAPE_SPD_REV;   /* REV: off the beat as heard */
    t0 = (int)ms;
    tap(H1_BTN_PLAY); go(20);
    CHECK(ons_of(1, got) == 0, "OFFBEAT in REV: the first eighth heard is silent");
    go(880);
    CHECK(ons_of(1, got) == 12 && near(on_ms(1, got[0], 0) - t0, 150), "OFFBEAT in REV: four strikes, off the beat");
    tap(H1_BTN_PLAY);
    CHECK(exact(), "and their offs");

    for (s = 1; s < 4; s++)                      /* every style: what ends or moves the tape under a chord */
        for (i = 0; i < 12; i++) {
            char what[48];
            chords4(); st.spare[3] = (uint8_t)s;
            tap(H1_BTN_PLAY); go(i == 2 ? 2500 : 560);
            switch (i) {
            case 0: tap(H1_BTN_PLAY); break;
            case 1: st.tape[1] = 2; break;
            case 2: st.seq[1] = 1; break;
            case 3: st.seq[2] = 1; break;
            case 4: st.tape[0] = TAPE_SPD_REV; break;
            case 5: st.tape[0] = TAPE_SPD_HALF; break;
            case 6: st.tape[0] = TAPE_SPD_2X; break;
            case 7:
                p = h1_state(&sn); memcpy(sb, p, sn);
                p = h1_loop(&ln); memcpy(lb, p, ln);
                h1_project_load(sb, sn, lb, ln);
                break;
            case 8: p = h1_state(&sn); memcpy(sb, p, sn); h1_state_load(sb, sn); break;
            case 9: h1_button(H1_BTN_HOME, 1); go(900); h1_button(H1_BTN_HOME, 0); break;
            case 10: st.seq[0] = SEQ_STEP; break;
            default: st.spare[3] = (uint8_t)(s % 3 + 1); break;   /* (STYLE turned under it) */
            }
            go(1500);
            if (i != 10 && playing()) tap(H1_BTN_PLAY);
            go(100);
            snprintf(what, sizeof what, "%s, change %d: every on has its off", STY[s], i);
            CHECK(exact() && gated() == 0, what);
        }
}

/* ---- HUMAN ---- */
static int vel_range(int ch, int *lo, int *hi)   /* note-ons on CH: how many, the lowest and highest velocity */
{
    int i, n = 0;
    *lo = 127; *hi = 0;
    for (i = 0; i < nmo; i++)
        if (mo[i][0] == (uint8_t)(0x90 | (ch - 1)) && mo[i][2]) {
            n++;
            if (mo[i][2] < *lo) *lo = mo[i][2];
            if (mo[i][2] > *hi) *hi = mo[i][2];
        }
    return n;
}
static int spread(int ch, int from, int n)       /* ms between the first and last of N note-ons on CH from the FROMth */
{
    int i, k = 0, t0 = -1, t1 = -1;
    for (i = 0; i < nmo; i++)
        if (mo[i][0] == (uint8_t)(0x90 | (ch - 1)) && mo[i][2] && k++ >= from) {
            if (t0 < 0) t0 = (int)mo_ms[i];
            t1 = (int)mo_ms[i];
            if (k >= from + n) break;
        }
    return t1 - t0;
}
static void human(void)
{
    int lo, hi, n, b, late = 0, wide = 0;

    chords4(); st.spare[4] = 100;                /* the loop, two passes */
    tap(H1_BTN_PLAY); go(7800); tap(H1_BTN_PLAY);
    n = vel_range(1, &lo, &hi);
    CHECK(n == 24 && lo >= 70 && hi <= 100 && lo < 95, "HUMAN 100: the loop's chords at 70 to 100, not all at 100");
    n = vel_range(2, &lo, &hi);
    CHECK(n == 8 && lo >= 70 && hi <= 100, "and its bass");
    for (b = 0; b < 8; b++) {                    /* each bar's three chord notes: within 25 ms (a frame or two here) */
        int w = spread(1, b * 3, 3);
        if (w > 0) late = 1;
        if (w > 45) wide = 1;
    }
    CHECK(late && !wide, "the chord's notes a little apart, never more than HUMAN allows");
    CHECK(restruck_clean() && exact() && gated() == 0, "HUMAN 100: every on has its off");

    for (late = 1, b = 0; b < 24; b++) {         /* stopped, or STYLE turned, inside HUMAN's delay */
        chords4(); st.spare[4] = 100; st.spare[3] = 1;
        tap(H1_BTN_PLAY); go(100 + b * 11);
        if (b & 1) { st.spare[3] = 2; go(3); }
        tap(H1_BTN_PLAY); go(100);
        late &= restruck_clean() && exact() && gated() == 0;
    }
    CHECK(late, "HUMAN 100: stopped or STYLE turned at 24 moments, no note on past its own off");

    fresh(); st.chord[0] = CHORD_PADS; st.spare[4] = 100;   /* a pad by hand */
    eng_post(EV_PAD_ON, 0); go(1);
    n = vel_range(1, &lo, &hi);
    CHECK(n == 1 && mo[0][1] == 48, "a pad at HUMAN 100: its lowest note at once");
    go(100);
    b = mo[0][2];
    n = vel_range(1, &lo, &hi);
    CHECK(n == 3 && hi == b && lo >= b - 30 && lo < b, "the rest late, softer by up to 30");
    eng_post(EV_PAD_OFF, 0); go(100);
    CHECK(exact(), "let go: every on has its off");
    for (b = 0; b < 20; b++) { eng_post(EV_PAD_ON, 0); go(1); eng_post(EV_PAD_OFF, 0); go(40); }
    CHECK(exact() && gated() == 0, "let go at once, twenty times: what went out ends, nothing after");

    fresh(); st.chord[0] = CHORD_PADS;           /* HUMAN 0: as before */
    eng_post(EV_PAD_ON, 0); go(1);
    n = vel_range(1, &lo, &hi);
    CHECK(n == 3 && lo == hi, "a pad at HUMAN 0: its notes at once, at one velocity");
    eng_post(EV_PAD_OFF, 0); go(60);

    fresh(); st.chord[0] = CHORD_MEMORY; st.spare[4] = 100;   /* chord memory: HUMAN leaves it alone */
    h1_key(7, 1); go(1);
    n = vel_range(1, &lo, &hi);
    CHECK(n >= 2 && lo == hi, "MEMORY at HUMAN 100: its notes at once, at one velocity");
    h1_key(7, 0); go(60);
    CHECK(exact(), "and their offs");
}

/* ---- SUGGEST: POP 1 is C, G, A MIN, F, D MIN, E MIN, F ADD9, G SUS4 on keys 0, 2, 4, 6, 7, 9, 11, 12 ---- */
static void press(int key) { h1_key(key, 1); go(60); h1_key(key, 0); go(60); }
static int blinks(int key, int *always)          /* over a second: KEY's light on in some frames, off in others */
{
    int i, on = 0;
    for (i = 0; i < 20; i++) { go(50); on += (int)(h1_key_leds() >> key & 1u); }
    *always = on == 20;
    return on > 0 && on < 20;
}
static void suggest(void)
{
    int always;
    fresh(); st.chord[0] = CHORD_PADS;
    press(0);
    CHECK(ui_suggest() == 0, "SUGGEST OFF: none");
    st.spare[5] = 1;
    CHECK(ui_suggest() == (1u << 3 | 1u << 1 | 1u << 2), "after C: F, G, A MIN (pad 7's F loses to pad 4)");
    press(2);
    CHECK(ui_suggest() == (1u << 0 | 1u << 4 | 1u << 5), "after G: C, D MIN, E MIN");
    press(6);
    CHECK(ui_suggest() == (1u << 0 | 1u << 4 | 1u << 1), "after F: C (up 7), D MIN (9), G (2: pad 2 before pad 8)");

    press(0);                                    /* drawn and lit */
    hold(H1_BTN_ARP); go(100);
    CHECK(gold(180, 52, 3, 46) > 20 && gold(186, 86, 42, 12) > 0, "PADS: pad 4 outlined gold (its left edge), its numeral gold");
    CHECK(blinks(6, &always), "pad 4's key blinks");
    st.spare[5] = 0; go(100);
    CHECK(gold(180, 45, 54, 59) == 0 && !blinks(6, &always) && !always, "SUGGEST OFF: no gold, no blink");
    st.spare[5] = 1;
    h1_key(6, 1); go(60);
    CHECK(!blinks(6, &always) && always, "a held pad's key stays lit");
    h1_key(6, 0); go(60);

    st.chord[0] = CHORD_MEMORY;
    CHECK(ui_suggest() == 0, "MODE MEMORY: none");
    st.chord[0] = CHORD_PADS;
    eng_post(EV_INST, INST_KIT); go(60);
    CHECK(ui_suggest() == 0, "a drum track: none");

    fresh(); st.chord[0] = CHORD_PADS; st.spare[5] = 1;   /* EDIT + a key on CHORD LOOP */
    hold(H1_BTN_ARP); h1_encoder(H1_ENC_SELECT, 1); go(60);
    h1_button(H1_BTN_EDIT, 1); go(30); press(2); h1_button(H1_BTN_EDIT, 0); go(60);
    CHECK(eng_lane_get(0, 3) == 1 && ui_suggest() == (1u << 0 | 1u << 4 | 1u << 5), "CHORD LOOP: pad 2 written, the hand on it");
}

int main(void)
{
    feel_page();
    golden();
    styles();
    human();
    suggest();
    printf("feel: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
