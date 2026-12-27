/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 the bodhi authors */
/* bodhi's ritual percussion: three instruments of a Tibetan monastery's ensemble, synthesized, and the gestures they
 * play, kept sparse so the monks stay in front. Separate -O2 unit (fm1.toml o2), in the audio path; app.c includes
 * ritual.h.
 *
 *   NGA       the large double-headed frame drum, struck with a curved stick: six membrane modes around ~70 Hz, a
 *             thump that drops in pitch, the stick's thock on the hide, and a gentle saturation that gives the boom
 *             harmonics (144, 216, 288 Hz...): from them the ear hears the low note on a speaker that can't play it.
 *             On the FM-1's own speaker (no headphones) the saturation is driven harder and the sub below ~120 Hz,
 *             which it can't play, is left out
 *   SILNYEN   the flatter cymbals, struck horizontally (the Nyingma and Kagyu schools'): a metallic shimmer of six
 *             inharmonic square waves high-passed (~3 kHz) and the plate's high modes, ringing ~3-4 s (the "tsing"), a
 *             sizzle of noise above ~4 kHz, the clash's hiss, and quietly, the plate's low modes. A soft stroke swells instead of crashing
 *   DRILBU    the hand bell: five bell partials, two of them a few hertz apart so it beats as it rings
 *
 * Each is a bank of two-pole resonators that a stroke excites: a stroke during a ring adds to it, as on the real
 * instrument, and nothing needs voices. The rhythm is not a step grid: the cymbals lead with single strokes, cadences
 * (a clash with the drum) and accelerating rolls that close a cycle, the drum follows, the bell marks a cycle's start
 * (after the monasteries' practice: Ellingson, The Mandala of Sound; the yang-yig's drum and cymbal marks). */

#include "fastmath.h"
#include "ritual.h"
#define RT_FS 44100.0f

typedef struct {
    float c1, c2, y1, y2, g;             /* y = c1 y1 - c2 y2 + g x */
} rt_mode_t;

static void rt_mode_set(rt_mode_t *m, float hz, float t60, float amp)
{
    float w = 6.2831853f * hz / RT_FS, r = fm_expf(-6.9078f / (t60 * RT_FS));
    m->c1 = 2.0f * r * fm_cosf(w);
    m->c2 = r * r;
    m->g = amp * fm_sinf(w);             /* an impulse of 1 rings at about amp */
    m->y1 = m->y2 = 0.0f;
}

static inline float rt_mode_tick(rt_mode_t *m, float x)
{
    float y = m->c1 * m->y1 - m->c2 * m->y2 + m->g * x;
    m->y2 = m->y1;
    m->y1 = y;
    return y;
}

/* the instruments' modes: frequency, ring time (T60, s), level */
#define NGA_M 6
static const float NGA_MODE[NGA_M][3] = {
    {72.0f, 1.3f, 1.0f}, {114.5f, 0.7f, 0.45f}, {154.1f, 0.45f, 0.3f},
    {165.6f, 0.4f, 0.25f}, {190.8f, 0.3f, 0.2f}, {210.2f, 0.22f, 0.15f},
};
#define SIL_M 12
static const float SIL_MODE[SIL_M][3] = {
    {523.0f, 3.2f, 0.55f}, {811.0f, 2.9f, 0.6f},  {1167.0f, 2.6f, 0.55f}, {1543.0f, 2.3f, 0.5f},
    {1987.0f, 2.0f, 0.45f}, {2462.0f, 1.8f, 0.4f}, {3011.0f, 1.6f, 0.35f}, {3593.0f, 1.4f, 0.3f},
    {4217.0f, 1.2f, 0.25f}, {4931.0f, 1.0f, 0.2f}, {5719.0f, 0.9f, 0.16f}, {6604.0f, 0.8f, 0.12f},
};
#define BELL_M 5
static const float BELL_MODE[BELL_M][3] = {
    {1180.0f, 4.0f, 0.6f}, {1183.5f, 4.0f, 0.5f}, {2734.0f, 2.6f, 0.35f}, {4990.0f, 1.5f, 0.2f}, {7790.0f, 0.9f, 0.1f},
};

static struct {
    rt_mode_t nga[NGA_M], sil[SIL_M], bell[BELL_M];
    /* the strokes' excitations, as they run out: a count of samples left and a level each */
    uint32_t nga_x, sil_x, bell_x;
    float nga_v, sil_v, bell_v, sil_soft;
    float thump_ph, thump_hz, thump_amp;     /* the drum's thump: a sine dropping to the fundamental */
    float hiss, hiss_hp;                     /* the cymbals' hiss, fast decaying, high-passed */
    float wash, wash_in, wash_att;           /* the cymbals' wash: its level, what the stroke put in, how fast it comes */
    float wash_hp, wash_lp;                  /* its band: ~4 to ~15 kHz */
    float metal, metal_ph[6], metal_hp1, metal_hp2, metal_x1;   /* the shimmer: its level, the squares, two high-passes */
    float slap;                              /* the drum stick's thock */
    float lp, slap_hp;                       /* the stick's noise, band-passed (~300 Hz to ~2 kHz) */
    float sub_lp;                            /* the speaker's drum: what's below ~120 Hz, taken out */
    uint32_t rng;
    uint8_t ready;
    uint8_t active;                      /* an instrument or excitation still has energy */
} rt;

static float rt_noise(void)              /* white, -1..1 */
{
    uint32_t x = rt.rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rt.rng = x;
    return (float)(int32_t)x * (1.0f / 2147483648.0f);
}

static void rt_init(void)
{
    uint32_t i;
    for (i = 0; i < NGA_M; i++)
        rt_mode_set(&rt.nga[i], NGA_MODE[i][0], NGA_MODE[i][1], NGA_MODE[i][2]);
    for (i = 0; i < SIL_M; i++) {        /* the plate's modes: the high ones ring (the "tsing"), the low ones only hint
                                          * (loud, they make a bell) */
        int hi = SIL_MODE[i][0] >= 3000.0f;
        rt_mode_set(&rt.sil[i], SIL_MODE[i][0], SIL_MODE[i][1] * (hi ? 2.4f : 0.35f), SIL_MODE[i][2] * (hi ? 0.9f : 0.15f));
    }
    for (i = 0; i < BELL_M; i++)
        rt_mode_set(&rt.bell[i], BELL_MODE[i][0], BELL_MODE[i][1], BELL_MODE[i][2]);
    rt.nga_x = rt.sil_x = rt.bell_x = 0;
    rt.thump_amp = rt.hiss = rt.slap = 0.0f;
    rt.rng = 0x9E3779B9u;
    rt.active = 0;
    rt.ready = 1;
}

/* the strokes (render): v 0..1 */
volatile uint32_t ui_hit_nga, ui_hit_sil, ui_hit_bell;   /* counts: the scene's rings and flashes */
volatile float ui_hit_v;
void rt_nga(float v)
{
    rt.nga_x = 132u;                     /* ~3 ms: a felt-padded stick's contact */
    rt.nga_v = v * (1.6f / 132.0f);      /* a push of about 1 in all (the low modes add the whole push up) */
    rt.thump_ph = 0.0f;
    rt.thump_hz = 72.0f * 1.5f;
    rt.thump_amp = v * 0.17f;
    rt.slap = v * 0.12f;
    rt.active = 1;
    ui_hit_v = v;
    ui_hit_nga++;
}
void rt_sil(float v, int soft)    /* soft: the plates brought together slowly, a swell */
{
    rt.sil_x = soft ? 1764u : 441u;      /* 40 ms or 10 ms of contact */
    rt.sil_v = soft ? v * (0.5f / 42.0f) : v * (1.0f / 21.0f);   /* noise: its sum grows as the square root of its length */
    rt.sil_soft = (float)soft;
    rt.hiss = soft ? v * 0.05f : v * 0.25f;
    rt.wash_in = soft ? v * 0.6f : v;
    rt.wash_att = soft ? 0.0004f : 0.5f;   /* soft: the wash swells over ~60 ms */
    rt.metal = soft ? v * 0.3f : v;
    rt.active = 1;
    ui_hit_v = v;
    ui_hit_sil++;
}
void rt_bell(float v)
{
    rt.bell_x = 22u;                     /* the clapper: half a millisecond */
    rt.bell_v = v * (1.0f / 22.0f);
    rt.active = 1;
    ui_hit_v = v;
    ui_hit_bell++;
}

/* n samples added to l and r at level (the PERC knob, squared, under MASTER) */
static void rt_render(float *l, float *r, uint32_t n, float level, int speaker)
{
    /* the drum's saturation: tanh(x * drive) / drive is x for small x and rounds the strokes' peaks off; then its
     * make-up gain */
    const float drive = speaker ? 12.0f : 1.6f, makeup = speaker ? 10.0f : 1.7f, thock = speaker ? 5.0f : 1.0f;
    uint32_t i, m;
    const float thump_drop = 0.9985f, thump_dec = 0.99975f, hiss_dec = 0.9992f, slap_dec = 0.995f;
    int nga_live = rt.nga_x != 0u || rt.thump_amp > 1e-4f || rt.slap > 1e-4f, sil_live = rt.sil_x != 0u,
        bell_live = rt.bell_x != 0u;
    if (!rt.active)
        return;
    for (m = 0; m < NGA_M; m++)
        if (rt.nga[m].y1 != 0.0f || rt.nga[m].y2 != 0.0f)
            nga_live = 1;
    for (m = 0; m < SIL_M; m++)
        if (rt.sil[m].y1 != 0.0f || rt.sil[m].y2 != 0.0f)
            sil_live = 1;
    for (m = 0; m < BELL_M; m++)
        if (rt.bell[m].y1 != 0.0f || rt.bell[m].y2 != 0.0f)
            bell_live = 1;
    for (i = 0; i < n; i++) {
        float xn = 0.0f, xs = 0.0f, xb = 0.0f, drum = 0.0f, cym = 0.0f, bell = 0.0f, nz;
        if (rt.nga_x) {                  /* the stick: a raised half-sine of noise into the membrane */
            rt.nga_x--;
            xn = rt.nga_v * (0.6f + 0.4f * rt_noise());
        }
        if (rt.sil_x) {
            rt.sil_x--;
            xs = rt.sil_v * rt_noise();
        }
        if (rt.bell_x) {
            rt.bell_x--;
            xb = rt.bell_v;
        }
        nz = rt_noise();
        if (nga_live) {
            for (m = 0; m < NGA_M; m++)
                drum += rt_mode_tick(&rt.nga[m], xn);
            if (rt.thump_amp > 1e-4f) {  /* the thump: it starts half again higher and settles in ~50 ms */
                rt.thump_hz = 72.0f + (rt.thump_hz - 72.0f) * thump_drop;
                rt.thump_ph += rt.thump_hz * (1.0f / RT_FS);
                if (rt.thump_ph >= 1.0f)
                    rt.thump_ph -= 1.0f;
                drum += fm_sin_turns(rt.thump_ph) * rt.thump_amp;
                rt.thump_amp *= thump_dec;
            }
            if (rt.slap > 1e-4f) {       /* the stick on the hide: a thock, noise in ~300 Hz to ~2 kHz */
                rt.lp += 0.25f * (nz - rt.lp);
                rt.slap_hp += 0.043f * (rt.lp - rt.slap_hp);
                drum += (rt.lp - rt.slap_hp) * rt.slap * thock;
                rt.slap *= slap_dec;
            }
            if (drum != 0.0f) {          /* harmonics for small speakers; on the speaker, no sub */
                drum = fm_tanhf(drum * drive) * (makeup / drive);
                if (speaker) {
                    rt.sub_lp += 0.017f * (drum - rt.sub_lp);
                    drum -= rt.sub_lp;
                }
            }
        }
        if (xs != 0.0f || sil_live) {
            for (m = 0; m < SIL_M; m++)
                cym += rt_mode_tick(&rt.sil[m], xs);
        }
        if (rt.wash_in > 1e-4f || rt.wash > 1e-4f) {   /* the wash: noise in a band, rising to the stroke, fading */
            float bp;
            rt.wash += (rt.wash_in - rt.wash) * rt.wash_att;
            rt.wash_in *= 0.99993f;      /* ~2.2 s to fade */
            rt.wash_lp += 0.88f * (nz - rt.wash_lp);       /* ~15 kHz low-pass */
            rt.wash_hp += 0.43f * (rt.wash_lp - rt.wash_hp);   /* minus ~4 kHz: the band */
            bp = rt.wash_lp - rt.wash_hp;
            cym += bp * rt.wash * 1.3f;
        }
        if (rt.metal > 1e-4f) {          /* the shimmer: six squares at a cymbal's inharmonic ratios, high-passed */
            static const float MHZ[6] = {328.5f, 487.0f, 591.4f, 836.3f, 864.0f, 1280.0f};   /* (TR-808's, x1.6) */
            float sq = 0.0f, h, hp2;
            for (m = 0; m < 6u; m++) {
                rt.metal_ph[m] += MHZ[m] * (1.0f / RT_FS);
                if (rt.metal_ph[m] >= 1.0f)
                    rt.metal_ph[m] -= 1.0f;
                sq += rt.metal_ph[m] < 0.5f ? 1.0f : -1.0f;
            }
            h = 0.65f * (rt.metal_hp1 + sq - rt.metal_x1);   /* two one-pole high-passes at ~3 kHz */
            rt.metal_x1 = sq;
            hp2 = 0.65f * (rt.metal_hp2 + h - rt.metal_hp1);
            rt.metal_hp1 = h;
            rt.metal_hp2 = hp2;
            cym += hp2 * rt.metal * 0.5f;
            rt.metal *= 0.999961f;       /* ~4 s: the shimmer hangs on after the wash */
        }
        if (rt.hiss > 1e-4f) {           /* the clash's hiss: noise high-passed (~3 kHz), fast decaying */
            rt.hiss_hp += 0.35f * (nz - rt.hiss_hp);
            cym += (nz - rt.hiss_hp) * rt.hiss;
            rt.hiss *= hiss_dec;
        }
        if (xb != 0.0f || bell_live) {
            for (m = 0; m < BELL_M; m++)
                bell += rt_mode_tick(&rt.bell[m], xb);
        }
        /* the ensemble: the drum in the middle, the cymbals a little right, the bell a little left. At full strength and
     * PERC 70 the drum is about as loud as a monk's note and the cymbals and the bell quieter; the patterns strike
     * softer than that */
        l[i] += level * (drum * 4.0f + cym * 2.3f + bell * 2.6f);
        r[i] += level * (drum * 4.0f + cym * 3.6f + bell * 1.6f);
    }
    /* (resonators that have rung out to nothing stop costing time: flushed to zero) */
    for (m = 0; m < SIL_M; m++)
        if (fm_fabsf(rt.sil[m].y1) < 1e-7f && fm_fabsf(rt.sil[m].y2) < 1e-7f)
            rt.sil[m].y1 = rt.sil[m].y2 = 0.0f;
    for (m = 0; m < BELL_M; m++)
        if (fm_fabsf(rt.bell[m].y1) < 1e-7f && fm_fabsf(rt.bell[m].y2) < 1e-7f)
            rt.bell[m].y1 = rt.bell[m].y2 = 0.0f;
    for (m = 0; m < NGA_M; m++)
        if (fm_fabsf(rt.nga[m].y1) < 1e-7f && fm_fabsf(rt.nga[m].y2) < 1e-7f)
            rt.nga[m].y1 = rt.nga[m].y2 = 0.0f;

    rt.active = 0;
    if (rt.nga_x || rt.sil_x || rt.bell_x || rt.thump_amp > 1e-4f || rt.slap > 1e-4f ||
        rt.hiss > 1e-4f || rt.wash_in > 1e-4f || rt.wash > 1e-4f || rt.metal > 1e-4f)
        rt.active = 1;
    for (m = 0; m < NGA_M && !rt.active; m++)
        if (rt.nga[m].y1 != 0.0f || rt.nga[m].y2 != 0.0f)
            rt.active = 1;
    for (m = 0; m < SIL_M && !rt.active; m++)
        if (rt.sil[m].y1 != 0.0f || rt.sil[m].y2 != 0.0f)
            rt.active = 1;
    for (m = 0; m < BELL_M && !rt.active; m++)
        if (rt.bell[m].y1 != 0.0f || rt.bell[m].y2 != 0.0f)
            rt.active = 1;
}

/* ------------------------------------------------------------------ the patterns --- */
/* A cycle is 16 beats. Each pattern says what falls on each beat; ROLL closes a cycle with an accelerating roll of the
 * cymbals (a bouncing ball: each stroke softer and sooner than the last) that lands on the next cycle's first beat, a
 * cadence: a clash with the drum. Stopping plays that cadence on the next beat, and nothing after it. */
#define NPATTERN 6
const char *const PATTERN_NAME[NPATTERN] = {"OFF", "CADENCE", "PULSE", "HEARTBEAT", "ROLLS", "BELL"};
enum { PT_OFF, PT_CADENCE, PT_PULSE, PT_HEART, PT_ROLLS, PT_BELL };

static struct {
    uint8_t run;                         /* playing */
    uint8_t stopping;                    /* the closing cadence is due on the next beat */
    uint32_t beat;                       /* in the cycle, 0..15 */
    float to_beat;                       /* samples to the next beat */
    float to_extra;                      /* samples to an extra stroke within the beat (< 0: none) */
    uint8_t extra;                       /* which: 1 the drum's second heartbeat, 2 a stroke of a roll */
    float extra_v;
    /* a roll: strokes left, the gap to the next, how it shrinks, the level */
    uint32_t roll_n;
    float roll_gap, roll_v;
    uint8_t started;                     /* it has played since power-on */
    uint8_t soft;                        /* the first cycle after power-on: it opens softly */
} sq;

static float rt_human(void) { return 1.0f + 0.1f * rt_noise(); }   /* a stroke's level, never quite the same */

void ritual_start(void)
{
    sq.run = 1;
    sq.stopping = 0;
    sq.beat = 0;
    sq.to_beat = 0.0f;                   /* the first beat now */
    if (!sq.started) {                   /* power-on: no clash out of nothing; the drone swells (~2 s), then the
                                          * ritual comes in softly */
        sq.started = 1;
        sq.soft = 1;
        sq.to_beat = 3.0f * RT_FS;
    }
    sq.to_extra = -1.0f;
    sq.roll_n = 0;
}

void ritual_stop(void)                /* a cadence on the next beat, then quiet */
{
    if (sq.run)
        sq.stopping = 1;
}

int ritual_run(void) { return sq.run; }
int ritual_stopping(void) { return sq.stopping; }

/* the strokes of one beat */
static void sq_beat(uint32_t pattern, float beat_len, float roll)
{
    uint32_t b = sq.beat;
    float h = rt_human();
    if (sq.stopping) {                   /* the closing cadence */
        rt_sil(0.9f * h, 0);
        rt_nga(0.9f * h);
        sq.run = sq.stopping = 0;
        sq.roll_n = 0;
        sq.to_extra = -1.0f;
        return;
    }
    if (b == 0u && sq.soft) {            /* the first cycle after power-on: a swell of the cymbals, the drum softly */
        sq.soft = 0;
        if (pattern == PT_BELL)
            rt_bell(0.35f * h);
        else
            rt_sil(0.35f * h, 1);
        rt_nga(0.35f * h);
        if (pattern == PT_HEART) {
            sq.to_extra = beat_len * 0.38f;
            sq.extra = 1;
            sq.extra_v = 0.25f * h;
        }
        return;
    }
    if (b == 0u && pattern != PT_BELL) { /* a cycle opens with a cadence */
        rt_sil((pattern == PT_HEART ? 0.45f : 0.8f) * h, pattern == PT_HEART);
        rt_nga(0.85f * h);
    }
    switch (pattern) {
    case PT_CADENCE:                     /* the sparest: the cadence, a drum stroke at half the cycle */
        if (b == 8u)
            rt_nga(0.55f * h);
        break;
    case PT_PULSE:                       /* the drum every second beat, a soft clash every eighth */
        if (b % 2u == 0u && b)
            rt_nga((b % 4u == 0u ? 0.7f : 0.45f) * h);
        if (b == 8u)
            rt_sil(0.5f * h, 1);
        break;
    case PT_HEART:                       /* the drum's double beat every four, the second softer and sooner */
        if (b % 4u == 0u) {
            if (b)
                rt_nga(0.75f * h);
            sq.to_extra = beat_len * 0.38f;
            sq.extra = 1;
            sq.extra_v = 0.4f * h;
        }
        break;
    case PT_ROLLS:                       /* the drum every four, and a roll closing every cycle */
        if (b % 4u == 0u && b)
            rt_nga(0.6f * h);
        if (roll < 0.35f)
            roll = 0.35f;
        break;
    case PT_BELL:                        /* the bell opens the cycle and rings again at its middle; the drum softly */
        if (b == 0u)
            rt_bell(0.8f * h);
        if (b == 8u)
            rt_bell(0.45f * h);
        if (b % 4u == 2u)
            rt_nga(0.4f * h);
        break;
    default: break;
    }
    /* a roll closing the cycle: from beat 12, ROLL of the cycles (and longer the higher ROLL is) */
    if (b == 12u && roll > 0.0f && (pattern == PT_ROLLS || (rt_noise() * 0.5f + 0.5f) < roll)) {
        sq.roll_n = 6u + (uint32_t)(roll * 10.0f);
        sq.roll_gap = beat_len * 0.55f;
        sq.roll_v = 0.75f;
        rt_sil(sq.roll_v * h, 0);
        sq.to_extra = sq.roll_gap;
        sq.extra = 2;
    }
}

/* the sequencer over n samples (render), then the instruments */
void ritual_render(float *l, float *r, uint32_t n, uint32_t pattern, float bpm, float roll, float level, int speaker)
{
    float beat_len = 60.0f / bpm * RT_FS, left = (float)n;
    if (!rt.ready)
        rt_init();
    if (pattern >= NPATTERN || pattern == PT_OFF)
        sq.run = sq.stopping = 0;
    while (sq.run && left > 0.0f) {      /* the strokes that fall in this block (to the block: ~6 ms) */
        float step = left;
        if (sq.to_beat < step)
            step = sq.to_beat;
        if (sq.to_extra >= 0.0f && sq.to_extra < step)
            step = sq.to_extra;
        sq.to_beat -= step;
        if (sq.to_extra >= 0.0f)
            sq.to_extra -= step;
        left -= step;
        if (sq.to_extra >= 0.0f && sq.to_extra <= 0.0f) {
            sq.to_extra = -1.0f;
            if (sq.extra == 1u) {
                rt_nga(sq.extra_v);
            } else if (sq.extra == 2u && sq.roll_n) {   /* the roll's next stroke: softer, and the gap shorter */
                sq.roll_n--;
                sq.roll_gap *= 0.8f;
                sq.roll_v *= 0.88f;
                if (sq.roll_n && sq.roll_gap > 0.04f * RT_FS) {   /* (it lands before the next cycle: <= 2.75 beats) */
                    rt_sil(sq.roll_v * rt_human(), 0);
                    sq.to_extra = sq.roll_gap;
                } else {
                    sq.roll_n = 0;
                }
            }
        }
        if (sq.to_beat <= 0.0f) {
            sq_beat(pattern, beat_len, roll);
            sq.beat = (sq.beat + 1u) % 16u;
            sq.to_beat += beat_len * (1.0f + 0.015f * rt_noise());   /* the ensemble breathes: never metronomic */
        }
    }
    rt_render(l, r, n, level, speaker);
}
