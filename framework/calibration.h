/* SPDX-License-Identifier: MPL-2.0 */
#ifndef FM1_FRAMEWORK_CALIBRATION_H
#define FM1_FRAMEWORK_CALIBRATION_H

#include <stdint.h>

/* Four is the current bounded calibration storage capacity. It is not the
 * width of the normal player-facing FX parameter family; a later contract
 * change may raise this value independently. */
enum {
    FM_CALIBRATION_MAX_PARAMETERS = 4u,
    FM_CALIBRATION_PAGE_NONE = 0u
};

typedef struct {
    const char *id;
    const char *name;
    const char *unit;
    int32_t minimum;
    int32_t maximum;
    int32_t initial;
} FmCalibrationParameter;

typedef struct {
    uint8_t parameter_count;
    const FmCalibrationParameter *parameters;
} FmCalibrationDescriptor;

/* Page zero is the normal FX page. Calibration pages are one-based so the
 * active page can be used directly as a descriptor index after subtracting
 * one. Products own the values; this state only owns navigation. */
typedef struct {
    uint8_t page;
} FmCalibrationState;

static inline uint8_t fm_calibration_page_count(
    const FmCalibrationDescriptor *descriptor)
{
    if (!descriptor || !descriptor->parameters)
        return 0u;
    return descriptor->parameter_count > FM_CALIBRATION_MAX_PARAMETERS
        ? FM_CALIBRATION_MAX_PARAMETERS : descriptor->parameter_count;
}

static inline void fm_calibration_init(FmCalibrationState *state)
{
    if (state)
        state->page = FM_CALIBRATION_PAGE_NONE;
}

static inline int fm_calibration_active(const FmCalibrationState *state)
{
    return state && state->page != FM_CALIBRATION_PAGE_NONE;
}

static inline void fm_calibration_exit(FmCalibrationState *state)
{
    if (state)
        state->page = FM_CALIBRATION_PAGE_NONE;
}

/* Advance from the normal FX page into calibration, then wrap through all
 * calibration pages. A descriptor with no parameters remains inactive. */
static inline uint8_t fm_calibration_advance(
    FmCalibrationState *state, const FmCalibrationDescriptor *descriptor)
{
    uint8_t count = fm_calibration_page_count(descriptor);

    if (!state)
        return FM_CALIBRATION_PAGE_NONE;
    if (!count) {
        state->page = FM_CALIBRATION_PAGE_NONE;
        return state->page;
    }
    if (state->page == FM_CALIBRATION_PAGE_NONE || state->page >= count)
        state->page = 1u;
    else
        ++state->page;
    return state->page;
}

static inline const FmCalibrationParameter *fm_calibration_parameter(
    const FmCalibrationDescriptor *descriptor, uint8_t page)
{
    uint8_t count = fm_calibration_page_count(descriptor);

    if (!descriptor || page == FM_CALIBRATION_PAGE_NONE || page > count)
        return 0;
    return &descriptor->parameters[page - 1u];
}

static inline int32_t fm_calibration_clamp(
    const FmCalibrationDescriptor *descriptor, uint8_t page, int32_t value)
{
    const FmCalibrationParameter *parameter =
        fm_calibration_parameter(descriptor, page);

    if (!parameter)
        return value;
    if (value < parameter->minimum)
        return parameter->minimum;
    if (value > parameter->maximum)
        return parameter->maximum;
    return value;
}

/* Return nonzero when the bounded value changed. Product code can use the
 * returned value to synchronize its DSP state without duplicating bounds
 * policy. Encoder deltas are expected to be bounded control deltas. */
static inline int fm_calibration_adjust(
    const FmCalibrationDescriptor *descriptor, uint8_t page,
    int32_t value, int32_t delta, int32_t *value_out)
{
    int32_t next;

    if (!value_out || !fm_calibration_parameter(descriptor, page))
        return 0;
    next = fm_calibration_clamp(descriptor, page, value + delta);
    *value_out = next;
    return next != value;
}

/* Produce the Foundation calibration label used by the shared renderer.
 * Twenty-three source-name characters plus the eight-character suffix fit
 * the existing 32-byte product buffers including the terminator. */
static inline void fm_calibration_label(const char *name, char *out,
                                        uint32_t capacity)
{
    static const char suffix[] = " TRIMPOT";
    const uint32_t suffix_length = (uint32_t)sizeof(suffix) - 1u;
    uint32_t limit;
    uint32_t name_limit;
    uint32_t index = 0u;

    if (!out || !capacity)
        return;
    limit = capacity - 1u;
    name_limit = limit > suffix_length ? limit - suffix_length : limit;
    while (name && name[index] && index < name_limit) {
        out[index] = name[index];
        ++index;
    }
    if (limit >= suffix_length) {
        for (uint32_t suffix_index = 0u;
             suffix_index < suffix_length && index < limit; ++suffix_index)
            out[index++] = suffix[suffix_index];
    }
    out[index] = 0;
}

#endif
