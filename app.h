/* SPDX-License-Identifier: MPL-2.0 */
#pragma once

#include <stdint.h>
#include "plat.h"

#define APP_NAME "NRDLR"
#define APP_SPLASH_RGB RGB(90, 160, 220)
#define APP_SPLASH
#define APP_BLOCK 256u
#define APP_CANVAS_PX (240u * 240u)
#define APP_HOST_EXPECT
#define APP_HOST_CMD
#define APP_TOUCH
#define APP_REDRAW

enum {
    OBJ_PANEL,
    OBJ_PATCH_0,
    OBJ_PATCH_N = OBJ_PATCH_0 + 11u,
    OBJ_NOBJ
};
#define APP_STORE_MAP {0xDC000u, 0x97000u, 0x99000u, 0x9B000u, 0x9D000u, \
                       0x9F000u, 0xA1000u, 0xA3000u, 0xA5000u, \
                       0xA7000u, 0xA9000u, 0xAB000u}

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_redraw(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
int app_expect(const char *what, int *got);
