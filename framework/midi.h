/* SPDX-License-Identifier: MPL-2.0 */
#ifndef FM1_FRAMEWORK_MIDI_H
#define FM1_FRAMEWORK_MIDI_H

#include <stdint.h>

enum {
    FM_MIDI_NOTE_MIN = 0,
    FM_MIDI_NOTE_MAX = 127,
    FM_MIDI_CHANNEL_OMNI = 0xFF,
    FM_MIDI_CC_ALL_SOUND_OFF = 120,
    FM_MIDI_CC_ALL_NOTES_OFF = 123
};

typedef struct {
    uint8_t minimum;
    uint8_t maximum;
} FmMidiNoteRange;

typedef struct {
    uint8_t status;
    uint8_t channel;
    uint8_t data1;
    uint8_t data2;
} FmMidiMessage;

/* fm1-base presents a short MIDI message in a packed word with the status
 * byte at bits 8..15 and the two data bytes at bits 16..31. */
static inline int fm_midi_decode_packet(uint32_t packet, FmMidiMessage *message)
{
    uint8_t status = (uint8_t)((packet >> 8) & 0xFFu);

    if (!message || status < 0x80u || status >= 0xF0u)
        return 0;
    message->status = status & 0xF0u;
    message->channel = status & 0x0Fu;
    message->data1 = (uint8_t)((packet >> 16) & 0x7Fu);
    message->data2 = (uint8_t)((packet >> 24) & 0x7Fu);
    return 1;
}

static inline int fm_midi_is_panic(const FmMidiMessage *message)
{
    return message && message->status == 0xB0u
        && (message->data1 == FM_MIDI_CC_ALL_SOUND_OFF
            || message->data1 == FM_MIDI_CC_ALL_NOTES_OFF);
}

/* Product code supplies its normal musical range. Developer mode bypasses
 * that product range while retaining the MIDI protocol's 0..127 boundary. */
static inline int fm_midi_note_allowed(uint8_t note,
                                       const FmMidiNoteRange *range,
                                       int developer_mode)
{
    if (note > FM_MIDI_NOTE_MAX)
        return 0;
    if (developer_mode)
        return 1;
    return range && range->minimum <= range->maximum &&
        note >= range->minimum && note <= range->maximum;
}

/* Channels are zero-based here, matching the decoded MIDI status nibble.
 * Product UI may present them as one-based values to users. */
static inline int fm_midi_channel_allowed(uint8_t channel,
                                          uint8_t selected_channel,
                                          int developer_mode)
{
    if (channel > 15u)
        return 0;
    if (developer_mode || selected_channel == FM_MIDI_CHANNEL_OMNI)
        return 1;
    return selected_channel <= 15u && channel == selected_channel;
}

#endif
