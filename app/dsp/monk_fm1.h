/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 the bodhi authors */
/* Included first in each of MonkSynth's units (fm1.toml o2_include): the FM-1 port's switches. */
#pragma once

#define MONK_FASTMATH 1   /* fm1-base's fastmath.h: the FM-1 links no libm */
#define MONK_NO_MALLOC 1  /* no heap: the app keeps the engine (monk_synth_init) */

/* the shared tables, ~42 KB, in the device's pool region (plat.h PLAT_POOL) */
#ifdef PLAT_HOST
#define MONK_BIG
#else
#define MONK_BIG __attribute__((section(".pool")))
#endif
