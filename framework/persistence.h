/* SPDX-License-Identifier: MPL-2.0 */
#ifndef FM1_FRAMEWORK_PERSISTENCE_H
#define FM1_FRAMEWORK_PERSISTENCE_H

#include <stdint.h>

/* Products place this header at the beginning of each stored settings record.
 * The magic is product-owned; version and byte count reject records that no
 * longer match the product's current schema. */
typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t bytes;
} FmPersistenceHeader;

typedef struct {
    uint16_t remaining;
    uint8_t pending;
} FmPersistenceDeferred;

static inline void fm_persistence_init(FmPersistenceDeferred *state)
{
    if (state)
        *state = (FmPersistenceDeferred){0};
}

static inline void fm_persistence_request(FmPersistenceDeferred *state,
                                           uint16_t delay_frames)
{
    if (!state)
        return;
    state->pending = 1u;
    state->remaining = delay_frames;
}

/* Call once per foreground frame. Returns 1 exactly once when the deferred
 * write is due. Repeated requests replace the countdown, coalescing rapid
 * encoder turns into one physical flash write. */
static inline int fm_persistence_tick(FmPersistenceDeferred *state)
{
    if (!state || !state->pending)
        return 0;
    if (state->remaining) {
        --state->remaining;
        return 0;
    }
    state->pending = 0;
    return 1;
}

static inline int fm_persistence_pending(
    const FmPersistenceDeferred *state)
{
    return state && state->pending;
}

static inline void fm_persistence_header_init(FmPersistenceHeader *header,
                                               uint32_t magic,
                                               uint16_t version,
                                               uint16_t bytes)
{
    if (!header)
        return;
    header->magic = magic;
    header->version = version;
    header->bytes = bytes;
}

static inline int fm_persistence_header_valid(
    const FmPersistenceHeader *header, uint32_t magic, uint16_t version,
    uint16_t bytes)
{
    return header && header->magic == magic && header->version == version
        && header->bytes == bytes;
}

#endif
