# Randylogue

Custom oscillators for the Korg minilogue xd, built with the [logue SDK](https://github.com/korginc/logue-sdk).

## Oscillators

### superrandysaw

A 7-saw supersaw with PolyBLEP anti-aliasing and a sub-octave.

| Control | Does |
|---|---|
| SHAPE | Detune spread (the xd's shape LFO modulates it) |
| SHIFT + SHAPE | Mix: center saw ↔ detuned side saws |
| Menu: Curve (0–100%) | Detune response: 0 = linear, 100 = cubic (finer control near zero) |
| Menu: Phase (0/1) | 0 = free-running saws (classic), 1 = reset phases on each note (same attack every time) |
| Menu: Sub (0–100%) | Square wave one octave down |

## Setup

```sh
git clone --recursive https://github.com/rhairy/therandylogue.git   # or, in an existing clone: git submodule update --init --recursive
```

You need Docker Desktop (running) and Xcode command line tools (`clang++`).

## Listen on your Mac first

```sh
make -C harness && ./harness/render out
```

This renders WAVs to `out/` (sweeps, knob ramps, a chord, sub, a naive-vs-PolyBLEP A/B) and checks for clipping, DC, clicks, NaNs and aliasing. It exits non-zero if a check fails.

## Build for the minilogue xd

```sh
./scripts/build.sh superrandysaw        # -> dist/superrandysaw.mnlgxdunit
./scripts/build.sh superrandysaw clean
```

The first run builds Korg's `logue-sdk-dev-env` Docker image, which takes a few minutes. Later builds take seconds.

## Load it onto the synth

1. Connect the xd over USB and open the **minilogue xd Sound Librarian**.
2. Go to **User Oscillators** and drag `dist/superrandysaw.mnlgxdunit` into a free slot.
3. Send it to the synth.
4. On the xd, set the MULTI ENGINE type to **USR** and pick **superrandysaw**.

## Layout

```
oscillators/<name>/
  <dsp>.h        pure DSP, no SDK includes (shared with the harness)
  unit.cpp       logue SDK glue (OSC_INIT / CYCLE / NOTEON / PARAM)
  manifest.json  name and menu parameters
  project.mk     source list
  Makefile, ld/, tpl/   from Korg's dummy-osc template (BSD-3)
harness/         desktop WAV renderer and checks
scripts/build.sh Docker build wrapper
logue-sdk/       Korg's SDK (git submodule)
```

To start a new oscillator, copy `oscillators/superrandysaw`, rename `PROJECT` in `project.mk` and `name` in `manifest.json` (13 characters max), then replace the DSP.
