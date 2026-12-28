/* SPDX-License-Identifier: MPL-2.0 */
#include "persistence.h"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

enum {
    TEST_MAGIC = 0x53455431u,
    TEST_CURRENT_VERSION = 2u,
    TEST_OLD_VERSION = 1u
};

static int migrate_v1(uint16_t from_version, const uint8_t *old_payload,
                      uint16_t old_bytes, uint8_t *current_payload,
                      uint16_t current_bytes, void *context)
{
    (void)context;
    if (from_version != TEST_OLD_VERSION || old_bytes != 2u
        || current_bytes != 4u)
        return 0;
    current_payload[0] = old_payload[0];
    current_payload[1] = old_payload[1];
    current_payload[2] = 7u;
    current_payload[3] = 0u;
    return 1;
}

enum {
    TEST_STORE_SLOTS = 3u,
    TEST_STORE_RECORD_BYTES = 64u
};

static uint8_t store_records[TEST_STORE_SLOTS][TEST_STORE_RECORD_BYTES];
static int store_record_lengths[TEST_STORE_SLOTS];
static uint32_t store_writes;
static uint32_t store_clears;

static void store_reset(void)
{
    for (uint16_t index = 0u; index < TEST_STORE_SLOTS; ++index)
        store_record_lengths[index] = -1;
    store_writes = 0u;
    store_clears = 0u;
}

static int store_read(void *context, uint32_t object, void *destination,
                      uint16_t capacity)
{
    (void)context;
    if (object >= TEST_STORE_SLOTS || store_record_lengths[object] < 0
        || capacity < (uint16_t)store_record_lengths[object])
        return -1;
    fm_persistence_copy_bytes(destination, store_records[object],
                               (uint16_t)store_record_lengths[object]);
    return store_record_lengths[object];
}

static int store_write(void *context, uint32_t object, const void *source,
                       uint16_t bytes)
{
    (void)context;
    if (object >= TEST_STORE_SLOTS || bytes > TEST_STORE_RECORD_BYTES)
        return -1;
    fm_persistence_copy_bytes(store_records[object], source, bytes);
    store_record_lengths[object] = bytes;
    ++store_writes;
    return 0;
}

static int store_clear(void *context, uint32_t object)
{
    (void)context;
    if (object >= TEST_STORE_SLOTS)
        return -1;
    store_record_lengths[object] = -1;
    ++store_clears;
    return 0;
}

int main(void)
{
    FmPersistenceDeferred state;
    FmPersistenceHeader header;
    FmPersistenceSchema schema;
    uint8_t old_record[sizeof(FmPersistenceHeader) + 2u] = {0};
    uint8_t current_record[sizeof(FmPersistenceHeader) + 4u] = {0};
    uint8_t expected_record[sizeof(FmPersistenceHeader) + 4u] = {0};
    uint8_t store_record_buffer[TEST_STORE_RECORD_BYTES];
    uint8_t store_migration_buffer[4u];
    uint8_t store_payload[4u] = {0x12u, 0x34u, 0x56u, 0x78u};
    uint8_t store_loaded[8u];
    FmPersistenceStore store;
    FmPersistenceStoreConfig store_config = {
        .object_base = 0u,
        .slot_count = TEST_STORE_SLOTS,
        .max_payload_bytes = 16u,
        .io = {store_read, store_write, store_clear, 0},
        .schema = {
            .magic = TEST_MAGIC,
            .current_version = TEST_CURRENT_VERSION,
            .minimum_version = TEST_OLD_VERSION,
            .current_payload_bytes = 4u,
            .migrate = migrate_v1,
            .context = 0
        },
        .record_buffer = store_record_buffer,
        .record_capacity = sizeof(store_record_buffer),
        .migration_buffer = store_migration_buffer,
        .migration_capacity = sizeof(store_migration_buffer)
    };
    uint16_t store_loaded_bytes;

    fm_persistence_init(&state);
    CHECK(!fm_persistence_pending(&state));
    CHECK(!fm_persistence_tick(&state));

    fm_persistence_request(&state, 3u);
    CHECK(fm_persistence_pending(&state));
    CHECK(!fm_persistence_tick(&state));
    CHECK(!fm_persistence_tick(&state));
    CHECK(!fm_persistence_tick(&state));
    CHECK(fm_persistence_tick(&state));
    CHECK(!fm_persistence_pending(&state));
    CHECK(!fm_persistence_tick(&state));

    fm_persistence_request(&state, 2u);
    CHECK(!fm_persistence_tick(&state));
    fm_persistence_request(&state, 2u);
    CHECK(!fm_persistence_tick(&state));
    CHECK(!fm_persistence_tick(&state));
    CHECK(fm_persistence_tick(&state));

    fm_persistence_header_init(&header, 0x53455431u, 2u, 24u);
    CHECK(fm_persistence_header_valid(&header, 0x53455431u, 2u, 24u));
    CHECK(!fm_persistence_header_valid(&header, 0x53455431u, 1u, 24u));
    CHECK(!fm_persistence_header_valid(&header, 0x53455431u, 2u, 20u));
    CHECK(!fm_persistence_header_valid(&header, 0x53455432u, 2u, 24u));

    CHECK(fm_persistence_schema_init(
        &schema, TEST_MAGIC, TEST_CURRENT_VERSION, sizeof(current_record),
        TEST_OLD_VERSION, migrate_v1, 0));
    CHECK(fm_persistence_schema_record_init(&schema, current_record));
    ((FmPersistenceHeader *)old_record)->magic = TEST_MAGIC;
    ((FmPersistenceHeader *)old_record)->version = TEST_OLD_VERSION;
    ((FmPersistenceHeader *)old_record)->bytes = sizeof(old_record);
    old_record[sizeof(FmPersistenceHeader)] = 0x34u;
    old_record[sizeof(FmPersistenceHeader) + 1u] = 0x12u;
    CHECK(fm_persistence_schema_load(
        &schema, old_record, sizeof(old_record), current_record,
        sizeof(current_record)) == FM_PERSISTENCE_MIGRATED);
    CHECK(((FmPersistenceHeader *)current_record)->version
          == TEST_CURRENT_VERSION);
    CHECK(current_record[sizeof(FmPersistenceHeader)] == 0x34u);
    CHECK(current_record[sizeof(FmPersistenceHeader) + 1u] == 0x12u);
    CHECK(current_record[sizeof(FmPersistenceHeader) + 2u] == 7u);

    fm_persistence_schema_record_init(&schema, expected_record);
    expected_record[sizeof(FmPersistenceHeader)] = 0xAAu;
    expected_record[sizeof(FmPersistenceHeader) + 1u] = 0x55u;
    expected_record[sizeof(FmPersistenceHeader) + 2u] = 0x11u;
    expected_record[sizeof(FmPersistenceHeader) + 3u] = 0x22u;
    CHECK(fm_persistence_schema_load(
        &schema, expected_record, sizeof(expected_record), current_record,
        sizeof(current_record)) == FM_PERSISTENCE_CURRENT);
    for (uint16_t index = 0u; index < sizeof(current_record); ++index)
        CHECK(current_record[index] == expected_record[index]);

    ((FmPersistenceHeader *)old_record)->magic = 0u;
    CHECK(fm_persistence_schema_load(
        &schema, old_record, sizeof(old_record), current_record,
        sizeof(current_record)) == FM_PERSISTENCE_REJECTED);
    ((FmPersistenceHeader *)old_record)->magic = TEST_MAGIC;
    ((FmPersistenceHeader *)old_record)->version = 3u;
    CHECK(fm_persistence_schema_load(
        &schema, old_record, sizeof(old_record), current_record,
        sizeof(current_record)) == FM_PERSISTENCE_REJECTED);

    CHECK(fm_persistence_store_crc32(
              (const uint8_t *)"123456789", 9u) == 0xCBF43926u);
    store_reset();
    CHECK(fm_persistence_store_init(&store, &store_config));
    CHECK(fm_persistence_store_save(&store, 0u, store_payload,
                                    sizeof(store_payload))
          == FM_PERSISTENCE_STORE_SAVED);
    CHECK(store_writes == 1u);
    for (uint16_t index = 0u; index < sizeof(store_loaded); ++index)
        store_loaded[index] = 0xA5u;
    CHECK(fm_persistence_store_load(
              &store, 0u, store_loaded, sizeof(store_loaded),
              &store_loaded_bytes) == FM_PERSISTENCE_CURRENT);
    CHECK(store_loaded_bytes == sizeof(store_payload));
    for (uint16_t index = 0u; index < sizeof(store_payload); ++index)
        CHECK(store_loaded[index] == store_payload[index]);

    CHECK(fm_persistence_store_load(
              &store, 0u, store_loaded, 2u,
              &store_loaded_bytes) == FM_PERSISTENCE_REJECTED);
    CHECK(store_loaded[0] == store_payload[0]);

    fm_persistence_store_write_u16(
        store_records[0] + 4u, TEST_CURRENT_VERSION + 1u);
    store_loaded[0] = 0xA5u;
    CHECK(fm_persistence_store_load(
              &store, 0u, store_loaded, sizeof(store_loaded),
              &store_loaded_bytes) == FM_PERSISTENCE_REJECTED);
    CHECK(store_loaded[0] == 0xA5u);
    fm_persistence_store_write_u16(
        store_records[0] + 4u, TEST_CURRENT_VERSION);

    store_records[0][FM_PERSISTENCE_STORE_HEADER_BYTES] ^= 1u;
    for (uint16_t index = 0u; index < sizeof(store_loaded); ++index)
        store_loaded[index] = 0xA5u;
    CHECK(fm_persistence_store_load(
              &store, 0u, store_loaded, sizeof(store_loaded),
              &store_loaded_bytes) == FM_PERSISTENCE_REJECTED);
    CHECK(store_loaded[0] == 0xA5u);

    store_records[1][0] = 0u;
    CHECK(fm_persistence_store_load(
              &store, 1u, store_loaded, sizeof(store_loaded),
              &store_loaded_bytes) == FM_PERSISTENCE_REJECTED);

    {
        const uint8_t old_payload[2u] = {0x34u, 0x12u};

        fm_persistence_store_write_u32(store_records[1], TEST_MAGIC);
        fm_persistence_store_write_u16(
            store_records[1] + 4u, TEST_OLD_VERSION);
        fm_persistence_store_write_u16(
            store_records[1] + 6u, sizeof(old_payload));
        fm_persistence_store_write_u32(
            store_records[1] + 8u,
            fm_persistence_store_crc32(old_payload, sizeof(old_payload)));
        fm_persistence_copy_bytes(
            store_records[1] + FM_PERSISTENCE_STORE_HEADER_BYTES, old_payload,
            sizeof(old_payload));
        store_record_lengths[1] = FM_PERSISTENCE_STORE_HEADER_BYTES
            + sizeof(old_payload);
        CHECK(fm_persistence_store_load(
                  &store, 1u, store_loaded, sizeof(store_loaded),
                  &store_loaded_bytes) == FM_PERSISTENCE_MIGRATED);
        CHECK(store_loaded_bytes == 4u);
        CHECK(store_loaded[0] == 0x34u && store_loaded[1] == 0x12u);
        CHECK(store_loaded[2] == 7u && store_loaded[3] == 0u);
    }

    CHECK(fm_persistence_store_clear(&store, 0u)
          == FM_PERSISTENCE_STORE_CLEARED);
    CHECK(store_clears == 1u);
    CHECK(fm_persistence_store_load(
              &store, 0u, store_loaded, sizeof(store_loaded),
              &store_loaded_bytes) == FM_PERSISTENCE_REJECTED);
    fm_persistence_store_request(&store, 2u);
    CHECK(!fm_persistence_store_tick(&store));
    CHECK(!fm_persistence_store_tick(&store));
    CHECK(fm_persistence_store_tick(&store));
    CHECK(fm_persistence_store_save(&store, 2u, store_payload,
                                    sizeof(store_payload))
          == FM_PERSISTENCE_STORE_SAVED);
    return 0;
}
