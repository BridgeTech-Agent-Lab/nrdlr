# NRDLR performance measurement plan

This document records the target measurement needed to determine how much
real-time and memory headroom NRDLR has on the FM-1. Host render timing is not
enough: it measures the desktop test process rather than the FM-1 target.

The NRDLR native workflow has an opt-in `target_measurement` dispatch input.
When enabled, it adds `debug_stats = true` to the generated diagnostic
configuration and the application enables the platform counters at boot. The
normal push and release builds do not enable these counters.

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

Compare these transport/gate states using the same patch and control values:

- PLAY-latched drone with no keybed key held;
- keybed-momentary drone with one key held;
- PLAY-latched drone while a keybed key is held, which should mute the gate;
- transport stopped with a keybed key still held; and
- fully idle with no transport or gate source.

Record whether the field animation is moving, whether PLAY short presses are
recognized, and whether keybed press/release transitions are recognized. A
keybed action that mutes or freezes the display is not by itself evidence of a
lower DSP cost; compare the target counters for the same interval.

Record the raw `fm1_remote.py stats` output, including `late`, `maxus`, `gap`,
`pass`, crashes, and stack headroom, for each test interval. A practical
acceptance target is to keep the worst-case callback below roughly 70–80% of its
deadline, leaving room for interrupts, MIDI, display activity, and timing
variation.

## Captured diagnostic baseline

An opt-in target-measurement build of commit `71ca0d3` (device build ID
`g71ca0d34`) captured the following short stress-test baseline: `maxus` reached
5757 microseconds, `late` reached 5, and crashes remained at 0. Reported peak
stack values were 21824 bytes for main and 7372 bytes for IRQ. Because the
nominal audio deadline is 5333 microseconds, this is evidence of limited target
headroom rather than a formal performance pass. The diagnostic build and its
stats are not release artifacts; repeat the full matrix above before claiming
formal headroom.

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

## Diagnostic provenance

Retain the workflow run URL, diagnostic package SHA-256, NRDLR build ID, target
measurement flag, FM-1 model, flash JEDEC ID, test duration, raw stats output,
and visible audio/UI faults together. The diagnostic package is not a release
candidate.
