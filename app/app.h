/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 the bodhi authors */
/* bodhi: a chanting-monk voice for the M-VAVE FM-1, on fm1-base. This header is the app's half of the contract with
 * the platform (fm1-base device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "BODHI"
#define APP_SPLASH_RGB RGB(230, 140, 40)   /* saffron */
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz (<= MONK_MAX_BLOCK) */
#define APP_TOUCH                        /* velocity and pressure from the keys (lib/touch.h): pressure opens the vowel */

/* the store: the app's settings and the panel calibration (the platform's), and their flash offsets */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u}

/* the objects a computer may keep as files (fm1.toml companion = true): object, kind, what it may do, the file's name.
 * Never OBJ_PANEL (the unit's own) */
#define APP_FILE_OBJS {{OBJ_SETTINGS, PLAT_FK_SETTINGS, PLAT_FF_READ | PLAT_FF_WRITE, "settings"}}
int app_file_busy(void);                 /* 1: no file written now (playing) */
void app_file_changed(uint32_t obj);     /* the computer wrote obj: load it again */

/* the contract: the platform calls these */
void app_init(void);                     /* boot: the engine, then the saved settings (or defaults) */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);   /* audio interrupt: n stereo frames, 24-bit */
void app_panic(void);                    /* silence now (before an update rewrites the flash) */
void app_ui_init(void);                  /* the first screen, after the splash */
void app_frame(void);                    /* the UI: input and a redraw, about 60 times a second */
void app_input_only(void);               /* between frames: input only */
void app_say(const char *a, const char *b);   /* a short message on the screen and to a screen reader */

#define APP_SPLASH                       /* the boot screen: बोधि, BODHI, a lotus on water (splash_img.h) */
void app_splash(void);

/* the host simulator's checks (host/plat_host.c "expect") */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
