/* SPDX-License-Identifier: MPL-2.0 */
#ifndef FM1_FRAMEWORK_RENDER_H
#define FM1_FRAMEWORK_RENDER_H

#include <stdint.h>

#include "calibration.h"
#include "credits.h"
#include "dev.h"
#include "fx.h"
#include "page.h"

enum {
    FM_RENDER_CREDITS = 0u,
    FM_RENDER_MIDI_MANAGEMENT = 1u,
    FM_RENDER_MIDI_MONITOR = 2u,
    FM_RENDER_MIDI_INPUT = 3u,
    FM_RENDER_FX = 4u,
    FM_RENDER_STUB = 5u
};

typedef enum {
    FM_RENDER_TITLE = 0u,
    FM_RENDER_HEADING,
    FM_RENDER_LABEL,
    FM_RENDER_VALUE,
    FM_RENDER_SMALL_VALUE,
    FM_RENDER_UNIT,
    FM_RENDER_HELP,
    FM_RENDER_DIM,
    FM_RENDER_RULE,
    FM_RENDER_BAR_BACKGROUND,
    FM_RENDER_BAR_VALUE
} FmRenderStyle;

typedef struct {
    void (*begin)(void *context);
    void (*text)(void *context, int32_t x, int32_t y, const char *text,
                 FmRenderStyle style);
    void (*rect)(void *context, int32_t x, int32_t y, int32_t width,
                 int32_t height, FmRenderStyle style);
    void (*end)(void *context);
    void *context;
} FmStandardRenderOps;

typedef void (*FmRenderDecoration)(void *context);

typedef struct {
    const FmCreditsDescriptor *credits;
    const char *authored_by;
    FmRenderDecoration decoration;
} FmCreditsRenderModel;

typedef struct {
    uint8_t page;
    const char *tempo;
    const char *channel;
    const char *clock;
    const char *rate;
    const char *arp_type;
    const char *source;
    const char *last_cc_number;
    const char *last_cc_value;
    const char *gate;
    const char *note;
    uint8_t source_selected;
    const char *page_number;
    const char *page_count;
} FmMidiRenderModel;

typedef struct {
    const char *main_db;
    const char *default_db;
    const char *master;
    const char *range;
    const char *control;
    const char *safe_start;
    const char *page_number;
    const char *page_count;
} FmMainOutputRenderModel;

typedef struct {
    const char *title;
    const char *rate;
    const char *depth;
    const char *waveform;
    const char *phase;
    const char *mode;
    const char *delay;
    const char *active;
    const char *page_number;
    const char *page_count;
} FmLfoRenderModel;

typedef struct {
    const char *width;
    const char *mode;
    uint8_t width_bar;
    const char *page_number;
    const char *page_count;
} FmStereoRenderModel;

typedef struct {
    const FmFxDescriptor *effect;
    uint8_t selected;
    const char *selected_label;
    const char *enabled;
    const char *parameter_values[FM_FX_PARAMETER_COUNT];
    uint8_t parameter_bars[FM_FX_PARAMETER_COUNT];
    const char *page_number;
    const char *page_count;
} FmFxRenderModel;

typedef struct {
    uint8_t active;
    const char *effect_name;
    const char *page_number;
    const char *page_count;
    const char *parameter_name;
    const char *value;
    const char *unit;
} FmCalibrationRenderModel;

enum { FM_STANDARD_FAMILY_CONTROL_COUNT = 4u };

typedef struct {
    const char *heading;
    const char *status;
    const char *control_names[FM_STANDARD_FAMILY_CONTROL_COUNT];
    const char *control_values[FM_STANDARD_FAMILY_CONTROL_COUNT];
    const char *instruction;
    const char *footer;
    const char *page_number;
    const char *page_count;
    uint8_t compact;
} FmStandardFamilyRenderModel;

typedef struct {
    uint8_t page;
    uint8_t capabilities;
    const char *version;
    const char *build_id;
    const char *package_id;
    const char *note;
    const char *note_name;
    const char *source;
    const char *gate;
    const char *held;
    const char *octave;
    const char *page_number;
    const char *page_count;
} FmDevRenderModel;

static inline void fm_render_text(const FmStandardRenderOps *ops,
                                  int32_t x, int32_t y, const char *text,
                                  FmRenderStyle style)
{
    if (ops && ops->text)
        ops->text(ops->context, x, y, text, style);
}

static inline void fm_render_begin(const FmStandardRenderOps *ops)
{
    if (ops && ops->begin)
        ops->begin(ops->context);
}

static inline void fm_render_end(const FmStandardRenderOps *ops)
{
    if (ops && ops->end)
        ops->end(ops->context);
}

static inline void fm_render_rect(const FmStandardRenderOps *ops,
                                  int32_t x, int32_t y, int32_t width,
                                  int32_t height, FmRenderStyle style)
{
    if (ops && ops->rect)
        ops->rect(ops->context, x, y, width, height, style);
}

/* Render a compact current/total indicator for a multi-page family. A
 * single-page family can pass null strings and omit the indicator. */
static inline void fm_standard_render_page_indicator(
    const FmStandardRenderOps *ops, const char *page_number,
    const char *page_count)
{
    if (!page_number || !page_count || !*page_number || !*page_count)
        return;
    fm_render_text(ops, 144, 10, page_number, FM_RENDER_SMALL_VALUE);
    fm_render_text(ops, 158, 10, "/", FM_RENDER_LABEL);
    fm_render_text(ops, 164, 10, page_count, FM_RENDER_SMALL_VALUE);
}

static inline void fm_standard_render_credits(
    const FmStandardRenderOps *ops, const FmCreditsRenderModel *model)
{
    const FmCreditsDescriptor *credits;

    if (!ops || !model || !(credits = model->credits))
        return;
    fm_render_begin(ops);
    fm_render_rect(ops, 6, 6, 228, 228, FM_RENDER_RULE);
    fm_render_rect(ops, 8, 8, 224, 224, FM_RENDER_DIM);
    if (model->decoration)
        model->decoration(ops->context);
    fm_render_text(ops, 16, 16, credits->product_name, FM_RENDER_TITLE);
    fm_render_text(ops, 156, 16, credits->version_label,
                   FM_RENDER_SMALL_VALUE);
    fm_render_text(ops, 126, 30, credits->package_identity,
                   FM_RENDER_LABEL);
    fm_render_rect(ops, 16, 45, 208, 1, FM_RENDER_RULE);
    fm_render_text(ops, 16, 58, "FM-1 NATIVE INSTRUMENT BASE",
                   FM_RENDER_LABEL);
    fm_render_text(ops, 16, 78, credits->platform, FM_RENDER_VALUE);
    fm_render_text(ops, 16, 108, "UPSTREAM AUTHOR", FM_RENDER_LABEL);
    fm_render_text(ops, 16, 124, credits->author, FM_RENDER_VALUE);
    fm_render_text(ops, 16, 154, "AUTHORED BY", FM_RENDER_LABEL);
    fm_render_text(ops, 16, 170,
                   model->authored_by ? model->authored_by : "",
                   FM_RENDER_SMALL_VALUE);
    fm_render_text(ops, 16, 198, credits->license, FM_RENDER_LABEL);
    fm_render_text(ops, 106, 198, credits->footer, FM_RENDER_LABEL);
    fm_render_text(ops, 16, 216, "NO MANUFACTURER AFFILIATION",
                   FM_RENDER_DIM);
    fm_render_end(ops);
}

static inline void fm_standard_render_midi(
    const FmStandardRenderOps *ops, const FmMidiRenderModel *model)
{
    if (!ops || !model)
        return;
    fm_render_begin(ops);
    fm_standard_render_page_indicator(ops, model->page_number,
                                      model->page_count);
    if (model->page == FM_RENDER_MIDI_MONITOR) {
        fm_render_text(ops, 8, 10, "MIDI MONITOR", FM_RENDER_TITLE);
        fm_render_text(ops, 176, 10, "HOME EXIT", FM_RENDER_LABEL);
        fm_render_text(ops, 8, 48, "CHANNEL", FM_RENDER_LABEL);
        fm_render_text(ops, 8, 64, model->channel, FM_RENDER_VALUE);
        fm_render_text(ops, 68, 48, "CLOCK", FM_RENDER_LABEL);
        fm_render_text(ops, 68, 64, model->clock, FM_RENDER_VALUE);
        fm_render_text(ops, 152, 48, "RATE", FM_RENDER_LABEL);
        fm_render_text(ops, 152, 64, model->rate, FM_RENDER_VALUE);
        fm_render_text(ops, 8, 94, "TEMPO", FM_RENDER_LABEL);
        fm_render_text(ops, 8, 110, model->tempo, FM_RENDER_VALUE);
        fm_render_text(ops, 42, 110, "BPM", FM_RENDER_UNIT);
        fm_render_text(ops, 88, 94, "LAST CC", FM_RENDER_LABEL);
        fm_render_text(ops, 88, 110, model->last_cc_number,
                       FM_RENDER_VALUE);
        fm_render_text(ops, 122, 110, model->last_cc_value,
                       FM_RENDER_VALUE);
        fm_render_text(ops, 8, 146, "INPUT / GATE", FM_RENDER_LABEL);
        fm_render_text(ops, 8, 162, model->gate, FM_RENDER_VALUE);
        fm_render_text(ops, 96, 146, "NOTE", FM_RENDER_LABEL);
        fm_render_text(ops, 96, 162, model->note, FM_RENDER_VALUE);
        fm_render_text(ops, 8, 206, "GLO: NEXT MIDI PAGE", FM_RENDER_LABEL);
        fm_render_text(ops, 8, 226, "LATEST CC / GATE STATE",
                       FM_RENDER_DIM);
    } else if (model->page == FM_RENDER_MIDI_INPUT) {
        fm_render_text(ops, 8, 10, "MIDI INPUT", FM_RENDER_TITLE);
        fm_render_text(ops, 176, 10, "HOME EXIT", FM_RENDER_LABEL);
        fm_render_text(ops, 8, 48, "SOURCE", FM_RENDER_LABEL);
        fm_render_text(ops, 8, 64, model->source, FM_RENDER_VALUE);
        fm_render_text(ops, 88, 48, "CHANNEL", FM_RENDER_LABEL);
        fm_render_text(ops, 88, 64, model->channel, FM_RENDER_VALUE);
        fm_render_text(ops, 8, 104, "SELECT SOURCE", FM_RENDER_LABEL);
        fm_render_text(ops, 8, 122, "ALL",
                       model->source_selected == 0u ? FM_RENDER_VALUE
                                                     : FM_RENDER_LABEL);
        fm_render_text(ops, 48, 122, "OFF",
                       model->source_selected == 1u ? FM_RENDER_VALUE
                                                     : FM_RENDER_LABEL);
        fm_render_text(ops, 82, 122, "USB",
                       model->source_selected == 2u ? FM_RENDER_VALUE
                                                     : FM_RENDER_LABEL);
        fm_render_text(ops, 118, 122, "MIDI",
                       model->source_selected == 3u ? FM_RENDER_VALUE
                                                     : FM_RENDER_LABEL);
        fm_render_text(ops, 8, 158, "ALL: USB + TRS INPUT", FM_RENDER_LABEL);
        fm_render_text(ops, 8, 178, "OFF: IGNORE EXTERNAL MIDI",
                       FM_RENDER_LABEL);
        fm_render_text(ops, 8, 198, "OCTAVE CONTROLS REMAIN ACTIVE",
                       FM_RENDER_DIM);
        fm_render_text(ops, 8, 226, "GLO: NEXT MIDI PAGE", FM_RENDER_LABEL);
    } else {
        fm_render_text(ops, 8, 10, "MIDI MANAGEMENT", FM_RENDER_TITLE);
        fm_render_text(ops, 176, 10, "HOME EXIT", FM_RENDER_LABEL);
        fm_render_text(ops, 8, 48, "TEMPO", FM_RENDER_LABEL);
        fm_render_text(ops, 8, 64, model->tempo, FM_RENDER_VALUE);
        fm_render_text(ops, 38, 64, "BPM", FM_RENDER_UNIT);
        fm_render_text(ops, 68, 48, "CHANNEL", FM_RENDER_LABEL);
        fm_render_text(ops, 68, 64, model->channel, FM_RENDER_VALUE);
        fm_render_text(ops, 126, 48, "CLOCK", FM_RENDER_LABEL);
        fm_render_text(ops, 126, 64, model->clock, FM_RENDER_VALUE);
        fm_render_text(ops, 194, 48, "RATE", FM_RENDER_LABEL);
        fm_render_text(ops, 194, 64, model->rate, FM_RENDER_VALUE);
        fm_render_text(ops, 8, 94, "ARP TYPE", FM_RENDER_LABEL);
        fm_render_text(ops, 68, 90, model->arp_type, FM_RENDER_VALUE);
        fm_render_text(ops, 8, 126, "SELECT TEMPO    40-240 BPM",
                       FM_RENDER_LABEL);
        fm_render_text(ops, 8, 146, "K1 MIDI CHANNEL OMNI / 1-16",
                       FM_RENDER_LABEL);
        fm_render_text(ops, 8, 166, "K2 CLOCK SOURCE INTERNAL / MIDI",
                       FM_RENDER_LABEL);
        fm_render_text(ops, 8, 186, "K3 CLOCK RATE   1/4 - 1/32T",
                       FM_RENDER_LABEL);
        fm_render_text(ops, 8, 206, "K4 ARP TYPE     UP DOWN P-P RANDOM",
                       FM_RENDER_LABEL);
        fm_render_text(ops, 8, 226, "ARP BUTTON: ON / OFF",
                       FM_RENDER_DIM);
    }
    fm_render_end(ops);
}

static inline void fm_standard_render_main_output(
    const FmStandardRenderOps *ops, const FmMainOutputRenderModel *model)
{
    if (!ops || !model)
        return;
    fm_render_begin(ops);
    fm_standard_render_page_indicator(ops, model->page_number,
                                      model->page_count);
    fm_render_text(ops, 8, 10, "MAIN OUTPUT", FM_RENDER_TITLE);
    fm_render_text(ops, 176, 10, "HOME EXIT", FM_RENDER_LABEL);

    fm_render_text(ops, 8, 48, "MAIN dB", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 64, model->main_db, FM_RENDER_VALUE);
    fm_render_text(ops, 68, 48, "DEFAULT", FM_RENDER_LABEL);
    fm_render_text(ops, 68, 64, model->default_db, FM_RENDER_VALUE);
    fm_render_text(ops, 148, 48, "MASTER", FM_RENDER_LABEL);
    fm_render_text(ops, 148, 64, model->master, FM_RENDER_VALUE);

    fm_render_text(ops, 8, 94, "RANGE", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 110, model->range, FM_RENDER_VALUE);
    fm_render_text(ops, 92, 94, "CONTROL", FM_RENDER_LABEL);
    fm_render_text(ops, 92, 110, model->control, FM_RENDER_VALUE);
    fm_render_text(ops, 164, 94, "SAFE START", FM_RENDER_LABEL);
    fm_render_text(ops, 164, 110, model->safe_start, FM_RENDER_VALUE);

    fm_render_text(ops, 8, 164, "K1 MAIN OUTPUT TRIM", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 190, "LOWER BEFORE PLAYING", FM_RENDER_DIM);
    fm_render_end(ops);
}

static inline void fm_standard_render_lfo(
    const FmStandardRenderOps *ops, const FmLfoRenderModel *model)
{
    if (!ops || !model)
        return;
    fm_render_begin(ops);
    fm_standard_render_page_indicator(ops, model->page_number,
                                      model->page_count);
    fm_render_text(ops, 8, 10, model->title, FM_RENDER_TITLE);
    fm_render_text(ops, 176, 10, "HOME EXIT", FM_RENDER_LABEL);

    fm_render_text(ops, 8, 48, "RATE", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 64, model->rate, FM_RENDER_VALUE);
    fm_render_text(ops, 68, 48, "DEPTH", FM_RENDER_LABEL);
    fm_render_text(ops, 68, 64, model->depth, FM_RENDER_VALUE);
    fm_render_text(ops, 148, 48, "WAVE", FM_RENDER_LABEL);
    fm_render_text(ops, 148, 64, model->waveform, FM_RENDER_VALUE);

    fm_render_text(ops, 8, 94, "PHASE", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 110, model->phase, FM_RENDER_VALUE);
    fm_render_text(ops, 68, 94, "MODE", FM_RENDER_LABEL);
    fm_render_text(ops, 68, 110, model->mode, FM_RENDER_VALUE);
    fm_render_text(ops, 148, 94, "DELAY", FM_RENDER_LABEL);
    fm_render_text(ops, 148, 110, model->delay, FM_RENDER_VALUE);

    fm_render_text(ops, 8, 154, "ALGO I/R/S  PRESET PHASE", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 178, "K1 RATE  K2 DEPTH", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 198, "K3 WAVE  K4 DELAY", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 222, model->active,
                   model->active && model->active[0] == 'A'
                       ? FM_RENDER_VALUE : FM_RENDER_DIM);
    fm_render_text(ops, 146, 222, "SELECT ON/OFF", FM_RENDER_LABEL);
    fm_render_end(ops);
}

static inline void fm_standard_render_stereo(
    const FmStandardRenderOps *ops, const FmStereoRenderModel *model)
{
    if (!ops || !model)
        return;
    fm_render_begin(ops);
    fm_standard_render_page_indicator(ops, model->page_number,
                                      model->page_count);
    fm_render_text(ops, 8, 10, "STEREO WIDTH", FM_RENDER_TITLE);
    fm_render_text(ops, 176, 10, "HOME EXIT", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 52, "WIDTH", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 70,
                   model->width ? model->width : "", FM_RENDER_VALUE);
    fm_render_text(ops, 64, 70,
                   model->mode ? model->mode : "", FM_RENDER_VALUE);
    fm_render_rect(ops, 8, 104, 184, 4, FM_RENDER_BAR_BACKGROUND);
    fm_render_rect(ops, 8, 104, model->width_bar, 4,
                   FM_RENDER_BAR_VALUE);
    fm_render_text(ops, 8, 142, "SELECT WIDTH", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 174, "0 DUAL MONO", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 194, "127 HARD L/R", FM_RENDER_LABEL);
    fm_render_end(ops);
}

static inline void fm_standard_render_fx(
    const FmStandardRenderOps *ops, const FmFxRenderModel *model)
{
    if (!ops || !model)
        return;
    fm_render_begin(ops);
    fm_standard_render_page_indicator(ops, model->page_number,
                                      model->page_count);
    fm_render_text(ops, 8, 10, "FX MANAGEMENT", FM_RENDER_TITLE);
    fm_render_text(ops, 184, 10, "HOME EXIT", FM_RENDER_LABEL);
    if (model->effect)
        fm_render_text(ops, 8, 42, model->effect->name, FM_RENDER_HEADING);
    fm_render_text(ops, 8, 72, "FX", FM_RENDER_LABEL);
    fm_render_text(ops, 28, 72,
                   model->selected_label ? model->selected_label : "",
                   FM_RENDER_VALUE);
    fm_render_text(ops, 52, 72,
                   model->enabled ? model->enabled : "",
                   FM_RENDER_SMALL_VALUE);
    fm_render_text(ops, 82, 72, "SELECT ON/OFF", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 96, "PRESS FX TO CYCLE", FM_RENDER_LABEL);
    for (uint32_t parameter = 0; parameter < FM_FX_PARAMETER_COUNT;
         ++parameter) {
        int32_t x = 8 + (int32_t)parameter * 60;
        const char *name = model->effect &&
                parameter < model->effect->parameter_count
            ? model->effect->parameters[parameter].name : "--";
        fm_render_text(ops, x, 142, name, FM_RENDER_LABEL);
        fm_render_text(ops, x, 158,
                       model->parameter_values[parameter]
                           ? model->parameter_values[parameter] : "",
                       FM_RENDER_VALUE);
        fm_render_rect(ops, x, 188, 40, 3, FM_RENDER_BAR_BACKGROUND);
        fm_render_rect(ops, x, 188, model->parameter_bars[parameter], 3,
                       FM_RENDER_BAR_VALUE);
    }
    fm_render_text(ops, 8, 222, "K1-K4 EDIT PARAMETERS", FM_RENDER_LABEL);
    fm_render_end(ops);
}

static inline int fm_standard_render_has_multiple_pages(
    const char *page_count)
{
    uint32_t count = 0u;

    if (!page_count)
        return 0;
    while (*page_count >= '0' && *page_count <= '9') {
        count = count * 10u + (uint32_t)(*page_count - '0');
        if (count > 1u)
            return 1;
        ++page_count;
    }
    return 0;
}

static inline void fm_standard_render_calibration(
    const FmStandardRenderOps *ops,
    const FmCalibrationRenderModel *model)
{
    if (!ops || !model || !model->active || !model->parameter_name)
        return;
    fm_render_begin(ops);
    fm_standard_render_page_indicator(ops, model->page_number,
                                      model->page_count);
    fm_render_text(ops, 8, 10, "FX CAL", FM_RENDER_TITLE);
    fm_render_text(ops, 184, 10, "HOME EXIT", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 42,
                   model->effect_name ? model->effect_name : "FX",
                   FM_RENDER_HEADING);
    fm_render_text(ops, 8, 96, model->parameter_name, FM_RENDER_LABEL);
    fm_render_text(ops, 8, 116, model->value ? model->value : "",
                   FM_RENDER_VALUE);
    fm_render_text(ops, 72, 116, model->unit ? model->unit : "",
                   FM_RENDER_UNIT);
    if (fm_standard_render_has_multiple_pages(model->page_count))
        fm_render_text(ops, 8, 212, "SEL: NEXT CALIBRATE", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 222, "FX: NORMAL FX PAGE", FM_RENDER_DIM);
    fm_render_end(ops);
}

static inline void fm_standard_render_family(
    const FmStandardRenderOps *ops, const char *title,
    const FmStandardFamilyRenderModel *model)
{
    if (!ops || !model)
        return;
    fm_render_begin(ops);
    fm_standard_render_page_indicator(ops, model->page_number,
                                      model->page_count);
    fm_render_text(ops, 8, 10, title ? title : "PAGE", FM_RENDER_TITLE);
    fm_render_text(ops, 176, 10, "HOME EXIT", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 48, model->heading ? model->heading : title,
                   FM_RENDER_HEADING);
    fm_render_text(ops, 8, 72, model->status ? model->status : "READY",
                   FM_RENDER_VALUE);
    if (model->compact) {
        fm_render_end(ops);
        return;
    }
    for (uint32_t control = 0u;
         control < FM_STANDARD_FAMILY_CONTROL_COUNT; ++control) {
        int32_t x = 8 + (int32_t)control * 60;
        fm_render_text(ops, x, 104,
                       model->control_names[control]
                           ? model->control_names[control] : "--",
                       FM_RENDER_LABEL);
        fm_render_text(ops, x, 122,
                       model->control_values[control]
                           ? model->control_values[control] : "--",
                       FM_RENDER_VALUE);
    }
    fm_render_text(ops, 8, 164,
                   model->instruction ? model->instruction :
                       "PRODUCT CONTROLS SUPPLIED",
                   FM_RENDER_LABEL);
    fm_render_text(ops, 8, 190, "OCT / ARP REMAIN ACTIVE", FM_RENDER_DIM);
    fm_render_text(ops, 8, 222, model->footer ? model->footer :
                   "ENTRY: NEXT PAGE", FM_RENDER_LABEL);
    fm_render_end(ops);
}

static inline void fm_standard_render_edit(
    const FmStandardRenderOps *ops,
    const FmStandardFamilyRenderModel *model)
{
    fm_standard_render_family(ops, "EDIT", model);
}

static inline void fm_standard_render_env(
    const FmStandardRenderOps *ops,
    const FmStandardFamilyRenderModel *model)
{
    fm_standard_render_family(ops, "ENV", model);
}

static inline void fm_standard_render_save(
    const FmStandardRenderOps *ops,
    const FmStandardFamilyRenderModel *model)
{
    fm_standard_render_family(ops, "SAVE", model);
}

static inline void fm_standard_render_rec(
    const FmStandardRenderOps *ops,
    const FmStandardFamilyRenderModel *model)
{
    fm_standard_render_family(ops, "REC", model);
}

static inline void fm_standard_render_seq(
    const FmStandardRenderOps *ops,
    const FmStandardFamilyRenderModel *model)
{
    fm_standard_render_family(ops, "SEQ", model);
}

static inline void fm_standard_render_dev(
    const FmStandardRenderOps *ops, const FmDevRenderModel *model)
{
    if (!ops || !model)
        return;
    fm_render_begin(ops);
    fm_standard_render_page_indicator(ops, model->page_number,
                                      model->page_count);
    fm_render_text(ops, 8, 10, "DEV", FM_RENDER_TITLE);
    fm_render_text(ops, 184, 10, "HOME EXIT", FM_RENDER_LABEL);
    if (model->page == 0u) {
        fm_render_text(ops, 8, 52, "VERSION", FM_RENDER_LABEL);
        fm_render_text(ops, 88, 52, model->version ? model->version : "--",
                       FM_RENDER_VALUE);
        fm_render_text(ops, 8, 84, "BUILD", FM_RENDER_LABEL);
        fm_render_text(ops, 88, 84,
                       model->build_id ? model->build_id : "--",
                       FM_RENDER_VALUE);
        fm_render_text(ops, 8, 116, "PACKAGE", FM_RENDER_LABEL);
        fm_render_text(ops, 88, 116,
                       model->package_id ? model->package_id : "--",
                       FM_RENDER_VALUE);
    } else if (model->capabilities & FM_DEV_CAP_NOTE_INPUT) {
        fm_render_text(ops, 8, 52, "CURRENT NOTE", FM_RENDER_LABEL);
        fm_render_text(ops, 8, 76,
                       model->note_name ? model->note_name : "--",
                       FM_RENDER_VALUE);
        fm_render_text(ops, 72, 76, "MIDI", FM_RENDER_LABEL);
        fm_render_text(ops, 112, 76, model->note ? model->note : "--",
                       FM_RENDER_VALUE);
        fm_render_text(ops, 8, 108, "SOURCE", FM_RENDER_LABEL);
        fm_render_text(ops, 72, 108, model->source ? model->source : "--",
                       FM_RENDER_VALUE);
        fm_render_text(ops, 8, 140, "GATE", FM_RENDER_LABEL);
        fm_render_text(ops, 72, 140, model->gate ? model->gate : "IDLE",
                       FM_RENDER_VALUE);
        fm_render_text(ops, 128, 140, "HELD", FM_RENDER_LABEL);
        fm_render_text(ops, 176, 140, model->held ? model->held : "0",
                       FM_RENDER_VALUE);
        fm_render_text(ops, 8, 172, "OCTAVE", FM_RENDER_LABEL);
        fm_render_text(ops, 72, 172,
                       model->capabilities & FM_DEV_CAP_OCTAVE
                           ? (model->octave ? model->octave : "--")
                           : "N/A",
                       FM_RENDER_VALUE);
        fm_render_text(ops, 8, 196,
                       model->capabilities & FM_DEV_CAP_MIDI
                           ? "MIDI 0..127 IN DEV" : "NO MIDI INPUT IN DEV",
                       FM_RENDER_DIM);
    } else {
        fm_render_text(ops, 8, 52, "CURRENT INPUT", FM_RENDER_LABEL);
        fm_render_text(ops, 8, 76, "NO NOTE INPUT", FM_RENDER_VALUE);
        fm_render_text(ops, 8, 108, "SOURCE", FM_RENDER_LABEL);
        fm_render_text(ops, 72, 108, "N/A", FM_RENDER_VALUE);
        fm_render_text(ops, 8, 140, "GATE", FM_RENDER_LABEL);
        fm_render_text(ops, 72, 140, "N/A", FM_RENDER_VALUE);
        fm_render_text(ops, 128, 140, "HELD", FM_RENDER_LABEL);
        fm_render_text(ops, 176, 140, "N/A", FM_RENDER_VALUE);
        fm_render_text(ops, 8, 172, "OCTAVE", FM_RENDER_LABEL);
        fm_render_text(ops, 72, 172, "N/A", FM_RENDER_VALUE);
        fm_render_text(ops, 8, 196, "NO MIDI INPUT IN DEV", FM_RENDER_DIM);
    }
    fm_render_text(ops, 8, 222, "SEL: NEXT DEV PAGE", FM_RENDER_LABEL);
    fm_render_end(ops);
}

#endif
