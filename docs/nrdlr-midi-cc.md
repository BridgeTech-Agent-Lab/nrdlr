# NRDLR MIDI CC reference

This document records the MIDI Continuous Controller (CC) contract for NRDLR.
It is intended to be the source material for the user manual and for testing
with MIDI controllers and sequencers.

## General rules

- NRDLR listens for CC messages on the selected MIDI channel. The MIDI page
  selects channels 1–16; the default is channel 1.
- CC routing is independent of the current display page. A CC can change a
  parameter while the main screen, MIDI page, FX page, or any LFO page is
  visible.
- All mapped CC values use the normal MIDI data-value range 0–127.
- The mappings below are NRDLR product mappings. They are not intended to
  redefine General MIDI controller meanings globally.
- CC 120–127 remain reserved for MIDI channel-mode behavior and panic-related
  handling; NRDLR does not use them as parameter controls.
- MIDI realtime Start, Continue, and Stop are handled as global transport
  messages, before channel filtering. They start, continue, or stop the drone
  and are not part of the CC parameter map.

## Main mathematical-field parameters

| CC | Parameter | NRDLR range | Value mapping |
| ---: | --- | --- | --- |
| 20 | Field | 0–7 | 0 selects ARC; 7 selects CLOUD |
| 21 | Trig function | 0–3 | SINE, COS, TAN, MIX |
| 22 | Shape | −64…63 logical | 0 is the negative endpoint; 127 is the positive endpoint |
| 23 | Spread | 0–127 | 0–100% logical spread |
| 24 | Motion | 0–127 | Exponential clock/motion range |
| 25 | Root | 80–8000 Hz | 0 is the low endpoint; 127 is the high endpoint |
| 26 | Trig variation | 0–127 | 0–100% logical variation |

CC 20–26 are routed through the same normalized control mapping used by the
FM-1 encoders. Intermediate values are scaled to the parameter's declared
range, including the signed Shape range.

## LFO controls

NRDLR has eight independent LFO slots. Each slot owns five consecutive CCs:

| LFO slot | Destination | Enable | Rate | Depth | Waveform | Delay |
| ---: | --- | ---: | ---: | ---: | ---: | ---: |
| 1 | Field | 80 | 81 | 82 | 83 | 84 |
| 2 | Motion | 85 | 86 | 87 | 88 | 89 |
| 3 | Spread | 90 | 91 | 92 | 93 | 94 |
| 4 | Trig function | 95 | 96 | 97 | 98 | 99 |
| 5 | Shape | 100 | 101 | 102 | 103 | 104 |
| 6 | Root | 105 | 106 | 107 | 108 | 109 |
| 7 | Trig variation | 110 | 111 | 112 | 113 | 114 |
| 8 | Bit Crusher RATE | 115 | 116 | 117 | 118 | 119 |

The five controls in every row have the following behavior:

| Control | CC value behavior |
| --- | --- |
| Enable | 0–63 = OFF; 64–127 = ON |
| Rate | 0–127 normalized LFO rate |
| Depth | 0–127 normalized modulation depth |
| Waveform | Five bands select SINE, TRI, SAW+, SAW−, SQUARE |
| Delay | 0–127 normalized delay, up to 2 seconds |

Waveform bands are:

| CC value | Waveform |
| ---: | --- |
| 0–25 | SINE |
| 26–51 | TRI |
| 52–76 | SAW+ |
| 77–102 | SAW− |
| 103–127 | SQUARE |

All eight LFOs boot OFF. A mapped Enable CC can turn a slot on without
changing its current rate, depth, waveform, or delay settings. LFO modulation
is bounded and is applied to the corresponding destination in the audio path;
the display follows the mathematical-field destinations where applicable.

The FM-1 LFO pages additionally expose phase and the eight combinations of
invert, reset, and sync through PRESET and ALGORITHM. These controls are
product-local and do not currently have MIDI CC assignments. REC randomizes
the complete LFO control state and gives each slot a 10% chance of starting
enabled, while limiting generated patches to two enabled LFOs; this does not
alter the CC map.

LFO 8 modulates the Bit Crusher's RATE control, not its MIX control. It has an
audible effect only while the Bit Crusher is selected and enabled on the FX
page. From the FX page, pressing LFO opens directly on the LFO 8 / Bit Crusher
RATE page.

## Current non-mappings

The following functions currently have no NRDLR MIDI CC assignment:

- Bit Crusher BITS, RATE, and LEVEL as direct external controls. MIX is an
  internal full-wet calibration value. LFO 8 modulates Bit Crusher RATE; the
  FX page remains the direct user interface.
- Killer Filter CUTOFF, Q, and MODE. MIX is an internal full-wet calibration
  value.
- Tremolo RATE, DEPTH, and MODE. MIX is an internal full-wet calibration value.
- Parts count.
- Stereo Width. This is intentionally a local GLO-page control for now; CC
  routing can be added later if external stereo automation proves useful.
- PLAY/STOP and MIDI realtime transport, plus panic.
- MIDI channel selection.
- Page selection and navigation.

This separation keeps transport, panic, and page navigation out of the
parameter-control range and leaves room for future, explicitly documented
extensions.
