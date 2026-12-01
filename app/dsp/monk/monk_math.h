/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Jonathan Taylor (MonkSynth); FM-1 port changes (c) 2026 the bodhi authors */
/* The maths MonkSynth's DSP uses. The FM-1 links no libm and its FPU is single precision only, so with
 * MONK_FASTMATH (bodhi's firmware, simulator and emulator builds) the calls go to fm1-base's fastmath.h; without
 * it (the desktop unit tests) they are libm's. */
#ifndef MONK_MATH_H
#define MONK_MATH_H

#ifdef MONK_FASTMATH
#include "fastmath.h"
#define monk_sinf fm_sinf
#define monk_cosf fm_cosf
#define monk_expf fm_expf
#define monk_powf fm_powf
#define monk_exp2f fm_exp2f
#define monk_log2f fm_log2f
#define monk_sqrtf fm_sqrtf
#define monk_fmaxf fm_maxf
#define monk_floorf fm_floorf
#else
#include <math.h>
#define monk_sinf sinf
#define monk_cosf cosf
#define monk_expf expf
#define monk_powf powf
#define monk_exp2f exp2f
#define monk_log2f log2f
#define monk_sqrtf sqrtf
#define monk_fmaxf fmaxf
#define monk_floorf floorf
#endif

/* x mod m for m > 0, x finite (fmodf without libm) */
static inline float monk_fmodf(float x, float m) { return x - m * monk_floorf(x / m); }

#endif
