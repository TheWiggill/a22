# Chord Loop (Sprint 3) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A progression written into the tape lane plays itself in time with the tape: chords on one track, bass on
another, each on its own MIDI channel, and any track can send MIDI without sounding.

**Architecture:** Each lane entry (a `LEV_KEY` event in the tape's tail) gains a CHORD field in `LEv.part`. The engine
keeps each bar's chord in force beside the bar's key (`lane_build`), and once a block the tape compares the chord in
force at the playhead with what it sounds, ending the old notes from a stored list and starting the new ones as
voices of their own (`seq` 2) and MIDI on the chosen tracks' channels. MIDI only is one gate in `voice_on_ex`, which
every note source passes through. The screens are a CHORDS subpage (LOOP) and a MIX subpage (OUT).

**Tech Stack:** C99 core (no libc, no malloc), host tests with sanitizers, fm1-base's host simulator scripts, the
fm1-base device build.

**Spec:** [2026-11-27-chords-design.md](../specs/2026-11-27-chords-design.md) (approved), sprint 3 of
[PLAN-chords.md](../../PLAN-chords.md).

## Calls made here, to check

1. **Bar to bar.** A bar plays the chord of the latest bar at or before it that has one (as ROOT is inherited). The
   same pad on two bars in a row strikes again at the second. Round the loop the chord in force at IN strikes again.
2. **What sounds.** The chord is the pad as it is now (edits, SET, the bar's ROOT, OCT, VOICING with SMOOTH), at
   velocity 100, on the CHORDS track's engine; a mono engine plays its root. Bass is the pad's root an octave below,
   on the BASS track. STRUM does not apply to the loop (STYLE, sprint 4, is how the loop plays its chord).
3. **Defaults.** CHORDS on T1 and BASS on T2 (the spec's "T1 and T2 at first"), so a lane with chords plays at once.
   Either can be OFF. Both on one track is allowed.
4. **Edits under a sounding chord** (a pad, SET, ROOT, VOICING, which track) take effect at the next bar with a
   chord; what sounds now ends as it started. A change of CHORDS or BASS track ends what sounds at once and starts
   again on the new track at once.
5. **EDIT + a chord key on CHORD LOOP** writes that pad to the bar in hand, moves to the next bar (wrapping to bar 1
   after the last) and also plays the pad, so the progression is heard as it is written. REST and "none" are set from
   K2.
6. **The degree from a chord** (the spec's rule) counts only in a scale of fewer than twelve notes: in CHROM a chord
   gives no degree. The degree is the pad's root's place among the scale's notes; a root off the scale gives none.
7. **MIDI ONLY: NO USB** is said on a key press on a MIDI-only track when nothing listens on USB (the port tells the
   core once a frame), at most once until the track or its OUT changes.

## Global Constraints

- Branch `chords-loop` from `chords-edit` (`6f5d34a` or later: CYCLE's KEYS bank already out). Never push to
  `origin`. Push to `a22`, open a PR or touch the FM-1 only on the owner's yes.
- `core/` is portable C99 with no libc and no malloc. The screen font has capitals only; notes are named with sharps.
- Eight voices. A chord has at most six notes (`CHORD_MAX`); chord and bass take seven at most.
- No new state version: version 6's spare bytes hold the new settings, 0 meaning the default. The tape blob keeps
  version 1: older firmware loads it and drops the CHORD fields (its loader zeroes `part` on lane entries and drops an
  entry whose ROOT, SCALE and DEG are all none).
- No note left sounding, on the FM-1 or in the DAW, whatever changes while the loop plays: a note's off goes where
  its on went (the same track's channel, the same `seq`).
- One timeline: the chord loop is the lane's; the CHORD LOOP and TAPE LANE subpages share the bar in hand.
- Every new page, column, value and toast is spoken (`app/words.tsv`, `app/web/words/`, `toast_said` for toasts).
- The screen's drawing speed stays as it is (the owner's): new functions that neither draw nor render are `SMALL`;
  nothing on the drawing or render path is.
- Commit messages end with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Test commands, from the repository's top (`PY`: a venv's `bin` with numpy, scipy and pillow):
  - one file: `cc -std=c99 -O1 -g -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all -w core/*.c tests/NAME.c -o build/a22NAME -lm && ASAN_OPTIONS=detect_leaks=0 build/a22NAME`
  - all: `PATH="$PY:$PATH" sh tests/run_tests.sh` and `PATH="$PY:$PATH" sh tests/run_fuzz.sh 4`

## Saved settings (version 6's spare bytes)

| Byte | Meaning | 0 means |
|---|---|---|
| `spare[0]` | bit t: track t is MIDI only (MIX OUT) | every track sounds |
| `spare[1]` | CHORDS track: knob value `(spare[1] + 1) % 5` over `OFF, T1, T2, T3, T4` | T1 |
| `spare[2]` | BASS track: knob value `(spare[2] + 2) % 5` over the same | T2 |

`h1_state_load` keeps `spare[0] & 15` and sets `spare[1]` and `spare[2]` above 4 to 0.

## The lane's CHORD field

- `LEv.part` of a lane entry: 0 none, 1 to 8 pad 1 to 8, 9 REST. An entry stays while any of its four fields is set.
- `EV_LANE` field 3 is CHORD (bits 16-17 already carry 0..3): value 0 to 7 a pad, 8 REST, 31 none.
- `eng_lane_get(bar, 3)`: the bar's own CHORD, -1 none, 0 to 7 a pad, 8 REST.
- `int eng_chord_at(int bar, int *from)`: the chord in force at BAR (-1 none, 0 to 7 a pad, 8 REST) and the bar whose
  entry set it (`*from`, -1 none).
- `eng_loop_load` keeps a lane entry's `part` when it is 1 to 9, and keeps an entry whose only field is CHORD.

## Budget and gate

Estimated: 5 KB of flash, 160 B of SRAM. The CYCLE change is expected to leave about 28 KB free (not yet measured:
`chords-edit`'s next CI build says). After this sprint the gate asks for sprint 4's 3 KB plus 4 KB: 7 KB free.

## Review Focus

- A pad edited, SET turned or ROOT changed while a loop chord sounds: it ends as it started, in the voices and on
  MIDI out (Task 3).
- The tape jumping while a loop chord sounds: IN or OUT moved, BARS shortened, METER changed, REV, 0.5X, 2X, a take
  closing round the loop (Task 3).
- A live key or the arpeggiator on the CHORDS track at a pitch the loop holds: neither cuts the other's voice; on MIDI
  the DAW may see the shared pitch end early, never stuck (Task 3).
- A state or project loaded, or HOLD HOME, while the loop plays: nothing left on (Task 3).
- The lane full (2,048 events) when a CHORD is set: refused like a full lane entry, no event lost (Task 2).

---

### Task 1: A tape with only lane entries

**Files:**
- Create: `tests/loop.c` (copy `tests/lane.c`'s harness: `go`, `tap`, the MIDI capture, `fresh`, `lane`)
- Modify: `tests/run_tests.sh` (build and run `loop`; its line in the header comment)

**Interfaces:**
- Produces: `tests/loop.c`, its harness reused by Tasks 2 to 5.

- [ ] **Step 1: Branch.** `git switch -c chords-loop`; commit this plan (`Chords: sprint 3's plan`).
- [ ] **Step 2: Write the test** `empty_tape()`: on a fresh unit with BARS 4, a ROOT entry on bar 2 only:
  `h1_loop` gives a blob with one event; PLAY starts (`LOOP_PLAY`), the playhead passes bar 2 and comes back to 0
  within one pass; STOP; the blob loaded into a fresh unit has the entry, and PLAY plays again; REC then a key
  overdubs and the entry stays.
- [ ] **Step 3: Run `loop`.** Expected: PASS (the lane's sprint already made this work). If it fails, fix the cause
  in `core/synth.c` before Task 2 and say so in the ledger.
- [ ] **Step 4: Commit** `tests/loop.c: a tape with only lane entries`.

### Task 2: CHORD in the lane

**Files:**
- Modify: `core/synth.c` (`lane_set`, `lane_build`, `eng_lane_get`, `eng_loop_load`, `eng_deg_at`, the lane's tables),
  `core/internal.h` (`eng_chord_at`, `EV_LANE`'s comment)
- Test: `tests/loop.c`, `tests/lane.c` (its corrupt-values test learns field 3)

**Interfaces:**
- Consumes: `eng_pad_get` (sprint 2), `SCALE_MASK`, `key_scale`.
- Produces: the lane's CHORD field above; `uint8_t lane_ch[32], lane_cf[32]` (chord in force + 1, 0 none; the bar
  that set it, 0xFF none), filled by `lane_build`.
- Degrees: `lane_build` keeps each bar's own DEG and own CHORD; `static void lane_degrees(void)` fills `lane_dg` from
  them (the bar's DEG, else its chord's degree, else the bar before's), and the engine calls it from `lane_build` and
  once a block when a signature of GLO's SCALE, the lane's scales, `st.rsv[1]`, `st.pad_mask` and `st.pad` changes.

- [ ] **Step 1: Failing tests** `chord_field()`:
  - `lane(1, 3, 2)`: `eng_lane_get(1, 3) == 2`, `eng_lane_get(1, 0) == -1`; `eng_chord_at(3, &f) == 2 && f == 1`;
    `eng_chord_at(0, &f) == -1 && f == -1`;
  - `lane(1, 3, 8)`: REST; `lane(1, 3, 31)`: the entry goes (`h1_loop` size back to 12);
  - a CHORD-only entry through `h1_loop` / `h1_loop_load` comes back; a blob whose lane entry has `part` 10 loads with
    CHORD none;
  - degrees, POP 1 (pads on C, G, A, F, D, E, F, G), C major: CHORD pad 4 (F) on bar 1 gives `eng_deg_at(1) == 3`,
    and bar 2 inherits it; a DEG V on bar 1 wins (`4`); a pad whose root is off the scale (POP 2 pad 8, A#) leaves the
    degree as it was; REST too; CHROM: none; turning SET to POP 2 moves bar 1's degree (signature) without a lane
    change;
  - the lane full: `lane(5, 3, 0)` refused, `loop_full` grows, no event lost;
  - a tape blob saved before this sprint (lane entries with `part` 0) loads to the byte, CHORD none everywhere;
  - a KEY-on track follows a chord bar: a recorded C4 on T3 (KEY on) plays as F4 over bar 1's pad 4, and a DEG V
    on bar 1 makes it G4; a note played over that bar on T3 while it plays is stored a degree down and plays back as
    played.
- [ ] **Step 2: Run `loop`.** Expected: FAIL (does not compile: no `eng_chord_at`).
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run `loop lane keyfollow pads`.** Expected: 0 failed.
- [ ] **Step 5: Commit** `The lane's CHORD field`.

### Task 3: The loop plays

**Files:**
- Modify: `core/synth.c` (`tape_tick`, `tape_release_seq`, a loop section after the lane's), `core/h1.c` (the spare
  bytes' clamps), `core/internal.h`
- Test: `tests/loop.c`, `tests/state.c` (clamps)

**Interfaces:**
- Consumes: `eng_chord_at`, `eng_pad_get`, `ch_user_notes`, `ch_base`, `chord_voice`, `voice_on_ex`, `voice_off_ex`,
  `mout_trk`, `track_muted`, `eng_key_at`.
- Produces: `int eng_loop_track(int which)` (0 chords, 1 bass: the track 0..3, -1 OFF, from `spare[1]`, `spare[2]`);
  `int eng_loop_sounding(int *pc, int *type)` (1 while a loop chord sounds, with the pad's root pitch class and type,
  for the screen); `static void loop_release(void)` (ends what the loop sounds, voices and MIDI, from its list).
- Behaviour: once a block in `LOOP_PLAY`, `LOOP_DUB` and `LOOP_REC` (tape mode only), the chord in force at the
  playhead's bar and the bar that set it are compared with what sounds; on a change the old notes end and the new
  start. Voices with `seq` 2, so `voice_off_ex` never ends a tape or live note; `tape_release_seq` calls
  `loop_release`. A muted track starts nothing. A drum engine (KIT, SKINS) on either track sends MIDI and starts no
  voice. Nothing of the loop is recorded on the tape.

- [ ] **Step 1: Failing tests** `loop_plays()` (BARS 4 at 240 BPM, POP 1, C major, MIDI captured with channels):
  - CHORD pads 1, 4, 2, 3 on bars 0 to 3 (values 0, 3, 1, 2: C, F, G, A MIN), PLAY: ch 1 gets 48 52 55 at bar 0,
    their offs and 53 57 60 at bar 1, then 55 59 62 and 57 60 64; ch 2 gets 36, 41, 43, 45; every on has its off on
    the same channel by the end of the pass;
  - round the loop bar 0 strikes again; with CHORD only on bar 0 and a 1-bar loop, each pass strikes it once;
  - bars before the first chord are silent; REST ends the chord and plays nothing;
  - STOP, the jump back to IN, BARS turned down under a chord, METER changed, REV, 0.5X, 2X, `h1_project_load`,
    `h1_state_load`, HOLD HOME and a swap to STEP: every on has its off and `gated() == 0` after;
  - a pad edited, SET turned, ROOT turned under a sounding chord: its offs are the notes that went on;
  - CHORDS OFF: no chord; BASS OFF: no bass; CHORDS on T3: ch 3; both on T1: chord and bass on ch 1;
  - T1 muted: nothing on ch 1, bass on ch 2 plays on; T2 on KIT: bass on ch 2 over MIDI, no voice;
  - MONO on T1: the root alone; VOICING OPEN: the chord voiced; a live key at a pitch the loop holds, on T1: the loop's
    voice keeps sounding when the key lets go;
  - REC over the loop: the tape holds only the key played (`h1_loop` event count);
  - `tests/state.c`: spare bytes out of range load clamped.
- [ ] **Step 2: Run `loop`.** Expected: FAIL (no chord on MIDI).
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run `loop lane pads state tracks tape keyfollow`.** Expected: 0 failed.
- [ ] **Step 5: Commit** `The chord loop plays`.

### Task 4: MIDI only (MIX OUT)

**Files:**
- Modify: `core/synth.c` (`voice_on_ex`), `core/ui.c` (MIX's sixth subpage, HOME's tag, the toast), `core/h1.h`,
  `core/h1.c`, `app/app.c` (tell the core whether a computer listens)
- Test: `tests/loop.c`, `tests/mixer.c` (its subpage count)

**Interfaces:**
- Produces: `void h1_midi_listening(int on);` (`h1.h`: the port says once a frame whether anything listens on USB MIDI;
  the app passes `plat_midi_out_room(TO_USB) > 0`; until called, the core counts it as listening). MIX subpage 6
  `MIX OUT`: K1 to K4 `T1`..`T4`, `SOUND` or `MIDI`, the column's text the track's engine; the page reads
  `MIDI: SENDS, STAYS SILENT` (as `docs/img/chords/mixout.png`).
- Behaviour: `voice_on_ex` starts nothing on a MIDI-only track; MIDI out goes as before (tape, STEP, keys, arpeggiator,
  the loop). Mute still stops both. HOME's right tag reads `MIDI` in gold for a MIDI-only track in hand. A key on it with
  nothing listening toasts `MIDI ONLY: NO USB` (spoken), once until the track in hand or its OUT changes.

- [ ] **Step 1: Failing tests** `midi_only()`: T1 MIDI only: a key, the arpeggiator, STEP, the tape and the loop on T1
  send their MIDI and `gated() == 0`; T2 still sounds; a voice sounding when OUT turns to MIDI ends at its off; the
  column reads `MIDI`, `h1_state` keeps bit 0; `h1_midi_listening(0)` and a key: toast `MIDI ONLY: NO USB`, said once;
  listening: no toast; HOME draws `MIDI` where the tempo was (pixels of the tag differ from a SOUND track's).
- [ ] **Step 2: Run `loop`.** Expected: FAIL (voices start).
- [ ] **Step 3: Implement**, and in `app/app.c` call `h1_midi_listening` once a frame beside `usb_news`.
- [ ] **Step 4: Run `loop mixer pads basics`.** Expected: 0 failed.
- [ ] **Step 5: Commit** `MIX OUT: a track can send MIDI without sounding`.

### Task 5: CHORD LOOP, PLAY's CHORDS and BASS, the lane's cells, the key line

**Files:**
- Modify: `core/ui.c` (CHORDS gains LOOP as its second subpage: PADS, LOOP, PLAY; `page_param`, `page_value`,
  `set_param`, `h1_key`, the drawing), `tests/pads.c` and `tests/pads.txt` (PLAY is now the third subpage)
- Test: `tests/loop.c`

**Interfaces:**
- Consumes: `eng_lane_get(bar, 3)`, `eng_chord_at`, `eng_post_lane(bar, 3, v)`, `eng_loop_sounding`, `lane_bar` (the
  TAPE LANE cursor, shared).
- Produces:
  - CHORD LOOP: K1 `BAR` (1 to BARS), K2 `CHORD` (`-`, `PAD 1`..`PAD 8`, `REST`); the header `EDIT+KEY: SET BAR` and
    the key in gold; eight cells of bars around the bar in hand, each with its own entry's chord (root and type as the
    pad is now) or a dash, the playhead outlined cyan, the bar in hand white (as `docs/img/chords/loop.png`).
  - EDIT + a chord key on CHORD LOOP: `eng_post_lane(lane_bar, 3, pad)`, `lane_bar` moves on, the pad plays, EDIT's
    release does nothing else (no knob strip, no volume ring).
  - PLAY: K3 `CHORDS`, K4 `BASS` (`OFF`, `T1`..`T4`).
  - TAPE LANE's cells: a bar with a CHORD shows `P` and the pad's number under its numeral.
  - The tape page's key line, while a loop chord sounds: its name (`G MAJ7`), then ` . ` and the numeral as now.
- [ ] **Step 1: Failing tests** `loop_page()`: hold ARP, SELECT 1: `SUBPAGE 2 LOOP`, columns `BAR 1`, `CHORD -`;
  K2 +3: `CHORD PAD 3` and `eng_lane_get(0, 3) == 2`; EDIT + key 4 (pad 3): bar 2 gets pad 3 (`eng_lane_get(1,3)`),
  `BAR 3`, the pad sounds and ends, and EDIT's release leaves `st.hud` as it was; at the last bar it wraps to bar 1;
  SELECT 2: `VOICING`, `STRUM`, `CHORDS T1`, `BASS T2`; K3 -1: `CHORDS OFF` and `spare[1] == 4`; the cells drawn;
  TAPE LANE shows bar 2's marker; with the tape playing over pad 3 the key line names `A MIN`.
- [ ] **Step 2: Run `loop`.** Expected: FAIL (no LOOP subpage).
- [ ] **Step 3: Implement.** Update `tests/pads.c` and `tests/pads.txt` where they step to PLAY.
- [ ] **Step 4: Run `loop pads chords lane lines`.** Expected: 0 failed.
- [ ] **Step 5: Commit** `CHORD LOOP, and PLAY's CHORDS and BASS`.

### Task 6: Words, script, fuzz, docs, size, FM-1, the DAW

**Files:**
- Modify: `app/words.tsv`, `app/web/words/` (`python3 base/tools/gen_words.py app/words.tsv app/web/words build/ann_words.h`),
  `tests/loop.txt` (new) and `tests/run_tests.sh`, `tests/fuzz.c`, `README.md`, `tools/build_site.py`,
  `docs/ARCHITECTURE.md`, `docs/PLAN-chords.md`, `CHANGELOG.md`

- [ ] **Step 1: Words:** `EDIT+KEY: SET BAR`, `MIDI ONLY: NO USB`, `MIDI: SENDS, STAYS SILENT`, `REST`, `PAD`, `BASS`.
- [ ] **Step 2: Simulator script** `tests/loop.txt`: write four bars on CHORD LOOP with EDIT + keys, PLAY, expect Start,
  the chords on channel 1 and bass on 2 (`expect_out USB 90 30 64` and so on), STOP, expect Stop and every off.
- [ ] **Step 3: Fuzz:** lane blobs with any `part` on lane entries; states with any spare bytes; the loop playing while
  the fuzz turns knobs.
- [ ] **Step 4: Docs:** README (the chord loop, CHORDS and BASS, MIX OUT), the site manual, ARCHITECTURE (the lane's
  CHORD field, the spare bytes), CHANGELOG Unreleased, PLAN-chords sprint 3 ticked.
- [ ] **Step 5: Screens:** CHORD LOOP, PLAY and MIX OUT rendered in the simulator and looked at against the mock-ups.
- [ ] **Step 6: Both full test commands.** Expected: `run_tests: all passed`; fuzz nothing found.
- [ ] **Step 7: Commit** `Chord loop: words, script and docs`.
- [ ] **Step 8: Size (owner's yes to push).** `release.yml` by hand on `chords-loop`; record the size against 5 KB
  and 160 B (the difference from `chords-edit`'s build); the gate: 7 KB free or stop and ask.
- [ ] **Step 9: On the FM-1, then in a DAW (the owner; each step asked first).** Install the test package; play a
  four-bar loop and time it (`tools/fm1_profile.py`, the loop jam: LATE 0); record four bars in a DAW from bar 1, chords
  and bass on their own channels, no stuck notes; end with `release-all` and `master pot`.
