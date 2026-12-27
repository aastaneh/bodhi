/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 the bodhi authors */
/* The audio output stage: soft knee, peak metering, master gain smoothing and
 * conversion to 24-bit stereo. Kept out of app.c's unity build so it is
 * compiled at -O2 (fm1.toml o2): this runs for every frame of every block. */
#include "fastmath.h"
#include <stdint.h>

static __attribute__((noinline)) float soft_knee_curve(float x)
{
    float a = fm_fabsf(x);
    a = 0.7f + 0.3f * fm_tanhf((a - 0.7f) * (1.0f / 0.3f));
    return x < 0.0f ? -a : a;
}
static inline __attribute__((always_inline)) float soft_knee(float x)
{
    return fm_fabsf(x) <= 0.7f ? x : soft_knee_curve(x);
}

float app_output_stage(int32_t *lr, const float *bl, const float *br, uint32_t n,
                       float gain, float *gain_now)
{
    float peak = 0.0f, g = *gain_now;
    for (uint32_t i = 0; i < n; i++) {
        float l = soft_knee(bl[i]), r = soft_knee(br[i]);
        float al = fm_fabsf(l), ar = fm_fabsf(r);
        float a = al > ar ? al : ar;
        if (a > peak)
            peak = a;
        g += (gain - g) * 0.004f;
        lr[2 * i] = (int32_t)(l * g);
        lr[2 * i + 1] = (int32_t)(r * g);
    }
    *gain_now = g;
    return peak;
}
