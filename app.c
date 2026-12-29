/* SPDX-License-Identifier: MPL-2.0 */
#include "app.h"

#include <stddef.h>
#include "build_id.h"
#include "foundation_library/bitcrusher.h"
#include "foundation_library/killer_bee_filter.h"
#include "foundation_library/tremolo.h"
#include "framework/control.h"
#include "framework/cc.h"
#include "framework/calibration.h"
#include "framework/display.h"
#include "framework/encoder.h"
#include "framework/fx.h"
#include "framework/gesture.h"
#include "framework/led.h"
#include "framework/lfo.h"
#include "framework/lfo_control.h"
#include "framework/midi.h"
#include "framework/output.h"
#include "framework/page.h"
#include "framework/persistence.h"
#include "framework/render.h"
#include "identity.h"
#include "version.h"
#include "touch.h"
#include "ui/nrdlr_nerd_face_assets.h"
#include "ui/nrdlr_splash_assets.h"

enum {
    NRDLR_SAMPLE_RATE = 44100u,
    NRDLR_PART_LIMIT = 8u,
    NRDLR_RANDOM_PART_LIMIT = 5u,
    NRDLR_STEREO_PART_LIMIT = 7u,
    NRDLR_PLAY_HOLD_FRAMES = 90u,
    NRDLR_CONTROL_COUNT = 7u,
    NRDLR_RANDOM_LFO_LIMIT = 2u,
    NRDLR_RANDOM_FX_LIMIT = 1u,
};
enum {
    NRDLR_LFO_FIELD = 0u,
    NRDLR_LFO_MOTION = 1u,
    NRDLR_LFO_SPREAD = 2u,
    NRDLR_LFO_TRIG = 3u,
    NRDLR_LFO_SHAPE = 4u,
    NRDLR_LFO_ROOT = 5u,
    NRDLR_LFO_VARIATION = 6u,
    NRDLR_LFO_FX_RATE = 7u,
    NRDLR_LFO_COUNT = 8u,
};
enum {
    NRDLR_PATCH_SLOT_COUNT = 11u,
    NRDLR_PATCH_VERSION = 1u,
    NRDLR_PATCH_SAVE_DELAY_FRAMES = 30u,
    NRDLR_PATCH_BLINK_HALF_MS = 400u,
    NRDLR_PATCH_MAGIC = 0x4E524450u, /* "NRDP" */
    NRDLR_PATCH_EFFECT_COUNT = 3u,
    NRDLR_PATCH_LFO_BYTES = 10u,
    NRDLR_PATCH_EFFECT_BYTES = 1u + (FM_FX_PARAMETER_COUNT * 2u),
    NRDLR_PATCH_PAYLOAD_BYTES = (NRDLR_CONTROL_COUNT * 2u) + 1u + 1u
        + 2u + (NRDLR_LFO_COUNT * NRDLR_PATCH_LFO_BYTES)
        + (NRDLR_PATCH_EFFECT_COUNT * NRDLR_PATCH_EFFECT_BYTES),
    NRDLR_PATCH_RECORD_BYTES = FM_PERSISTENCE_STORE_HEADER_BYTES
        + NRDLR_PATCH_PAYLOAD_BYTES,
};
enum { NRDLR_MIDI_CHANNEL_MIN = 1u, NRDLR_MIDI_CHANNEL_MAX = 16u };
enum {
    NRDLR_PATCH_STATUS_EMPTY,
    NRDLR_PATCH_STATUS_SAVING,
    NRDLR_PATCH_STATUS_SAVED,
    NRDLR_PATCH_STATUS_LOADED
};
enum {
    NRDLR_PATCH_MODE_SAVE,
    NRDLR_PATCH_MODE_LOAD,
    NRDLR_PATCH_MODE_CLEAR
};

/* The browser reference uses a dark green-gray instrument palette. Native
 * primitives are opaque, so these are solid approximations of its grid,
 * axes, and three dynamic line colors. */
#define NRDLR_BACKGROUND_COLOR RGB(11, 13, 14)
#define NRDLR_GRID_COLOR       RGB(37, 48, 41)
#define NRDLR_AXIS_COLOR       RGB(105, 117, 104)
#define NRDLR_LIME_COLOR       RGB(215, 243, 107)
#define NRDLR_OLIVE_COLOR      RGB(142, 170, 98)
#define NRDLR_ORANGE_COLOR     RGB(255, 129, 91)
#define NRDLR_LABEL_COLOR      RGB(142, 145, 139)

/* The display graph is centered at (120, 142). These projection scales are
 * 10% larger than the original 42/19/52 geometry while staying inside the
 * 240-pixel product frame. */
#define NRDLR_GRAPH_X_SCALE    46
#define NRDLR_GRAPH_Y_SCALE    21
#define NRDLR_GRAPH_Z_SCALE    57

typedef struct {
    uint32_t phase[NRDLR_PART_LIMIT];
    /* One full traversal is 2^32 units. The fractional accumulator keeps
     * the 0.05 Hz end of the clock range moving at audio sample resolution. */
    uint64_t position_phase;
    uint32_t phase_increment[NRDLR_PART_LIMIT];
    int32_t field;
    int32_t root;
    int32_t shape;
    int32_t trig;
    int32_t trig_mix;
    int32_t motion;
    int32_t spread;
    int32_t smooth_root;
    int32_t smooth_shape;
    int32_t smooth_motion;
    int32_t smooth_spread;
    uint32_t elapsed_samples;
    uint8_t parts;
    uint8_t running;
    uint8_t held;
    uint8_t credits_page;
    uint8_t midi_page;
    uint8_t stereo_page;
    uint8_t lfo_page;
    uint8_t save_page;
    uint8_t midi_channel;
    uint8_t developer_ui;
    uint8_t developer_page;
    uint8_t boot_sampled;
    uint8_t cc_seen;
    uint8_t cc_number;
    uint8_t cc_value;
    uint8_t stereo_width;
    uint8_t keybed_momentary;
    uint8_t rec_flash_frames;
    uint8_t randomized_lfo_count;
    uint16_t randomize_count;
    uint32_t random_state;
    uint32_t touch_keys;
    FmPageController pages;
    uint8_t midi_notes[128];
    FmGestureRouter gestures;
    FmEncoderAcceleration acceleration[NRDLR_CONTROL_COUNT];
    int32_t encoder_values[NRDLR_CONTROL_COUNT];
    FmLfoBank lfos;
    FmLfoControl lfo_controls[NRDLR_LFO_COUNT];
    int32_t lfo_values[NRDLR_LFO_COUNT];
    FmFxShell fx;
    FmCalibrationState fx_calibration;
    int32_t fx_calibration_values[3u]
        [FOUNDATION_LIBRARY_MAX_CALIBRATION_PARAMETERS];
    FmMainOutput main_output;
    FmPersistenceStore persistence;
    uint8_t patch_record_buffer[NRDLR_PATCH_RECORD_BYTES];
    uint8_t patch_payload[NRDLR_PATCH_PAYLOAD_BYTES];
    uint8_t patch_save_slot;
    uint8_t patch_save_mode;
    uint8_t patch_save_pending;
    uint8_t patch_slot_present[NRDLR_PATCH_SLOT_COUNT];
    uint8_t patch_status;
    int patch_last_result;
    FoundationLibraryBitCrusher bitcrusher;
    FoundationLibraryKillerBeeFilter killer_bee_filter;
    FoundationLibraryTremolo tremolo;
    FmDisplayState display;
    FmLedFrame leds;
} NrdlrVoice;

static NrdlrVoice voice;

static const FmControlDescriptor nrdlr_controls[NRDLR_CONTROL_COUNT] = {
    {0, "SELECT", "field", 0, 7, 0, FM_CONTROL_EDITABLE},
    {1, "ALGO", "trig", 0, 3, 2, FM_CONTROL_EDITABLE},
    {2, "PRESET", "shape", -64, 63, 0, FM_CONTROL_EDITABLE | FM_CONTROL_SIGNED},
    {3, "K1", "spread", 0, 127, 18, FM_CONTROL_EDITABLE},
    {4, "K2", "motion", 0, 127, 8, FM_CONTROL_EDITABLE},
    {5, "K3", "root", 0, 127, 68, FM_CONTROL_EDITABLE},
    {6, "K4", "variation", 0, 127, 30, FM_CONTROL_EDITABLE},
};

static const FmControlDescriptor nrdlr_stereo_width_control = {
    502u, "WIDTH", "width", 0, 127, 0, FM_CONTROL_EDITABLE
};

static const FmControlDescriptor nrdlr_patch_mode_control = {
    503u, "MODE", "mode", 0, 2, 0, FM_CONTROL_EDITABLE
};

static const uint8_t nrdlr_patch_slot_keys[NRDLR_PATCH_SLOT_COUNT] = {
    1u, 3u, 5u, 8u, 10u, 13u, 15u, 17u, 20u, 22u, 25u
};

enum {
    NRDLR_PAGE_MIDI = 1u,
    NRDLR_PAGE_FX_BITCRUSH = 2u,
    NRDLR_PAGE_FX_FILTER = 3u,
    NRDLR_PAGE_FX_TREMOLO = 4u,
    NRDLR_PAGE_LFO_1 = 5u,
    NRDLR_PAGE_LFO_2 = 6u,
    NRDLR_PAGE_LFO_3 = 7u,
    NRDLR_PAGE_LFO_4 = 8u,
    NRDLR_PAGE_LFO_5 = 9u,
    NRDLR_PAGE_LFO_6 = 10u,
    NRDLR_PAGE_LFO_7 = 11u,
    NRDLR_PAGE_LFO_8 = 12u,
    NRDLR_PAGE_STEREO = 13u,
    NRDLR_PAGE_MAIN_OUTPUT = 14u,
    NRDLR_PAGE_SAVE = 15u,
    NRDLR_PAGE_FAMILY_MIDI = 1u,
    NRDLR_PAGE_FAMILY_FX = 2u,
    NRDLR_PAGE_FAMILY_LFO = 3u,
    NRDLR_PAGE_FAMILY_SAVE = 4u,
    NRDLR_PAGE_PERFORMANCE = (1u << B_OCTDN) | (1u << B_OCTUP),
};

static const FmPageDescriptor nrdlr_pages[] = {
    {NRDLR_PAGE_STEREO, NRDLR_PAGE_FAMILY_MIDI, B_GLO, B_HOME,
     FM_PAGE_SHORT, NRDLR_PAGE_PERFORMANCE},
    {NRDLR_PAGE_MIDI, NRDLR_PAGE_FAMILY_MIDI, B_GLO, B_HOME,
     FM_PAGE_SHORT, NRDLR_PAGE_PERFORMANCE},
    {NRDLR_PAGE_MAIN_OUTPUT, NRDLR_PAGE_FAMILY_MIDI, B_GLO, B_HOME,
     FM_PAGE_SHORT, NRDLR_PAGE_PERFORMANCE},
    {NRDLR_PAGE_FX_BITCRUSH, NRDLR_PAGE_FAMILY_FX, B_FX, B_HOME,
     FM_PAGE_SHORT, NRDLR_PAGE_PERFORMANCE},
    {NRDLR_PAGE_FX_FILTER, NRDLR_PAGE_FAMILY_FX, B_FX, B_HOME,
     FM_PAGE_SHORT, NRDLR_PAGE_PERFORMANCE},
    {NRDLR_PAGE_FX_TREMOLO, NRDLR_PAGE_FAMILY_FX, B_FX, B_HOME,
     FM_PAGE_SHORT, NRDLR_PAGE_PERFORMANCE},
    {NRDLR_PAGE_LFO_1, NRDLR_PAGE_FAMILY_LFO, B_LFO, B_HOME,
     FM_PAGE_SHORT, NRDLR_PAGE_PERFORMANCE},
    {NRDLR_PAGE_LFO_2, NRDLR_PAGE_FAMILY_LFO, B_LFO, B_HOME,
     FM_PAGE_SHORT, NRDLR_PAGE_PERFORMANCE},
    {NRDLR_PAGE_LFO_3, NRDLR_PAGE_FAMILY_LFO, B_LFO, B_HOME,
     FM_PAGE_SHORT, NRDLR_PAGE_PERFORMANCE},
    {NRDLR_PAGE_LFO_4, NRDLR_PAGE_FAMILY_LFO, B_LFO, B_HOME,
     FM_PAGE_SHORT, NRDLR_PAGE_PERFORMANCE},
    {NRDLR_PAGE_LFO_5, NRDLR_PAGE_FAMILY_LFO, B_LFO, B_HOME,
     FM_PAGE_SHORT, NRDLR_PAGE_PERFORMANCE},
    {NRDLR_PAGE_LFO_6, NRDLR_PAGE_FAMILY_LFO, B_LFO, B_HOME,
     FM_PAGE_SHORT, NRDLR_PAGE_PERFORMANCE},
    {NRDLR_PAGE_LFO_7, NRDLR_PAGE_FAMILY_LFO, B_LFO, B_HOME,
     FM_PAGE_SHORT, NRDLR_PAGE_PERFORMANCE},
    {NRDLR_PAGE_LFO_8, NRDLR_PAGE_FAMILY_LFO, B_LFO, B_HOME,
     FM_PAGE_SHORT, NRDLR_PAGE_PERFORMANCE},
    {NRDLR_PAGE_SAVE, NRDLR_PAGE_FAMILY_SAVE, B_SAVE, B_HOME,
     FM_PAGE_SHORT, NRDLR_PAGE_PERFORMANCE},
};

enum { NRDLR_PAGE_DESCRIPTOR_COUNT = sizeof nrdlr_pages /
                                      sizeof nrdlr_pages[0] };

static void nrdlr_page_activate(uint8_t page)
{
    voice.midi_page = page == NRDLR_PAGE_MIDI || page == NRDLR_PAGE_STEREO
        || page == NRDLR_PAGE_MAIN_OUTPUT;
    voice.stereo_page = page == NRDLR_PAGE_STEREO;
    voice.lfo_page = page >= NRDLR_PAGE_LFO_1 && page <= NRDLR_PAGE_LFO_8
        ? (uint8_t)(page - NRDLR_PAGE_LFO_1 + 1u) : 0u;
    voice.save_page = page == NRDLR_PAGE_SAVE;
    fm_calibration_exit(&voice.fx_calibration);
    if (page >= NRDLR_PAGE_FX_BITCRUSH && page <= NRDLR_PAGE_FX_TREMOLO) {
        fm_fx_shell_enter(&voice.fx);
        fm_fx_shell_select(&voice.fx, page - NRDLR_PAGE_FX_BITCRUSH);
    } else {
        fm_fx_shell_exit(&voice.fx);
    }
    voice.pages.active_id = page;
}

static void nrdlr_page_exit(void)
{
    voice.midi_page = 0u;
    voice.stereo_page = 0u;
    voice.lfo_page = 0u;
    voice.save_page = 0u;
    fm_calibration_exit(&voice.fx_calibration);
    fm_fx_shell_exit(&voice.fx);
    fm_page_controller_exit(&voice.pages);
}

static void nrdlr_page_select(uint8_t button)
{
    uint8_t page = fm_page_controller_select(
        &voice.pages, nrdlr_pages, NRDLR_PAGE_DESCRIPTOR_COUNT, button);
    if (page != FM_PAGE_NONE)
        nrdlr_page_activate(page);
}

static uint32_t nrdlr_page_number(void)
{
    return fm_page_controller_page_number(
        &voice.pages, nrdlr_pages, NRDLR_PAGE_DESCRIPTOR_COUNT);
}

static uint32_t nrdlr_page_count(void)
{
    return fm_page_controller_page_count(
        &voice.pages, nrdlr_pages, NRDLR_PAGE_DESCRIPTOR_COUNT);
}

static const FmControlDescriptor nrdlr_midi_channel_control = {
    500u, "MIDI CH", "channel", NRDLR_MIDI_CHANNEL_MIN,
    NRDLR_MIDI_CHANNEL_MAX, NRDLR_MIDI_CHANNEL_MIN, FM_CONTROL_EDITABLE
};

static const FmControlDescriptor nrdlr_lfo_7bit_control = {
    600u, "LFO", "value", 0, 127, 0, FM_CONTROL_EDITABLE
};
static const FmControlDescriptor nrdlr_lfo_waveform_control = {
    601u, "LFO WAVE", "waveform", FM_LFO_SINE, FM_LFO_SQUARE,
    FM_LFO_SINE, FM_CONTROL_EDITABLE
};
static const char *const nrdlr_lfo_waveform_name[] = {
    "SINE", "TRI", "SAW+", "SAW-", "SQUARE"
};

enum {
    NRDLR_CC_FIELD = 20u,
    NRDLR_CC_TRIG = 21u,
    NRDLR_CC_SHAPE = 22u,
    NRDLR_CC_SPREAD = 23u,
    NRDLR_CC_MOTION = 24u,
    NRDLR_CC_ROOT = 25u,
    NRDLR_CC_VARIATION = 26u,
    NRDLR_LFO_CC_BASE = 80u,
    NRDLR_LFO_CC_STRIDE = 5u,
    NRDLR_LFO_CC_ENABLE = 0u,
    NRDLR_LFO_CC_RATE = 1u,
    NRDLR_LFO_CC_DEPTH = 2u,
    NRDLR_LFO_CC_WAVEFORM = 3u,
    NRDLR_LFO_CC_DELAY = 4u,
};

static const FmMidiCcRoute nrdlr_cc_routes[] = {
    {NRDLR_CC_FIELD, 0u},
    {NRDLR_CC_TRIG, 1u},
    {NRDLR_CC_SHAPE, 2u},
    {NRDLR_CC_SPREAD, 3u},
    {NRDLR_CC_MOTION, 4u},
    {NRDLR_CC_ROOT, 5u},
    {NRDLR_CC_VARIATION, 6u},
};

static const FmControlDescriptor bitcrusher_parameters[] = {
    {20u, "BITS", "bits", 1, 16, 12, FM_CONTROL_EDITABLE},
    {21u, "RATE", "hold", 0, 127, 0, FM_CONTROL_EDITABLE},
    {22u, "MIX", "percent", 0, 127, 127, FM_CONTROL_INTERNAL},
    {23u, "LEVEL", "percent", 0, 127, 127, FM_CONTROL_EDITABLE}
};

static const FmControlDescriptor killer_bee_filter_parameters[] = {
    {310u, "CUTOFF", "frequency", 0, 127, 64, FM_CONTROL_EDITABLE},
    {311u, "Q", "resonance", 0, 127, 32, FM_CONTROL_EDITABLE},
    {312u, "MODE", "low/band/notch/high", 0, 3, 0, FM_CONTROL_EDITABLE},
    {313u, "MIX", "dry/wet", 0, 127, 127, FM_CONTROL_INTERNAL}
};

static const FmControlDescriptor tremolo_parameters[] = {
    {320u, "RATE", "rate", 0, 127, 32, FM_CONTROL_EDITABLE},
    {321u, "DEPTH", "depth", 0, 127, 64, FM_CONTROL_EDITABLE},
    {322u, "MIX", "dry/wet", 0, 127, 127, FM_CONTROL_INTERNAL},
    {323u, "MODE", "mono/stereo", 0, 1, 0, FM_CONTROL_EDITABLE}
};

static const FmFxDescriptor nrdlr_fx_descriptors[] = {
    {300u, "BIT CRUSH", 4u, bitcrusher_parameters},
    {310u, "KILLER FILTER", 4u, killer_bee_filter_parameters},
    {320u, "TREMOLO", 4u, tremolo_parameters}
};

static const FoundationLibraryEffect *const nrdlr_library_effects[] = {
    &foundation_library_bitcrusher_effect,
    &foundation_library_killer_bee_filter_effect,
    &foundation_library_tremolo_effect,
};

static int same_text(const char *a, const char *b);

static const FoundationLibraryCalibrationDescriptor *
nrdlr_library_calibration(uint32_t slot)
{
    const FoundationLibraryEffect *effect;

    if (slot >= sizeof nrdlr_library_effects /
                    sizeof nrdlr_library_effects[0])
        return 0;
    effect = nrdlr_library_effects[slot];
    return effect ? effect->calibration : 0;
}

/* Translate Library metadata into Foundation's product-neutral descriptor.
 * NRDLR owns the stored values; Foundation owns navigation, bounds, and
 * rendering behavior. */
static FmCalibrationDescriptor nrdlr_calibration_descriptor;
static FmCalibrationParameter nrdlr_calibration_parameters[
    FM_CALIBRATION_MAX_PARAMETERS];

static const FmCalibrationDescriptor *nrdlr_calibration_for_selected(
    uint32_t slot)
{
    const FoundationLibraryCalibrationDescriptor *source =
        nrdlr_library_calibration(slot);
    uint32_t count;

    nrdlr_calibration_descriptor.parameter_count = 0u;
    nrdlr_calibration_descriptor.parameters = 0;
    if (!source || !source->parameters)
        return &nrdlr_calibration_descriptor;
    count = source->parameter_count;
    if (count > FM_CALIBRATION_MAX_PARAMETERS)
        count = FM_CALIBRATION_MAX_PARAMETERS;
    for (uint32_t index = 0u; index < count; ++index) {
        const FoundationLibraryCalibrationParameter *parameter =
            &source->parameters[index];
        nrdlr_calibration_parameters[index].id = parameter->id;
        nrdlr_calibration_parameters[index].name = parameter->name;
        nrdlr_calibration_parameters[index].unit = parameter->unit;
        nrdlr_calibration_parameters[index].minimum = parameter->minimum;
        nrdlr_calibration_parameters[index].maximum = parameter->maximum;
        nrdlr_calibration_parameters[index].initial = parameter->initial;
    }
    nrdlr_calibration_descriptor.parameter_count = (uint8_t)count;
    nrdlr_calibration_descriptor.parameters = nrdlr_calibration_parameters;
    return &nrdlr_calibration_descriptor;
}

static uint32_t nrdlr_fx_calibration_count(uint32_t slot)
{
    return fm_calibration_page_count(nrdlr_calibration_for_selected(slot));
}

static int32_t nrdlr_fx_calibration_value(uint32_t slot, const char *id,
                                           int32_t fallback)
{
    const FmCalibrationDescriptor *calibration =
        nrdlr_calibration_for_selected(slot);
    uint32_t count = fm_calibration_page_count(calibration);

    if (!id)
        return fallback;
    for (uint32_t index = 0u; index < count; ++index) {
        if (same_text(calibration->parameters[index].id, id))
            return voice.fx_calibration_values[slot][index];
    }
    return fallback;
}

static const char *const field_names[8] = {
    "ARC", "DESCENT", "ASCENT", "FOLD",
    "DRIFT", "ORBIT", "CASCADE", "CLOUD",
};

static const char *const trig_names[4] = {
    "SINE", "COS", "TAN", "MIX",
};

static const uint32_t motion_table_q16[17] = {
    3277u, 7107u, 15416u, 33438u, 72528u, 157313u,
    341216u, 740103u, 1605298u, 3481920u, 7552347u,
    16381179u, 35531077u, 77067553u, 167160927u,
    362575099u, 786432000u,
};

static const uint32_t visual_log_motion_q16[17] = {
    4613u, 9734u, 19974u, 38978u, 70450u, 115717u,
    172608u, 237226u, 306193u, 377379u, 449640u,
    522407u, 595410u, 668523u, 741686u, 814872u,
    888070u,
};

static const int32_t visual_field_a[8] = {
    0, 0, 42598, 49152, 16384, -29491, 32768, -19661,
};
static const int32_t visual_field_b[8] = {
    52429, -52429, 0, -42598, 13107, 36045, -13107, -29491,
};
static const int32_t visual_field_c[8] = {
    0, 0, -13107, 16384, 45875, 29491, -36045, 45875,
};
static const int32_t visual_field_d[8] = {
    -3277, 13107, 0, 0, -13107, 3277, 6554, 0,
};

static int32_t qmul(int32_t a, int32_t b)
{
    return (int32_t)(((int64_t)a * b) >> 16);
}

/* Equal-energy compensation for the averaged part mix. Because the mixer
 * already divides by parts, this table supplies sqrt(parts), producing the
 * equivalent of sum / sqrt(parts) after the FX stage. */
static int32_t part_compensation_q16(uint32_t parts)
{
    static const int32_t gain_q16[NRDLR_PART_LIMIT] = {
        65536, 92682, 113512, 131072, 146542, 160509, 173401, 185364
    };

    if (parts < 1u)
        parts = 1u;
    if (parts > NRDLR_PART_LIMIT)
        parts = NRDLR_PART_LIMIT;
    return gain_q16[parts - 1u];
}

/* Temporary containment for the eight-part stereo buzz observed on hardware.
 * Width 0 retains the full eight-part path; any stereo width renders at most
 * seven parts until we can characterize the artifact with reference audio. */
static uint32_t nrdlr_render_part_count(void)
{
    if (voice.stereo_width && voice.parts > NRDLR_STEREO_PART_LIMIT)
        return NRDLR_STEREO_PART_LIMIT;
    return voice.parts;
}

static int32_t pan_gain_q15(int32_t pan_q16, int toward)
{
    static const int32_t toward_gain[17] = {
        23170, 24279, 25329, 26319, 27245, 28105, 28898, 29621,
        30273, 30852, 31356, 31785, 32137, 32412, 32609, 32728, 32767
    };
    static const int32_t away_gain[17] = {
        23170, 22005, 20787, 19519, 18204, 16846, 15446, 14010,
        12539, 11039, 9512, 7962, 6393, 4808, 3212, 1608, 0
    };
    uint32_t magnitude = (uint32_t)(pan_q16 < 0 ? -pan_q16 : pan_q16);
    uint32_t scaled = magnitude * 16u;
    uint32_t index = scaled >> 16;
    uint32_t fraction = scaled & 0xFFFFu;
    const int32_t *table = toward ? toward_gain : away_gain;
    int32_t a;
    int32_t b;

    if (index >= 16u)
        return table[16];
    a = table[index];
    b = table[index + 1u];
    return a + ((b - a) * (int32_t)fraction) / 65536;
}

static int32_t pan_product_q15(int32_t sample, int32_t gain)
{
    return (sample * gain) / 32768;
}

static int32_t lerp_q16(int32_t a, int32_t b, uint32_t amount)
{
    return a + qmul(b - a, (int32_t)amount);
}

/* The pi32v2 target has no 64-bit division helper. This computes the Q32
 * product divided by the native sample rate using a 64-bit multiply followed
 * only by 32-bit divisions. The discarded low product bits are below one Q32
 * unit and do not affect the audible clock trajectory. */
static uint32_t q16_product_div_sample(uint32_t a, uint32_t b)
{
    uint32_t high = (uint32_t)(((uint64_t)a * b) >> 16);
    uint32_t whole = high / NRDLR_SAMPLE_RATE;
    uint32_t remainder = high % NRDLR_SAMPLE_RATE;
    return (whole << 16) +
           ((remainder << 16) / NRDLR_SAMPLE_RATE);
}

static uint32_t phase_increment_from_frequency(uint32_t frequency)
{
    /* floor(2^32 / 44100), with the residual error far below one cent. */
    return frequency * 97391u;
}

/* A compact parabolic sine approximation. The phase is one full turn in
 * Q0.32; the result is Q1.15. It is deliberately cheap enough for eight
 * moving drone parts on the native target. */
static int32_t sine_q15(uint32_t phase)
{
    int32_t x = (int32_t)(phase >> 16);
    int32_t distance;
    int32_t value;

    if (x >= 32768)
        x -= 65536;
    distance = x < 0 ? -x : x;
    value = 4 * x * (32768 - distance);
    value /= 32768;
    if (value > 32767)
        value = 32767;
    if (value < -32768)
        value = -32768;
    return (int32_t)value;
}

static int32_t cosine_q15(uint32_t phase)
{
    return sine_q15(phase + 0x40000000u);
}

/* Bounded tan(t) with a smooth tanh-like limiter. This keeps the reference's
 * aggressive tangent character without allowing a pole to explode the mix. */
static int32_t bounded_tangent_q15(uint32_t phase)
{
    int32_t sine = sine_q15(phase);
    int32_t cosine = cosine_q15(phase);
    int32_t x;
    uint32_t magnitude;
    uint32_t bounded;

    if (cosine > -256 && cosine < 256)
        cosine = cosine < 0 ? -256 : 256;
    x = (sine * 7209) / cosine;
    if (x > 131071)
        x = 131071;
    if (x < -131071)
        x = -131071;
    magnitude = (uint32_t)(x < 0 ? -x : x);
    bounded = (magnitude * 32768u) / (32768u + magnitude);
    return x < 0 ? -(int32_t)bounded : (int32_t)bounded;
}

static int32_t field_sine(uint32_t position, uint32_t turn_offset)
{
    return sine_q15((position << 16) + turn_offset);
}

static int32_t field_ratio(uint32_t position, uint32_t field, uint32_t part)
{
    const int32_t one = 65536;
    int32_t u = (int32_t)position;
    int32_t u2 = qmul(u, u);
    int32_t ratio;
    int32_t wave;
    uint32_t offset = (uint32_t)((uint64_t)part * 343597383u);

    switch (field) {
    case 0:
        ratio = 51118 + qmul(72090, u) - qmul(72090, u2);
        break;
    case 1:
        ratio = 88474 - qmul(49152, u);
        break;
    case 2:
        ratio = 36045 + qmul(55706, u);
        break;
    case 3:
        ratio = 40632 + qmul(95027, qmul(u, one - u));
        break;
    case 4:
        wave = field_sine(position, offset);
        ratio = one + qmul(14418, wave);
        break;
    case 5:
        wave = field_sine(position, offset);
        ratio = one + qmul(14418, wave);
        break;
    case 6:
        wave = field_sine(position * 2u, part * 42949673u);
        ratio = 47186 + qmul(32768, u) + qmul(14418, wave);
        break;
    default:
        wave = field_sine(position * 3u, part * 55834628u);
        ratio = one + qmul(13107, wave);
        ratio += qmul(5243, field_sine(position * 7u, part * 429496729u));
        break;
    }

    return ratio;
}

static int32_t clock_warp(uint32_t position, uint32_t field);

static int lfo_slot_enabled(uint32_t index)
{
    FmLfo *lfo = fm_lfo_bank_slot(&voice.lfos, index);
    return lfo && lfo->enabled;
}

static int32_t lfo_delta_q16(uint32_t index, int32_t depth_q16)
{
    if (!lfo_slot_enabled(index))
        return 0;
    return (voice.lfo_values[index] * depth_q16) / FM_LFO_Q15_MAX;
}

static int32_t clamp_q16(int32_t value)
{
    if (value < 0)
        return 0;
    if (value > 65536)
        return 65536;
    return value;
}

static int32_t effective_motion_q16(void)
{
    return clamp_q16(voice.smooth_motion +
                     lfo_delta_q16(NRDLR_LFO_MOTION, 8192));
}

static int32_t effective_spread_q16(void)
{
    return clamp_q16(voice.smooth_spread +
                     lfo_delta_q16(NRDLR_LFO_SPREAD, 8192));
}

/* Field is a discrete product control, so the LFO morphs toward the next
 * field instead of abruptly changing the selected field number. */
static int32_t effective_field_blend_q16(void)
{
    if (!lfo_slot_enabled(NRDLR_LFO_FIELD))
        return 0;
    return clamp_q16(32768 + lfo_delta_q16(NRDLR_LFO_FIELD, 8192));
}

static int32_t clamp_signed_q16(int32_t value)
{
    if (value < -65536)
        return -65536;
    if (value > 65536)
        return 65536;
    return value;
}

static int32_t effective_shape_q16(void)
{
    return clamp_signed_q16(voice.smooth_shape +
                            lfo_delta_q16(NRDLR_LFO_SHAPE, 16384));
}

static int32_t effective_root_hz(void)
{
    int32_t normalized = ((voice.smooth_root - 80) * 65536) / 7920;
    normalized = clamp_q16(normalized +
                           lfo_delta_q16(NRDLR_LFO_ROOT, 8192));
    return 80 + (normalized * 7920) / 65536;
}

/* Trig is a discrete mode selector. Its LFO scans nearby modes and rounds to
 * a stable mode, avoiding an invalid intermediate waveform index. */
static uint32_t effective_trig_mode(void)
{
    int32_t position = (int32_t)voice.trig * 21845 +
                       lfo_delta_q16(NRDLR_LFO_TRIG, 32768);

    if (position < 0)
        position = 0;
    if (position > 65535)
        position = 65535;
    return (uint32_t)((position + 10922) / 21845);
}

static int32_t effective_trig_mix_q16(void)
{
    return clamp_q16(voice.trig_mix +
                     lfo_delta_q16(NRDLR_LFO_VARIATION, 16384));
}

static int32_t display_q16_7bit(int32_t value)
{
    value = clamp_q16(value);
    return (value * 127 + 32768) / 65536;
}

static int32_t nrdlr_fx_value(uint32_t slot, uint32_t parameter);

static int32_t effective_bitcrusher_rate(void)
{
    int32_t rate = nrdlr_fx_value(0u, 1u);
    int32_t normalized = (rate * 65536) / 127;

    normalized = clamp_q16(normalized +
                           lfo_delta_q16(NRDLR_LFO_FX_RATE, 32768));
    return (normalized * 127) / 65536;
}

static int32_t field_ratio_lfo(uint32_t position, uint32_t field,
                               uint32_t part, int32_t blend_q16)
{
    int32_t base = field_ratio(position, field, part);

    if (!blend_q16)
        return base;
    return lerp_q16(base, field_ratio(position, (field + 1u) % 8u, part),
                    (uint32_t)blend_q16);
}

static int32_t clock_warp_lfo(uint32_t position, uint32_t field,
                              int32_t blend_q16)
{
    int32_t base = clock_warp(position, field);

    if (!blend_q16)
        return base;
    return lerp_q16(base, clock_warp(position, (field + 1u) % 8u),
                    (uint32_t)blend_q16);
}

static int32_t clock_warp(uint32_t position, uint32_t field)
{
    const int32_t one = 65536;
    int32_t u = (int32_t)position;
    int32_t wave;

    switch (field) {
    case 0: return 29491 + qmul(288358, qmul(u, one - u));
    case 1: return 95027 - qmul(52429, u);
    case 2: return 39322 + qmul(55706, u);
    case 3:
        wave = field_sine(position / 2u, 0u);
        return 32768 + qmul(81920, wave);
    case 4:
        wave = field_sine(position, 0u);
        return one + qmul(29491, wave);
    case 5:
        wave = field_sine(position * 2u, 0u);
        return one + qmul(19661, wave);
    case 6: return 36045 + qmul(72090, qmul(u, u));
    default:
        wave = field_sine(position * 3u, 0u);
        return 52429 + qmul(14418, wave) + qmul(9830, field_sine(position * 7u, 0u));
    }
}

static uint32_t motion_hz_q16(int32_t motion)
{
    uint32_t position = motion < 0 ? 0u
        : motion > 65536 ? 65536u : (uint32_t)motion;
    uint32_t index = position >> 12;
    uint32_t fraction = (position & 4095u) << 4;

    if (index >= 16u)
        return motion_table_q16[16];
    return (uint32_t)lerp_q16((int32_t)motion_table_q16[index],
                              (int32_t)motion_table_q16[index + 1u], fraction);
}

static uint32_t visual_log_motion_q16_value(int32_t motion)
{
    uint32_t position = motion < 0 ? 0u
        : motion > 65536 ? 65536u : (uint32_t)motion;
    uint32_t index = position >> 12;
    uint32_t fraction = (position & 4095u) << 4;

    if (index >= 16u)
        return visual_log_motion_q16[16];
    return (uint32_t)lerp_q16((int32_t)visual_log_motion_q16[index],
                              (int32_t)visual_log_motion_q16[index + 1u],
                              fraction);
}

static int32_t visual_motion_q16(void)
{
    return effective_motion_q16();
}

static int32_t visual_spread_q16(void)
{
    return effective_spread_q16();
}

/* Return rate * elapsed_samples / sample_rate as a Q32 phase, without
 * requiring the target's unavailable 64-bit division helper. */
static uint32_t visual_phase_from_samples(uint32_t rate_q16,
                                          uint32_t elapsed_samples)
{
    uint32_t seconds = elapsed_samples / NRDLR_SAMPLE_RATE;
    uint32_t remainder = elapsed_samples % NRDLR_SAMPLE_RATE;
    uint32_t phase_per_second = rate_q16 << 16;
    uint32_t fractional = q16_product_div_sample(rate_q16, remainder) << 16;
    return seconds * phase_per_second + fractional;
}

static uint32_t visual_elapsed_q16(uint32_t elapsed_samples)
{
    uint32_t seconds = elapsed_samples / NRDLR_SAMPLE_RATE;
    uint32_t remainder = elapsed_samples % NRDLR_SAMPLE_RATE;
    return (seconds << 16) +
           q16_product_div_sample(65536u, remainder);
}

static int32_t normalized_q16(int32_t value)
{
    return (value * 65536) / 127;
}

static int32_t root_hz(int32_t value)
{
    if (value <= 66)
        return 4200 - ((66 - value) * (4200 - 80)) / 66;
    return 4200 + ((value - 66) * (8000 - 4200)) / 61;
}

static int32_t shape_q16(int32_t value)
{
    return value * 1024;
}

static void apply_control_values(void)
{
    voice.field = voice.encoder_values[0];
    voice.trig = voice.encoder_values[1];
    voice.shape = shape_q16(voice.encoder_values[2]);
    voice.spread = normalized_q16(voice.encoder_values[3]);
    voice.motion = normalized_q16(voice.encoder_values[4]);
    voice.root = root_hz(voice.encoder_values[5]);
    voice.trig_mix = normalized_q16(voice.encoder_values[6]);
}

static uint32_t nrdlr_random_next(void)
{
    uint32_t value = voice.random_state;

    if (!value)
        value = 0x6D2B79F5u;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    voice.random_state = value;
    return value;
}

static int32_t nrdlr_random_range(int32_t minimum, int32_t maximum)
{
    uint32_t span;

    if (maximum <= minimum)
        return minimum;
    span = (uint32_t)(maximum - minimum) + 1u;
    return minimum + (int32_t)(nrdlr_random_next() % span);
}

static void reset_library_effects(void);

static void randomize_patch(void)
{
    uint8_t enabled_lfos = 0u;
    uint8_t enabled_fx = 0u;

    for (uint32_t role = 0u; role < NRDLR_CONTROL_COUNT; ++role) {
        const FmControlDescriptor *control = &nrdlr_controls[role];
        voice.encoder_values[role] = nrdlr_random_range(
            control->minimum, control->maximum);
    }
    voice.parts = (uint8_t)nrdlr_random_range(1, NRDLR_RANDOM_PART_LIMIT);
    voice.stereo_width = (uint8_t)nrdlr_random_range(
        nrdlr_stereo_width_control.minimum,
        nrdlr_stereo_width_control.maximum);
    apply_control_values();

    for (uint32_t index = 0u; index < NRDLR_LFO_COUNT; ++index) {
        FmLfoControl *control = &voice.lfo_controls[index];
        FmLfo *lfo = fm_lfo_bank_slot(&voice.lfos, index);

        control->rate = (uint8_t)nrdlr_random_range(0, 127);
        control->depth = (uint8_t)nrdlr_random_range(0, 127);
        control->offset = (uint8_t)nrdlr_random_range(0, 127);
        control->phase = (uint8_t)nrdlr_random_range(0, 127);
        control->mode = (uint8_t)nrdlr_random_range(0, 7);
        control->delay = (uint8_t)nrdlr_random_range(0, 127);
        control->waveform = (uint8_t)nrdlr_random_range(
            FM_LFO_SINE, FM_LFO_SQUARE);
        control->unipolar = (uint8_t)nrdlr_random_range(0, 1);
        control->retrigger_on_note = 0u;
        control->enabled = (uint8_t)(nrdlr_random_next() % 10u == 0u
            && enabled_lfos < NRDLR_RANDOM_LFO_LIMIT);
        if (control->enabled)
            ++enabled_lfos;
        fm_lfo_control_apply(control, lfo);
    }
    voice.randomized_lfo_count = enabled_lfos;
    fm_lfo_bank_reset(&voice.lfos);

    for (uint32_t slot = 0u; slot < voice.fx.effect_count; ++slot) {
        FmFxInstance *instance = &voice.fx.effects[slot];
        const FmFxDescriptor *descriptor = instance->descriptor;

        instance->enabled = (uint8_t)((nrdlr_random_next() & 1u) != 0u
            && enabled_fx < NRDLR_RANDOM_FX_LIMIT);
        if (instance->enabled)
            ++enabled_fx;
        for (uint32_t parameter = 0u;
             parameter < descriptor->parameter_count; ++parameter) {
            const FmControlDescriptor *control =
                &descriptor->parameters[parameter];
            instance->values[parameter] = nrdlr_random_range(
                control->minimum, control->maximum);
        }
    }
    fm_main_output_set_db(&voice.main_output,
                          nrdlr_random_range(FM_MAIN_OUTPUT_DB_MIN,
                                             FM_MAIN_OUTPUT_DB_MAX));
    reset_library_effects();
    voice.randomize_count = (uint16_t)(voice.randomize_count + 1u);
    voice.rec_flash_frames = 12u;
}

static int apply_lfo_midi_cc(const FmMidiMessage *message)
{
    uint32_t relative;
    uint32_t index;
    uint32_t parameter;
    FmLfoControl *control;
    FmLfo *lfo;

    if (!message || message->status != 0xB0u ||
        message->data1 < NRDLR_LFO_CC_BASE ||
        message->data1 >= NRDLR_LFO_CC_BASE +
                          NRDLR_LFO_COUNT * NRDLR_LFO_CC_STRIDE)
        return 0;
    relative = message->data1 - NRDLR_LFO_CC_BASE;
    index = relative / NRDLR_LFO_CC_STRIDE;
    parameter = relative % NRDLR_LFO_CC_STRIDE;
    control = &voice.lfo_controls[index];
    lfo = fm_lfo_bank_slot(&voice.lfos, index);
    switch (parameter) {
    case NRDLR_LFO_CC_ENABLE:
        fm_lfo_control_set_enabled(control, lfo, message->data2 >= 64u);
        break;
    case NRDLR_LFO_CC_RATE:
        fm_lfo_control_set_rate(control, lfo, message->data2);
        break;
    case NRDLR_LFO_CC_DEPTH:
        fm_lfo_control_set_depth(control, lfo, message->data2);
        break;
    case NRDLR_LFO_CC_WAVEFORM:
        fm_lfo_control_set_waveform(
            control, lfo, (FmLfoWaveform)(((uint32_t)message->data2 * 5u) /
                                          128u));
        break;
    default:
        fm_lfo_control_set_delay(control, lfo, message->data2);
        break;
    }
    return 1;
}

static void apply_midi_cc(const FmMidiMessage *message)
{
    uint16_t control_id;
    int32_t value;

    if (apply_lfo_midi_cc(message))
        return;
    if (!fm_midi_cc_route_value(message, nrdlr_cc_routes,
                                sizeof nrdlr_cc_routes /
                                    sizeof nrdlr_cc_routes[0],
                                nrdlr_controls, NRDLR_CONTROL_COUNT,
                                &control_id, &value))
        return;
    if (control_id >= NRDLR_CONTROL_COUNT)
        return;
    voice.encoder_values[control_id] = value;
    apply_control_values();
}

static int32_t nrdlr_q16_to_library(int32_t sample)
{
    if (sample >= 65536)
        return FOUNDATION_LIBRARY_AUDIO_MAX;
    if (sample <= -65536)
        return -((int32_t)FOUNDATION_LIBRARY_AUDIO_MAX) - 1;
    return sample * 128;
}

static int32_t nrdlr_library_to_q16(int32_t sample)
{
    return sample / 128;
}

static int32_t nrdlr_fx_value(uint32_t slot, uint32_t parameter)
{
    if (slot >= voice.fx.effect_count || parameter >= FM_FX_PARAMETER_COUNT)
        return 0;
    return voice.fx.effects[slot].values[parameter];
}

static int nrdlr_fx_enabled(uint32_t slot)
{
    return slot < voice.fx.effect_count
        && voice.fx.effects[slot].enabled != 0u;
}

static void bitcrusher_process_stereo(int32_t *left, int32_t *right)
{
    int32_t bits = nrdlr_fx_value(0u, 0u);
    int32_t rate = effective_bitcrusher_rate();
    uint32_t hold = 1u + ((uint32_t)rate * 63u) / 127u;
    int32_t library_left;
    int32_t library_right;

    if (!left || !right)
        return;
    if (!nrdlr_fx_enabled(0u)) {
        foundation_library_bitcrusher_reset(&voice.bitcrusher);
        return;
    }

    voice.bitcrusher.bits = (uint8_t)bits;
    voice.bitcrusher.sample_hold = (uint8_t)hold;
    voice.bitcrusher.mix = (uint8_t)nrdlr_fx_calibration_value(
        0u, "mix", FOUNDATION_LIBRARY_MIX_FULL);
    voice.bitcrusher.level = (uint8_t)nrdlr_fx_value(0u, 3u);
    library_left = nrdlr_q16_to_library(*left);
    library_right = nrdlr_q16_to_library(*right);
    foundation_library_bitcrusher_process(
        &voice.bitcrusher, &library_left, &library_right, 1u);
    *left = nrdlr_library_to_q16(library_left);
    *right = nrdlr_library_to_q16(library_right);
}

static void killer_bee_filter_process_stereo(int32_t *left, int32_t *right)
{
    int32_t library_left;
    int32_t library_right;

    if (!left || !right)
        return;
    if (!nrdlr_fx_enabled(1u)) {
        foundation_library_killer_bee_filter_reset(
            &voice.killer_bee_filter);
        return;
    }
    voice.killer_bee_filter.cutoff = (uint8_t)nrdlr_fx_value(1u, 0u);
    voice.killer_bee_filter.q = (uint8_t)nrdlr_fx_value(1u, 1u);
    voice.killer_bee_filter.mode = (uint8_t)nrdlr_fx_value(1u, 2u);
    voice.killer_bee_filter.mix = (uint8_t)nrdlr_fx_calibration_value(
        1u, "mix", FOUNDATION_LIBRARY_MIX_FULL);
    library_left = nrdlr_q16_to_library(*left);
    library_right = nrdlr_q16_to_library(*right);
    foundation_library_killer_bee_filter_process(
        &voice.killer_bee_filter, &library_left, &library_right, 1u);
    *left = nrdlr_library_to_q16(library_left);
    *right = nrdlr_library_to_q16(library_right);
}

static void tremolo_process_stereo(int32_t *left, int32_t *right)
{
    int32_t library_left;
    int32_t library_right;

    if (!left || !right)
        return;
    if (!nrdlr_fx_enabled(2u)) {
        foundation_library_tremolo_reset(&voice.tremolo);
        return;
    }
    voice.tremolo.rate = (uint8_t)nrdlr_fx_value(2u, 0u);
    voice.tremolo.depth = (uint8_t)nrdlr_fx_value(2u, 1u);
    voice.tremolo.mix = (uint8_t)nrdlr_fx_calibration_value(
        2u, "mix", FOUNDATION_LIBRARY_MIX_FULL);
    voice.tremolo.mode = (uint8_t)nrdlr_fx_value(2u, 3u)
        ? FOUNDATION_LIBRARY_TREMOLO_MODE_STEREO
        : FOUNDATION_LIBRARY_TREMOLO_MODE_MONO;
    library_left = nrdlr_q16_to_library(*left);
    library_right = nrdlr_q16_to_library(*right);
    foundation_library_tremolo_process(
        &voice.tremolo, &library_left, &library_right, 1u);
    *left = nrdlr_library_to_q16(library_left);
    *right = nrdlr_library_to_q16(library_right);
}

static void reset_library_effects(void)
{
    foundation_library_bitcrusher_reset(&voice.bitcrusher);
    foundation_library_killer_bee_filter_reset(&voice.killer_bee_filter);
    foundation_library_tremolo_reset(&voice.tremolo);
}

/* NRDLR's patch payload is deliberately explicit: it does not persist the
 * layout of NrdlrVoice or any Foundation framework struct. The generic
 * Foundation store owns the outer record header, version, CRC, slot bounds,
 * and migration staging; this product owns these sound-state bytes. */
static void nrdlr_patch_write_i16(uint8_t *bytes, int32_t value)
{
    if (value < -32768)
        value = -32768;
    if (value > 32767)
        value = 32767;
    fm_persistence_store_write_u16(bytes, (uint16_t)(int16_t)value);
}

static int32_t nrdlr_patch_read_i16(const uint8_t *bytes)
{
    uint16_t raw = fm_persistence_store_read_u16(bytes);
    return raw <= 32767u ? (int32_t)raw : (int32_t)raw - 65536;
}

static uint16_t nrdlr_patch_encode(uint8_t *payload)
{
    uint16_t offset = 0u;

    for (uint32_t role = 0u; role < NRDLR_CONTROL_COUNT; ++role) {
        nrdlr_patch_write_i16(payload + offset, voice.encoder_values[role]);
        offset += 2u;
    }
    payload[offset++] = voice.parts;
    payload[offset++] = voice.stereo_width;
    nrdlr_patch_write_i16(payload + offset, voice.main_output.db);
    offset += 2u;

    for (uint32_t index = 0u; index < NRDLR_LFO_COUNT; ++index) {
        const FmLfoControl *control = &voice.lfo_controls[index];

        payload[offset++] = control->rate;
        payload[offset++] = control->depth;
        payload[offset++] = control->offset;
        payload[offset++] = control->phase;
        payload[offset++] = control->mode;
        payload[offset++] = control->delay;
        payload[offset++] = control->waveform;
        payload[offset++] = control->unipolar;
        payload[offset++] = control->enabled;
        payload[offset++] = control->retrigger_on_note;
    }

    for (uint32_t slot = 0u; slot < NRDLR_PATCH_EFFECT_COUNT; ++slot) {
        const FmFxInstance *instance = &voice.fx.effects[slot];

        payload[offset++] = instance->enabled;
        for (uint32_t parameter = 0u;
             parameter < FM_FX_PARAMETER_COUNT; ++parameter) {
            nrdlr_patch_write_i16(
                payload + offset, instance->values[parameter]);
            offset += 2u;
        }
    }
    return offset;
}

static int nrdlr_patch_decode(const uint8_t *payload, uint16_t payload_bytes)
{
    uint16_t offset = 0u;
    uint8_t enabled_lfos = 0u;

    if (!payload || payload_bytes != NRDLR_PATCH_PAYLOAD_BYTES)
        return 0;
    for (uint32_t role = 0u; role < NRDLR_CONTROL_COUNT; ++role) {
        voice.encoder_values[role] = fm_control_clamp(
            &nrdlr_controls[role], nrdlr_patch_read_i16(payload + offset));
        offset += 2u;
    }
    voice.parts = payload[offset];
    ++offset;
    if (voice.parts < 1u)
        voice.parts = 1u;
    if (voice.parts > NRDLR_PART_LIMIT)
        voice.parts = NRDLR_PART_LIMIT;
    voice.stereo_width = (uint8_t)fm_control_clamp(
        &nrdlr_stereo_width_control,
        payload[offset++]);
    fm_main_output_set_db(&voice.main_output,
                          nrdlr_patch_read_i16(payload + offset));
    offset += 2u;

    for (uint32_t index = 0u; index < NRDLR_LFO_COUNT; ++index) {
        FmLfoControl *control = &voice.lfo_controls[index];
        FmLfo *lfo = fm_lfo_bank_slot(&voice.lfos, index);

        control->rate = fm_lfo_control_clamp(payload[offset++]);
        control->depth = fm_lfo_control_clamp(payload[offset++]);
        control->offset = fm_lfo_control_clamp(payload[offset++]);
        control->phase = fm_lfo_control_clamp(payload[offset++]);
        control->mode = payload[offset++] & 7u;
        control->delay = fm_lfo_control_clamp(payload[offset++]);
        control->waveform = payload[offset++];
        if (control->waveform > FM_LFO_SQUARE)
            control->waveform = FM_LFO_SINE;
        control->unipolar = payload[offset++] ? 1u : 0u;
        control->enabled = payload[offset++] ? 1u : 0u;
        control->retrigger_on_note = payload[offset++] ? 1u : 0u;
        if (control->enabled)
            ++enabled_lfos;
        fm_lfo_control_apply(control, lfo);
    }
    voice.randomized_lfo_count = enabled_lfos;
    fm_lfo_bank_reset(&voice.lfos);

    for (uint32_t slot = 0u; slot < NRDLR_PATCH_EFFECT_COUNT; ++slot) {
        FmFxInstance *instance = &voice.fx.effects[slot];
        const FmFxDescriptor *descriptor = instance->descriptor;

        instance->enabled = payload[offset++] ? 1u : 0u;
        for (uint32_t parameter = 0u;
             parameter < FM_FX_PARAMETER_COUNT; ++parameter) {
            int32_t value = nrdlr_patch_read_i16(payload + offset);

            offset += 2u;
            instance->values[parameter] = descriptor
                && parameter < descriptor->parameter_count
                ? fm_control_clamp(&descriptor->parameters[parameter], value)
                : 0;
        }
    }
    apply_control_values();
    voice.smooth_root = voice.root;
    voice.smooth_shape = voice.shape;
    voice.smooth_motion = voice.motion;
    voice.smooth_spread = voice.spread;
    reset_library_effects();
    return 1;
}

static int nrdlr_patch_store_read(void *context, uint32_t object,
                                  void *destination, uint16_t capacity)
{
    (void)context;
    return plat_store_load(object, destination, capacity);
}

static int nrdlr_patch_store_write(void *context, uint32_t object,
                                   const void *source, uint16_t bytes)
{
    (void)context;
    return plat_store_save(object, source, bytes);
}

static int nrdlr_patch_store_clear(void *context, uint32_t object)
{
    (void)context;
    return plat_store_save(object, 0, 0u);
}

static int nrdlr_patch_store_init(void)
{
    const FmPersistenceStoreConfig config = {
        .object_base = OBJ_PATCH_0,
        .slot_count = NRDLR_PATCH_SLOT_COUNT,
        .max_payload_bytes = NRDLR_PATCH_PAYLOAD_BYTES,
        .io = {
            nrdlr_patch_store_read,
            nrdlr_patch_store_write,
            nrdlr_patch_store_clear,
            0
        },
        .schema = {
            .magic = NRDLR_PATCH_MAGIC,
            .current_version = NRDLR_PATCH_VERSION,
            .minimum_version = NRDLR_PATCH_VERSION,
            .current_payload_bytes = NRDLR_PATCH_PAYLOAD_BYTES,
            .migrate = 0,
            .context = 0
        },
        .record_buffer = voice.patch_record_buffer,
        .record_capacity = sizeof voice.patch_record_buffer,
        .migration_buffer = 0,
        .migration_capacity = 0u
    };

    return fm_persistence_store_init(&voice.persistence, &config);
}

static FmPersistenceStoreResult nrdlr_patch_save_slot(uint16_t slot)
{
    uint16_t payload_bytes = nrdlr_patch_encode(voice.patch_payload);

    if (payload_bytes != NRDLR_PATCH_PAYLOAD_BYTES)
        return FM_PERSISTENCE_STORE_FAILED;
    return fm_persistence_store_save(
        &voice.persistence, slot, voice.patch_payload, payload_bytes);
}

static FmPersistenceLoadResult nrdlr_patch_load_slot(uint16_t slot)
{
    uint16_t payload_bytes = 0u;
    FmPersistenceLoadResult result = fm_persistence_store_load(
        &voice.persistence, slot, voice.patch_payload,
        sizeof voice.patch_payload, &payload_bytes);

    if (result == FM_PERSISTENCE_CURRENT || result == FM_PERSISTENCE_MIGRATED)
        if (!nrdlr_patch_decode(voice.patch_payload, payload_bytes))
            result = FM_PERSISTENCE_REJECTED;
    if (slot < NRDLR_PATCH_SLOT_COUNT)
        voice.patch_slot_present[slot] = result == FM_PERSISTENCE_CURRENT
            || result == FM_PERSISTENCE_MIGRATED;
    return result;
}

static uint8_t nrdlr_patch_slot_present(uint16_t slot)
{
    uint16_t payload_bytes = 0u;
    FmPersistenceLoadResult result;

    if (slot >= NRDLR_PATCH_SLOT_COUNT)
        return 0u;
    result = fm_persistence_store_load(
        &voice.persistence, slot, voice.patch_payload,
        sizeof voice.patch_payload, &payload_bytes);
    return result == FM_PERSISTENCE_CURRENT
        || result == FM_PERSISTENCE_MIGRATED;
}

static void nrdlr_patch_request_save(uint16_t slot)
{
    if (slot >= NRDLR_PATCH_SLOT_COUNT)
        return;
    voice.patch_save_slot = (uint8_t)slot;
    voice.patch_save_pending = 1u;
    voice.patch_status = NRDLR_PATCH_STATUS_SAVING;
    fm_persistence_store_request(
        &voice.persistence, NRDLR_PATCH_SAVE_DELAY_FRAMES);
}

static void nrdlr_patch_drain_save(void)
{
    FmPersistenceStoreResult result;

    if (!voice.patch_save_pending
        || !fm_persistence_store_tick(&voice.persistence))
        return;
    result = nrdlr_patch_save_slot(voice.patch_save_slot);
    voice.patch_last_result = result;
    voice.patch_status = result == FM_PERSISTENCE_STORE_SAVED
        ? NRDLR_PATCH_STATUS_SAVED : NRDLR_PATCH_STATUS_EMPTY;
    voice.patch_slot_present[voice.patch_save_slot] =
        result == FM_PERSISTENCE_STORE_SAVED;
    voice.patch_save_pending = 0u;
}

static void nrdlr_patch_key_action(uint8_t slot)
{
    if (slot >= NRDLR_PATCH_SLOT_COUNT)
        return;
    voice.patch_save_slot = slot;
    if (voice.patch_save_mode == NRDLR_PATCH_MODE_SAVE) {
        nrdlr_patch_request_save(slot);
        nrdlr_page_exit();
    } else if (voice.patch_save_mode == NRDLR_PATCH_MODE_LOAD) {
        voice.patch_last_result = nrdlr_patch_load_slot(slot);
        voice.patch_status = voice.patch_last_result == FM_PERSISTENCE_CURRENT
            || voice.patch_last_result == FM_PERSISTENCE_MIGRATED
            ? NRDLR_PATCH_STATUS_LOADED : NRDLR_PATCH_STATUS_EMPTY;
        nrdlr_page_exit();
    } else {
        voice.patch_save_pending = 0u;
        fm_persistence_init(&voice.persistence.deferred);
        voice.patch_last_result = fm_persistence_store_clear(
            &voice.persistence, slot);
        voice.patch_status = NRDLR_PATCH_STATUS_EMPTY;
        voice.patch_slot_present[slot] = 0u;
    }
}

static int32_t slew_parameter(int32_t current, int32_t target)
{
    int32_t difference = target - current;
    int32_t step = difference / 256;

    if (!step)
        step = difference > 0 ? 1 : difference < 0 ? -1 : 0;
    return current + step;
}

static int32_t waveform_q15(uint32_t phase, uint32_t mode)
{
    if (mode == 0u)
        return sine_q15(phase);
    if (mode == 1u)
        return cosine_q15(phase);
    return bounded_tangent_q15(phase);
}

static uint32_t part_mode(uint32_t part, uint32_t trig, int32_t trig_mix)
{
    if (trig == 3u)
        return part % 3u;
    return (trig + ((part + 1u) * (uint32_t)trig_mix >> 16)) % 3u;
}

static uint32_t part_frequency(uint32_t position, uint32_t part,
                               int32_t field_blend_q16,
                               int32_t spread_q16, int32_t shape_q16,
                               int32_t root_hz)
{
    int32_t ratio = field_ratio_lfo(position, (uint32_t)voice.field, part,
                                    field_blend_q16);
    int32_t shape_bend = 65536 + qmul(20972, qmul(shape_q16,
                                                     (int32_t)(position * 2u) - 65536));
    int32_t spread_ratio = 65536 + (int32_t)(((uint64_t)part *
                                               (6554 + qmul(24904, spread_q16))));
    int64_t frequency = root_hz;

    ratio = qmul(ratio, shape_bend);
    ratio = qmul(ratio, spread_ratio);
    frequency = (frequency * ratio) >> 16;
    if (frequency < 20)
        frequency = 20;
    if (frequency > 20000)
        frequency = 20000;
    return (uint32_t)frequency;
}

static void reset_parameters(void)
{
    voice.parts = 4;
    voice.position_phase = 0;
    voice.elapsed_samples = 0;
    voice.running = 0;
    voice.keybed_momentary = 0;
    voice.rec_flash_frames = 0u;
    voice.randomized_lfo_count = 0u;
    voice.held = 0;
    voice.stereo_width = 0u;
    for (uint32_t role = 0; role < NRDLR_CONTROL_COUNT; ++role)
        voice.encoder_values[role] = nrdlr_controls[role].initial;
    apply_control_values();
    voice.smooth_root = voice.root;
    voice.smooth_shape = voice.shape;
    voice.smooth_motion = voice.motion;
    voice.smooth_spread = voice.spread;
    reset_library_effects();
    fm_lfo_bank_reset(&voice.lfos);
}

static void configure_lfos(void)
{
    static const uint8_t default_rate[] = {6u, 8u, 4u, 5u, 7u, 3u, 9u, 6u};
    FmLfoControl *control;

    if (!fm_lfo_bank_init(&voice.lfos, NRDLR_SAMPLE_RATE, NRDLR_LFO_COUNT))
        return;
    for (uint32_t index = 0; index < NRDLR_LFO_COUNT; ++index) {
        control = &voice.lfo_controls[index];
        fm_lfo_control_init(control, FM_LFO_RATE_MIN_Q16, 131072u);
        control->rate = default_rate[index];
        control->depth = 127u;
        control->waveform = FM_LFO_SINE;
        control->enabled = 0u;
        control->retrigger_on_note = 0u;
        fm_lfo_control_apply(control,
                             fm_lfo_bank_slot(&voice.lfos, index));
    }
}

static void nrldlr_panic(void)
{
    voice.running = 0;
    voice.keybed_momentary = 0;
    voice.touch_keys = touch_keys();
    for (uint32_t note = 0; note < 128u; ++note)
        voice.midi_notes[note] = 0;
    voice.position_phase = 0;
    reset_library_effects();
    for (uint32_t part = 0; part < NRDLR_PART_LIMIT; ++part) {
        voice.phase[part] = 0;
        voice.phase_increment[part] = 0;
    }
}

static void midi_gate_note(int on, int note)
{
    if (note < 0 || note > 127)
        return;
    if (on) {
        if (voice.midi_notes[note] < 255u)
            ++voice.midi_notes[note];
    } else if (voice.midi_notes[note]) {
        --voice.midi_notes[note];
    }
}

static int gate_source_active(void)
{
    if (voice.touch_keys)
        return 1;
    for (uint32_t note = 0; note < 128u; ++note) {
        if (voice.midi_notes[note])
            return 1;
    }
    return 0;
}

static int running_gate_source_active(void)
{
    if (voice.touch_keys)
        return 1;
    for (uint32_t note = 0; note < 128u; ++note) {
        if (voice.midi_notes[note])
            return 1;
    }
    return 0;
}

static int gate_open(void)
{
    if (!voice.running)
        return gate_source_active();
    if (voice.keybed_momentary)
        return voice.touch_keys != 0u;
    return !running_gate_source_active();
}

static void transport_start_latched(void)
{
    voice.running = 1u;
    voice.keybed_momentary = 0u;
}

static void transport_stop(void)
{
    voice.running = 0u;
    voice.keybed_momentary = 0u;
}

static void transport_toggle_latched(void)
{
    if (voice.running)
        transport_stop();
    else
        transport_start_latched();
}

static void drain_midi(void)
{
    uint32_t packet;
    int port;
    while (plat_midi_in(&packet, &port)) {
        FmMidiMessage message;
        (void)port;
        if (!fm_midi_decode_packet(packet, &message))
            continue;
        /* MIDI realtime transport is global, not channelized. Handle it
         * before the channel filter so a sequencer can start or stop the
         * drone regardless of the selected MIDI channel. */
        if (fm_midi_is_start(&message) || fm_midi_is_continue(&message)) {
            transport_start_latched();
            continue;
        }
        if (fm_midi_is_stop(&message)) {
            transport_stop();
            continue;
        }
        if (fm_midi_is_panic(&message)) {
            nrldlr_panic();
            continue;
        }
        if (!fm_midi_channel_allowed(message.channel,
                                     (uint8_t)(voice.midi_channel - 1u), 0))
            continue;
        if (message.status == 0xB0u) {
            voice.cc_seen = 1u;
            voice.cc_number = message.data1;
            voice.cc_value = message.data2;
            apply_midi_cc(&message);
            continue;
        }
        if (message.status == 0x90u && message.data2)
            midi_gate_note(1, message.data1);
        else if (message.status == 0x80u
                 || (message.status == 0x90u && !message.data2))
            midi_gate_note(0, message.data1);
    }
}

static void drain_touch(void)
{
    uint32_t previous = voice.touch_keys;
    uint32_t current = touch_keys();
    voice.touch_keys = current;
    if (voice.save_page) {
        uint32_t pressed = current & ~previous;

        for (uint32_t slot = 0u; slot < NRDLR_PATCH_SLOT_COUNT; ++slot)
            if (pressed & (1u << nrdlr_patch_slot_keys[slot])) {
                nrdlr_patch_key_action((uint8_t)slot);
                break;
            }
        return;
    }
    if (!voice.running && (current & ~previous)) {
        voice.running = 1u;
        voice.keybed_momentary = 1u;
    } else if (voice.keybed_momentary && !current) {
        transport_stop();
    }
}

static void adjust_parts(uint32_t pressed)
{
    if (pressed & (1u << B_OCTDN) && voice.parts > 1u)
        --voice.parts;
    if (pressed & (1u << B_OCTUP) && voice.parts < NRDLR_PART_LIMIT)
        ++voice.parts;
}

static void drain_buttons(void)
{
    FmGestureEvents events = fm_gesture_update(
        &voice.gestures, plat_buttons(), NRDLR_PLAY_HOLD_FRAMES);

    if (events.long_press & (1u << B_PLAY))
        nrldlr_panic();
    if (!voice.credits_page
        && (events.short_press & (1u << B_REC))) {
        randomize_patch();
        return;
    }
    if (!voice.credits_page && !voice.save_page
        && ((events.short_press | events.long_press) & (1u << B_SAVE))) {
        nrdlr_page_activate(NRDLR_PAGE_SAVE);
        return;
    }
    if (voice.developer_ui && (events.pressed & (1u << B_SEL)))
        voice.developer_page ^= 1u;
    if (voice.credits_page) {
        if (events.short_press & (1u << B_HOME))
            voice.credits_page = 0u;
        return;
    }
    if (voice.save_page) {
        if (events.long_press & (1u << B_EDIT)) {
            nrdlr_page_exit();
            voice.credits_page = 1u;
        } else if (events.short_press & (1u << B_HOME))
            nrdlr_page_exit();
        else if (events.short_press & (1u << B_PLAY))
            transport_toggle_latched();
        else if (events.pressed & (1u << B_GLO))
            nrdlr_page_select(B_GLO);
        else if (events.pressed & (1u << B_FX))
            nrdlr_page_select(B_FX);
        else if (events.pressed & (1u << B_LFO))
            nrdlr_page_select(B_LFO);
        adjust_parts(events.pressed);
        return;
    }
    if (voice.lfo_page) {
        if (events.short_press & (1u << B_HOME))
            nrdlr_page_exit();
        else if (events.short_press & (1u << B_PLAY)) {
            transport_toggle_latched();
        }
        else if (events.pressed & (1u << B_LFO))
            nrdlr_page_select(B_LFO);
        else if (events.pressed & (1u << B_GLO)) {
            nrdlr_page_select(B_GLO);
        } else if (events.pressed & (1u << B_FX)) {
            nrdlr_page_select(B_FX);
        }
        adjust_parts(events.pressed);
        return;
    }
    if (voice.midi_page) {
        if (events.short_press & (1u << B_HOME))
            nrdlr_page_exit();
        else if (events.short_press & (1u << B_PLAY)) {
            transport_toggle_latched();
        }
        else if (events.pressed & (1u << B_GLO)) {
            nrdlr_page_select(B_GLO);
        } else if (events.pressed & (1u << B_FX)) {
            nrdlr_page_select(B_FX);
        } else if (events.pressed & (1u << B_LFO)) {
            nrdlr_page_select(B_LFO);
        }
        adjust_parts(events.pressed);
        return;
    }
    if (voice.fx.active) {
        if (events.short_press & (1u << B_HOME))
            nrdlr_page_exit();
        else if (events.short_press & (1u << B_PLAY)) {
            transport_toggle_latched();
        }
        else if (events.short_press & (1u << B_SEL)) {
            (void)fm_calibration_advance(
                &voice.fx_calibration,
                nrdlr_calibration_for_selected(voice.fx.selected));
        }
        else if (fm_calibration_active(&voice.fx_calibration)
                 && (events.pressed & (1u << B_FX))) {
            fm_calibration_exit(&voice.fx_calibration);
        }
        else if (events.pressed & (1u << B_GLO)) {
            nrdlr_page_select(B_GLO);
        } else if (events.pressed & (1u << B_LFO)) {
            /* FX has one especially useful LFO destination: jump straight
             * to the Bit Crusher RATE page instead of cycling unrelated
             * destinations first. */
            nrdlr_page_activate(NRDLR_PAGE_LFO_8);
        } else if (events.pressed & (1u << B_FX))
            nrdlr_page_select(B_FX);
        adjust_parts(events.pressed);
        return;
    }
    if (!voice.developer_ui && (events.pressed & (1u << B_GLO))) {
        nrdlr_page_select(B_GLO);
        return;
    }
    if (!voice.developer_ui && (events.pressed & (1u << B_FX))) {
        nrdlr_page_select(B_FX);
        return;
    }
    if (!voice.developer_ui && (events.pressed & (1u << B_LFO))) {
        nrdlr_page_select(B_LFO);
        return;
    }
    if (events.short_press & (1u << B_PLAY))
        transport_toggle_latched();
    if (events.short_press & (1u << B_HOME))
        reset_parameters();
    if (!voice.developer_ui && (events.long_press & (1u << B_EDIT))) {
        voice.credits_page = 1u;
        return;
    }
    adjust_parts(events.pressed);
}

static void drain_encoders(void)
{
    if (voice.credits_page)
        return;
    if (voice.save_page) {
        for (uint32_t role = EN_SELECT; role <= EN_K4; ++role) {
            int32_t delta = fm_encoder_accelerated_delta(
                &voice.acceleration[role], plat_enc((int)role));
            if (role == EN_K1 && delta)
                voice.patch_save_mode = (uint8_t)fm_control_clamp(
                    &nrdlr_patch_mode_control,
                    (int32_t)voice.patch_save_mode - delta);
        }
        return;
    }
    if (voice.lfo_page) {
        uint32_t index = voice.lfo_page - 1u;
        FmLfoControl *control = &voice.lfo_controls[index];
        FmLfo *lfo = fm_lfo_bank_slot(&voice.lfos, index);
        int32_t delta;
        int32_t select_delta = fm_encoder_accelerated_delta(
            &voice.acceleration[EN_SELECT], plat_enc(EN_SELECT));

        if (select_delta)
            fm_lfo_control_set_enabled(control, lfo, select_delta > 0);
        delta = fm_encoder_accelerated_delta(
            &voice.acceleration[EN_ALGO], plat_enc(EN_ALGO));
        if (delta) {
            int32_t mode = (int32_t)control->mode +
                (delta > 0 ? 1 : -1);
            if (mode < 0)
                mode = 0;
            if (mode > 7)
                mode = 7;
            fm_lfo_control_set_mode(control, lfo, (uint32_t)mode);
        }
        delta = fm_encoder_accelerated_delta(
            &voice.acceleration[EN_PRESET], plat_enc(EN_PRESET));
        if (delta)
            fm_lfo_control_set_phase(control, lfo,
                (uint32_t)fm_control_clamp(
                    &nrdlr_lfo_7bit_control,
                    (int32_t)control->phase + delta));
        delta = fm_encoder_accelerated_delta(
            &voice.acceleration[EN_K1], plat_enc(EN_K1));
        control->rate = (uint8_t)fm_control_clamp(
            &nrdlr_lfo_7bit_control, (int32_t)control->rate + delta);
        delta = fm_encoder_accelerated_delta(
            &voice.acceleration[EN_K2], plat_enc(EN_K2));
        control->depth = (uint8_t)fm_control_clamp(
            &nrdlr_lfo_7bit_control, (int32_t)control->depth + delta);
        delta = fm_encoder_accelerated_delta(
            &voice.acceleration[EN_K3], plat_enc(EN_K3));
        control->waveform = (uint8_t)fm_control_clamp(
            &nrdlr_lfo_waveform_control, (int32_t)control->waveform + delta);
        delta = fm_encoder_accelerated_delta(
            &voice.acceleration[EN_K4], plat_enc(EN_K4));
        control->delay = (uint8_t)fm_control_clamp(
            &nrdlr_lfo_7bit_control, (int32_t)control->delay + delta);
        fm_lfo_control_apply(control, lfo);
        return;
    }
    if (voice.midi_page) {
        if (voice.stereo_page) {
            int32_t delta = fm_encoder_accelerated_delta(
                &voice.acceleration[EN_SELECT], plat_enc(EN_SELECT));
            voice.stereo_width = (uint8_t)fm_control_clamp(
                &nrdlr_stereo_width_control,
                (int32_t)voice.stereo_width + delta);
        } else if (voice.pages.active_id == NRDLR_PAGE_MAIN_OUTPUT) {
            int32_t delta = fm_encoder_accelerated_delta(
                &voice.acceleration[EN_K1], plat_enc(EN_K1));
            if (delta)
                fm_main_output_set_db(
                    &voice.main_output,
                    (int32_t)voice.main_output.db + delta);
        } else {
            int32_t delta = fm_encoder_accelerated_delta(
                &voice.acceleration[EN_K1], plat_enc(EN_K1));
            voice.midi_channel = (uint8_t)fm_control_clamp(
                &nrdlr_midi_channel_control,
                (int32_t)voice.midi_channel + delta);
        }
        return;
    }
    if (voice.fx.active) {
        const FmCalibrationDescriptor *calibration =
            nrdlr_calibration_for_selected(voice.fx.selected);

        if (fm_calibration_active(&voice.fx_calibration)) {
            uint8_t page = voice.fx_calibration.page;
            const FmCalibrationParameter *parameter =
                fm_calibration_parameter(calibration, page);
            uint32_t index;

            if (!parameter) {
                fm_calibration_exit(&voice.fx_calibration);
                return;
            }
            index = (uint32_t)page - 1u;

            for (uint32_t role = EN_K1; role <= EN_K4; ++role) {
                int32_t delta = fm_encoder_accelerated_delta(
                    &voice.acceleration[role], plat_enc((int)role));
                int32_t next;

                if (delta && fm_calibration_adjust(
                        calibration, page,
                        voice.fx_calibration_values[voice.fx.selected][index],
                        delta, &next))
                    voice.fx_calibration_values[voice.fx.selected][index] =
                        next;
            }
            return;
        }
        int32_t select_delta = fm_encoder_accelerated_delta(
            &voice.acceleration[EN_SELECT], plat_enc(EN_SELECT));
        if (select_delta)
            fm_fx_shell_set_enabled(&voice.fx, select_delta > 0);
        for (uint32_t role = EN_K1; role <= EN_K4; ++role) {
            int32_t delta = fm_encoder_accelerated_delta(
                &voice.acceleration[role], plat_enc((int)role));
            fm_fx_shell_adjust(&voice.fx, role - EN_K1, delta);
        }
        return;
    }
    for (uint32_t role = 0; role < NRDLR_CONTROL_COUNT; ++role) {
        int32_t delta = fm_encoder_accelerated_delta(
            &voice.acceleration[role], plat_enc((int)role));
        if (voice.held)
            continue;
        voice.encoder_values[role] = fm_control_clamp(
            &nrdlr_controls[role], voice.encoder_values[role] + delta);
    }
    if (!voice.held)
        apply_control_values();
}

static void update_lights(void)
{
    const uint32_t all_buttons = (1u << NB) - 1u;
    const uint32_t all_keys = (1u << NKEYS) - 1u;
    const uint32_t play_button = 1u << B_PLAY;
    uint32_t wave_position = (uint32_t)(voice.position_phase >> 16);
    uint32_t triangle = wave_position < 32768u
        ? wave_position << 1 : (65535u - wave_position) << 1;
    uint32_t key = (triangle * NKEYS) >> 16;
    uint32_t midi_keys = key < NKEYS ? 1u << key : 1u << (NKEYS - 1u);
    uint32_t bright_buttons = voice.gestures.previous & all_buttons;
    uint32_t bright_keys = midi_keys;
    uint32_t dim_keys = all_keys & ~bright_keys;

    if (voice.fx.active) {
        bright_buttons |= 1u << B_FX;
        bright_buttons |= 1u << B_HOME;
        bright_buttons |= 1u << B_LFO;
        bright_buttons |= 1u << B_GLO;
        bright_buttons |= 1u << B_SAVE;
        bright_buttons |= 1u << B_REC;
        if (nrdlr_fx_calibration_count(voice.fx.selected))
            bright_buttons |= 1u << B_SEL;
    }
    if (voice.midi_page) {
        bright_buttons |= 1u << B_GLO;
        bright_buttons |= 1u << B_HOME;
        bright_buttons |= 1u << B_FX;
        bright_buttons |= 1u << B_LFO;
        bright_buttons |= 1u << B_SAVE;
        bright_buttons |= 1u << B_REC;
    }
    if (voice.lfo_page) {
        bright_buttons |= 1u << B_LFO;
        bright_buttons |= 1u << B_HOME;
        bright_buttons |= 1u << B_FX;
        bright_buttons |= 1u << B_GLO;
        bright_buttons |= 1u << B_SAVE;
        bright_buttons |= 1u << B_REC;
    }
    if (voice.credits_page) {
        bright_buttons |= 1u << B_EDIT;
        bright_buttons |= 1u << B_HOME;
    }
    if (voice.save_page) {
        bright_buttons |= 1u << B_SAVE;
        bright_buttons |= 1u << B_HOME;
        bright_buttons |= 1u << B_FX;
        bright_buttons |= 1u << B_LFO;
        bright_buttons |= 1u << B_GLO;
        bright_buttons |= 1u << B_REC;
    } else if (!voice.credits_page && !voice.developer_ui
               && !voice.midi_page && !voice.lfo_page
               && !voice.fx.active) {
        bright_buttons |= 1u << B_FX;
        bright_buttons |= 1u << B_LFO;
        bright_buttons |= 1u << B_GLO;
        bright_buttons |= 1u << B_SAVE;
        bright_buttons |= 1u << B_REC;
    }
    if (voice.developer_ui) {
        bright_buttons |= 1u << B_EDIT;
        bright_buttons |= 1u << B_SEL;
    }
    if (voice.rec_flash_frames) {
        bright_buttons |= 1u << B_REC;
        --voice.rec_flash_frames;
    }

    /* Keep PLAY's LED tied to transport state, even while a page is active;
     * HOME is the universal page exit and the page entry button remains lit. */
    bright_buttons &= ~play_button;
    bright_buttons |= voice.running ? play_button : LED_PLAY_GREEN;

    voice.leds.bright_buttons = bright_buttons;
    voice.leds.dim_buttons = all_buttons & ~(bright_buttons & all_buttons);
    if (voice.save_page) {
        bright_keys = 0u;
        dim_keys = 0u;
        for (uint32_t slot = 0u; slot < NRDLR_PATCH_SLOT_COUNT; ++slot) {
            uint32_t slot_bit = 1u << nrdlr_patch_slot_keys[slot];

            if (voice.patch_slot_present[slot]
                || ((plat_ms() / NRDLR_PATCH_BLINK_HALF_MS) & 1u))
                bright_keys |= slot_bit;
        }
    }
    voice.leds.bright_keys = bright_keys;
    voice.leds.dim_keys = dim_keys;
    voice.leds.physical_keys = 0u;
    voice.leds.midi_keys = bright_keys;
    voice.leds.enabled = 1u;
    plat_lights(bright_buttons, bright_keys, voice.leds.dim_buttons,
                dim_keys, voice.leds.enabled);
}

void app_init(void)
{
    uint8_t *bytes = (uint8_t *)&voice;
    for (size_t index = 0; index < sizeof voice; ++index)
        bytes[index] = 0;
    voice.random_state = plat_ms() ^ 0xA5C39E17u;
    foundation_library_bitcrusher_init(&voice.bitcrusher, NRDLR_SAMPLE_RATE);
    foundation_library_killer_bee_filter_init(
        &voice.killer_bee_filter, NRDLR_SAMPLE_RATE);
    foundation_library_tremolo_init(&voice.tremolo, NRDLR_SAMPLE_RATE);
    for (uint32_t slot = 0u;
         slot < sizeof nrdlr_library_effects /
                   sizeof nrdlr_library_effects[0]; ++slot) {
        const FmCalibrationDescriptor *calibration =
            nrdlr_calibration_for_selected(slot);
        uint32_t count = fm_calibration_page_count(calibration);

        for (uint32_t index = 0u; index < count; ++index)
            voice.fx_calibration_values[slot][index] =
                fm_calibration_clamp(calibration, (uint8_t)(index + 1u),
                                     calibration->parameters[index].initial);
    }
    fm_main_output_init(&voice.main_output);
    fm_calibration_init(&voice.fx_calibration);
    reset_parameters();
    configure_lfos();
    voice.midi_channel = NRDLR_MIDI_CHANNEL_MIN;
    fm_page_controller_init(&voice.pages);
    voice.touch_keys = touch_keys();
    fm_fx_shell_init(&voice.fx);
    for (uint32_t index = 0; index < sizeof nrdlr_fx_descriptors /
                                  sizeof nrdlr_fx_descriptors[0]; ++index)
        fm_fx_shell_register(&voice.fx, &nrdlr_fx_descriptors[index]);
    voice.patch_last_result = FM_PERSISTENCE_REJECTED;
    if (nrdlr_patch_store_init()) {
        for (uint32_t slot = 0u; slot < NRDLR_PATCH_SLOT_COUNT; ++slot)
            voice.patch_slot_present[slot] = nrdlr_patch_slot_present(slot);
        voice.patch_last_result = nrdlr_patch_load_slot(0u);
        if (voice.patch_last_result == FM_PERSISTENCE_CURRENT
            || voice.patch_last_result == FM_PERSISTENCE_MIGRATED)
            voice.patch_status = NRDLR_PATCH_STATUS_LOADED;
    }
#ifdef FM1B_DBGSTATS
    plat_stats_enable(1);
#endif
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t master = master_q12 > 4096u ? 4096u : master_q12;
    uint32_t render_parts = nrdlr_render_part_count();
    int source_active;
    drain_midi();
    source_active = gate_source_active();
    if (voice.running)
        voice.elapsed_samples += n;

    for (uint32_t i = 0; i < n; ++i) {
        int32_t mixed = 0;
        int32_t mixed_left = 0;
        int32_t mixed_right = 0;
        int32_t output_left;
        int32_t output_right;
        uint32_t motion;
        uint32_t position = (uint32_t)(voice.position_phase >> 16);
        int32_t field_blend_q16;
        int32_t spread_q16;
        int32_t motion_q16;
        int32_t shape_q16;
        int32_t root_hz;
        int32_t trig_mix_q16;
        uint32_t trig_mode;

        for (uint32_t index = 0; index < NRDLR_LFO_COUNT; ++index)
            voice.lfo_values[index] = fm_lfo_bank_sample(&voice.lfos, index);
        field_blend_q16 = effective_field_blend_q16();
        motion_q16 = effective_motion_q16();
        spread_q16 = effective_spread_q16();
        shape_q16 = effective_shape_q16();
        root_hz = effective_root_hz();
        trig_mode = effective_trig_mode();
        trig_mix_q16 = effective_trig_mix_q16();
        uint32_t warp = (uint32_t)clock_warp_lfo(
            position, (uint32_t)voice.field, field_blend_q16);

        voice.smooth_root = slew_parameter(voice.smooth_root, voice.root);
        voice.smooth_shape = slew_parameter(voice.smooth_shape, voice.shape);
        voice.smooth_motion = slew_parameter(voice.smooth_motion, voice.motion);
        voice.smooth_spread = slew_parameter(voice.smooth_spread, voice.spread);
        motion = motion_hz_q16(motion_q16);

        if (voice.running || source_active) {
            for (uint32_t part = 0; part < render_parts; ++part) {
                uint32_t frequency = part_frequency(position, part,
                                                    field_blend_q16,
                                                    spread_q16, shape_q16,
                                                    root_hz);
                voice.phase_increment[part] =
                    phase_increment_from_frequency(frequency);
                voice.phase[part] += voice.phase_increment[part];
                {
                    int32_t wave = waveform_q15(
                        voice.phase[part],
                        part_mode(part, trig_mode, trig_mix_q16));
                    mixed += wave;
                    if (voice.stereo_width) {
                        int32_t position_q16 = render_parts > 1u
                            ? (int32_t)(((uint32_t)part * 131072u) /
                                        (render_parts - 1u)) - 65536
                            : 0;
                        int32_t pan_q16 = (position_q16 *
                                           (int32_t)voice.stereo_width) / 127;
                        int32_t left_gain = pan_gain_q15(
                            pan_q16, pan_q16 <= 0);
                        int32_t right_gain = pan_gain_q15(
                            pan_q16, pan_q16 >= 0);
                        mixed_left += pan_product_q15(wave, left_gain);
                        mixed_right += pan_product_q15(wave, right_gain);
                    }
                }
            }
            if (render_parts) {
                mixed /= (int32_t)render_parts;
                if (voice.stereo_width) {
                    mixed_left /= (int32_t)render_parts;
                    mixed_right /= (int32_t)render_parts;
                }
            }
            if (voice.running) {
                voice.position_phase += q16_product_div_sample(motion, warp);
                voice.position_phase &= 0xFFFFFFFFu;
            }
            if (!gate_open()) {
                mixed = 0;
                mixed_left = 0;
                mixed_right = 0;
            }
        } else {
            mixed = 0;
        }
        if (voice.stereo_width) {
            output_left = mixed_left;
            output_right = mixed_right;
        } else {
            output_left = mixed;
            output_right = mixed;
        }
        bitcrusher_process_stereo(&output_left, &output_right);
        killer_bee_filter_process_stereo(&output_left, &output_right);
        tremolo_process_stereo(&output_left, &output_right);
        output_left = qmul(output_left,
                           part_compensation_q16(render_parts));
        output_right = qmul(output_right,
                            part_compensation_q16(render_parts));
        output_left = fm_main_output_apply(&voice.main_output, output_left);
        output_right = fm_main_output_apply(&voice.main_output, output_right);
        output_left = (output_left * (int32_t)master) / 4096;
        output_right = (output_right * (int32_t)master) / 4096;
        output_left *= 256;
        output_right *= 256;
        lr[2 * i] = output_left;
        lr[2 * i + 1] = output_right;
    }
}

void app_panic(void) { nrldlr_panic(); }

static void int_text(int32_t value, char *out)
{
    char digits[16];
    int count = 0;
    uint32_t magnitude = (uint32_t)(value < 0 ? -value : value);

    do {
        digits[count++] = (char)('0' + magnitude % 10u);
        magnitude /= 10u;
    } while (magnitude && count < (int)sizeof digits);
    if (value < 0)
        *out++ = '-';
    while (count)
        *out++ = digits[--count];
    *out = 0;
}

static void append_text(char **out, const char *text)
{
    while (*text)
        *(*out)++ = *text++;
    **out = 0;
}

static void append_int(char **out, int32_t value)
{
    char number[16];
    int_text(value, number);
    append_text(out, number);
}

static void draw_nr_segment(int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                            int color)
{
    int32_t dx = x1 - x0;
    int32_t dy = y1 - y0;
    int32_t steps = dx < 0 ? -dx : dx;
    int32_t vertical = dy < 0 ? -dy : dy;
    if (vertical > steps)
        steps = vertical;
    if (!steps)
        steps = 1;
    for (int32_t step = 0; step <= steps; ++step) {
        int32_t x = x0 + (dx * step) / steps;
        int32_t y = y0 + (dy * step) / steps;
        cv_rect(x, y, 1, 1, color);
    }
}

static void draw_nrdlr_splash_row(const uint8_t *row, uint32_t y)
{
    uint32_t x = 0;
    while (x < nrdlr_splash_width) {
        uint32_t color_index = (row[x >> 1] >> ((x & 1u) * 4u)) & 0x0Fu;
        uint32_t start = x++;
        while (x < nrdlr_splash_width
               && (((row[x >> 1] >> ((x & 1u) * 4u)) & 0x0Fu)
                   == color_index))
            ++x;
        cv_rect((int32_t)start, (int32_t)y, (int32_t)(x - start), 1,
                nrdlr_splash_colors[color_index]);
    }
}

static void draw_nrdlr_splash(void)
{
    static uint8_t window[4096];
    static uint8_t row[120];
    uint32_t input = 0;
    uint32_t output = 0;
    uint32_t window_position = 0;
    uint32_t row_bytes = 0;
    uint8_t control = 0;
    uint8_t control_bits = 0;

    cv_begin(nrdlr_splash_width, nrdlr_splash_height,
             nrdlr_splash_colors[0]);
    while (output < nrdlr_splash_width * nrdlr_splash_height
           && input < nrdlr_splash_data_size) {
        if (!control_bits) {
            control = nrdlr_splash_data[input++];
            control_bits = 8;
        }
        if (control & 1u) {
            uint8_t value = nrdlr_splash_data[input++];
            window[window_position] = value;
            row[row_bytes++] = value;
            window_position = (window_position + 1u) & 4095u;
            ++output;
            if (row_bytes == 120u) {
                draw_nrdlr_splash_row(row, (output / 120u) - 1u);
                row_bytes = 0;
            }
        } else {
            uint32_t offset = ((uint32_t)nrdlr_splash_data[input] << 4)
                | ((uint32_t)nrdlr_splash_data[input + 1u] >> 4);
            uint32_t length = (nrdlr_splash_data[input + 1u] & 0x0Fu) + 3u;
            input += 2u;
            for (uint32_t i = 0; i < length
                         && output < nrdlr_splash_width * nrdlr_splash_height;
                 ++i) {
                uint8_t value = window[(window_position - offset) & 4095u];
                window[window_position] = value;
                row[row_bytes++] = value;
                window_position = (window_position + 1u) & 4095u;
                ++output;
                if (row_bytes == 120u) {
                    draw_nrdlr_splash_row(row, (output / 120u) - 1u);
                    row_bytes = 0;
                }
            }
        }
        control >>= 1;
        --control_bits;
    }
    cv_text(85, 220, &FONT_T, NRDLR_VERSION_LABEL, NRDLR_LIME_COLOR);
    cv_blit(0, 0);
}

static void draw_nrdlr_nerd_face(int32_t left, int32_t top)
{
    for (uint32_t y = 0; y < nrdlr_nerd_face_height; ++y) {
        uint32_t x = 0;
        while (x < nrdlr_nerd_face_width) {
            uint32_t offset = y * nrdlr_nerd_face_width + x;
            uint32_t color_index = (nrdlr_nerd_face_data[offset >> 1]
                >> ((offset & 1u) * 4u)) & 0x0Fu;
            if (!color_index) {
                ++x;
                continue;
            }
            uint32_t start = x++;
            while (x < nrdlr_nerd_face_width) {
                offset = y * nrdlr_nerd_face_width + x;
                uint32_t next = (nrdlr_nerd_face_data[offset >> 1]
                    >> ((offset & 1u) * 4u)) & 0x0Fu;
                if (next != color_index)
                    break;
                ++x;
            }
            cv_rect(left + (int32_t)start, top + (int32_t)y,
                    (int32_t)(x - start), 1,
                    nrdlr_nerd_face_colors[color_index]);
        }
    }
}

void app_splash(void)
{
    draw_nrdlr_splash();
#ifndef PLAT_HOST
    fm1_delay_ms(3000u);
#endif
}

static void visual_coefficients(int32_t *a, int32_t *b, int32_t *c,
                                int32_t *d)
{
    int32_t shape = effective_shape_q16();
    uint32_t field = (uint32_t)voice.field;
    int32_t shape_scale = 65536 + qmul(shape, 42598);

    *a = visual_field_a[field] + qmul(shape, 22938);
    *b = qmul(visual_field_b[field], shape_scale);
    *c = visual_field_c[field] + qmul(shape, 14418);
    *d = qmul(visual_field_d[field], 65536 - qmul(shape, 22938));
}

static int32_t visual_polynomial(int32_t x, int32_t a, int32_t b,
                                 int32_t c, int32_t d)
{
    int32_t x2 = qmul(x, x);
    int32_t x3 = qmul(x2, x);
    return qmul(a, x3) + qmul(b, x2) + qmul(c, x) + d;
}

static int32_t visual_integral(int32_t x, int32_t a, int32_t b,
                               int32_t c, int32_t d)
{
    int32_t x2 = qmul(x, x);
    int32_t x3 = qmul(x2, x);
    int32_t x4 = qmul(x2, x2);
    return qmul(a, x4) / 4 + qmul(b, x3) / 3 +
           qmul(c, x2) / 2 + qmul(d, x);
}

static uint32_t nr_visual_phase(int32_t x, int32_t y, uint32_t part,
                                int32_t a, int32_t b, int32_t c, int32_t d,
                                uint32_t time_q16)
{
    int32_t q = (x + y) / 2;
    int32_t root_cycles = (effective_root_hz() * 65536) / 520;
    uint32_t spread_step = 6554u +
        (uint32_t)qmul(24904, visual_spread_q16());
    uint32_t part_scale = 65536u + part * spread_step;
    int32_t time_x = q + qmul((int32_t)time_q16, 655);
    int32_t cycles = qmul(qmul(q, root_cycles), (int32_t)part_scale);
    uint32_t phase;

    cycles += qmul((int32_t)time_q16,
                       (int32_t)qmul((int32_t)visual_log_motion_q16_value(
                       visual_motion_q16()), 52429));
    cycles += qmul(visual_integral(time_x, a, b, c, d), 7864);
    phase = (uint32_t)cycles << 16;
    /* The JavaScript term is radians outside the 2π-scaled expression;
     * convert .9 radians to .9/(2π) turns here. */
    phase += (uint32_t)(qmul(x - y, 9384) * (int32_t)part) << 16;
    return phase;
}

static int32_t nr_graph_surface(int32_t x, int32_t y)
{
    int32_t a;
    int32_t b;
    int32_t c;
    int32_t d;
    int32_t q = (x + y) / 2;
    int32_t time_q16 = (int32_t)visual_elapsed_q16(voice.elapsed_samples);
    uint32_t clock_log = visual_log_motion_q16_value(visual_motion_q16());
    uint32_t ocean_clock = 5243u + (uint32_t)qmul(983, clock_log);
    uint32_t ocean_phase;
    int32_t ocean;
    int32_t total = 0;
    int32_t visible;
    int32_t polynomial;
    int32_t amplitude;
    uint32_t trig_mode = effective_trig_mode();
    int32_t trig_mix_q16 = effective_trig_mix_q16();

    visual_coefficients(&a, &b, &c, &d);
    ocean_phase = (uint32_t)qmul(q, 40632) << 16;
    ocean_phase += visual_phase_from_samples(ocean_clock,
                                             voice.elapsed_samples);
    ocean_phase += (uint32_t)(qmul(visual_integral(q, a, b, c, d), 5243))
                   << 16;
    ocean = qmul(sine_q15(ocean_phase), 47186);

    for (uint32_t part = 0; part < voice.parts; ++part) {
        uint32_t phase = nr_visual_phase(x, y, part, a, b, c, d,
                                         (uint32_t)time_q16);
        int32_t wave = waveform_q15(phase,
                                    part_mode(part, trig_mode,
                                              trig_mix_q16));
        int32_t weight = 58982 - (int32_t)part * 5243;
        total += qmul(wave, weight);
    }
    if (voice.parts)
        total /= (int32_t)voice.parts;
    visible = qmul(ocean, 38011) + qmul(total, 40632);

    polynomial = visual_polynomial(q, a, b, c, d);
    if (polynomial < 0)
        polynomial = -polynomial;
    amplitude = 22938 + qmul(polynomial, 15729);
    if (amplitude > 95027)
        amplitude = 95027;
    return qmul(visible, amplitude);
}

static int32_t nr_project_x(int32_t x, int32_t y)
{
    return 120 + ((x - y) * NRDLR_GRAPH_X_SCALE) / 65536;
}

static int32_t nr_project_y(int32_t x, int32_t y, int32_t z)
{
    return 142 + ((x + y) * NRDLR_GRAPH_Y_SCALE) / 65536
           - (z * NRDLR_GRAPH_Z_SCALE) / 32768;
}

static void draw_nr_field_graph(void)
{
    const int32_t one = 65536;

    /* Projected XY plane and axes, matching the browser diagnostic. */
    for (int32_t tick = -4; tick <= 4; ++tick) {
        int32_t q = tick * one / 4;
        draw_nr_segment(nr_project_x(-one, q), nr_project_y(-one, q, 0),
                        nr_project_x(one, q), nr_project_y(one, q, 0),
                        NRDLR_GRID_COLOR);
        draw_nr_segment(nr_project_x(q, -one), nr_project_y(q, -one, 0),
                        nr_project_x(q, one), nr_project_y(q, one, 0),
                        NRDLR_GRID_COLOR);
    }
    draw_nr_segment(nr_project_x(-one, 0), nr_project_y(-one, 0, 0),
                    nr_project_x(one, 0), nr_project_y(one, 0, 0),
                    NRDLR_AXIS_COLOR);
    draw_nr_segment(nr_project_x(0, -one), nr_project_y(0, -one, 0),
                    nr_project_x(0, one), nr_project_y(0, one, 0),
                    NRDLR_AXIS_COLOR);
    draw_nr_segment(120, 142, 120, 142 - 2 * NRDLR_GRAPH_Z_SCALE,
                    NRDLR_LIME_COLOR);

    for (uint32_t row = 0; row <= 8u; ++row) {
        int32_t y = (int32_t)row * one / 4 - one;
        int32_t previous_x = 0;
        int32_t previous_y = 0;
        for (uint32_t column = 0; column <= 32u; ++column) {
            int32_t x = (int32_t)column * one / 16 - one;
            int32_t z = nr_graph_surface(x, y);
            int32_t screen_x = nr_project_x(x, y);
            int32_t screen_y = nr_project_y(x, y, z);
            if (column)
                draw_nr_segment(previous_x, previous_y, screen_x, screen_y,
                                row & 1u ? NRDLR_LIME_COLOR : NRDLR_OLIVE_COLOR);
            previous_x = screen_x;
            previous_y = screen_y;
        }
    }
    for (uint32_t column = 0; column <= 8u; ++column) {
        int32_t x = (int32_t)column * one / 4 - one;
        int32_t previous_x = 0;
        int32_t previous_y = 0;
        for (uint32_t row = 0; row <= 32u; ++row) {
            int32_t y = (int32_t)row * one / 16 - one;
            int32_t z = nr_graph_surface(x, y);
            int32_t screen_x = nr_project_x(x, y);
            int32_t screen_y = nr_project_y(x, y, z);
            if (row)
                draw_nr_segment(previous_x, previous_y, screen_x, screen_y,
                                NRDLR_ORANGE_COLOR);
            previous_x = screen_x;
            previous_y = screen_y;
        }
    }

    cv_text(224, 137, &FONT_XS, "X", NRDLR_LABEL_COLOR);
    cv_text(13, 137, &FONT_XS, "Y", NRDLR_LABEL_COLOR);
    cv_text(126, 70, &FONT_XS, "Z", NRDLR_LIME_COLOR);
}

static void nrdlr_render_begin(void *context)
{
    (void)context;
    cv_begin(FM_DISPLAY_WIDTH, FM_DISPLAY_HEIGHT, C_BLACK);
}

static void nrdlr_render_text(void *context, int32_t x, int32_t y,
                               const char *text, FmRenderStyle style)
{
    int color;

    (void)context;
    switch (style) {
    case FM_RENDER_TITLE:
    case FM_RENDER_HEADING:
    case FM_RENDER_VALUE:
    case FM_RENDER_SMALL_VALUE:
        color = NRDLR_LIME_COLOR;
        break;
    case FM_RENDER_UNIT:
        color = C_WHITE;
        break;
    case FM_RENDER_DIM:
    case FM_RENDER_LABEL:
    case FM_RENDER_HELP:
    default:
        color = NRDLR_LABEL_COLOR;
        break;
    }
    cv_text(x, y, &FONT_XS, text, color);
}

static void nrdlr_render_rect(void *context, int32_t x, int32_t y,
                               int32_t width, int32_t height,
                               FmRenderStyle style)
{
    (void)context;
    cv_rect(x, y, width, height,
            style == FM_RENDER_BAR_VALUE ? NRDLR_ORANGE_COLOR
                                          : NRDLR_GRID_COLOR);
}

static void nrdlr_render_end(void *context)
{
    (void)context;
    cv_blit(0, 0);
}

static const FmStandardRenderOps nrdlr_render_ops = {
    nrdlr_render_begin,
    nrdlr_render_text,
    nrdlr_render_rect,
    nrdlr_render_end,
    0
};

static void nrdlr_page_strings(char *number, char *count)
{
    uint32_t page_number = nrdlr_page_number();
    uint32_t page_count = nrdlr_page_count();

    if (page_count <= 1u) {
        number[0] = 0;
        count[0] = 0;
        return;
    }
    int_text((int32_t)page_number, number);
    int_text((int32_t)page_count, count);
}

static void draw_midi_page(void)
{
    char channel[16], cc_number[16], cc_value[16];
    char page_number[8], page_count[8];
    const char *last_cc_number = "--";
    const char *last_cc_value = "--";

    int_text(voice.midi_channel, channel);
    nrdlr_page_strings(page_number, page_count);
    if (voice.cc_seen) {
        int_text(voice.cc_number, cc_number);
        int_text(voice.cc_value, cc_value);
        last_cc_number = cc_number;
        last_cc_value = cc_value;
    }
    FmMidiRenderModel model = {
        .page = FM_RENDER_MIDI_MONITOR,
        .tempo = "--",
        .channel = channel,
        .clock = "INTERNAL",
        .rate = "--",
        .arp_type = "--",
        .last_cc_number = last_cc_number,
        .last_cc_value = last_cc_value,
        .gate = gate_source_active() ? "ACTIVE" : "IDLE",
        .note = "--",
        .page_number = page_number,
        .page_count = page_count
    };
    fm_standard_render_midi(&nrdlr_render_ops, &model);
}

static void draw_stereo_page(void)
{
    char value[16], page_number[8], page_count[8];
    const char *mode = voice.stereo_width == 0u
        ? "DUAL MONO" : voice.stereo_width >= 112u ? "HARD" : "MODERATE";
    FmStereoRenderModel model;

    nrdlr_page_strings(page_number, page_count);
    int_text(voice.stereo_width, value);
    model.width = value;
    model.mode = mode;
    model.width_bar = (uint8_t)(((uint32_t)voice.stereo_width * 184u) /
                                127u);
    model.page_number = page_number;
    model.page_count = page_count;
    fm_standard_render_stereo(&nrdlr_render_ops, &model);
}

static void draw_main_output_page(void)
{
    char page_number[8], page_count[8], main_db[16], master[16];
    FmMainOutputRenderModel model;

    nrdlr_page_strings(page_number, page_count);
    int_text(voice.main_output.db, main_db);
    int_text((int32_t)(plat_master() * 100u / 4096u), master);
    model.main_db = main_db;
    model.default_db = "-24 dB";
    model.master = master;
    model.range = "-24..0";
    model.control = "K1";
    model.safe_start = "LOW";
    model.page_number = page_number;
    model.page_count = page_count;
    fm_standard_render_main_output(&nrdlr_render_ops, &model);
}

static void draw_fx_calibration_page(void)
{
    const FoundationLibraryEffect *effect =
        nrdlr_library_effects[voice.fx.selected];
    const FmCalibrationDescriptor *calibration =
        nrdlr_calibration_for_selected(voice.fx.selected);
    const FmCalibrationParameter *parameter = fm_calibration_parameter(
        calibration, voice.fx_calibration.page);
    char page[8], pages[8], value[16], label[32];
    FmCalibrationRenderModel model;

    if (!parameter) {
        fm_calibration_exit(&voice.fx_calibration);
        return;
    }
    int_text((int32_t)voice.fx_calibration.page, page);
    int_text((int32_t)fm_calibration_page_count(calibration), pages);
    int_text(voice.fx_calibration_values[voice.fx.selected]
             [voice.fx_calibration.page - 1u], value);
    fm_calibration_label(parameter->name, label, sizeof label);
    model.active = 1u;
    model.effect_name = effect ? effect->name : "FX";
    model.page_number = page;
    model.page_count = pages;
    model.parameter_name = label;
    model.value = value;
    model.unit = parameter->unit;
    fm_standard_render_calibration(&nrdlr_render_ops, &model);
}

static void draw_fx_page(void)
{
    if (fm_calibration_active(&voice.fx_calibration)) {
        draw_fx_calibration_page();
        return;
    }
    const FmFxDescriptor *effect = fm_fx_shell_selected(&voice.fx);
    char formatted[FM_FX_PARAMETER_COUNT][16];
    char selected[16], page_number[8], page_count[8];
    const char *parameter_values[FM_FX_PARAMETER_COUNT];
    uint8_t parameter_bars[FM_FX_PARAMETER_COUNT];

    for (uint32_t parameter = 0; parameter < FM_FX_PARAMETER_COUNT;
         ++parameter) {
        const FmControlDescriptor *control = effect &&
                parameter < effect->parameter_count
            ? &effect->parameters[parameter] : 0;
        int32_t value = fm_fx_shell_value(&voice.fx, parameter);
        if (control && !(control->flags & FM_CONTROL_INTERNAL)) {
            int32_t range = control->maximum - control->minimum;
            int32_t bar = range > 0
                ? (value - control->minimum) * 40 / range : 0;
            if (bar < 0)
                bar = 0;
            if (bar > 40)
                bar = 40;
            parameter_bars[parameter] = (uint8_t)bar;
            int_text(value, formatted[parameter]);
            parameter_values[parameter] = formatted[parameter];
        } else {
            parameter_bars[parameter] = 0u;
            parameter_values[parameter] = "--";
        }
    }
    int_text((int32_t)voice.fx.selected + 1, selected);
    nrdlr_page_strings(page_number, page_count);
    FmFxRenderModel model = {
        .effect = effect,
        .selected = voice.fx.selected,
        .selected_label = selected,
        .enabled = fm_fx_shell_enabled(&voice.fx) ? "ON" : "OFF",
        .parameter_values = {
            parameter_values[0], parameter_values[1], parameter_values[2],
            parameter_values[3]
        },
        .parameter_bars = {
            parameter_bars[0], parameter_bars[1], parameter_bars[2],
            parameter_bars[3]
        },
        .page_number = page_number,
        .page_count = page_count
    };
    fm_standard_render_fx(&nrdlr_render_ops, &model);
}

static void draw_save_selector(void)
{
    static const uint8_t knob_widths[] = {
        18u, 27u, 34u, 40u, 44u, 47u, 49u, 50u,
        49u, 47u, 44u, 40u, 34u, 27u, 18u
    };
    static const uint8_t cap_widths[] = {
        13u, 21u, 27u, 32u, 35u, 38u, 39u, 40u,
        39u, 38u, 35u, 32u, 27u, 21u, 13u
    };
    static const int32_t pointer_x[] = {46, 120, 194};
    static const int32_t label_x[] = {28, 100, 168};
    static const char *const labels[] = {"SAVE", "LOAD", "CLEAR"};
    const int32_t center_x = 120;
    const int32_t center_y = 92;
    uint32_t mode = voice.patch_save_mode < 3u
        ? voice.patch_save_mode : NRDLR_PATCH_MODE_SAVE;

    /* A compact pixel-built knob keeps this page product-owned while the
     * persistence and slot behavior remain shared-service based. */
    for (uint32_t row = 0u; row < sizeof knob_widths; ++row) {
        int32_t y = center_y - 35 + (int32_t)row * 5;
        int32_t width = knob_widths[row];
        cv_rect(center_x - width, y, width * 2, 5, NRDLR_GRID_COLOR);
    }
    for (uint32_t row = 0u; row < sizeof cap_widths; ++row) {
        int32_t y = center_y - 35 + (int32_t)row * 5;
        int32_t width = cap_widths[row];
        cv_rect(center_x - width, y, width * 2, 5, NRDLR_AXIS_COLOR);
    }
    draw_nr_segment(center_x, center_y, pointer_x[mode], 150,
                    NRDLR_LIME_COLOR);
    cv_rect(center_x - 3, center_y - 3, 7, 7, NRDLR_LIME_COLOR);

    for (uint32_t index = 0u; index < 3u; ++index)
        cv_text(label_x[index], 174, &FONT_B, labels[index],
                index == mode ? NRDLR_LIME_COLOR : NRDLR_LABEL_COLOR);
    cv_text(8, 218, &FONT_XS, "K1: SELECT", NRDLR_LABEL_COLOR);
    cv_blit(0, 0);
}

static void draw_save_page(void)
{
    cv_begin(FM_DISPLAY_WIDTH, FM_DISPLAY_HEIGHT, C_BLACK);
    cv_text(8, 10, &FONT_B, "SAVE", NRDLR_LIME_COLOR);
    cv_text(176, 10, &FONT_XS, "HOME EXIT", NRDLR_LABEL_COLOR);
    cv_text(8, 44, &FONT_XS, "PATCH MEMORY", NRDLR_LABEL_COLOR);
    draw_save_selector();
}

static void draw_credits_page(void)
{
    cv_begin(FM_DISPLAY_WIDTH, FM_DISPLAY_HEIGHT, C_BLACK);
    cv_rect(9, 8, 222, 224, NRDLR_GRID_COLOR);
    cv_rect(11, 10, 218, 220, NRDLR_BACKGROUND_COLOR);
    cv_text(28, 28, &FONT_B, "NRDLR", NRDLR_LIME_COLOR);
    cv_text(130, 28, &FONT_XS, NRDLR_VERSION_LABEL, NRDLR_LABEL_COLOR);
    draw_nrdlr_nerd_face(156, 88);
    cv_text(28, 66, &FONT_XS, "MADE BY", NRDLR_LABEL_COLOR);
    cv_text(28, 86, &FONT_B, "HAZE ANDERSON", NRDLR_LIME_COLOR);
    cv_text(28, 122, &FONT_XS, "BUILT ON", NRDLR_LABEL_COLOR);
    cv_text(28, 142, &FONT_B, "FM1-BASE", NRDLR_LIME_COLOR);
    cv_text(28, 174, &FONT_XS, "CHARLES VESTAL / MPL-2.0", NRDLR_LABEL_COLOR);
    cv_text(28, 202, &FONT_XS, "INDEPENDENT PROJECT", NRDLR_LABEL_COLOR);
    cv_text(28, 218, &FONT_XS, "ID", NRDLR_LABEL_COLOR);
    cv_text(48, 218, &FONT_XS, NRDLR_PACKAGE_ID, NRDLR_LIME_COLOR);
    cv_blit(0, 0);
}

static void draw_developer_page(void)
{
    char value[16];

    cv_begin(FM_DISPLAY_WIDTH, FM_DISPLAY_HEIGHT, C_BLACK);
    cv_rect(9, 8, 222, 224, NRDLR_GRID_COLOR);
    cv_rect(11, 10, 218, 220, NRDLR_BACKGROUND_COLOR);
    cv_text(18, 20, &FONT_B, "NRDLR DEV", NRDLR_LIME_COLOR);
    cv_text(132, 20, &FONT_XS, NRDLR_BUILD_LABEL, NRDLR_LABEL_COLOR);
    cv_text(18, 38, &FONT_XS, "ID", NRDLR_LABEL_COLOR);
    cv_text(38, 38, &FONT_XS, NRDLR_PACKAGE_ID, NRDLR_LIME_COLOR);
    cv_text(18, 56, &FONT_XS, voice.developer_page ?
            "PAGE 2/2  SEL NEXT" : "PAGE 1/2  SEL NEXT", NRDLR_LABEL_COLOR);

    if (!voice.developer_page) {
        cv_text(18, 82, &FONT_XS, "RUN", NRDLR_LABEL_COLOR);
        cv_text(52, 82, &FONT_B, voice.running ? "ON" : "OFF",
                voice.running ? NRDLR_LIME_COLOR : NRDLR_LABEL_COLOR);
        cv_text(94, 82, &FONT_XS, "GATE", NRDLR_LABEL_COLOR);
        cv_text(132, 82, &FONT_B, gate_open() ? "OPEN" : "MUTE",
                gate_open() ? NRDLR_LIME_COLOR : NRDLR_ORANGE_COLOR);
        cv_text(18, 108, &FONT_XS, "FIELD", NRDLR_LABEL_COLOR);
        cv_text(70, 108, &FONT_B, field_names[voice.field], NRDLR_LIME_COLOR);
        int_text(voice.field, value);
        cv_text(186, 108, &FONT_XS, value, NRDLR_LABEL_COLOR);
        cv_text(18, 130, &FONT_XS, "ROOT HZ", NRDLR_LABEL_COLOR);
        int_text(voice.root, value);
        cv_text(82, 130, &FONT_B, value, NRDLR_LIME_COLOR);
        cv_text(18, 152, &FONT_XS, "SHAPE", NRDLR_LABEL_COLOR);
        int_text(voice.shape, value);
        cv_text(82, 152, &FONT_B, value, NRDLR_LIME_COLOR);
        cv_text(18, 174, &FONT_XS, "TRIG", NRDLR_LABEL_COLOR);
        cv_text(70, 174, &FONT_B, trig_names[voice.trig], NRDLR_LIME_COLOR);
        int_text(voice.trig_mix >> 9, value);
        cv_text(150, 174, &FONT_XS, "VAR", NRDLR_LABEL_COLOR);
        cv_text(178, 174, &FONT_XS, value, NRDLR_LABEL_COLOR);
        cv_text(18, 196, &FONT_XS, "MOTION", NRDLR_LABEL_COLOR);
        int_text(voice.encoder_values[4], value);
        cv_text(82, 196, &FONT_B, value, NRDLR_LIME_COLOR);
        cv_text(18, 218, &FONT_XS, "SPREAD", NRDLR_LABEL_COLOR);
        int_text(voice.encoder_values[3], value);
        cv_text(82, 218, &FONT_B, value, NRDLR_LIME_COLOR);
        cv_text(150, 218, &FONT_XS, "PARTS", NRDLR_LABEL_COLOR);
        int_text(voice.parts, value);
        cv_text(190, 218, &FONT_B, value, NRDLR_LIME_COLOR);
    } else {
        cv_text(18, 82, &FONT_XS, "MIDI CH", NRDLR_LABEL_COLOR);
        int_text(voice.midi_channel, value);
        cv_text(82, 82, &FONT_B, value, NRDLR_LIME_COLOR);
        cv_text(18, 104, &FONT_XS, "CC", NRDLR_LABEL_COLOR);
        if (voice.cc_seen) {
            int_text(voice.cc_number, value);
            cv_text(54, 104, &FONT_B, value, NRDLR_LIME_COLOR);
            cv_text(96, 104, &FONT_XS, "VALUE", NRDLR_LABEL_COLOR);
            int_text(voice.cc_value, value);
            cv_text(142, 104, &FONT_B, value, NRDLR_LIME_COLOR);
        } else {
            cv_text(54, 104, &FONT_B, "--", NRDLR_LABEL_COLOR);
        }
        cv_text(18, 130, &FONT_XS, "GATE SOURCES", NRDLR_LABEL_COLOR);
        cv_text(118, 130, &FONT_B, gate_source_active() ? "ACTIVE" : "NONE",
                gate_source_active() ? NRDLR_ORANGE_COLOR : NRDLR_LABEL_COLOR);
        cv_text(18, 154, &FONT_XS, "FX", NRDLR_LABEL_COLOR);
        {
            const FmFxDescriptor *effect = fm_fx_shell_selected(&voice.fx);
            cv_text(54, 154, &FONT_B, effect ? effect->name : "NONE",
                    NRDLR_LIME_COLOR);
        }
        const FmFxDescriptor *effect = fm_fx_shell_selected(&voice.fx);
        for (uint32_t parameter = 0; parameter < FM_FX_PARAMETER_COUNT;
             ++parameter) {
            const FmControlDescriptor *control = effect &&
                    parameter < effect->parameter_count
                ? &effect->parameters[parameter] : 0;
            int32_t x = 18 + (int32_t)(parameter % 2u) * 108;
            int32_t y = 180 + (int32_t)(parameter / 2u) * 20;
            if (control && !(control->flags & FM_CONTROL_INTERNAL)) {
                int_text(fm_fx_shell_value(&voice.fx, parameter), value);
                cv_text(x, y, &FONT_XS, value, NRDLR_LIME_COLOR);
                cv_text(x + 38, y, &FONT_XS, "FX", NRDLR_LABEL_COLOR);
            }
        }
    }
    cv_blit(0, 0);
}

static void draw_lfo_page(void)
{
    static const char *const destination[] = {
        "FIELD", "MOTION", "SPREAD", "TRIG",
        "SHAPE", "ROOT", "VAR", "FX RATE"
    };
    uint32_t index = voice.lfo_page - 1u;
    const FmLfoControl *control = &voice.lfo_controls[index];
    char rate[16], depth[16], phase[16], delay[16];
    char mode[8], page_number[8], page_count[8];
    const char *waveform = control->waveform <= FM_LFO_SQUARE
        ? nrdlr_lfo_waveform_name[control->waveform] : "?";
    FmLfoRenderModel model;

    nrdlr_page_strings(page_number, page_count);
    int_text(control->rate, rate);
    int_text(control->depth, depth);
    int_text(control->phase, phase);
    int_text((int32_t)fm_lfo_control_delay_ms(control), delay);
    mode[0] = control->mode & FM_LFO_MODE_INVERT ? 'I' : '-';
    mode[1] = '-';
    mode[2] = control->mode & FM_LFO_MODE_RESET ? 'R' : '-';
    mode[3] = '-';
    mode[4] = control->mode & FM_LFO_MODE_SYNC ? 'S' : '-';
    mode[5] = 0;
    model.title = destination[index];
    model.rate = rate;
    model.depth = depth;
    model.waveform = waveform;
    model.phase = phase;
    model.mode = mode;
    model.delay = delay;
    model.active = control->enabled ? "ACTIVE" : "OFF";
    model.page_number = page_number;
    model.page_count = page_count;
    fm_standard_render_lfo(&nrdlr_render_ops, &model);
}

static void draw_ui(void)
{
    char line[48];
    char root_value[16];
    char parts_value[16];
    char shape_value[16];
    char spread_value[16];
    char motion_value[16];
    char variation_value[16];
    char *cursor;
    uint32_t signature = 2166136261u;

    signature = fm_display_signature_mix(signature,
                                         (uint32_t)(voice.position_phase >> 22));
    signature = fm_display_signature_mix(signature,
                                         voice.elapsed_samples >> 10);
    signature = fm_display_signature_mix(signature, voice.running);
    signature = fm_display_signature_mix(signature, voice.credits_page);
    signature = fm_display_signature_mix(signature, voice.midi_page);
    signature = fm_display_signature_mix(signature, voice.stereo_page);
    signature = fm_display_signature_mix(signature, voice.pages.active_id);
    signature = fm_display_signature_mix(signature, voice.stereo_width);
    signature = fm_display_signature_mix(signature, voice.lfo_page);
    signature = fm_display_signature_mix(signature, voice.save_page);
    signature = fm_display_signature_mix(signature, voice.patch_save_slot);
    signature = fm_display_signature_mix(signature, voice.patch_save_mode);
    signature = fm_display_signature_mix(signature, voice.patch_save_pending);
    signature = fm_display_signature_mix(signature, voice.patch_status);
    signature = fm_display_signature_mix(
        signature, (uint32_t)voice.patch_last_result);
    signature = fm_display_signature_mix(signature, voice.developer_ui);
    signature = fm_display_signature_mix(signature, voice.developer_page);
    signature = fm_display_signature_mix(signature, gate_source_active());
    signature = fm_display_signature_mix(signature, voice.midi_channel);
    signature = fm_display_signature_mix(
        signature, (uint32_t)(voice.main_output.db - FM_MAIN_OUTPUT_DB_MIN));
    signature = fm_display_signature_mix(signature, voice.main_output.gain_q12);
    signature = fm_display_signature_mix(signature, voice.cc_seen);
    signature = fm_display_signature_mix(signature, voice.cc_number);
    signature = fm_display_signature_mix(signature, voice.cc_value);
    for (uint32_t index = 0; index < NRDLR_LFO_COUNT; ++index) {
        signature = fm_display_signature_mix(
            signature, voice.lfo_controls[index].rate);
        signature = fm_display_signature_mix(
            signature, voice.lfo_controls[index].depth);
        signature = fm_display_signature_mix(
            signature, voice.lfo_controls[index].phase);
        signature = fm_display_signature_mix(
            signature, voice.lfo_controls[index].mode);
        signature = fm_display_signature_mix(
            signature, voice.lfo_controls[index].delay);
        signature = fm_display_signature_mix(
            signature, voice.lfo_controls[index].waveform);
        signature = fm_display_signature_mix(
            signature, voice.lfo_controls[index].enabled);
    }
    signature = fm_display_signature_mix(signature, voice.fx.active);
    signature = fm_display_signature_mix(signature, voice.fx.selected);
    signature = fm_display_signature_mix(signature,
                                         voice.fx_calibration.page);
    signature = fm_display_signature_mix(signature,
                                         fm_fx_shell_enabled(&voice.fx));
    for (uint32_t parameter = 0; parameter < FM_FX_PARAMETER_COUNT;
         ++parameter)
        signature = fm_display_signature_mix(
            signature, (uint32_t)fm_fx_shell_value(&voice.fx, parameter));
    for (uint32_t index = 0u;
         index < FOUNDATION_LIBRARY_MAX_CALIBRATION_PARAMETERS; ++index)
        signature = fm_display_signature_mix(
            signature, (uint32_t)voice.fx_calibration_values[
                voice.fx.selected][index]);
    signature = fm_display_signature_mix(signature, voice.parts);
    if (voice.running) {
        for (uint32_t index = 0; index < NRDLR_LFO_COUNT; ++index)
            signature = fm_display_signature_mix(
                signature, (uint32_t)voice.lfo_values[index]);
    }
    for (uint32_t role = 0; role < NRDLR_CONTROL_COUNT; ++role)
        signature = fm_display_signature_mix(signature,
                                             (uint32_t)voice.encoder_values[role]);
    if (!fm_display_should_redraw(&voice.display, signature))
        return;

    cv_begin(FM_DISPLAY_WIDTH, FM_DISPLAY_HEIGHT, NRDLR_BACKGROUND_COLOR);
    if (voice.developer_ui) {
        draw_developer_page();
        return;
    }
    if (voice.credits_page) {
        draw_credits_page();
        return;
    }
    if (voice.save_page) {
        draw_save_page();
        return;
    }
    if (voice.midi_page) {
        if (voice.stereo_page)
            draw_stereo_page();
        else if (voice.pages.active_id == NRDLR_PAGE_MAIN_OUTPUT)
            draw_main_output_page();
        else
            draw_midi_page();
        return;
    }
    if (voice.lfo_page) {
        draw_lfo_page();
        return;
    }
    if (voice.fx.active) {
        draw_fx_page();
        return;
    }
    cv_rect(9, 8, 222, 224, NRDLR_GRID_COLOR);
    cv_rect(11, 10, 218, 220, NRDLR_BACKGROUND_COLOR);

    {
        int32_t root_display = voice.root;
        int32_t shape_display = voice.encoder_values[2];
        int32_t spread_display = voice.encoder_values[3];
        int32_t motion_display = voice.encoder_values[4];
        int32_t variation_display = voice.encoder_values[6];
        uint32_t trig_display = (uint32_t)voice.trig;

        if (lfo_slot_enabled(NRDLR_LFO_ROOT))
            root_display = effective_root_hz();
        if (lfo_slot_enabled(NRDLR_LFO_SHAPE))
            shape_display = (effective_shape_q16() * 64) / 65536;
        if (lfo_slot_enabled(NRDLR_LFO_SPREAD))
            spread_display = display_q16_7bit(effective_spread_q16());
        if (lfo_slot_enabled(NRDLR_LFO_MOTION))
            motion_display = display_q16_7bit(effective_motion_q16());
        if (lfo_slot_enabled(NRDLR_LFO_VARIATION))
            variation_display = display_q16_7bit(effective_trig_mix_q16());
        if (lfo_slot_enabled(NRDLR_LFO_TRIG))
            trig_display = effective_trig_mode();

        int_text(root_display, root_value);
        int_text(shape_display, shape_value);
        int_text(spread_display, spread_value);
        int_text(motion_display, motion_value);
        int_text(variation_display, variation_value);
        cv_text(28, 45, &FONT_XS, trig_names[trig_display],
                NRDLR_LABEL_COLOR);
    }
    int_text(voice.parts, parts_value);

    /* The perimeter HUD leaves the mathematical field visually dominant.
     * Numeric controls stay unlabeled by design: their fixed positions map
     * clockwise to PRESET/Shape, K1/Spread, K2/Motion, and K4/Variation. */
    cv_text(28, 28, &FONT_B, field_names[voice.field], NRDLR_LIME_COLOR);
    cv_text(172, 28, &FONT_B, root_value, NRDLR_LIME_COLOR);
    cv_text(211, 28, &FONT_XS, "HZ", NRDLR_LABEL_COLOR);
    cursor = line;
    append_text(&cursor, "PARTS ");
    append_text(&cursor, parts_value);
    cv_text(92, 45, &FONT_XS, line, NRDLR_LABEL_COLOR);

    cv_text(24, 78, &FONT_B, shape_value, NRDLR_LIME_COLOR);
    cv_text(198, 78, &FONT_B, spread_value, NRDLR_LIME_COLOR);
    cv_text(24, 215, &FONT_B, motion_value, NRDLR_LIME_COLOR);
    cv_text(198, 215, &FONT_B, variation_value, NRDLR_LIME_COLOR);

    draw_nr_field_graph();
    cv_blit(0, 0);
}

void app_ui_init(void)
{
    touch_on(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);
}

void app_redraw(void)
{
    fm_display_invalidate(&voice.display);
}

void app_frame(void)
{
    if (!voice.boot_sampled) {
        voice.developer_ui = (plat_buttons() & (1u << B_EDIT)) ? 1u : 0u;
        voice.boot_sampled = 1u;
    }
    touch_poll();
    drain_touch();
    drain_buttons();
    drain_encoders();
    nrdlr_patch_drain_save();
    update_lights();
    draw_ui();
}

void app_input_only(void) {}
void app_say(const char *a, const char *b) { (void)a; (void)b; }

static int same_text(const char *a, const char *b)
{
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

#ifdef PLAT_HOST
static int nrdlr_patch_host_slot(const char *text, uint16_t *slot)
{
    uint16_t value = 0u;
    uint32_t index = 0u;

    if (!text || !text[0])
        return 0;
    while (text[index]) {
        if (index >= 2u || text[index] < '0' || text[index] > '9')
            return 0;
        value = (uint16_t)(value * 10u + (uint16_t)(text[index] - '0'));
        ++index;
    }
    if (value >= NRDLR_PATCH_SLOT_COUNT)
        return 0;
    *slot = value;
    return 1;
}

int app_host_cmd(const char *cmd, const char *a, const char *b,
                 const char *c, const char *d)
{
    uint16_t slot;

    (void)b;
    (void)c;
    (void)d;
    if (same_text(cmd, "patch_request")) {
        if (!nrdlr_patch_host_slot(a, &slot))
            return 0;
        nrdlr_patch_request_save(slot);
        return 1;
    }
    if (same_text(cmd, "patch_save")) {
        if (!nrdlr_patch_host_slot(a, &slot))
            return 0;
        voice.patch_last_result = nrdlr_patch_save_slot(slot);
        voice.patch_status = voice.patch_last_result == FM_PERSISTENCE_STORE_SAVED
            ? NRDLR_PATCH_STATUS_SAVED : NRDLR_PATCH_STATUS_EMPTY;
        voice.patch_slot_present[slot] = voice.patch_last_result
            == FM_PERSISTENCE_STORE_SAVED;
        return 1;
    }
    if (same_text(cmd, "patch_load")) {
        if (!nrdlr_patch_host_slot(a, &slot))
            return 0;
        voice.patch_last_result = nrdlr_patch_load_slot(slot);
        voice.patch_status = voice.patch_last_result == FM_PERSISTENCE_CURRENT
            || voice.patch_last_result == FM_PERSISTENCE_MIGRATED
            ? NRDLR_PATCH_STATUS_LOADED : NRDLR_PATCH_STATUS_EMPTY;
        return 1;
    }
    if (same_text(cmd, "patch_clear")) {
        if (!nrdlr_patch_host_slot(a, &slot))
            return 0;
        voice.patch_last_result = fm_persistence_store_clear(
            &voice.persistence, slot);
        voice.patch_status = NRDLR_PATCH_STATUS_EMPTY;
        voice.patch_slot_present[slot] = 0u;
        return 1;
    }
    if (same_text(cmd, "patch_reset")) {
        reset_parameters();
        return 1;
    }
    return 0;
}
#endif

int app_expect(const char *what, int *got)
{
    if (same_text(what, "running")) *got = voice.running;
    else if (same_text(what, "held")) *got = voice.held;
    else if (same_text(what, "field")) *got = voice.field;
    else if (same_text(what, "root")) *got = voice.root;
    else if (same_text(what, "shape")) *got = voice.shape;
    else if (same_text(what, "trig")) *got = voice.trig;
    else if (same_text(what, "trig_mix")) *got = voice.trig_mix;
    else if (same_text(what, "motion")) *got = voice.motion;
    else if (same_text(what, "spread")) *got = voice.spread;
    else if (same_text(what, "parts")) *got = voice.parts;
    else if (same_text(what, "render_parts"))
        *got = (int)nrdlr_render_part_count();
    else if (same_text(what, "lfo_active")) {
        *got = 1;
        for (uint32_t index = 0; index < NRDLR_LFO_COUNT; ++index)
            *got = *got && lfo_slot_enabled(index);
    }
    else if (same_text(what, "lfo_field"))
        *got = voice.lfo_values[NRDLR_LFO_FIELD];
    else if (same_text(what, "lfo_motion"))
        *got = voice.lfo_values[NRDLR_LFO_MOTION];
    else if (same_text(what, "lfo_spread"))
        *got = voice.lfo_values[NRDLR_LFO_SPREAD];
    else if (same_text(what, "audio_active")) *got = gate_open();
    else if (same_text(what, "gate_sources")) *got = gate_source_active();
    else if (same_text(what, "dev_ui")) *got = voice.developer_ui;
    else if (same_text(what, "dev_page")) *got = voice.developer_page;
    else if (same_text(what, "gate_muted"))
        *got = voice.running && !voice.keybed_momentary
            && running_gate_source_active();
    else if (same_text(what, "gate_open"))
        *got = gate_open();
    else if (same_text(what, "credits_page")) *got = voice.credits_page;
    else if (same_text(what, "midi_page")) *got = voice.midi_page;
    else if (same_text(what, "stereo_page")) *got = voice.stereo_page;
    else if (same_text(what, "stereo_width")) *got = voice.stereo_width;
    else if (same_text(what, "save_page")) *got = voice.save_page;
    else if (same_text(what, "patch_slot")) *got = voice.patch_save_slot;
    else if (same_text(what, "patch_mode")) *got = voice.patch_save_mode;
    else if (same_text(what, "main_output_page"))
        *got = voice.pages.active_id == NRDLR_PAGE_MAIN_OUTPUT;
    else if (same_text(what, "main_db"))
        *got = voice.main_output.db;
    else if (same_text(what, "main_gain_q12"))
        *got = voice.main_output.gain_q12;
    else if (same_text(what, "randomize_count"))
        *got = voice.randomize_count;
    else if (same_text(what, "randomized_lfo_count"))
        *got = voice.randomized_lfo_count;
    else if (same_text(what, "active_fx_count")) {
        *got = 0;
        for (uint32_t index = 0u; index < voice.fx.effect_count; ++index)
            if (voice.fx.effects[index].enabled)
                ++*got;
    }
    else if (same_text(what, "patch_save_pending"))
        *got = voice.patch_save_pending;
    else if (same_text(what, "patch_last_result"))
        *got = voice.patch_last_result;
    else if (same_text(what, "rec_led"))
        *got = (voice.leds.bright_buttons & (1u << B_REC)) != 0u;
    else if (same_text(what, "save_led"))
        *got = (voice.leds.bright_buttons & (1u << B_SAVE)) != 0u;
    else if (same_text(what, "lfo_page")) *got = voice.lfo_page;
    else if (same_text(what, "page_number")) *got = (int)nrdlr_page_number();
    else if (same_text(what, "page_count")) *got = (int)nrdlr_page_count();
    else if (same_text(what, "lfo1_enabled"))
        *got = voice.lfo_controls[NRDLR_LFO_FIELD].enabled;
    else if (same_text(what, "lfo2_enabled"))
        *got = voice.lfo_controls[NRDLR_LFO_MOTION].enabled;
    else if (same_text(what, "lfo3_enabled"))
        *got = voice.lfo_controls[NRDLR_LFO_SPREAD].enabled;
    else if (same_text(what, "lfo4_enabled"))
        *got = voice.lfo_controls[NRDLR_LFO_TRIG].enabled;
    else if (same_text(what, "lfo5_enabled"))
        *got = voice.lfo_controls[NRDLR_LFO_SHAPE].enabled;
    else if (same_text(what, "lfo6_enabled"))
        *got = voice.lfo_controls[NRDLR_LFO_ROOT].enabled;
    else if (same_text(what, "lfo7_enabled"))
        *got = voice.lfo_controls[NRDLR_LFO_VARIATION].enabled;
    else if (same_text(what, "lfo8_enabled"))
        *got = voice.lfo_controls[NRDLR_LFO_FX_RATE].enabled;
    else if (same_text(what, "lfo_rate"))
        *got = voice.lfo_page
            ? voice.lfo_controls[voice.lfo_page - 1u].rate : -1;
    else if (same_text(what, "lfo_depth"))
        *got = voice.lfo_page
            ? voice.lfo_controls[voice.lfo_page - 1u].depth : -1;
    else if (same_text(what, "lfo_phase"))
        *got = voice.lfo_page
            ? voice.lfo_controls[voice.lfo_page - 1u].phase : -1;
    else if (same_text(what, "lfo_mode"))
        *got = voice.lfo_page
            ? voice.lfo_controls[voice.lfo_page - 1u].mode : -1;
    else if (same_text(what, "lfo_delay"))
        *got = voice.lfo_page
            ? voice.lfo_controls[voice.lfo_page - 1u].delay : -1;
    else if (same_text(what, "lfo_waveform"))
        *got = voice.lfo_page
            ? voice.lfo_controls[voice.lfo_page - 1u].waveform : -1;
    else if (same_text(what, "midi_channel")) *got = voice.midi_channel;
    else if (same_text(what, "cc_seen")) *got = voice.cc_seen;
    else if (same_text(what, "cc_number")) *got = voice.cc_number;
    else if (same_text(what, "cc_value")) *got = voice.cc_value;
    else if (same_text(what, "led_keys")) *got = (int)voice.leds.bright_keys;
    else if (same_text(what, "edit_led"))
        *got = (voice.leds.bright_buttons & (1u << B_EDIT)) != 0u;
    else if (same_text(what, "sel_led"))
        *got = (voice.leds.bright_buttons & (1u << B_SEL)) != 0u;
    else if (same_text(what, "play_led_green"))
        *got = (voice.leds.bright_buttons & LED_PLAY_GREEN) != 0u;
    else if (same_text(what, "play_led_red"))
        *got = (voice.leds.bright_buttons & (1u << B_PLAY)) != 0u;
    else if (same_text(what, "fx_led"))
        *got = (voice.leds.bright_buttons & (1u << B_FX)) != 0u;
    else if (same_text(what, "glo_led"))
        *got = (voice.leds.bright_buttons & (1u << B_GLO)) != 0u;
    else if (same_text(what, "lfo_led"))
        *got = (voice.leds.bright_buttons & (1u << B_LFO)) != 0u;
    else if (same_text(what, "home_led"))
        *got = (voice.leds.bright_buttons & (1u << B_HOME)) != 0u;
    else if (same_text(what, "fx_page")) *got = voice.fx.active;
    else if (same_text(what, "fx_cal_page"))
        *got = voice.fx_calibration.page;
    else if (same_text(what, "fx_selected"))
        *got = voice.fx.active ? (int)voice.fx.selected : -1;
    else if (same_text(what, "fx_enabled"))
        *got = fm_fx_shell_enabled(&voice.fx);
    else if (what[0] == 'f' && what[1] == 'x' && what[2] == '_'
             && what[3] == 'p' && what[4] == 'a' && what[5] == 'r'
             && what[6] == 'a' && what[7] == 'm' && what[8] >= '0'
             && what[8] <= '3' && what[9] == 0)
        *got = fm_fx_shell_value(&voice.fx, what[8] - '0');
    else if (what[0] == 'f' && what[1] == 'x' && what[2] == '_'
             && what[3] == 'c' && what[4] == 'a' && what[5] == 'l'
             && what[6] == '_' && what[7] == 'p' && what[8] == 'a'
             && what[9] == 'r' && what[10] == 'a' && what[11] == 'm'
             && what[13] == 0 && what[12] >= '0'
             && what[12] < '0' + FOUNDATION_LIBRARY_MAX_CALIBRATION_PARAMETERS)
        *got = voice.fx_calibration_values[voice.fx.selected]
            [what[12] - '0'];
    else if (same_text(what, "note")) *got = -1;
    else if (same_text(what, "app_name")) *got = 5;
    else return 0;
    return 1;
}
