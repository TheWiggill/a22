# Chord Feel (Sprint 4) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The chord loop gets a feel (STYLE: held, pulsed, rolled up or off the beat), loop and pad chords can be
played a little late and soft (HUMAN), and the pads light the chords that follow the last one well (SUGGEST), all on
a fourth CHORDS subpage, FEEL.

**Architecture:** The loop's notes stop going out at once: each is put on a short schedule (a block number and a
velocity), and `loop_tick` sends those that are due, so STYLE (when a note goes on) and HUMAN (how late and how soft)
are both a matter of filling in the schedule. PULSE and OFFBEAT add the eighth the playhead is in to what the loop
compares, so a new eighth ends the chord and strikes it again. HUMAN on pads adds to the delays STRUM already writes
into a pad's `ChSlot`. SUGGEST is the panel's alone: a ranking of the eight pads from the pad in hand, drawn on PADS
and lit on the keys.

**Tech Stack:** C99 core (no libc, no malloc), host tests with sanitizers, fm1-base's host simulator scripts, the
fm1-base device build.

**Spec:** [2026-11-27-chords-design.md](../specs/2026-11-27-chords-design.md) (approved), "Suggestions and feel
(sprint 4)" and the CHORDS page table; sprint 4 of [PLAN-chords.md](../../PLAN-chords.md).

## Calls made here, to check

1. **STYLE applies to the chord and its bass alike.** BLOCK is sprint 3's loop, to the byte. PULSE strikes both again
   on every eighth (the off and the new on in the same block). UP plays the bass at the bar, then the chord's notes from
   the lowest up, a sixteenth apart at TEMPO, and holds them. OFFBEAT sounds both on the eighths between the beats
   only, each ending at the next eighth: the 2nd, 4th, 6th... in 4/4, 3/4 and 5/4; in 6/8 (two dotted-quarter beats)
   the 2nd, 3rd, 5th and 6th; in 7/8 (2+2+3) the 2nd, 4th, 6th and 7th. Eighths are counted as heard, so in REV
   from the bar's end. (Amended after the final review: the first build used plain parity.)
2. **HUMAN, 0 to 100.** Each note is late by up to HUMAN × 0.25 ms (25 ms at 100) and its velocity lower by up to
   HUMAN × 0.3 (100 becomes 70 at most), picked anew for every note. In the loop every note, bass too. On a pad played
   by hand every note but the lowest, so the key still answers at once. Chord memory (MEMORY, SCALE, SHAPE) and single
   keys are untouched. HUMAN's delay adds to STRUM's and to UP's.
3. **A late note never outlives its off.** If a note's off comes before its late on went out, neither goes out (the
   rule `ch_release` already keeps for STRUM). So a note is never sent past the next on of its own pitch.
4. **SUGGEST** ranks from the pad in hand (the last pad pressed, pad 1 at power-on). One pad per root, the lowest
   numbered; a pad on the hand's own root is never suggested. Roots rank by how far the root moves up, in semitones:
   5 (a fifth down) first, then 7, 9, 2, 10, 3, 8, 4, 1, 11, 6. Up to three. With POP 1 and pad 1 in hand that is pad
   4 (F), pad 2 (G), pad 3 (A MIN): IV, V, vi.
5. **Where SUGGEST shows.** On PADS the suggested cards are outlined gold and their numeral is gold (as
   `docs/img/chords/pads.png`); the pad in hand and held pads keep their own look. Their keys blink (2.5 Hz, ARP's
   blink) on every page while MODE is PADS on a non-drum track and the key is not held. EDIT + a chord key on CHORD LOOP
   also makes that pad the pad in hand, so the suggestions follow a progression as it is written.
6. **Defaults:** STYLE BLOCK, HUMAN 0, SUGGEST OFF, so a unit from sprint 3 plays exactly as it did.
7. **FEEL is CHORDS' fourth subpage**, after PLAY. The tags become `1/4` to `4/4`, as the mock-ups read. SELECT wraps,
   so tests that reached PLAY with one turn back now turn back twice.

## Global Constraints

- Branch `chords-feel` from `chords-loop` (`8a1305c` or later). Never push to `origin`. Push to `a22`, open a PR or
  touch the FM-1 only on the owner's yes.
- `core/` is portable C99 with no libc and no malloc. The screen font has capitals only; notes are named with sharps.
- Eight voices. A chord has at most six notes (`CHORD_MAX`); the loop's chord and bass take seven at most.
- No new state version: version 6's spare bytes hold the new settings, 0 meaning the default. The tape blob is not
  touched.
- No note left sounding, on the FM-1 or in the DAW, whatever changes while the loop or a pad plays: a note's off goes
  where its on went (the same track's channel, the same `seq`).
- Every new page, column, value and toast is spoken (`app/words.tsv`, `app/web/words/`, `toast_said` for toasts).
- The screen's drawing speed stays as it is (the owner's): new functions that neither draw nor render are `SMALL`;
  nothing on the drawing or render path is (`loop_tick` and what it calls run in the render: not `SMALL`).
- Commit messages end with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Test commands, from the repository's top (`PY`: a venv's `bin` with numpy, scipy and pillow):
  - one file: `cc -std=c99 -O1 -g -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all -w core/*.c tests/NAME.c -o build/a22NAME -lm && ASAN_OPTIONS=detect_leaks=0 build/a22NAME`
  - all: `PATH="$PY:$PATH" sh tests/run_tests.sh` and `PATH="$PY:$PATH" sh tests/run_fuzz.sh 4`

## Saved settings (version 6's spare bytes)

| Byte | Meaning | 0 means | Loaded out of range |
|---|---|---|---|
| `spare[3]` | STYLE: 0 BLOCK, 1 PULSE, 2 UP, 3 OFFBEAT | BLOCK | above 3: 0 |
| `spare[4]` | HUMAN, 0 to 100 | 0 | above 100: 0 |
| `spare[5]` | SUGGEST, bit 0 | OFF | other bits cleared |

`spare[0]` to `spare[2]` are sprint 3's (MIX OUT, CHORDS, BASS); `spare[6]` to `spare[14]` stay free.

## Timing

The tape runs 96 ticks a quarter note (`METER_TICKS`: 384 a 4/4 bar), so an eighth is 48 ticks and a sixteenth 24,
in every meter. The engine works in blocks (`blkno`, one block is `CTRL * ISR` seconds, as `ch_start`'s STRUM uses).
`loop_tick` receives the block's `dticks` (clock ticks this block, at TEMPO) to turn a sixteenth into blocks:
`(uint32_t)(24.0f / dticks + 0.5f)`, at least 1.

## Budget and gate

Estimated: 3 KB of flash, 40 B of SRAM (the loop's schedule: 7 block numbers, 7 velocities and a sent mask, 36 B).
The gate after sprint 3 asks for sprint 4's 3 KB plus 4 KB: **7 KB free in `chords-loop`'s CI build**, read before
Task 1. Short of it, stop and ask the owner; the plan's first cut is STYLE (Task 3), which drops the schedule's
STYLE paths but keeps HUMAN.

## Review Focus

- A note late by HUMAN or UP whose off comes first (the tape stopped, a jump, the next eighth in PULSE at a fast
  tempo, a pad let go inside its strum): neither on nor off goes out, in the voices and on MIDI (Tasks 2 to 4).
- STYLE turned while the loop sounds, and every tape change of sprint 3's list (STOP, IN, BARS, METER, REV, 0.5X, 2X,
  a load, HOLD HOME, STEP) in each style: every on has its off (Task 3).
- HUMAN 0 and STYLE BLOCK: sprint 3's MIDI out to the byte and to the millisecond (Task 2's golden log).
- The FEEL subpage added: nothing else still assumes CHORDS has three subpages (Task 1).
- SUGGEST's key blink never hides what the keys light today (STEP's LEDs, a project's keys, held pads) (Task 5).

---

### Task 1: The settings and the FEEL subpage

**Files:**
- Create: `tests/loop_harness.h` (moved out of `tests/loop.c`: `go`, `tap`, the MIDI capture `mo`/`mo_n`, `exact`,
  `gated`, `seq`, `fresh`, `lane`, the blob helpers, `ons_of`, `open_before`, `open_n`, `on_ms`, `voices_on`,
  `chords4`, `playing`, `drawn`, `gold`, `col_is`, `hold`, `inked`), `tests/feel.c`
- Modify: `tests/loop.c` (includes the harness), `core/h1.c` (clamps), `core/ui.c` (`page_nsub`, `CHORD_SUBT`,
  `page_param`, `page_value`, `draw_chords_page`, a `draw_chord_feel`), `core/internal.h` (the spare bytes' comment),
  `tests/pads.c`, `tests/pads.txt` and `tests/loop.c` where they turn SELECT on CHORDS, `tests/run_tests.sh`
- Test: `tests/feel.c`, `tests/state.c`

**Interfaces:**
- Produces: CHORDS subpage 4 `FEEL`: K1 `STYLE` (`BLOCK`, `PULSE`, `UP`, `OFFBEAT`) over `st.spare[3]`, K2 `HUMAN`
  (0 to 100, `PK_PCT`) over `st.spare[4]`, K3 `SUGGEST` (`OFF`, `ON`) over `st.spare[5]`, K4 empty. Title
  `CHORD FEEL`, tag `4/4`; the others `1/4`, `2/4`, `3/4`.
- The page's body: one bar of the style as two rows of eight eighth-cells, CHORDS above (blue) and BASS below
  (green), a cell filled where a note sounds: BLOCK one bar-long fill a row; PULSE eight fills with a gap between;
  UP the bass at cell 1 and the chord as three steps rising across cells 1 and 2, then held; OFFBEAT cells 2, 4, 6, 8.
  Below it `HUMAN 40: LATE, SOFT` (the value as set; `HUMAN 0: ON THE GRID` at 0).
- `tests/loop_harness.h` is included by `tests/loop.c` and `tests/feel.c`; its functions stay `static`.

- [ ] **Step 1: Branch.** `git switch -c chords-feel chords-loop`; commit this plan (`Chords: sprint 4's plan`).
- [ ] **Step 2: Move the harness.** Cut the helpers above from `tests/loop.c` into `tests/loop_harness.h` (with its
  includes and `CHECK`), `#include "loop_harness.h"` at the top of `tests/loop.c`. Run `loop`: expected 134 checks,
  0 failed, as before the move.
- [ ] **Step 3: Failing tests.** `tests/feel.c` `feel_page()`: hold ARP, SELECT -1: `SUBPAGE 4 FEEL`, columns
  `STYLE BLOCK`, `HUMAN 0`, `SUGGEST OFF`; K1 +1 `PULSE` and `st.spare[3] == 1`; K1 +5 stays `OFFBEAT` (3); K2 +40
  `HUMAN 40` and `st.spare[4] == 40`; K3 +1 `SUGGEST ON`, `st.spare[5] == 1`; the body redrawn when STYLE turns (the
  cells' pixels differ between BLOCK and OFFBEAT); SELECT +1 from FEEL: `1 PADS`. `tests/state.c`: a state with
  `spare[3] = 9`, `spare[4] = 101`, `spare[5] = 0xFE` loads as 0, 0, 0; with 3, 100, 1 it loads as saved.
  In `tests/run_tests.sh` build and run `feel` beside `loop`, with its header line
  (`#   feel       the chord loop's STYLE and HUMAN, pads' HUMAN, SUGGEST, the FEEL subpage`).
- [ ] **Step 4: Run `feel state`.** Expected: FAIL (`SUBPAGE 3 PLAY` where `4 FEEL` is asked; the clamps).
- [ ] **Step 5: Implement.** `page_nsub(PG_CHORD)` returns 4; `CHORD_SUBT[4]` gains `"FEEL"` and the `v < 3` test in
  the SUBPAGE value becomes `v < 4`; `draw_chords_page`'s `TITLE`, `POS` and `sub < 3` follow; `page_param` and
  `page_value` gain `sub == 3`; the clamps in `h1_state_load` beside sprint 3's:
  ```c
      if (st.spare[3] > 3) st.spare[3] = 0;        /* STYLE, HUMAN, SUGGEST */
      if (st.spare[4] > 100) st.spare[4] = 0;
      st.spare[5] &= 1u;
  ```
  Then fix the tests that turn SELECT to PLAY with -1: `tests/pads.c` (both `turn(H1_ENC_SELECT, -1)` become -2),
  `tests/pads.txt` (`spin SELECT -1` becomes -2), `tests/loop.c` (`loop_page`: from PLAY, +1 now reaches `4 FEEL`, a
  second +1 `1 PADS`).
- [ ] **Step 6: Run `feel state loop pads chords`.** Expected: 0 failed.
- [ ] **Step 7: Commit** `CHORDS: the FEEL subpage and its settings`.

### Task 2: The loop's notes on a schedule (no change in sound)

**Files:**
- Modify: `core/synth.c` (the chord loop's section: `loop_add`, `loop_offs`, `loop_tick`, a `loop_send`; `block`'s
  call passes `dticks`)
- Test: `tests/feel.c`

**Interfaces:**
- Consumes: `loop_nt`, `loop_tk`, `loop_nn` (sprint 3).
- Produces: `static uint32_t loop_due[LOOP_NN]; static uint8_t loop_vl[LOOP_NN], loop_sent;` (bit i: entry i went
  out). `static void loop_add(int t, int note, uint32_t due, int vel)` puts a note on the schedule (the same
  refusals as now: muted track, out of range, full, the pitch already there on that track) and sends it at once when
  `due == blkno`; `static void loop_send(int i)` does what `loop_add` does today (the voice unless a drum engine,
  `mout_trk`), with `loop_vl[i]`; `loop_offs` ends only the entries whose bit is set in `loop_sent`;
  `static void loop_tick(f32 dticks)` sends every unsent entry whose `(int32_t)(blkno - loop_due[i]) >= 0`, after its
  comparison.

- [ ] **Step 1: The golden log, on the code as it is.** In `tests/feel.c` `golden()`: `chords4()`, PLAY, 8,200 ms
  (two passes and a bit), STOP; hash every captured message with its time:
  `h = (h ^ mo_ms[i]) * 16777619u; h = (h ^ (mo[i][0] | mo[i][1] << 8 | mo[i][2] << 16)) * 16777619u;` from
  `h = 2166136261u`. Print it: `printf("golden %08x %d\n", h, nmo);`. Run `feel` now, before any engine change of
  this task (Task 1 changed no sound, so this is sprint 3's output), and write the printed values into the check:
  `CHECK(h == 0xVALUE && nmo == COUNT, "STYLE BLOCK, HUMAN 0: sprint 3's MIDI out to the byte");` where `VALUE` and
  `COUNT` are what was printed. Run again: PASS.
- [ ] **Step 2: Implement** the schedule above; `loop_strike` passes `blkno` and 100 to every `loop_add`.
- [ ] **Step 3: Run `feel loop`.** Expected: 0 failed, the golden check unchanged.
- [ ] **Step 4: Commit** `The chord loop's notes on a schedule`.

### Task 3: STYLE

**Files:**
- Modify: `core/synth.c` (`loop_tick`, `loop_strike`)
- Test: `tests/feel.c`

**Interfaces:**
- Consumes: Task 2's schedule, `st.spare[3]`.
- Behaviour: what `loop_tick` compares gains, for PULSE and OFFBEAT, the eighth the playhead is in:
  `e = ((int)loop_pos % bt) / 48` added as `(e + 1) << 20`. At a change the old notes end as now; the new chord is
  struck unless the style is OFFBEAT and `e` is even (on the beat: silence until the next eighth). UP: `loop_strike`
  schedules the bass at `blkno` and chord note k (lowest first) at `blkno + (k + 1) * six`, `six` the sixteenth in
  blocks (see Timing); with both on one track the bass is still first. `loop_show` names the chord in force through an
  OFFBEAT's silent eighths (only `loop_release` clears it), so the key line does not flicker.

- [ ] **Step 1: Failing tests** `styles()` (BARS 4 at 240 BPM: a bar 1,000 ms, an eighth 125, a sixteenth 62.5;
  `chords4()`; MIDI captured with times):
  - PULSE: in bar 1, channel 1 gets 48 52 55 eight times and channel 2 gets 36 eight times, 125 ms ± 6 apart; every
    off before the next on of its pitch (`open_before`);
  - UP: in bar 1, 36 on channel 2 at t0, then 48, 52, 55 on channel 1 at t0 + 62, + 125, + 187 (± 6); none again
    until bar 2;
  - OFFBEAT: bar 1's chord on at t0 + 125, + 375, + 625, + 875 (± 6), and nothing on at t0, + 250, + 500, + 750; the
    key line names `C MAJ` at t0 + 60 (`ui_lane_head`);
  - 7/8 (METER 4) with OFFBEAT: seven eighths a bar, the last one sounds;
  - in every style, sprint 3's list (STOP, IN to bar 3, BARS 2 under bar 3, METER, REV, 0.5X, 2X, a project load, a
    state load, HOLD HOME, STEP) and STYLE turned from each to the next mid-bar: `exact() && gated() == 0`;
  - BLOCK: the golden check still holds.
- [ ] **Step 2: Run `feel`.** Expected: FAIL (PULSE strikes once a bar).
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run `feel loop`.** Expected: 0 failed.
- [ ] **Step 5: Commit** `The chord loop's STYLE: BLOCK, PULSE, UP, OFFBEAT`.

### Task 4: HUMAN

**Files:**
- Modify: `core/synth.c` (a feel random generator beside `lfo_rng`, reset where it is; `loop_strike`; `ch_start` and
  `ch_on` for pads)
- Test: `tests/feel.c`

**Interfaces:**
- Consumes: Task 2's schedule, `st.spare[4]`, `ChSlot` (`due`, `pad`, `vel`).
- Produces: `static uint32_t feel_rng = 0x5EED1234u;` (reset in `eng_init` as `lfo_rng` is) and
  ```c
  static int feel_rand(int n)                       /* 0..n-1 (n > 0) */
  {
      feel_rng ^= feel_rng << 13; feel_rng ^= feel_rng >> 17; feel_rng ^= feel_rng << 5;
      return (int)(feel_rng % (uint32_t)n);
  }
  static uint32_t human_late(void)                  /* up to HUMAN x 0.25 ms, in blocks */
  {
      int h = st.spare[4];
      return h ? (uint32_t)((f32)feel_rand(h + 1) * 0.00025f / ((f32)CTRL * ISR) + 0.5f) : 0u;
  }
  static int human_vel(int vel)                     /* up to HUMAN x 0.3 lower, never below 1 */
  {
      int h = st.spare[4];
      return h ? iclamp(vel - feel_rand(h * 3 / 10 + 1), 1, 127) : vel;
  }
  ```
- Behaviour: `loop_strike` adds `human_late()` to every note's due and passes `human_vel(100)`. A pad's `ch_start`
  adds `human_late()` to `due[i]` for i ≥ 1, and sends note i at once only when `due[i] == blkno` (in place of
  `i == 0 || !gap`); `ch_on` uses `human_vel(c->vel)` for a pad's notes after the lowest. At HUMAN 0 neither calls
  `feel_rand`, so nothing moves.

- [ ] **Step 1: Failing tests** `human()`:
  - HUMAN 100, `chords4()`, two passes: every loop note on within 0 to 26 ms after its bar (or eighth, with PULSE),
    velocities between 70 and 100, at least one note later than 5 ms and one below 95 (not all on the grid),
    `exact() && gated() == 0`;
  - HUMAN 100, PULSE at 300 BPM: no note on after its own off (`open_n` never below 0 on any channel), offs matched;
  - HUMAN 100, a pad pressed by hand (STRUM 0): its lowest note on in the same block as the key at velocity 100, the
    others within 26 ms and 70 to 100; a pad let go within 5 ms of its press: what went out has its off and nothing
    goes out after (`exact()`);
  - HUMAN 0: the golden check; a pad's notes all in one block at 100;
  - chord memory (MODE MEMORY) at HUMAN 100: its notes in one block at 100.
- [ ] **Step 2: Run `feel`.** Expected: FAIL (no note late).
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run `feel loop pads chords`.** Expected: 0 failed.
- [ ] **Step 5: Commit** `HUMAN: loop and pad chords a little late and soft`.

### Task 5: SUGGEST

**Files:**
- Modify: `core/ui.c` (a ranking, `chord_card`, `h1_key_leds`, the CHORD LOOP EDIT + key branch), `core/internal.h`
- Test: `tests/feel.c`

**Interfaces:**
- Consumes: `pad_hand`, `eng_pad_get`, `st.spare[5]`, `pads_drum`.
- Produces: `uint8_t ui_suggest(void);` (`internal.h`; bit p: pad p suggested; 0 with SUGGEST OFF, MODE not PADS or a
  drum track), not `SMALL` (the drawing calls it):
  ```c
  uint8_t ui_suggest(void)
  {
      static const uint8_t RANK[11] = {5, 7, 9, 2, 10, 3, 8, 4, 1, 11, 6};   /* the root's move up, best first */
      ChUser h, u;
      uint8_t m = 0;
      int r, p, n = 0;
      if (!(st.spare[5] & 1u) || st.chord[0] != CHORD_PADS || pads_drum()) return 0;
      eng_pad_get(pad_hand, &h);
      for (r = 0; r < 11 && n < 3; r++)
          for (p = 0; p < 8; p++) {             /* (a rank is one root: its lowest numbered pad, then the next rank) */
              eng_pad_get(p, &u);
              if (((int)u.off - (int)h.off + 12) % 12 != RANK[r]) continue;
              m |= (uint8_t)(1u << p);
              n++;
              break;
          }
      return m;
  }
  ```
  (`u.off` is the pad's root in semitones above ROOT, 0 to 11.)
- Behaviour: `chord_card` outlines a suggested pad gold (`g_box`, 1.8, as the hand's white) and draws its numeral gold,
  unless it is held or in hand. `h1_key_leds`, in its PADS branch: a suggested pad's key lights while
  `fractf(tsec * 2.5f) < 0.5f` and is not held. CHORD LOOP's EDIT + key sets `pad_hand = pad`.

- [ ] **Step 1: Failing tests** `suggest()` (POP 1: C, G, A MIN, F, D MIN, E MIN, F ADD9, G SUS4):
  - SUGGEST OFF: `ui_suggest() == 0`;
  - ON, pad 1 (C) in hand: `ui_suggest() == (1 << 3 | 1 << 1 | 1 << 2)`: F moves up 5, G 7, A MIN 9 (pad 7, F ADD9,
    loses to pad 4 on the same root);
  - pad 2 (G) pressed: `1 << 0 | 1 << 4 | 1 << 5`: C up 5, D MIN up 7, E MIN up 9;
  - pad 4 (F) pressed: `1 << 0 | 1 << 4 | 1 << 1`: nothing is up 5 (B is no pad), C up 7, D MIN up 9, G up 2 (pad 2
    before pad 8); pad 7 shares F's root and is never suggested;
  - PADS drawn: gold pixels on card 4's outline (`gold(x, y, 54, 3)` along its top) with SUGGEST ON, none with OFF;
  - the keys: over 1,000 ms, `h1_key_leds()` has key 4's bit (pad 4's key, `SNAP_KEYS[3]`) on in some frames and off
    in others; never with SUGGEST OFF; a held pad's key stays lit;
  - a drum track, MODE MEMORY: `ui_suggest() == 0`;
  - CHORD LOOP, EDIT + pad 2's key: the suggestions become pads 1, 5, 6.
- [ ] **Step 2: Run `feel`.** Expected: FAIL (no `ui_suggest`).
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run `feel loop pads`.** Expected: 0 failed.
- [ ] **Step 5: Commit** `SUGGEST: the pads that follow the one in hand`.

### Task 6: Words, script, fuzz, docs, size, FM-1, the DAW

**Files:**
- Modify: `app/words.tsv`, `app/web/words/` (`python3 base/tools/gen_words.py app/words.tsv app/web/words build/ann_words.h`),
  `tests/feel.txt` (new) and `tests/run_tests.sh`, `tests/fuzz.c`, `README.md`, `tools/build_site.py`,
  `docs/ARCHITECTURE.md`, `docs/PLAN-chords.md`, `CHANGELOG.md`

- [ ] **Step 1: Words:** `CHORD FEEL`, `STYLE`, `HUMAN`, `SUGGEST`, `BLOCK`, `PULSE`, `UP`, `OFFBEAT`,
  `LATE, SOFT`, `ON THE GRID`, only those the reader would mispronounce as written (sprint 3's rule: `PLAY` and
  `SOUND` have no entries).
- [ ] **Step 2: Simulator script** `tests/feel.txt`: four bars on CHORD LOOP with EDIT + keys, FEEL STYLE PULSE,
  PLAY, expect the chord on channel 1 eight times in bar 1 (`expect_out USB 90 30 64` and so on), STOP, expect Stop
  and every off. Check that a wrong `expect_out` fails the run before trusting it.
- [ ] **Step 3: Fuzz:** states with any `spare[3]` to `spare[5]`; the fuzz turns FEEL's knobs while the loop plays.
- [ ] **Step 4: Docs:** README (FEEL, its three knobs and SUGGEST's lights), the site manual, ARCHITECTURE (the
  loop's schedule, the spare bytes), CHANGELOG Unreleased, PLAN-chords sprint 4 ticked.
- [ ] **Step 5: Screens:** FEEL in each style and PADS with suggestions rendered in the simulator; PADS against
  `docs/img/chords/pads.png`, FEEL against Task 1's description; show both to the owner.
- [ ] **Step 6: Both full test commands.** Expected: `run_tests: all passed`; fuzz nothing found.
- [ ] **Step 7: Commit** `Chord feel: words, script and docs`.
- [ ] **Step 8: Size (owner's yes to push).** `release.yml` by hand on `chords-feel`; record the size against 3 KB
  and 40 B (the difference from `chords-loop`'s build); 4 KB must stay free.
- [ ] **Step 9: On the FM-1, then in a DAW (the owner; each step asked first).** Install the test package; play the
  four-bar loop in each style at HUMAN 100 and time it (`tools/fm1_profile.py`, the loop jam: LATE 0); record four
  bars in a DAW in PULSE and OFFBEAT, no stuck notes; end with `release-all` and `master pot`.
