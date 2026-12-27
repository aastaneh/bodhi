#ifndef MONK_VOICE_H
#define MONK_VOICE_H

#include <stdbool.h>
#include <stdint.h>

/* FM-1 port: sized for the FM-1's 44.1 kHz (and up to 48 kHz) instead of 192 kHz, so that a voice fits the
 * FM-1's RAM. The overlap buffer must hold a render block plus a grain: MONK_MAX_BLOCK + MONK_MAX_GRAIN fits
 * with room to spare. Its size is a power of two, so its index wraps with a mask. */
#define MONK_OVERLAP_BUF_SIZE 2048u
#define MONK_OVERLAP_MASK (MONK_OVERLAP_BUF_SIZE - 1u)
#define MONK_MAX_BLOCK 512u /* the most samples one monk_voice_process call takes */
#define MONK_NUM_FORMANTS 3
#define MONK_SPLINE_TBL_SIZE 1280
#define MONK_SINE_TBL_SIZE 1024
#define MONK_MAX_GRAIN 960 /* 48000 * 0.02: the grain is clamped to this above 48 kHz */

/* Sample rates outside this range fall back to 44.1 kHz. Zero or NaN would
 * make the vibrato phase advance by inf and spin forever. The comparison is
 * written so NaN fails it. FM-1 port: at most 48 kHz (the tables' size). */
#define MONK_MIN_SAMPLE_RATE 8000.0f
#define MONK_MAX_SAMPLE_RATE 48000.0f
static inline float monk_sanitize_sample_rate(float sr) {
    return (sr >= MONK_MIN_SAMPLE_RATE && sr <= MONK_MAX_SAMPLE_RATE) ? sr : 44100.0f;
}

/* FM-1 port: the tables every voice reads, built once for the sample rate and shared by all of them (they were
 * a copy in each voice: 10 x 133 KB at 192 kHz). */
typedef struct {
    float sample_rate; /* the rate they were built for, 0 = not yet */
    uint32_t grain_len;
    float sine_tbl[MONK_SINE_TBL_SIZE];
    float formant_tbl[MONK_NUM_FORMANTS][MONK_SPLINE_TBL_SIZE];
    float cos_window[MONK_MAX_GRAIN];
    float exp_decay[MONK_MAX_GRAIN * 4];
    float aspiration[MONK_MAX_GRAIN];
} MonkTables;
extern MonkTables monk_tables;
/* where a build puts the big buffers (the FM-1's: its pool region, dsp/monk_fm1.h) */
#ifndef MONK_BIG
#define MONK_BIG
#endif

typedef struct {
    float sample_rate;

    bool active;
    float current_pitch; /* MIDI note space */
    float target_pitch;
    float pitch_bend_offset; /* semitones, clamped to [-12, 12] */

    float glide_param;
    float glide_rate; /* FM-1 port: 12 / ((glide_param + 0.01) * sample_rate), cached from the setter */
    float min_glide; /* minimum glide for XY pad smoothing, independent of knob */

    /* Linear ramp state (matches original Delay Lama's 10-tick ramp) */
    float pitch_step;       /* semitones per tick */
    int pitch_ramp_ticks;   /* ticks remaining */
    float vowel_step;       /* vowel units per tick */
    int vowel_ramp_ticks;   /* ticks remaining */
    int ramp_counter;       /* samples until next tick */
    int ramp_period;        /* samples between ticks (sampleRate * 0.01) */

    float vibrato_phase;
    float vibrato_depth;
    float vibrato_rate; /* 0-1 normalized, scales LFO speed */
    float random_jitter;
    uint32_t jitter_counter;
    uint32_t jitter_period;
    float sr_per_vib_tbl;
    float vib_tbl_inv;    /* FM-1 port: 1 / sr_per_vib_tbl, cached when the sample rate changes */
    float vib_rate_scale; /* FM-1 port: 4^(vibrato_rate * 2 - 1), kept from the setter (was a powf a sample) */
    int32_t period_idx;   /* FM-1 port: grain_period()'s last table index and its period (was a powf a sample) */
    float period_cached;
    uint32_t rng_state;

    float overlap_buf[MONK_OVERLAP_BUF_SIZE];
    uint32_t overlap_write_pos;
    uint32_t overlap_read_pos;
    uint32_t overlap_offset;
    uint32_t overlap_pending; /* samples from overlap_read_pos still holding a grain tail */

    float grain[MONK_MAX_GRAIN];
    /* FM-1 port: what the grain in grain[] was built from. A grain depends on
     * these alone (not on the pitch), so it is rebuilt only when one changes
     * (upstream rebuilt it at every trigger: 882 samples x 3 formants, 500+
     * times a second at high notes, which overran the FM-1's audio deadline) */
    float grain_vowel, grain_voice, grain_asp;
    float current_vowel;
    float target_vowel;
    float current_voice;
    float aspiration_amp;
    bool grain_dirty;

    /* ADSR envelope */
    enum { ENV_IDLE, ENV_ATTACK, ENV_DECAY, ENV_SUSTAIN, ENV_RELEASE } env_stage;
    float env_level;   /* current envelope value 0-1 */
    float env_attack;  /* attack time in seconds (0 = instant) */
    float env_decay;   /* decay time in seconds (0 = instant) */
    float env_sustain; /* sustain level 0-1 (1 = full) */
    float env_release; /* release time in seconds (0 = instant) */
    /* FM-1 port: the envelope's per-sample steps, cached from the setters and the sample rate */
    float env_attack_rate;
    float env_decay_step;
    float env_release_rate;
} MonkVoice;

void monk_voice_init(MonkVoice *v, float sample_rate);
void monk_voice_set_sample_rate(MonkVoice *v, float sample_rate);
void monk_voice_reset(MonkVoice *v);
void monk_voice_note_on(MonkVoice *v, float pitch_hz, float velocity);
void monk_voice_note_off(MonkVoice *v);
bool monk_voice_is_active(const MonkVoice *v);
void monk_voice_set_pitch_direct(MonkVoice *v, float hz);
void monk_voice_set_pitch_target(MonkVoice *v, float hz);
void monk_voice_set_vowel(MonkVoice *v, float vowel);
void monk_voice_set_voice(MonkVoice *v, float voice);
void monk_voice_set_glide(MonkVoice *v, float glide);
void monk_voice_set_vibrato(MonkVoice *v, float depth);
void monk_voice_set_vibrato_rate(MonkVoice *v, float rate);
void monk_voice_set_pitch_bend(MonkVoice *v, float semitones);
void monk_voice_set_aspiration(MonkVoice *v, float amp);
void monk_voice_set_attack(MonkVoice *v, float seconds);
void monk_voice_set_decay(MonkVoice *v, float seconds);
void monk_voice_set_sustain(MonkVoice *v, float level);
void monk_voice_set_release(MonkVoice *v, float seconds);
float monk_voice_amplitude(const MonkVoice *v);
/* FM-1 port: n <= MONK_MAX_BLOCK, and it adds to output instead of overwriting it */
void monk_voice_process(MonkVoice *v, float *output, uint32_t n);

float monk_note_to_hz(float note);
float monk_hz_to_note(float hz);
float monk_midi_note_to_freq(uint8_t note);

#endif
