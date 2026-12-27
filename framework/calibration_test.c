/* SPDX-License-Identifier: MPL-2.0 */
#include "calibration.h"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

int main(void)
{
    static const FmCalibrationParameter parameters[] = {
        {"mix", "MIX", "dry/wet", 0, 127, 127},
        {"bias", "BIAS", "internal", -12, 12, 0}
    };
    static const FmCalibrationDescriptor none = {0u, 0};
    static const FmCalibrationDescriptor one = {1u, parameters};
    static const FmCalibrationDescriptor many = {2u, parameters};
    FmCalibrationState state;
    int32_t value;
    char label[32];

    fm_calibration_init(&state);
    CHECK(!fm_calibration_active(&state));
    CHECK(fm_calibration_page_count(0) == 0u);
    CHECK(fm_calibration_page_count(&none) == 0u);
    CHECK(fm_calibration_advance(&state, &none) == 0u);
    CHECK(!fm_calibration_active(&state));

    CHECK(fm_calibration_advance(&state, &one) == 1u);
    CHECK(fm_calibration_active(&state));
    CHECK(fm_calibration_page_count(&one) == 1u);
    CHECK(fm_calibration_parameter(&one, 1u) == &parameters[0]);
    CHECK(fm_calibration_advance(&state, &one) == 1u);
    fm_calibration_exit(&state);
    CHECK(!fm_calibration_active(&state));

    CHECK(fm_calibration_advance(&state, &many) == 1u);
    CHECK(fm_calibration_advance(&state, &many) == 2u);
    CHECK(fm_calibration_parameter(&many, 2u) == &parameters[1]);
    CHECK(fm_calibration_advance(&state, &many) == 1u);
    CHECK(fm_calibration_parameter(&many, 0u) == 0);
    CHECK(fm_calibration_parameter(&many, 3u) == 0);

    CHECK(fm_calibration_clamp(&many, 1u, -1) == 0);
    CHECK(fm_calibration_clamp(&many, 1u, 200) == 127);
    CHECK(fm_calibration_clamp(&many, 2u, -100) == -12);
    CHECK(!fm_calibration_adjust(&many, 1u, 127, 1, &value));
    CHECK(value == 127);
    CHECK(fm_calibration_adjust(&many, 1u, 126, 1, &value));
    CHECK(value == 127);
    CHECK(fm_calibration_adjust(&many, 2u, 0, -20, &value));
    CHECK(value == -12);
    CHECK(!fm_calibration_adjust(&many, 3u, 0, 1, &value));

    fm_calibration_label("PHASE MIX", label, sizeof label);
    CHECK(__builtin_strcmp(label, "PHASE MIX TRIMPOT") == 0);
    return 0;
}
