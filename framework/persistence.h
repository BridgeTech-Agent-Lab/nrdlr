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

typedef enum {
    FM_PERSISTENCE_REJECTED = 0,
    FM_PERSISTENCE_CURRENT = 1,
    FM_PERSISTENCE_MIGRATED = 2
} FmPersistenceLoadResult;

/* Products own the payload format. The migration callback receives only the
 * old payload bytes and writes the current payload bytes; the shared helper
 * owns envelope validation and initializes the current header. Payloads must
 * be explicit byte formats rather than compiler-layout-dependent structs. */
typedef int (*FmPersistenceMigration)(uint16_t from_version,
                                      const uint8_t *old_payload,
                                      uint16_t old_bytes,
                                      uint8_t *current_payload,
                                      uint16_t current_bytes,
                                      void *context);

typedef struct {
    uint32_t magic;
    uint16_t current_version;
    uint16_t current_bytes;
    uint16_t minimum_version;
    FmPersistenceMigration migrate;
    void *context;
} FmPersistenceSchema;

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

static inline int fm_persistence_schema_init(
    FmPersistenceSchema *schema, uint32_t magic, uint16_t current_version,
    uint16_t current_bytes, uint16_t minimum_version,
    FmPersistenceMigration migrate, void *context)
{
    if (!schema || !current_version || current_bytes < sizeof(FmPersistenceHeader)
        || !minimum_version || minimum_version > current_version)
        return 0;
    schema->magic = magic;
    schema->current_version = current_version;
    schema->current_bytes = current_bytes;
    schema->minimum_version = minimum_version;
    schema->migrate = migrate;
    schema->context = context;
    return 1;
}

static inline int fm_persistence_schema_record_init(
    const FmPersistenceSchema *schema, void *record)
{
    if (!schema || !record)
        return 0;
    fm_persistence_header_init((FmPersistenceHeader *)record, schema->magic,
                               schema->current_version, schema->current_bytes);
    return 1;
}

static inline void fm_persistence_copy_bytes(uint8_t *destination,
                                             const uint8_t *source,
                                             uint16_t bytes)
{
    uint16_t index;

    for (index = 0u; index < bytes; ++index)
        destination[index] = source[index];
}

/* Load a complete stored record into the product's current record buffer.
 * CURRENT is returned for an exact schema match. MIGRATED is returned when a
 * product callback accepted an older supported version. Newer, malformed,
 * wrong-magic, or unsupported records are rejected without touching output. */
static inline FmPersistenceLoadResult fm_persistence_schema_load(
    const FmPersistenceSchema *schema, const void *stored_record,
    uint16_t stored_bytes, void *current_record, uint16_t current_bytes)
{
    const FmPersistenceHeader *stored_header;
    FmPersistenceHeader *current_header;
    uint16_t old_payload_bytes;
    uint16_t current_payload_bytes;

    if (!schema || !stored_record || !current_record
        || current_bytes != schema->current_bytes
        || current_bytes < sizeof(FmPersistenceHeader)
        || stored_bytes < sizeof(FmPersistenceHeader))
        return FM_PERSISTENCE_REJECTED;

    stored_header = (const FmPersistenceHeader *)stored_record;
    if (stored_header->magic != schema->magic
        || stored_header->bytes != stored_bytes
        || stored_header->bytes < sizeof(FmPersistenceHeader))
        return FM_PERSISTENCE_REJECTED;

    if (stored_header->version == schema->current_version
        && stored_bytes == schema->current_bytes) {
        fm_persistence_copy_bytes((uint8_t *)current_record,
                                   (const uint8_t *)stored_record,
                                   current_bytes);
        return FM_PERSISTENCE_CURRENT;
    }

    if (stored_header->version < schema->minimum_version
        || stored_header->version >= schema->current_version
        || !schema->migrate)
        return FM_PERSISTENCE_REJECTED;

    old_payload_bytes = (uint16_t)(stored_bytes - sizeof(FmPersistenceHeader));
    current_payload_bytes =
        (uint16_t)(current_bytes - sizeof(FmPersistenceHeader));
    current_header = (FmPersistenceHeader *)current_record;
    fm_persistence_header_init(current_header, schema->magic,
                               schema->current_version, schema->current_bytes);
    if (!schema->migrate(
            stored_header->version,
            (const uint8_t *)stored_record + sizeof(FmPersistenceHeader),
            old_payload_bytes,
            (uint8_t *)current_record + sizeof(FmPersistenceHeader),
            current_payload_bytes, schema->context)) {
        return FM_PERSISTENCE_REJECTED;
    }
    return FM_PERSISTENCE_MIGRATED;
}

/* Generic bounded persistence slots. The callbacks are deliberately small
 * adapters around the platform's object store (plat_store_load/save on the
 * FM-1). Foundation owns slot bounds, record framing, CRC validation, and
 * migration staging; products own the object-number range and payload bytes.
 * The service performs no allocation and is never intended for app_render(). */
#define FM_PERSISTENCE_STORE_MAX_SLOTS 32u
#define FM_PERSISTENCE_STORE_HEADER_BYTES 12u

typedef struct {
    uint32_t magic;          /* product/record type identifier */
    uint16_t version;
    uint16_t payload_bytes;
    uint32_t checksum;       /* CRC-32 of payload bytes */
} FmPersistenceStoreHeader;

typedef int (*FmPersistenceStoreRead)(void *context, uint32_t object,
                                      void *destination, uint16_t capacity);
typedef int (*FmPersistenceStoreWrite)(void *context, uint32_t object,
                                       const void *source, uint16_t bytes);
typedef int (*FmPersistenceStoreClear)(void *context, uint32_t object);

typedef struct {
    FmPersistenceStoreRead read;
    FmPersistenceStoreWrite write;
    FmPersistenceStoreClear clear;
    void *context;
} FmPersistenceStoreIo;

typedef struct {
    uint32_t magic;
    uint16_t current_version;
    uint16_t minimum_version;
    uint16_t current_payload_bytes;
    FmPersistenceMigration migrate;
    void *context;
} FmPersistenceStoreSchema;

typedef struct {
    uint32_t object_base;
    uint16_t slot_count;
    uint16_t max_payload_bytes;
    FmPersistenceStoreIo io;
    FmPersistenceStoreSchema schema;
    uint8_t *record_buffer;
    uint16_t record_capacity;
    uint8_t *migration_buffer;
    uint16_t migration_capacity;
} FmPersistenceStoreConfig;

typedef struct {
    FmPersistenceStoreConfig config;
    FmPersistenceDeferred deferred;
} FmPersistenceStore;

typedef enum {
    FM_PERSISTENCE_STORE_FAILED = 0,
    FM_PERSISTENCE_STORE_SAVED = 1,
    FM_PERSISTENCE_STORE_CLEARED = 2
} FmPersistenceStoreResult;

/* This is the standard CRC-32 used by the platform storage envelope. It is
 * intentionally bounded and allocation-free so it can be tested independently
 * of the target storage implementation. */
static inline uint32_t fm_persistence_store_crc32(const uint8_t *bytes,
                                                   uint16_t count)
{
    uint32_t crc = 0xFFFFFFFFu;

    if (!bytes && count)
        return 0u;
    for (uint16_t index = 0u; index < count; ++index) {
        crc ^= bytes[index];
        for (uint8_t bit = 0u; bit < 8u; ++bit)
            crc = (crc >> 1u) ^ (0xEDB88320u & (uint32_t)-(int32_t)(crc & 1u));
    }
    return ~crc;
}

static inline uint16_t fm_persistence_store_read_u16(const uint8_t *bytes)
{
    return (uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8u);
}

static inline uint32_t fm_persistence_store_read_u32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8u)
        | ((uint32_t)bytes[2] << 16u) | ((uint32_t)bytes[3] << 24u);
}

static inline void fm_persistence_store_write_u16(uint8_t *bytes,
                                                  uint16_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8u);
}

static inline void fm_persistence_store_write_u32(uint8_t *bytes,
                                                  uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8u);
    bytes[2] = (uint8_t)(value >> 16u);
    bytes[3] = (uint8_t)(value >> 24u);
}

static inline int fm_persistence_store_slot_valid(
    const FmPersistenceStore *store, uint16_t slot)
{
    return store && slot < store->config.slot_count;
}

static inline uint32_t fm_persistence_store_object(
    const FmPersistenceStore *store, uint16_t slot)
{
    return store->config.object_base + (uint32_t)slot;
}

/* A product supplies one bounded raw-record buffer and, when migrations are
 * supported, one bounded migration buffer. The buffers are reused across all
 * slots, so storage cost does not multiply by slot count. */
static inline int fm_persistence_store_init(
    FmPersistenceStore *store, const FmPersistenceStoreConfig *config)
{
    uint32_t record_bytes;

    if (!store || !config || !config->io.read || !config->io.write
        || !config->io.clear || !config->slot_count
        || config->slot_count > FM_PERSISTENCE_STORE_MAX_SLOTS
        || !config->schema.magic || !config->schema.current_version
        || !config->schema.minimum_version
        || config->schema.minimum_version > config->schema.current_version
        || !config->max_payload_bytes
        || config->schema.current_payload_bytes > config->max_payload_bytes
        || !config->record_buffer)
        return 0;
    if (config->object_base > UINT32_MAX
            - (uint32_t)(config->slot_count - 1u))
        return 0;
    record_bytes = FM_PERSISTENCE_STORE_HEADER_BYTES
        + (uint32_t)config->max_payload_bytes;
    if (record_bytes > UINT16_MAX || config->record_capacity < record_bytes)
        return 0;
    if (config->schema.migrate
        && (!config->migration_buffer
            || config->migration_capacity
                < config->schema.current_payload_bytes))
        return 0;
    store->config = *config;
    fm_persistence_init(&store->deferred);
    return 1;
}

static inline FmPersistenceStoreResult fm_persistence_store_save(
    FmPersistenceStore *store, uint16_t slot, const uint8_t *payload,
    uint16_t payload_bytes)
{
    uint8_t *record;
    uint32_t record_bytes;

    if (!fm_persistence_store_slot_valid(store, slot)
        || (payload_bytes && !payload)
        || payload_bytes > store->config.max_payload_bytes)
        return FM_PERSISTENCE_STORE_FAILED;
    record_bytes = FM_PERSISTENCE_STORE_HEADER_BYTES
        + (uint32_t)payload_bytes;
    record = store->config.record_buffer;
    fm_persistence_store_write_u32(record, store->config.schema.magic);
    fm_persistence_store_write_u16(record + 4u,
                                    store->config.schema.current_version);
    fm_persistence_store_write_u16(record + 6u, payload_bytes);
    fm_persistence_store_write_u32(
        record + 8u, fm_persistence_store_crc32(payload, payload_bytes));
    fm_persistence_copy_bytes(store->config.record_buffer
                                   + FM_PERSISTENCE_STORE_HEADER_BYTES,
                               payload, payload_bytes);
    return store->config.io.write(
               store->config.io.context,
               fm_persistence_store_object(store, slot),
               store->config.record_buffer, (uint16_t)record_bytes) == 0
        ? FM_PERSISTENCE_STORE_SAVED : FM_PERSISTENCE_STORE_FAILED;
}

static inline FmPersistenceLoadResult fm_persistence_store_load(
    FmPersistenceStore *store, uint16_t slot, uint8_t *payload,
    uint16_t payload_capacity, uint16_t *payload_bytes)
{
    uint8_t *stored_payload;
    uint32_t magic, checksum;
    uint16_t version, stored_payload_bytes;
    int stored_bytes;

    if (!fm_persistence_store_slot_valid(store, slot) || !payload
        || !payload_bytes)
        return FM_PERSISTENCE_REJECTED;
    stored_bytes = store->config.io.read(
        store->config.io.context, fm_persistence_store_object(store, slot),
        store->config.record_buffer, store->config.record_capacity);
    if (stored_bytes < (int)FM_PERSISTENCE_STORE_HEADER_BYTES)
        return FM_PERSISTENCE_REJECTED;
    magic = fm_persistence_store_read_u32(store->config.record_buffer);
    version = fm_persistence_store_read_u16(
        store->config.record_buffer + 4u);
    stored_payload_bytes = fm_persistence_store_read_u16(
        store->config.record_buffer + 6u);
    checksum = fm_persistence_store_read_u32(
        store->config.record_buffer + 8u);
    stored_payload = store->config.record_buffer
        + FM_PERSISTENCE_STORE_HEADER_BYTES;
    if (magic != store->config.schema.magic
        || stored_payload_bytes > store->config.max_payload_bytes
        || stored_bytes != (int)(FM_PERSISTENCE_STORE_HEADER_BYTES
                                 + stored_payload_bytes)
        || checksum != fm_persistence_store_crc32(
               stored_payload, stored_payload_bytes))
        return FM_PERSISTENCE_REJECTED;
    if (version == store->config.schema.current_version) {
        if (stored_payload_bytes > payload_capacity)
            return FM_PERSISTENCE_REJECTED;
        fm_persistence_copy_bytes(payload, stored_payload,
                                   stored_payload_bytes);
        *payload_bytes = stored_payload_bytes;
        return FM_PERSISTENCE_CURRENT;
    }
    if (version < store->config.schema.minimum_version
        || version > store->config.schema.current_version
        || !store->config.schema.migrate
        || store->config.migration_capacity
            < store->config.schema.current_payload_bytes)
        return FM_PERSISTENCE_REJECTED;
    if (store->config.schema.current_payload_bytes > payload_capacity
        || !store->config.schema.migrate(
            version, stored_payload, stored_payload_bytes,
            store->config.migration_buffer,
            store->config.schema.current_payload_bytes,
            store->config.schema.context)
        || store->config.schema.current_payload_bytes > payload_capacity)
        return FM_PERSISTENCE_REJECTED;
    fm_persistence_copy_bytes(payload, store->config.migration_buffer,
                               store->config.schema.current_payload_bytes);
    *payload_bytes = store->config.schema.current_payload_bytes;
    return FM_PERSISTENCE_MIGRATED;
}

static inline FmPersistenceStoreResult fm_persistence_store_clear(
    FmPersistenceStore *store, uint16_t slot)
{
    if (!fm_persistence_store_slot_valid(store, slot)
        || store->config.io.clear(
               store->config.io.context,
               fm_persistence_store_object(store, slot)) != 0)
        return FM_PERSISTENCE_STORE_FAILED;
    return FM_PERSISTENCE_STORE_CLEARED;
}

/* The scheduler remains separate from storage so products can decide what a
 * persistence boundary means. A request coalesces rapid edits; when tick()
 * returns 1 the product calls fm_persistence_store_save() once in foreground
 * context. Audio callbacks must never call either storage operation. */
static inline void fm_persistence_store_request(
    FmPersistenceStore *store, uint16_t delay_frames)
{
    if (store)
        fm_persistence_request(&store->deferred, delay_frames);
}

static inline int fm_persistence_store_tick(FmPersistenceStore *store)
{
    return store ? fm_persistence_tick(&store->deferred) : 0;
}

#endif
