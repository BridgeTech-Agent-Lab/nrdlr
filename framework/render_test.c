/* SPDX-License-Identifier: MPL-2.0 */
#include "render.h"

#include <string.h>

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

typedef struct {
    uint32_t begins;
    uint32_t texts;
    uint32_t rects;
    uint32_t ends;
    uint8_t saw_cal_title;
    uint8_t saw_cal_help;
    uint32_t cal_help_count;
    uint8_t saw_cal_exit;
    uint8_t saw_dev_title;
    uint8_t saw_dev_help;
    uint8_t saw_dev_exit;
    uint8_t saw_dev_note;
    uint8_t saw_dev_no_octave;
    uint8_t saw_dev_no_midi;
} RenderLog;

static void begin(void *context) { ++((RenderLog *)context)->begins; }
static void text(void *context, int32_t x, int32_t y, const char *value,
                 FmRenderStyle style)
{
    RenderLog *log = context;
    (void)x;
    (void)y;
    (void)style;
    if (value && strcmp(value, "FX CAL") == 0)
        ((RenderLog *)context)->saw_cal_title = 1u;
    if (value && strcmp(value, "SEL: NEXT CALIBRATE") == 0) {
        ((RenderLog *)context)->saw_cal_help = 1u;
        ++((RenderLog *)context)->cal_help_count;
    }
    if (value && strcmp(value, "FX: NORMAL FX PAGE") == 0)
        ((RenderLog *)context)->saw_cal_exit = 1u;
    if (value && strcmp(value, "DEV") == 0)
        ((RenderLog *)context)->saw_dev_title = 1u;
    if (value && strcmp(value, "SEL: NEXT DEV PAGE") == 0)
        ((RenderLog *)context)->saw_dev_help = 1u;
    if (value && strcmp(value, "HOME EXIT") == 0)
        ((RenderLog *)context)->saw_dev_exit = 1u;
    if (value && strcmp(value, "CURRENT NOTE") == 0)
        ((RenderLog *)context)->saw_dev_note = 1u;
    if (value && strcmp(value, "N/A") == 0)
        ((RenderLog *)context)->saw_dev_no_octave = 1u;
    if (value && strcmp(value, "NO MIDI INPUT IN DEV") == 0)
        ((RenderLog *)context)->saw_dev_no_midi = 1u;
    ++log->texts;
}
static void rect(void *context, int32_t x, int32_t y, int32_t width,
                 int32_t height, FmRenderStyle style)
{
    RenderLog *log = context;
    (void)x;
    (void)y;
    (void)width;
    (void)height;
    (void)style;
    ++log->rects;
}
static void end(void *context) { ++((RenderLog *)context)->ends; }

int main(void)
{
    RenderLog log = {0};
    FmStandardRenderOps ops = {begin, text, rect, end, &log};
    FmCreditsDescriptor credits = {
        "PRODUCT", "VERSION", "IDENTITY", "AUTHOR", "PLATFORM",
        "MPL-2.0", "FOOTER", 7u
    };
    FmCreditsRenderModel credits_model = {&credits, "AUTHORED", 0};
    FmMidiRenderModel midi = {
        FM_RENDER_MIDI_MANAGEMENT, "120", "OMNI", "INTERNAL", "1/8",
        "UP", "ALL", "--", "--", "IDLE", "--", 0u, "1", "3"
    };
    FmFxRenderModel fx = {0};
    FmStandardFamilyRenderModel family = {
        "FAMILY", "READY", {"K1", "K2", "K3", "K4"},
        {"0", "1", "2", "3"}, "K1-K4 CONTROLS", "ENTRY: NEXT PAGE",
        "1", "2", 0u
    };
    FmMainOutputRenderModel output = {
        "-24 dB", "-24 dB", "50", "-24..0", "K1", "LOW", "4", "4"
    };
    FmLfoRenderModel lfo = {
        "LFO 1 / PITCH", "120", "64", "SINE", "0", "-----", "250",
        "ACTIVE", "1", "2"
    };
    FmStereoRenderModel stereo = {
        "64", "MODERATE", 92u, "1", "3"
    };
    FmCalibrationRenderModel calibration = {
        1u, "TEST FX", "1", "2", "MIX TRIMPOT", "127", "dry/wet"
    };
    FmCalibrationRenderModel inactive_calibration = {0};
    FmDevRenderModel dev = {
        1u, FM_DEV_CAP_MIDI | FM_DEV_CAP_KEYBED | FM_DEV_CAP_OCTAVE,
        "VERSION", "BUILD", "PACKAGE", "23", "B1", "MIDI",
        "ACTIVE", "1", "0", "2", "2"
    };
    FmDevRenderModel midi_only = {
        1u, FM_DEV_CAP_MIDI, "VERSION", "BUILD", "PACKAGE", "23", "B1",
        "MIDI", "ACTIVE", "1", "0", "2", "2"
    };
    FmDevRenderModel no_input = {
        1u, 0u, "VERSION", "BUILD", "PACKAGE", "--", "--", "--",
        "IDLE", "0", "N/A", "2", "2"
    };

    fm_standard_render_credits(&ops, &credits_model);
    fm_standard_render_midi(&ops, &midi);
    fm_standard_render_main_output(&ops, &output);
    fm_standard_render_lfo(&ops, &lfo);
    fm_standard_render_stereo(&ops, &stereo);
    fm_standard_render_fx(&ops, &fx);
    fm_standard_render_calibration(&ops, &calibration);
    fm_standard_render_dev(&ops, &dev);
    CHECK(log.begins == 8u && log.ends == 8u);
    CHECK(log.saw_cal_title && log.saw_cal_help && log.saw_cal_exit);
    CHECK(log.saw_dev_title && log.saw_dev_help && log.saw_dev_exit
          && log.saw_dev_note);
    fm_standard_render_dev(&ops, &midi_only);
    CHECK(log.saw_dev_no_octave);
    fm_standard_render_dev(&ops, &no_input);
    CHECK(log.saw_dev_no_midi);
    {
        FmCalibrationRenderModel single_calibration = calibration;
        uint32_t help_count = log.cal_help_count;

        single_calibration.page_number = "1";
        single_calibration.page_count = "1";
        fm_standard_render_calibration(&ops, &single_calibration);
        CHECK(log.cal_help_count == help_count);
    }
    {
        uint32_t begins = log.begins;
        uint32_t ends = log.ends;
        fm_standard_render_calibration(&ops, &inactive_calibration);
        CHECK(log.begins == begins && log.ends == ends);
    }
    fm_standard_render_edit(&ops, &family);
    fm_standard_render_env(&ops, &family);
    fm_standard_render_save(&ops, &family);
    fm_standard_render_rec(&ops, &family);
    fm_standard_render_seq(&ops, &family);
    CHECK(log.begins == 16u && log.ends == 16u);
    CHECK(log.texts > 20u && log.rects >= 2u);
    {
        uint32_t texts = log.texts;
        family.compact = 1u;
        fm_standard_render_save(&ops, &family);
        CHECK(log.texts - texts == 7u);
    }
    return 0;
}
