# Valeton GP-5 Metronome — Overview (Baseline: Frost v0.3.0)

## Goal
Add a standalone metronome mode to Frost GP-5 tailored for the Valeton GP-5 OLED screen and single-knob (`PARA`) + footswitch controls.

## Entry Point
- From the home screen, hold `PARA` to open **Global Settings**.
- Place **Metronome** as item **1** in **Global Settings**.
- Shift existing items down by one position: `1. Metronome`, `2. Audio`, `3. Display`, `4. Tap Tempo`, `5. System`, `6. Back`.

## Scope
- `PLAY` / `STOP` transport control
- `TAP` tempo input
- `BPM` adjustment
- `VOL` control
- 4-beat `BEAT` pattern with toggleable quarter notes
- Click `SMPL` selection (initial release: `WOOD` only)

## Reference Baseline
- Upstream firmware release: `freelender/frost-gp5` `v0.3.0`
- Pedal UX & state rules: see `docs/metro/02-pedal-ux.md`
