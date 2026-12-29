# NRDLR Foundation conformance

NRDLR is an existing product retrofitted to the Foundation inheritance
contract. Its snapshot advances deliberately when NRDLR adopts a Foundation
correction or capability.

## Foundation snapshot

- Source: `https://github.com/BridgeTech-Agent-Lab/foundation`
- Commit: `5dfba454f7e9bdca78412e7b44bf33c5d8a0c8f6`
- Adopted correction: phase, invert, reset, and lock/sync controls are now
  available through the shared LFO contract.
- Adopted service: the shared `FmMainOutput` trim provides a conservative
  -24 dB startup attenuation, adjustable up to unity gain from the MAIN
  OUTPUT page. It is an attenuation stage, not a brick-wall limiter.
- Copied framework files are listed in `foundation.snapshot`.

## Adopted Foundation services

NRDLR uses the shared calibration, control, credits, display, encoder, FX,
gesture, LED, MIDI, note, page, renderer, and phase/mode-extended LFO
services. The product workflow runs the corresponding framework tests and host
smoke tests. The Foundation renderer snapshot includes the standard family
renderer API (`EDIT`, `ENV`, `SAVE`, `REC`, and `SEQ`). NRDLR uses the shared
family renderers where their layouts fit; its SAVE page is an approved
product-local exception because the page is intentionally a single large
three-way selector graphic rather than a standard control grid.
The snapshot includes Foundation's versioned persistence schema, generic
bounded slot backend, CRC validation, migration staging, and deferred write
helpers. NRDLR connects those services to its product-owned patch payload and
uses its custom SAVE renderer for the first user-facing save/recall page.
Short SAVE opens that page. K1 selects SAVE, LOAD, or CLEAR; all eleven black
keys select slots from left to right. SAVE or LOAD returns HOME after the
selected operation, while CLEAR stays on the page. Empty slots blink and
occupied slots glow solid. HOME remains the exit, PLAY remains transport, and
FX, LFO, and GLO remain available as illuminated family navigation buttons.
Each NRDLR LFO page now follows the Foundation control order: K1/K2/K3/K4
edit rate, depth, waveform, and delay; PRESETS edits phase; and ALGORITHM
selects the eight invert/reset/sync mode combinations.
Development and candidate builds also enable Foundation's screen mirror;
the generated `fm1.toml` must contain `mirror = true` so exact display PNGs
can be captured with `tools/fm1_mirror.py`. NRDLR provides Foundation's
`APP_REDRAW` hook so dropped or refreshed mirror frames invalidate the shared
display state and are redrawn correctly.

## Foundation Library dependency

NRDLR pins Foundation Library commit
`277b32de92befe9ba79c756cf1613d435f83a560` for its Bit Crusher, Killer Filter,
and Tremolo. The product retains its existing parameter indices and Q16 voice
pipeline, using a narrow Q16 to signed-24-bit adapter at the FX boundary. The
registered effect algorithms, parameter definitions, lifecycle state, and
no-cross-mix lane contracts are Library-owned. Legacy MIX slots remain stored
for compatibility but are internal calibration controls: the player FX page
does not render or edit them. The `FX CAL` page exposes the selected effect's
calibration metadata through Foundation's shared state, bounds, label, and
renderer helpers with the approved SEL/FX/HOME navigation contract, and the
DSP boundary applies the stored calibration value, initialized full wet.

## Intentionally omitted Foundation services

NRDLR does not currently use the shared ARP, input-pump, note-ownership, or
instrument-rendering services. Its drone gate, field engine, and product-owned
MIDI/LFO routing remain local to NRDLR.

## Product-owned extensions

The moving mathematical field, drone gate policy, eight LFO destinations,
stereo-width path, MIDI CC map, REC patch randomizer, display HUD, and
product-specific splash and credits assets are NRDLR-owned behavior. REC
randomizes only declared product ranges; generated patches are limited to five
parts, two enabled LFOs, and one active FX slot. It leaves transport and MIDI
channel selection unchanged, and gives each LFO an independent 10% enable
chance subject to the enabled-LFO limit.
