/* SPDX-License-Identifier: MPL-2.0 */
#ifndef FM1_FRAMEWORK_DEV_H
#define FM1_FRAMEWORK_DEV_H

#include <stdint.h>

#include "note.h"

enum {
    FM_DEV_PAGE_IDENTITY = 0u,
    FM_DEV_PAGE_INPUT = 1u,
    FM_DEV_PAGE_COUNT = 2u
};

enum {
    FM_DEV_CAP_MIDI = 1u << 0,
    FM_DEV_CAP_KEYBED = 1u << 1,
    FM_DEV_CAP_OCTAVE = 1u << 2
};

#define FM_DEV_CAP_NOTE_INPUT (FM_DEV_CAP_MIDI | FM_DEV_CAP_KEYBED)

/* Foundation's standard diagnostic state. Products may add product-specific
 * fields, but the current note, octave, page, and source behavior belong to
 * this contract. */
typedef struct {
    uint8_t page;
    uint8_t page_count;
    uint8_t capabilities;
    int16_t note;
    uint8_t note_source;
    uint8_t gate;
    int8_t octave;
    int8_t octave_min;
    int8_t octave_max;
} FmDevState;

static inline void fm_dev_init(FmDevState *state, uint8_t page_count,
                               uint8_t capabilities, int8_t octave_min,
                               int8_t octave_max, int8_t octave)
{
    if (!state)
        return;
    *state = (FmDevState){0};
    state->page_count = page_count ? page_count : 1u;
    state->capabilities = capabilities;
    if (capabilities & FM_DEV_CAP_OCTAVE) {
        state->octave_min = octave_min;
        state->octave_max = octave_max < octave_min ? octave_min : octave_max;
        state->octave = octave < state->octave_min ? state->octave_min
                                                    : octave;
        if (state->octave > state->octave_max)
            state->octave = state->octave_max;
    }
    state->note = -1;
    state->note_source = FM_NOTE_SOURCE_COUNT;
}

static inline uint8_t fm_dev_next_page(FmDevState *state)
{
    if (!state || !state->page_count)
        return 0u;
    state->page = (uint8_t)((state->page + 1u) % state->page_count);
    return state->page;
}

static inline void fm_dev_set_octave(FmDevState *state, int32_t delta)
{
    int32_t next;

    if (!state || !(state->capabilities & FM_DEV_CAP_OCTAVE))
        return;
    next = (int32_t)state->octave + delta;
    if (next < state->octave_min)
        next = state->octave_min;
    if (next > state->octave_max)
        next = state->octave_max;
    state->octave = (int8_t)next;
}

static inline void fm_dev_clear_note(FmDevState *state)
{
    if (!state)
        return;
    state->note = -1;
    state->note_source = FM_NOTE_SOURCE_COUNT;
    state->gate = 0u;
}

/* Update the displayed note after the input pump has updated the shared note
 * tracker. On release, another held note wins deterministically, so a keybed
 * release cannot erase a still-held MIDI note (or vice versa). */
static inline void fm_dev_note_event(FmDevState *state,
                                     const FmNoteTracker *tracker,
                                     uint8_t source, int on, uint8_t note)
{
    int source_enabled;

    if (!state || note >= FM_NOTE_COUNT)
        return;
    source_enabled = source == FM_NOTE_SOURCE_KEYBED
        ? (state->capabilities & FM_DEV_CAP_KEYBED) != 0
        : source == FM_NOTE_SOURCE_MIDI
        ? (state->capabilities & FM_DEV_CAP_MIDI) != 0
        : 0;
    if (!source_enabled)
        return;
    if (on) {
        state->note = (int16_t)note;
        state->note_source = source < FM_NOTE_SOURCE_COUNT
            ? source : FM_NOTE_SOURCE_COUNT;
        state->gate = 1u;
        return;
    }
    if (tracker && fm_note_tracker_any(tracker)) {
        for (int32_t candidate = FM_NOTE_COUNT - 1; candidate >= 0;
             --candidate) {
            uint8_t found_source = FM_NOTE_SOURCE_COUNT;

            if (!fm_note_tracker_note_active(tracker,
                                              (uint8_t)candidate))
                continue;
            for (uint8_t active_source = 0;
                 active_source < FM_NOTE_SOURCE_COUNT; ++active_source) {
                int active_source_enabled = active_source
                    == FM_NOTE_SOURCE_KEYBED
                    ? (state->capabilities & FM_DEV_CAP_KEYBED) != 0
                    : active_source == FM_NOTE_SOURCE_MIDI
                    ? (state->capabilities & FM_DEV_CAP_MIDI) != 0
                    : 0;

                if (!active_source_enabled)
                    continue;
                if (tracker->source_counts[active_source][candidate]) {
                    found_source = active_source;
                    break;
                }
            }
            if (found_source == FM_NOTE_SOURCE_COUNT)
                continue;
            state->note = (int16_t)candidate;
            state->note_source = found_source;
            state->gate = 1u;
            return;
        }
    }
    fm_dev_clear_note(state);
}

#endif
