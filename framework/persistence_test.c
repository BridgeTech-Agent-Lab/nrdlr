/* SPDX-License-Identifier: MPL-2.0 */
#include "persistence.h"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

int main(void)
{
    FmPersistenceDeferred state;
    FmPersistenceHeader header;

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
    return 0;
}
