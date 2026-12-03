# A22 on the M-VAVE SMK-37

A22 runs on the M-VAVE SMK-37 as well as the FM-1: the same engines, effects, tape, projects and screens, with the
SMK's 37 velocity keys, 16 pads, 4 faders, 2 wheels and 8 knobs added. Everything in the [README](README.md) applies;
this page says what is different.

> **Not yet played at length on a unit.** The board support comes from fm1-base and felucca-bsp, whose SMK-37 layer has
> run on an SMK-37 Elite. A22's mapping is tested in fm1-base's simulator. Install it only if you are ready to go back
> to stock (below).

## Models

| Keyboard | Package | Identity |
|---|---|---|
| SMK-37 Pro (also Starrykey 37 Play) | `a22-smk37.fwsc` | `SMK-37 Pro_...` |
| SMK-37 Elite | `a22-smk37-elite.fwsc` | `SMK-37 Elite_...` |
| MKE-P37 | `a22-smk37-mke.fwsc` | `MKE-P37_...` |

Each package carries its model's identity, so the installer refuses it on another model, and M-VAVE's updater
still takes that model's own firmware afterwards.

## Controls

The FM-1's controls all keep a home, so the FM-1 manual still applies; the SMK's extras add to them.

| SMK-37 | A22 |
|---|---|
| Keys F3..G5 (the middle 27) | the FM-1's 27 keys, with velocity |
| Keys C3..E3 and G#5..C6 | more notes, with velocity (octave and scale as the other keys) |
| Pads 1..8 (top row), 9..16 (bottom) | the FM-1's 16 white keys, left to right, with velocity: steps, snapshots and chord pads as those keys are. Lit as the keys' lights, in the track in hand's colour |
| K1 | MASTER (kept through power-off) |
| K2 | SELECT |
| K3 | ALGORITHM |
| K4 | PRESETS |
| K5..K8 | KNOB 1..4 (the screen's blue, green, white and orange columns). Where the FM-1 screen says K1..K4, the SMK's says K5..K8 |
| Faders 1..4 | the volume of tracks 1..4; a fader takes over once it is moved |
| Pitch wheel | pitch bend, +-2 semitones, on the track in hand |
| Mod wheel | vibrato, 10 Hz, up to +-1 semitone, on the track in hand |
| FX | FX |
| SCALE | SEL |
| CHORD | ENV |
| NOTE REPEAT | LFO |
| PARA | EDIT |
| GLOBE | GLO |
| PATCH | HOME |
| BT | SAVE |
| ARP, SEQ, SEQ PLAY, SEQ REC | ARP, SEQ, PLAY, REC |
| OCTAVE- / OCTAVE+ | OCT- / OCT+ |
| KNOB BANK, FADER BANK, < and > | not used yet |
| TRS jack | MIDI out (what goes to USB). There is no MIDI in over TRS on the SMK-37 |

## Build

As for the FM-1 ([README](README.md#for-developers)), with the board and model in the environment:

```
FM1B_BOARD=smk37 FM1B_MODEL=pro   ./build.sh    # app/build/a22-smk37.fwsc
FM1B_BOARD=smk37 FM1B_MODEL=elite ./build.sh    # app/build/a22-smk37-elite.fwsc
FM1B_BOARD=smk37 FM1B_MODEL=mke   ./build.sh    # app/build/a22-smk37-mke.fwsc
FM1B_BOARD=smk37 FM1B_MODEL=pro   ./build.sh --host   # the simulator: tests/smk37.txt
```

Both boards write the same intermediate files: build the FM-1 last before running `tests/run_tests.sh`.

## Install

**Back up first:** a full flash backup of the keyboard, as fm1-base's backup tool makes it, kept somewhere safe.
Charge the keyboard and use a USB cable that carries data. A22 is community firmware with no warranty and nothing to
do with M-VAVE; you install it at your own risk.

```
pip3 install mido python-rtmidi
python3 base/tools/fm1_install.py app/build/a22-smk37.fwsc     # your model's package
```

The first start clears the settings the stock firmware or another firmware kept (its data is not A22's). The
keyboard's calibration and the way back to stock are not touched.

## Back to stock

Install M-VAVE's own firmware for your model with M-VAVE's **M-UPGRADE**. A22 keeps the stock firmware's protected
areas (its boot, calibration and settings windows) as they were.

## Safety

- A22 never writes the SMK-37's protected flash: the boot area, the calibration (BTIF, USRTRIM), the stock settings
  area (USR) and key_mac. The flash driver and the update loader refuse them.
- A package for another model, or an FM-1 package, is refused before anything is written, also when an install that
  was cut off is resumed.
- If A22 doesn't start twice in a row it comes up in SAFE MODE, with working USB, so it can be installed again or
  replaced.
