# NRDLR performance measurement plan

This document records the future measurement needed to determine how much
real-time and memory headroom NRDLR has on the FM-1. Host render timing is not
enough: it measures the desktop test process rather than the FM-1 target.

## Audio callback budget

Measure the worst-case and average cycles used by `app_render`, along with the
available cycles for one audio block and the remaining percentage of the
deadline. The measurement must run on the FM-1 target with the normal 44.1 kHz
audio path.

The worst-case matrix is:

- 8 parts in mono;
- 7 parts in stereo with nonzero Stereo Width (the current eighth-part safety
  containment remains in place);
- all eight LFOs enabled;
- the most expensive trig mode;
- Stereo Width enabled;
- Bit Crusher enabled;
- active gate and sustained audio;
- MIDI traffic present but not continuous enough to invalidate the test.

Record maximum callback cycles, average callback cycles, available callback
cycles, and percentage headroom. A practical acceptance target is to keep the
worst-case callback below roughly 70–80% of its deadline, leaving room for
interrupts, MIDI, display activity, and timing variation.

## Display budget

Measure one `app_frame` with the animated field display active, including the
field graph and `cv_blit`. The graph currently evaluates approximately 594
projected field samples per redraw. Display-only telemetry, including the
effective LFO values, should be sampled once per display refresh and must not
be moved into the audio callback or evaluated once per graph point.

Record the maximum frame time and confirm that display work cannot cause an
audio callback deadline miss.

## Memory and resource budget

Record flash and RAM usage from the target build, including static application
state, framework services, fonts, raster assets, and audio buffers. Repeat the
measurement after adding effects, additional LFO destinations, or new display
assets.

## Interpretation

The known eight-part stereo buzz is not, by itself, evidence of processor
overload. Its fixed pitch and dependence on Stereo Width currently make it a
signal-path or numerical-artifact investigation. Remove the seven-part stereo
containment only after both this timing measurement and the stereo WAV/scope
diagnostics pass.

No target-cycle measurement has been captured yet. Until one exists, hardware
success and clean audio are encouraging but should not be treated as a formal
headroom guarantee.
