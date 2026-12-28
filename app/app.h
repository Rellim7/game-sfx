/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Patrick Kellogg (aikellogg.com). Built on fm1-base by Charles Vestal (MPL-2.0). */
/* GAME SFX: sound effects for video games, designed on the M-VAVE FM-1. This header is the app's half of the contract
 * with the platform (device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "GAME SFX"
#define APP_SPLASH_RGB RGB(0, 230, 255)
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#define APP_TOUCH                        /* velocity from the keys (lib/touch.h): a soft tap, a quieter hit */
#define APP_REDRAW                       /* the mirror lost a part: the whole screen again */
void app_redraw(void);

/* the store: settings, the panel's calibration (the platform's), the cue pass, the pattern, the user sounds by eights */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_CUE, OBJ_PAT, OBJ_USER0, OBJ_USER1, OBJ_USER2, OBJ_USER3, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xD8000u, 0xD6000u, 0xD4000u, 0xD2000u, 0xD0000u, 0xCE000u}

#define APP_FILE_OBJS {{OBJ_SETTINGS, PLAT_FK_SETTINGS, PLAT_FF_READ | PLAT_FF_WRITE, "settings"}, \
                       {OBJ_CUE, PLAT_FK_PATTERN, PLAT_FF_READ | PLAT_FF_WRITE, "cue"}, \
                       {OBJ_PAT, PLAT_FK_PATTERN, PLAT_FF_READ | PLAT_FF_WRITE, "pattern"}, \
                       {OBJ_USER0, PLAT_FK_PRESET, PLAT_FF_READ | PLAT_FF_WRITE, "user a1-8"}, \
                       {OBJ_USER1, PLAT_FK_PRESET, PLAT_FF_READ | PLAT_FF_WRITE, "user a9-16"}, \
                       {OBJ_USER2, PLAT_FK_PRESET, PLAT_FF_READ | PLAT_FF_WRITE, "user b1-8"}, \
                       {OBJ_USER3, PLAT_FK_PRESET, PLAT_FF_READ | PLAT_FF_WRITE, "user b9-16"}}
int app_file_busy(void);
void app_file_changed(uint32_t obj);

#define APP_SYSEX                        /* the studio's frames (link.h) */
int app_sysex(const uint8_t *p, uint32_t n);

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
#define APP_WEB                          /* web.c: the interactive guide reads the app's state */
