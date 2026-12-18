# Valeton GP-5 Metronome — Pedal OLED UX & Controls (Baseline: Frost v0.3.0)

## Control Concept
Single-knob navigation and editing via **PARA** encoder/button + **Footswitch** for quick exit/return, without deep submenus.

## Entry Point (Global Settings)
- From the home screen, hold **PARA** to open **Global Settings**.
- **Metronome** is item **1**; existing items shift down by one:
  1. Metronome
  2. Audio
  3. Display
  4. Tap Tempo
  5. System
  6. Back

## Screen Zones
1. **Header (`METRONOME`)**: Always-lit top bar and accent lines.
2. **Transport (`PLAY` / `STOP`)**: Start/stop metronome click.
3. **Tempo (`TAP`)**: Tap tempo input.
4. **BPM**: Main tempo value (fast/step adjustment).
5. **VOL**: Metronome volume (`0–100`, bar + numeric readout).
6. **BEAT**: 4 quarter-note slots (`[■]` active, `[ ]` muted).
7. **SMPL**: Click sound sample (`WOOD` only for the initial release).

## Focus & Highlight States
- **Active / focused element**: Bright cyan frame/highlight.
- **Passive elements**: Dimmed cyan/dark framing.

## PARA & Footswitch Behavior
- **Rotate PARA (left / right)**: Move focus between zones (navigation mode) or change value (edit mode).
- **Short press PARA**:
  - On `PLAY` / `STOP`: toggle playback.
  - On `TAP`: register tap tempo.
  - On `BPM` / `VOL`: enter/confirm edit mode.
  - On `SMPL`: fixed to `WOOD` in the initial release (confirm/no-op if no alternate samples exist).
  - On `BEAT`: enter/confirm edit mode (move across slots 1–4 as defined by firmware).
- **Hold PARA (in `BEAT` edit mode)**: Toggle the selected quarter-note slot on/off.
- **Footswitch (short press)**: Return to previous screen / exit without discarding committed changes (confirm exact conflict rules with TAP binding).
