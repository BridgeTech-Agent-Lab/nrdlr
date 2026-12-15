/* SPDX-License-Identifier: MPL-2.0 */
#ifndef FM1_FRAMEWORK_LED_H
#define FM1_FRAMEWORK_LED_H

#include <stdint.h>

typedef struct {
    uint32_t bright_buttons;
    uint32_t dim_buttons;
    uint32_t bright_keys;
    uint32_t dim_keys;
    uint32_t physical_keys;
    uint32_t midi_keys;
    uint8_t enabled;
} FmLedFrame;

/* Compose a product policy into the four masks expected by fm1-base's LED
 * driver. Physical and MIDI key ownership remain separate in the frame even
 * though the default visual policy combines them for brightness. */
static inline void fm_led_compose(FmLedFrame *frame,
                                  uint32_t all_buttons, uint32_t all_keys,
                                  uint32_t bright_buttons,
                                  uint32_t physical_keys, uint32_t midi_keys,
                                  int background_glow)
{
    uint32_t bright_keys;

    if (!frame)
        return;
    bright_buttons &= all_buttons;
    physical_keys &= all_keys;
    midi_keys &= all_keys;
    bright_keys = physical_keys | midi_keys;
    frame->bright_buttons = bright_buttons;
    frame->dim_buttons = background_glow
        ? all_buttons & ~bright_buttons : 0u;
    frame->bright_keys = bright_keys;
    frame->dim_keys = background_glow ? all_keys & ~bright_keys : 0u;
    frame->physical_keys = physical_keys;
    frame->midi_keys = midi_keys;
    frame->enabled = 1u;
}

#endif
