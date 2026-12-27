/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 the bodhi authors */
/* bodhi's ritual percussion (ritual.c, a separate -O2 unit since the percussion is in the audio path).
 * The instrument voices, their patterns, and the hit counters the screen reads. */
#pragma once
#include <stdint.h>

extern const char *const PATTERN_NAME[];

/* the scene's rings and flashes: counts and the last stroke's level */
extern volatile uint32_t ui_hit_nga, ui_hit_sil, ui_hit_bell;
extern volatile float ui_hit_v;

/* the sequencer (render) */
void ritual_start(void);
void ritual_stop(void);
int ritual_run(void);
int ritual_stopping(void);
void ritual_render(float *l, float *r, uint32_t n, uint32_t pattern, float bpm, float roll, float level, int speaker);

/* the instruments, also played directly from MIDI channel 10 */
void rt_nga(float v);
void rt_sil(float v, int soft);
void rt_bell(float v);
