/*
 * Private header for MonkSynthEngine internals.
 *
 * This exposes the struct definition and the internal constants so that
 * tests in cpp/tests/ can inspect and assert on the engine's state. It
 * is NOT part of the public DSP API — the plugin shell should continue
 * to use synth.h only.
 */

#ifndef MONK_SYNTH_INTERNAL_H
#define MONK_SYNTH_INTERNAL_H

#include "delay.h"
#include "synth.h"
#include "voice.h"

/* FM-1 port: a render chunk of MONK_MAX_BLOCK, and up to 4 unison voices (was
 * 10): ~12 KB a voice, and each one's grains cost CPU time. */
#define MONK_MAX_BUF MONK_MAX_BLOCK
#define MONK_MAX_NOTES 16
#define MONK_MAX_UNISON 4
#define MONK_UNISON_STAGGER 10 /* the vibrato phase offsets of the original's 10 voices */
#define MONK_DRONE_VOICES 2   /* bodhi: the drone's monks (root, and a fifth, fourth or octave) */

typedef struct {
    uint8_t note;
    float velocity;
} MonkHeldNote;

struct MonkSynthEngine {
    MonkVoice voices[MONK_MAX_UNISON];
    int unison_count;
    float unison_detune;       /* max detune spread in cents */
    float unison_voice_spread; /* voice character spread across unison (0-1) */
    float base_voice;          /* center voice value before spread */
    float last_base_hz;        /* last note frequency for live detune updates */

    MonkDelay delay;

    MonkHeldNote held[MONK_MAX_NOTES];
    uint32_t held_count;
    float cc_volume;
    float level;              /* output level 0-1 (GUI knob) */
    float current_voice_gain; /* smoothed unison gain */
    float target_voice_gain;
    float current_out_gain;   /* smoothed output gain (pitch compensation * volume * level) */
    float gain_coeff;         /* per-sample one-pole coefficient for the two gains above */

    float scratch_mono[MONK_MAX_BUF]; /* FM-1 port: the voices add into it; the delay writes the output */

    /* bodhi: the drone, monks that keep singing under the played one, through the same echo. Its own voices, vowel
     * and level; the played voice's head, breath and vibrato. Mixed before the echo, so the played voice's pitch
     * compensation is applied before the echo too (upstream applied it after, to the echoes as well) */
    MonkVoice drone[MONK_DRONE_VOICES];
    int drone_count;           /* voices singing: 0 (off, releasing), 1 or 2 */
    float drone_level;         /* 0-1 */
    float current_drone_gain;  /* smoothed: drone_level * the drone's pitch compensation */
    float current_lead_gain;   /* smoothed: the played voice's pitch compensation, before the echo */
    float drone_vowel;         /* D.VOWEL, before the breath moves it */
    float drone_sung_vowel;    /* the vowel last given to the drone's voices */
    float drone_lp_a;          /* the low-pass's coefficient, from D.VOWEL: ~500 Hz (closed) to ~2.5 kHz (open) */
    float drone_lp1, drone_lp2;   /* the low-pass's two poles */
    float drone_breath_phase;  /* 0-1, one breath in ~7 s: the vowel and the level rise and fall with it */
    float drone_breath_step;   /* phase per sample */
    float scratch_drone[MONK_MAX_BUF];
};

#endif
