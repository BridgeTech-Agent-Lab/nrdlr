# NRDLR / The Nerdler

![NRDLR splash screen](nrdlr-splash.png)

NRDLR is a mathematical drone synthesizer for the M-VAVE FM-1. It is built
for evolving, unstable, richly textured sound: eight independent parts move
through a complex oscillator field, while trigonometric and calculated roots
shape the result in real time.

There are no conventional pitch keys to learn. The keybed acts as a visual
and performance gate while the main controls work directly on the drone. The
interface is immediate: turn a control, hear the field change, and watch the
instrument respond.

## The sound engine

- Eight independently addressable oscillator parts;
- Calculated roots and selectable trigonometric functions;
- Shape, spread, motion, root, and trig-variation controls;
- A moving mathematical field with synchronized keybed animation;
- Stereo width from dual-mono through moderate spread to hard placement;
- Bit Crusher, Killer Filter, and Tremolo effects with live modulation support;
- Eight independent LFOs for field, oscillator, and Bit Crusher destinations.

All eight LFOs start OFF. Each LFO has its own rate, depth, waveform, delay,
phase, and invert/reset/sync mode, so the player can add motion gradually and
keep the base sound under control. REC can also generate a complete random
patch; generated patches are limited to five parts, two enabled LFOs, and one
active effect at a time.

## Start exploring

1. Press PLAY/STOP to start the drone.
2. Turn SELECT to choose a field parameter.
3. Use the four main knobs to explore spread, motion, root, and trig variation.
4. Use ALGORITHM to change the trigonometric function and PRESET to change
   the oscillator shape.
5. Use OCT− and OCT+ to reduce or increase the number of active parts.

The field display shows the current mathematical shape, root, trig function,
part count, and effective runtime values when LFO modulation is active. The
keybed animation follows the running field rather than acting as a pitched
keyboard.

## Effects, LFOs, and pages

Press FX to open and cycle the effect pages. SELECT enables or bypasses the
selected effect, and K1–K4 control its available parameters. Effects start OFF and
process in the order Bit Crusher, Killer Filter, and Tremolo. HOME exits the
FX pages.

When the selected effect has calibration metadata, press SEL to open its `FX CAL`
page. SEL advances through calibration pages, FX returns to the normal page for
that effect, and HOME exits the FX family. Calibration controls are maintainer
trimpots, not normal performance parameters.

Press LFO to enter the eight-page LFO family. Each page controls one LFO;
SELECT toggles that LFO, K1 sets rate, K2 sets depth, K3 selects waveform, and
K4 sets delay. PRESET sets phase and ALGORITHM selects the eight combinations
of invert, reset, and sync. When entering from FX, LFO opens directly on the
Bit Crusher destination.

GLO opens Stereo Width, MIDI, and MAIN OUTPUT pages. MAIN OUTPUT starts at
−24 dB and can be raised to unity gain. HOME is the universal page exit.
PLAY/STOP remains the transport and panic control. MIDI realtime Start,
Continue, and Stop messages control the drone transport, while incoming MIDI
notes provide gate sources rather than pitch.

Press REC to generate a new patch within the declared ranges. This changes
the mathematical-field controls, active parts, stereo width, MAIN trim, FX
parameters and bypass states, and all LFO settings. Generated patches are
limited to five parts, two enabled LFOs, and one active effect at a time. It
does not change the transport state or MIDI channel. REC briefly confirms the
action with its red LED. Press SAVE to open patch memory. Turn K1 to SAVE, LOAD, or CLEAR, then
press one of the eleven black keys to choose a slot. SAVE and LOAD
return to the main screen; CLEAR stays in patch memory. Empty slots blink and
occupied slots glow solid.

## MIDI control

NRDLR accepts the main parameter mappings on MIDI CC 20–26 and provides a
documented five-CC group for each of its eight LFOs. The visual
[MIDI CC quick reference](https://www.hazeanderson.com/nrdlr/nrdlr-midi-cc.html)
is designed for use beside the instrument, while the complete [NRDLR user
manual](https://www.hazeanderson.com/nrdlr/nrdlr-manual.html) covers the
interface, pages, MIDI behavior, LFOs, effects, and installation.

## Installation

Use the [NRDLR web installer](https://www.hazeanderson.com/nrdlr/install.html)
or download a tagged package from the
[GitHub releases page](https://github.com/BridgeTech-Agent-Lab/nrdlr/releases).
Development builds are for testing; use a published release for normal
installation.

## Required Foundation inheritance

NRDLR carries a deliberate, pinned snapshot of the reusable FM-1 Foundation
services. The exact Foundation commit and copied framework inventory are
recorded in [`foundation.snapshot`](foundation.snapshot), while the adopted,
omitted, and NRDLR-owned boundaries are documented in
[`docs/foundation-conformance.md`](docs/foundation-conformance.md). The
snapshot changes only when NRDLR needs a Foundation correction or capability.

## Project and licensing

NRDLR was created by Haze Anderson with OpenAI Codex assistance and is built on
the open-source [fm1-base project](https://github.com/charlesvestal/fm1-base),
created and maintained by Charles Vestal, and the reusable FM-1 Foundation
services.

Project-owned source is released under the Mozilla Public License 2.0. See
[`LICENSE`](LICENSE) and [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md) for
the complete licensing boundaries.
