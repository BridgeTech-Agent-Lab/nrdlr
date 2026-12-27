/* SPDX-License-Identifier: MPL-2.0 */
#ifndef FM1_FRAMEWORK_RENDER_H
#define FM1_FRAMEWORK_RENDER_H

#include <stdint.h>

#include "calibration.h"
#include "credits.h"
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

typedef struct {
    const char *destination;
    const char *enabled;
    const char *rate;
    const char *depth;
    const char *waveform;
    const char *phase;
    const char *mode;
    const char *delay;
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
    const char *db;
    const char *default_db;
    const char *page_number;
    const char *page_count;
} FmMainOutputRenderModel;

typedef struct {
    const char *entry_name;
    const char *page_number;
    const char *page_count;
} FmStubRenderModel;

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
    uint32_t visible_parameter = 0u;
    for (uint32_t parameter = 0; parameter < FM_FX_PARAMETER_COUNT;
         ++parameter) {
        const FmControlDescriptor *control = model->effect &&
                parameter < model->effect->parameter_count
            ? &model->effect->parameters[parameter] : 0;
        if (!control || (control->flags & FM_CONTROL_INTERNAL))
            continue;
        int32_t x = 8 + (int32_t)visible_parameter * 60;
        visible_parameter++;
        const char *name = control &&
                !(control->flags & FM_CONTROL_INTERNAL)
            ? control->name : "";
        const char *value = control &&
                !(control->flags & FM_CONTROL_INTERNAL)
            ? model->parameter_values[parameter] : "";
        fm_render_text(ops, x, 142, name, FM_RENDER_LABEL);
        fm_render_text(ops, x, 158, value ? value : "", FM_RENDER_VALUE);
        if (control && !(control->flags & FM_CONTROL_INTERNAL)) {
            fm_render_rect(ops, x, 188, 40, 3, FM_RENDER_BAR_BACKGROUND);
            fm_render_rect(ops, x, 188, model->parameter_bars[parameter], 3,
                           FM_RENDER_BAR_VALUE);
        }
    }
    fm_render_text(ops, 8, 222, "K1-K4 EDIT AVAILABLE", FM_RENDER_LABEL);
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

static inline void fm_standard_render_lfo(
    const FmStandardRenderOps *ops, const FmLfoRenderModel *model)
{
    if (!ops || !model)
        return;
    fm_render_begin(ops);
    fm_standard_render_page_indicator(ops, model->page_number,
                                      model->page_count);
    fm_render_text(ops, 8, 10, "LFO", FM_RENDER_TITLE);
    fm_render_text(ops, 52, 10,
                   model->destination ? model->destination : "",
                   FM_RENDER_HEADING);
    fm_render_text(ops, 176, 10, "HOME EXIT", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 48, "ACTIVE", FM_RENDER_LABEL);
    fm_render_text(ops, 58, 48,
                   model->enabled ? model->enabled : "", FM_RENDER_VALUE);
    fm_render_text(ops, 104, 48, "SELECT ON/OFF", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 88, "RATE", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 104,
                   model->rate ? model->rate : "", FM_RENDER_VALUE);
    fm_render_text(ops, 68, 88, "DEPTH", FM_RENDER_LABEL);
    fm_render_text(ops, 68, 104,
                   model->depth ? model->depth : "", FM_RENDER_VALUE);
    fm_render_text(ops, 128, 88, "WAVE", FM_RENDER_LABEL);
    fm_render_text(ops, 128, 104,
                   model->waveform ? model->waveform : "", FM_RENDER_VALUE);
    fm_render_text(ops, 8, 144, "PHASE", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 160,
                   model->phase ? model->phase : "", FM_RENDER_VALUE);
    fm_render_text(ops, 68, 144, "MODE", FM_RENDER_LABEL);
    fm_render_text(ops, 68, 160,
                   model->mode ? model->mode : "", FM_RENDER_VALUE);
    fm_render_text(ops, 128, 144, "DELAY", FM_RENDER_LABEL);
    fm_render_text(ops, 128, 160,
                   model->delay ? model->delay : "", FM_RENDER_VALUE);
    fm_render_text(ops, 8, 204, "ALGO MODE  PRESET PHASE",
                   FM_RENDER_LABEL);
    fm_render_text(ops, 8, 220, "K1 RATE  K2 DEPTH  K3 WAVE  K4 DELAY",
                   FM_RENDER_LABEL);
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
    fm_render_text(ops, 8, 64, model->db ? model->db : "", FM_RENDER_VALUE);
    fm_render_text(ops, 88, 48, "DEFAULT", FM_RENDER_LABEL);
    fm_render_text(ops, 88, 64,
                   model->default_db ? model->default_db : "",
                   FM_RENDER_VALUE);
    fm_render_text(ops, 8, 104, "K1 MAIN dB", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 134, "ATTENUATION ONLY", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 222, "K1 MAIN dB  HOME EXIT", FM_RENDER_DIM);
    fm_render_end(ops);
}

static inline void fm_standard_render_stub(
    const FmStandardRenderOps *ops, const FmStubRenderModel *model)
{
    if (!ops || !model)
        return;
    fm_render_begin(ops);
    fm_standard_render_page_indicator(ops, model->page_number,
                                      model->page_count);
    fm_render_text(ops, 8, 10,
                   model->entry_name ? model->entry_name : "PAGE",
                   FM_RENDER_TITLE);
    fm_render_text(ops, 176, 10, "HOME EXIT", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 52, model->entry_name, FM_RENDER_HEADING);
    fm_render_text(ops, 8, 94, "INERT STUB FAMILY", FM_RENDER_LABEL);
    fm_render_text(ops, 8, 124, "PRESS ENTRY BUTTON TO CYCLE",
                   FM_RENDER_LABEL);
    fm_render_text(ops, 8, 158, "OCT / ARP REMAIN ACTIVE", FM_RENDER_DIM);
    fm_render_end(ops);
}

#endif
