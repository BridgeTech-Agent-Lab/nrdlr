# NRDLR Foundation conformance

NRDLR is an existing product retrofitted to the Foundation inheritance
contract. Its snapshot remains deliberately pinned until NRDLR needs another
Foundation correction or capability.

## Foundation snapshot

- Source: `https://github.com/BridgeTech-Agent-Lab/foundation`
- Commit: `549c90fdc969e51080531aef29444e6c0baafdb0`
- Copied framework files are listed in `foundation.snapshot`.

## Adopted Foundation services

NRDLR uses the shared control, credits, display, encoder, FX, gesture, LED,
MIDI, page, persistence, renderer, and delayed LFO services. The product
workflow runs the corresponding framework tests and host smoke tests.

## Intentionally omitted Foundation services

NRDLR does not currently use the shared ARP, input-pump, note-ownership, or
instrument-rendering services. Its drone gate, field engine, and product-owned
MIDI/LFO routing remain local to NRDLR.

## Product-owned extensions

The moving mathematical field, drone gate policy, eight LFO destinations, Bit
Crusher implementation, stereo-width path, MIDI CC map, display HUD, and
product-specific splash and credits assets are NRDLR-owned behavior.
