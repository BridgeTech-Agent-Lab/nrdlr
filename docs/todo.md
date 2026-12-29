# NRDLR TODO

## Migrate the DEV page to the Foundation contract

- [ ] Replace the product-local DEV identity/current-input renderer with
  `framework/dev.h` and `fm_standard_render_dev()`.
- [ ] Declare NRDLR's non-keybed DEV capabilities and preserve only its
  product-specific diagnostics as extensions of the shared model.
- [ ] Add native host coverage for DEV page navigation, unavailable input
  fields, redraw invalidation, and full diagnostic behavior before hardware
  validation.

## Diagnose the eighth-part stereo buzz

Hardware testing found a persistent buzz when all eight parts are requested
with any nonzero Stereo Width. The buzz disappears at Width 0 and does not
audibly change pitch as Width increases. As a temporary safety containment,
nonzero Width renders at most seven parts; Width 0 retains the full eight-part
path. The UI preserves the requested part count so this behavior is visible as
a known limitation rather than silently changing the setting.

When revisiting this chore, capture stereo WAV files and oscilloscope traces
for 7 versus 8 requested parts at Width 0, 1, and 127. Compare SINE and TAN
trig modes, inspect the eighth part's phase entry, and determine whether the
artifact is caused by alias-rich oscillator content, phase/cancellation
changes, or stereo accumulation. Remove the containment only after the
corrected path passes host and hardware audio checks.

## Measure target performance headroom

Follow `docs/nrdlr-performance-measurement.md` to capture worst-case audio
callback cycles, display frame time, flash, and RAM usage on the FM-1. Host
render timing is not a substitute for target-cycle measurements.

## Save inspiring random patches

- [x] Pilot eleven Foundation-backed patch slots with an explicit versioned
  payload. The saved state includes the seven main controls, parts, stereo
  width, all eight LFO controls, effect states and values, and MAIN output;
  transport, runtime phase, random seed/count, MIDI settings, and effect
  calibration trims remain excluded.
- [x] Use Foundation's bounded, CRC-protected persistence helpers and the
  target storage API with deferred foreground writes; do not add an NRDLR-only
  raw storage format.
- [x] Add the first user-facing SAVE family page as an approved product-local
  custom renderer. Short SAVE opens the page; its large three-way selector
  shows K1's SAVE, LOAD, or CLEAR mode, and all eleven black keys select slots
  from left to right. SAVE and LOAD return HOME; CLEAR stays on the page.
  Empty slots blink and occupied slots glow solid. HOME remains exit, PLAY
  remains transport, and FX/LFO/GLO remain family navigation buttons.
