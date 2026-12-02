/*
 * Top-level synth API — glues together the voice(s) and delay, manages the
 * monophonic note stack, routes MIDI CCs to parameters, and handles
 * gain staging. This is the only file external code needs to call.
 *
 * Unison mode runs multiple detuned copies of the voice on the same note,
 * creating a thicker choir-like sound. Count=1 is a single voice.
 */

#include "synth_internal.h"

#include "monk_math.h"
#ifndef MONK_NO_MALLOC
#include <stdlib.h>
#endif
#include <string.h>

#define MAX_BUF MONK_MAX_BUF
#define MAX_NOTES MONK_MAX_NOTES
#define MAX_UNISON MONK_MAX_UNISON

/* Remove a note from the held-note stack, compacting in place. */
static void remove_note(MonkSynthEngine *s, uint8_t note) {
    uint32_t j = 0;
    for (uint32_t i = 0; i < s->held_count; i++) {
        if (s->held[i].note != note)
            s->held[j++] = s->held[i];
    }
    s->held_count = j;
}

/* Apply a function to all active unison voices. */
#define FOR_VOICES(s, call)                                                                        \
    for (int _i = 0; _i < (s)->unison_count; _i++)                                                 \
    call(&(s)->voices[_i])

/* ---- Lifecycle ---- */

/* One-pole coefficient for a ~5 ms gain smoothing time constant. Per-sample
 * smoothing keeps the ramp length independent of how the caller chunks its
 * blocks (the VST3 shell renders between MIDI events, so chunks can be
 * a single sample long). */
static float gain_smoothing_coeff(float sample_rate) {
    if (sample_rate <= 0.0f)
        return 1.0f;
    return 1.0f - monk_expf(-1.0f / (0.005f * sample_rate));
}

#ifndef MONK_NO_MALLOC
MonkSynthEngine *monk_synth_new(float sample_rate) {
    MonkSynthEngine *s = calloc(1, sizeof(MonkSynthEngine));
    if (s)
        monk_synth_init(s, sample_rate);
    return s;
}

void monk_synth_free(MonkSynthEngine *s) { free(s); }
#endif

void monk_synth_init(MonkSynthEngine *s, float sample_rate) {
    sample_rate = monk_sanitize_sample_rate(sample_rate);
    memset(s, 0, sizeof(*s));

    s->unison_count = 1;
    s->unison_detune = 0.0f;
    s->current_voice_gain = 1.0f;
    s->target_voice_gain = 1.0f;
    s->current_out_gain = -1.0f; /* unset: first process() call snaps to target */
    s->gain_coeff = gain_smoothing_coeff(sample_rate);

    for (int i = 0; i < MAX_UNISON; i++) {
        monk_voice_init(&s->voices[i], sample_rate);
        /* Stagger vibrato phase and RNG seed so unison voices don't move
         * in lockstep — each one sounds like an independent singer. */
        s->voices[i].vibrato_phase = (float)(MONK_SINE_TBL_SIZE * i) / MONK_UNISON_STAGGER;
        s->voices[i].rng_state = 12345 + i * 7919;
    }

    for (int i = 0; i < MONK_DRONE_VOICES; i++) {   /* bodhi: the drone, slow to come and go */
        MonkVoice *d = &s->drone[i];
        monk_voice_init(d, sample_rate);
        d->vibrato_phase = (float)(MONK_SINE_TBL_SIZE * (MAX_UNISON + i)) / MONK_UNISON_STAGGER;
        d->rng_state = 12345 + (MAX_UNISON + i) * 7919;
        monk_voice_set_attack(d, 2.0f);
        monk_voice_set_release(d, 3.0f);
        monk_voice_set_glide(d, 0.6f);
        /* its own vibrato, not the played voice's: slow and shallow. The voice's vibrato is (depth + 0.2)
         * semitones at any depth, ~20 cents at 4-7 Hz: under a low drone that flutter sounds like an engine. A
         * depth below 0 (set here, past the setter's clamp) makes it ~5 and ~8 cents, at the slowest rate */
        monk_voice_set_vibrato_rate(d, 0.0f);
        d->vibrato_depth = i ? -0.12f : -0.15f;
    }
    s->drone_breath_step = 1.0f / (7.0f * sample_rate);
    monk_synth_set_drone_vowel(s, 0.2f);
    s->current_lead_gain = -1.0f;   /* unset: the first process() call snaps to it */

    monk_delay_init(&s->delay, sample_rate);
    s->cc_volume = 0.1f;
    s->level = 1.0f;

    /* Rabten preset defaults */
    monk_synth_set_glide(s, 0.5f);
    monk_synth_set_vowel(s, 0.5f);
    monk_synth_set_voice(s, 0.5f);
    monk_delay_set_mix(&s->delay, 0.8f);
}

void monk_synth_set_sample_rate(MonkSynthEngine *s, float sample_rate) {
    if (!s)
        return;
    sample_rate = monk_sanitize_sample_rate(sample_rate);
    s->gain_coeff = gain_smoothing_coeff(sample_rate);
    for (int i = 0; i < MAX_UNISON; i++)
        monk_voice_set_sample_rate(&s->voices[i], sample_rate);
    for (int i = 0; i < MONK_DRONE_VOICES; i++)
        monk_voice_set_sample_rate(&s->drone[i], sample_rate);
    s->drone_breath_step = 1.0f / (7.0f * sample_rate);
    monk_synth_set_drone_vowel(s, s->drone_vowel);
    monk_delay_set_sample_rate(&s->delay, sample_rate);
}

void monk_synth_reset(MonkSynthEngine *s) {
    if (!s)
        return;
    for (int i = 0; i < MAX_UNISON; i++)
        monk_voice_reset(&s->voices[i]);
    for (int i = 0; i < MONK_DRONE_VOICES; i++)
        monk_voice_reset(&s->drone[i]);
    s->drone_count = 0;
    s->current_drone_gain = 0.0f;
    s->drone_lp1 = s->drone_lp2 = 0.0f;
    s->current_lead_gain = -1.0f;
    monk_delay_reset(&s->delay);
    s->held_count = 0;
    s->cc_volume = 0.1f;
    /* Re-arm the gain smoothers too, so a non-finite value can't persist
     * across a reset (the -1 sentinel makes the next process() snap). */
    s->current_voice_gain = s->target_voice_gain;
    s->current_out_gain = -1.0f;
}

/* ---- Helpers ---- */

/* NaN-safe: NaN fails both comparisons and maps to 0. */
static float clamp01(float v) { return v > 0.0f ? (v < 1.0f ? v : 1.0f) : 0.0f; }

/* Apply voice character spread across unison voices. Each voice gets a
 * symmetric offset from the base voice value, clamped to 0-1. */
static void apply_voice_spread(MonkSynthEngine *s) {
    int n = s->unison_count;
    for (int i = 0; i < n; i++) {
        float offset = 0.0f;
        if (n > 1)
            offset = s->unison_voice_spread * ((float)i / (float)(n - 1) * 2.0f - 1.0f);
        monk_voice_set_voice(&s->voices[i], clamp01(s->base_voice + offset));
    }
}

/* ---- Note control ---- */

/* Compute frequency for a single unison voice with detune spread. */
static float detuned_hz(float base_hz, float detune_cents, int voice_idx, int voice_count) {
    if (voice_count <= 1)
        return base_hz;
    float offset = detune_cents * ((float)voice_idx / (float)(voice_count - 1) * 2.0f - 1.0f);
    return base_hz * monk_exp2f(offset / 1200.0f);
}

/* Apply detuning spread across unison voices. Voice 0 is centered,
 * others spread symmetrically in cents: -detune ... 0 ... +detune */
static void apply_unison_detune(MonkSynthEngine *s, float base_hz) {
    s->last_base_hz = base_hz;
    int n = s->unison_count;
    for (int i = 0; i < n; i++) {
        float hz = detuned_hz(base_hz, s->unison_detune, i, n);
        monk_voice_note_on(&s->voices[i], hz, 1.0f);
    }
}

/* Monophonic note stack: last-note priority. When multiple keys are held,
 * the most recent note sounds. Releasing it falls back to the previous. */
void monk_synth_note_on(MonkSynthEngine *s, uint8_t note, float velocity) {
    if (!s)
        return;
    /* Clear XY pad smoothing — MIDI uses the portamento knob only */
    for (int i = 0; i < MAX_UNISON; i++)
        s->voices[i].min_glide = 0.0f;
    remove_note(s, note);
    if (s->held_count < MAX_NOTES) {
        s->held[s->held_count].note = note;
        s->held[s->held_count].velocity = velocity;
        s->held_count++;
    }
    apply_unison_detune(s, monk_midi_note_to_freq(note));
}

void monk_synth_note_off(MonkSynthEngine *s, uint8_t note) {
    if (!s)
        return;
    remove_note(s, note);
    if (s->held_count > 0) {
        uint8_t top = s->held[s->held_count - 1].note;
        apply_unison_detune(s, monk_midi_note_to_freq(top));
    } else {
        for (int i = 0; i < MAX_UNISON; i++)
            monk_voice_note_off(&s->voices[i]);
    }
}

/* Direct pitch control for the XY pad. Only sets the target pitch —
 * min_glide ensures smooth slewing independent of the portamento knob,
 * providing smooth slewing for mouse/touch input. */
#define XY_PAD_GLIDE 0.035f
void monk_synth_set_pitch_hz(MonkSynthEngine *s, float hz) {
    if (!s)
        return;
    s->last_base_hz = hz;
    if (!monk_voice_is_active(&s->voices[0]))
        apply_unison_detune(s, hz);
    int n = s->unison_count;
    for (int i = 0; i < n; i++) {
        s->voices[i].min_glide = XY_PAD_GLIDE;
        monk_voice_set_pitch_target(&s->voices[i], detuned_hz(hz, s->unison_detune, i, n));
    }
}

/* Restore pitch to the top of the MIDI note stack without retriggering
 * the envelope. Used when the XY pad releases while MIDI keys are held,
 * so the voice slides back to the held note naturally. */
void monk_synth_restore_note_stack(MonkSynthEngine *s) {
    if (!s || s->held_count == 0)
        return;
    uint8_t top = s->held[s->held_count - 1].note;
    float hz = monk_midi_note_to_freq(top);
    s->last_base_hz = hz;
    int n = s->unison_count;
    for (int i = 0; i < n; i++) {
        s->voices[i].min_glide = 0.0f;
        monk_voice_set_pitch_target(&s->voices[i], detuned_hz(hz, s->unison_detune, i, n));
    }
}

/* ---- Parameters ---- */

void monk_synth_set_vowel(MonkSynthEngine *s, float v) {
    if (!s)
        return;
    for (int i = 0; i < MAX_UNISON; i++)
        monk_voice_set_vowel(&s->voices[i], v);
}
void monk_synth_set_voice(MonkSynthEngine *s, float v) {
    if (!s)
        return;
    s->base_voice = v;
    apply_voice_spread(s);
    for (int i = 0; i < MONK_DRONE_VOICES; i++)   /* bodhi: the drone's head is the played voice's */
        monk_voice_set_voice(&s->drone[i], clamp01(v));
}
void monk_synth_set_glide(MonkSynthEngine *s, float v) {
    if (!s)
        return;
    for (int i = 0; i < MAX_UNISON; i++)
        monk_voice_set_glide(&s->voices[i], v);
}
void monk_synth_set_vibrato(MonkSynthEngine *s, float v) {
    if (!s)
        return;
    for (int i = 0; i < MAX_UNISON; i++)
        monk_voice_set_vibrato(&s->voices[i], v);
}
void monk_synth_set_vibrato_rate(MonkSynthEngine *s, float v) {
    if (!s)
        return;
    for (int i = 0; i < MAX_UNISON; i++)
        monk_voice_set_vibrato_rate(&s->voices[i], v);
}
void monk_synth_set_pitch_bend(MonkSynthEngine *s, float semitones) {
    if (!s)
        return;
    for (int i = 0; i < MAX_UNISON; i++)
        monk_voice_set_pitch_bend(&s->voices[i], semitones);
}
void monk_synth_set_aspiration(MonkSynthEngine *s, float v) {
    if (!s)
        return;
    for (int i = 0; i < MAX_UNISON; i++)
        monk_voice_set_aspiration(&s->voices[i], v);
    for (int i = 0; i < MONK_DRONE_VOICES; i++)
        monk_voice_set_aspiration(&s->drone[i], v);
}
void monk_synth_set_attack(MonkSynthEngine *s, float v) {
    if (!s)
        return;
    for (int i = 0; i < MAX_UNISON; i++)
        monk_voice_set_attack(&s->voices[i], v);
}
void monk_synth_set_decay(MonkSynthEngine *s, float v) {
    if (!s)
        return;
    for (int i = 0; i < MAX_UNISON; i++)
        monk_voice_set_decay(&s->voices[i], v);
}
void monk_synth_set_sustain(MonkSynthEngine *s, float v) {
    if (!s)
        return;
    for (int i = 0; i < MAX_UNISON; i++)
        monk_voice_set_sustain(&s->voices[i], v);
}
void monk_synth_set_release(MonkSynthEngine *s, float v) {
    if (!s)
        return;
    for (int i = 0; i < MAX_UNISON; i++)
        monk_voice_set_release(&s->voices[i], v);
}

void monk_synth_set_unison(MonkSynthEngine *s, int count) {
    if (!s)
        return;
    if (count < 1)
        count = 1;
    if (count > MAX_UNISON)
        count = MAX_UNISON;

    int old_count = s->unison_count;
    s->unison_count = count;
    s->target_voice_gain = 1.0f / monk_sqrtf((float)count);

    if (old_count == count)
        return;

    /* If a note is sounding, adjust voices live */
    if (!monk_voice_is_active(&s->voices[0]))
        return;

    float base_hz = s->last_base_hz;

    /* Fade out excess voices — force into ENV_RELEASE directly so the
     * anti-click minimum (~3ms) applies even with default envelope. */
    for (int i = count; i < old_count; i++)
        s->voices[i].env_stage = ENV_RELEASE;

    /* Re-pitch existing voices to the new spread */
    for (int i = 0; i < count && i < old_count; i++)
        monk_voice_set_pitch_direct(&s->voices[i], detuned_hz(base_hz, s->unison_detune, i, count));

    /* Start new voices */
    for (int i = old_count; i < count; i++)
        monk_voice_note_on(&s->voices[i], detuned_hz(base_hz, s->unison_detune, i, count), 1.0f);

    apply_voice_spread(s);
}

void monk_synth_set_unison_detune(MonkSynthEngine *s, float cents) {
    if (!s)
        return;
    s->unison_detune = cents;

    /* Apply immediately if voices are sounding */
    if (monk_voice_is_active(&s->voices[0]) && s->unison_count > 1) {
        int n = s->unison_count;
        float base_hz = s->last_base_hz;
        for (int i = 0; i < n; i++)
            monk_voice_set_pitch_direct(&s->voices[i], detuned_hz(base_hz, cents, i, n));
    }
}

void monk_synth_set_unison_voice_spread(MonkSynthEngine *s, float spread) {
    if (!s)
        return;
    s->unison_voice_spread = spread;
    apply_voice_spread(s);
}

void monk_synth_set_delay_mix(MonkSynthEngine *s, float v) {
    if (s)
        monk_delay_set_mix(&s->delay, v);
}
void monk_synth_set_delay_rate(MonkSynthEngine *s, float v) {
    if (s)
        monk_delay_set_rate(&s->delay, v);
}
void monk_synth_set_volume(MonkSynthEngine *s, float v) {
    if (s)
        s->cc_volume = clamp01(v);
}
void monk_synth_set_level(MonkSynthEngine *s, float v) {
    if (s)
        s->level = clamp01(v);
}

/* ---- MIDI routing ---- */

/* Standard CC mapping for vocal synthesis parameters.
 * All values are 0.0–1.0 normalized (host/framework does the scaling). */
void monk_synth_midi_cc(MonkSynthEngine *s, uint8_t cc, float value) {
    if (!s)
        return;
    switch (cc) {
    case 1:
        monk_synth_set_vibrato(s, value);
        break;
    case 5:
        monk_synth_set_glide(s, value);
        break;
    case 7:
        s->cc_volume = value * 127.0f * 0.001f;
        break;
    case 12:
        monk_delay_set_mix(&s->delay, value);
        break;
    case 13:
        monk_synth_set_voice(s, value);
        break;
    default:
        break;
    }
}

float monk_synth_get_vowel(MonkSynthEngine *s) {
    if (!s)
        return 0.5f;
    return s->voices[0].current_vowel;
}

/* Return current pitch as 0-1 normalized value matching the XY pad range
 * (C3=0.0 to C4=1.0). current_pitch is in MIDI note space. */
float monk_synth_get_pitch_normalized(MonkSynthEngine *s) {
    if (!s)
        return 0.5f;
    float note = s->voices[0].current_pitch;
    float norm = (note - 48.0f) / 12.0f; /* C3=48 → 0.0, C4=60 → 1.0 */
    if (norm < 0.0f) norm = 0.0f;
    if (norm > 1.0f) norm = 1.0f;
    return norm;
}

/* ---- bodhi: the drone ---- */

/* the played voices silent and the echo emptied now; the drone goes on (it fades only when it is set off) */
void monk_synth_silence(MonkSynthEngine *s) {
    if (!s)
        return;
    for (int i = 0; i < MAX_UNISON; i++) {
        float ph = s->voices[i].vibrato_phase;
        monk_voice_reset(&s->voices[i]);
        s->voices[i].vibrato_phase = ph;   /* (the unison's staggered vibratos stay staggered) */
    }
    s->held_count = 0;
    monk_delay_reset(&s->delay);
}

/* count voices sing (0: the drone fades out), at hz[0] and hz[1]; a singing voice glides to a new pitch */
void monk_synth_set_drone(MonkSynthEngine *s, int count, const float *hz) {
    if (!s)
        return;
    if (count < 0)
        count = 0;
    if (count > MONK_DRONE_VOICES)
        count = MONK_DRONE_VOICES;
    for (int i = 0; i < MONK_DRONE_VOICES; i++) {
        MonkVoice *d = &s->drone[i];
        if (i < count) {
            if (d->active)
                monk_voice_set_pitch_target(d, hz[i]);
            else
                monk_voice_note_on(d, hz[i], 1.0f);
        } else if (d->active) {
            monk_voice_note_off(d);
        }
    }
    s->drone_count = count;
}
static void drone_sing_vowel(MonkSynthEngine *s, float v) {
    s->drone_sung_vowel = v;
    for (int i = 0; i < MONK_DRONE_VOICES; i++)
        monk_voice_set_vowel(&s->drone[i], v);
}
/* the drone's vowel, and with it the low-pass that rounds the low voices' buzz into a hum */
void monk_synth_set_drone_vowel(MonkSynthEngine *s, float v) {
    if (!s)
        return;
    v = clamp01(v);
    s->drone_vowel = v;
    float fc = 500.0f + 2000.0f * v;
    s->drone_lp_a = 1.0f - monk_expf(-6.2831853f * fc / s->drone[0].sample_rate);
    drone_sing_vowel(s, v);
}
void monk_synth_set_drone_level(MonkSynthEngine *s, float v) {
    if (s)
        s->drone_level = clamp01(v);
}
int32_t monk_synth_drone_active(const MonkSynthEngine *s) {
    for (int i = 0; s && i < MONK_DRONE_VOICES; i++)
        if (monk_voice_is_active(&s->drone[i]) || s->drone[i].env_stage == ENV_RELEASE)
            return 1;
    return 0;
}

/* ---- Audio processing ---- */

/* Process pipeline: sum unison voices → (bodhi) their pitch compensation, the drone added → stereo delay → gain
 * staging. Upstream applied the pitch compensation after the delay, to the echoes as well; with the drone mixed in
 * it is applied to each part before the delay, and only CC7 * level after it. */
/* Render one chunk of at most MAX_BUF samples (the scratch buffer size). */
static void process_chunk(MonkSynthEngine *s, float *out_l, float *out_r, uint32_t n) {
    memset(s->scratch_mono, 0, n * sizeof(float));

    /* Sum all active voices into scratch_mono. We iterate ALL voices (not
     * just unison_count) so that releasing voices fade out properly when
     * the unison count is reduced. Gain is smoothed per-sample to prevent
     * clicks when the count changes mid-note. */
    for (int v = 0; v < MAX_UNISON; v++) {
        /* Always process voices in the current unison set (to drain overlap
         * buffers after note-off). Beyond that, only process releasing voices. */
        if (v >= s->unison_count && !monk_voice_is_active(&s->voices[v]))
            continue;
        monk_voice_process(&s->voices[v], s->scratch_mono, n); /* adds */
    }

    /* Apply smoothed voice gain (1/sqrt(unison_count)) and the played voice's
     * pitch compensation. One-pole per sample: the ramp takes a fixed time
     * regardless of chunk length. */
    const float k = s->gain_coeff;
    float lead_target = monk_voice_amplitude(&s->voices[0]);
    if (s->current_lead_gain < 0.0f)
        s->current_lead_gain = lead_target;
    for (uint32_t i = 0; i < n; i++) {
        s->current_voice_gain += k * (s->target_voice_gain - s->current_voice_gain);
        s->current_lead_gain += k * (lead_target - s->current_lead_gain);
        s->scratch_mono[i] *= s->current_voice_gain * s->current_lead_gain;
    }

    /* bodhi: the drone, its own level and pitch compensation (both voices sing near one pitch: the lower one's) */
    if (s->drone_count > 0 || monk_synth_drone_active(s) || s->current_drone_gain > 1e-4f) {
        memset(s->scratch_drone, 0, n * sizeof(float));
        for (int v = 0; v < MONK_DRONE_VOICES; v++)
            if (monk_voice_is_active(&s->drone[v]) || s->drone[v].env_stage == ENV_RELEASE || v < s->drone_count)
                monk_voice_process(&s->drone[v], s->scratch_drone, n);
        /* the breath: the vowel opens a little and the level swells, one breath in ~7 s */
        s->drone_breath_phase += s->drone_breath_step * (float)n;
        if (s->drone_breath_phase >= 1.0f)
            s->drone_breath_phase -= 1.0f;
        float b = monk_sinf(6.2831853f * s->drone_breath_phase);   /* -1..1 */
        float bv = clamp01(s->drone_vowel + 0.06f * b);
        if (bv - s->drone_sung_vowel > 0.004f || s->drone_sung_vowel - bv > 0.004f)
            drone_sing_vowel(s, bv);   /* (in steps: each step rebuilds the voices' grains) */
        float drone_target = s->drone_level * monk_voice_amplitude(&s->drone[0]) * (0.85f + 0.15f * b);
        const float a = s->drone_lp_a;
        for (uint32_t i = 0; i < n; i++) {
            s->drone_lp1 += a * (s->scratch_drone[i] - s->drone_lp1);
            s->drone_lp2 += a * (s->drone_lp1 - s->drone_lp2);
            s->current_drone_gain += k * (drone_target - s->current_drone_gain);
            s->scratch_mono[i] += s->drone_lp2 * s->current_drone_gain;
        }
    }

    monk_delay_process(&s->delay, s->scratch_mono, out_l, out_r, n);

    /* Output gain: CC7 * level (the pitch compensation is applied above) */
    float target_gain = s->cc_volume * s->level;
    if (s->current_out_gain < 0.0f)
        s->current_out_gain = target_gain;
    for (uint32_t i = 0; i < n; i++) {
        s->current_out_gain += k * (target_gain - s->current_out_gain);
        out_l[i] *= s->current_out_gain;
        out_r[i] *= s->current_out_gain;
    }
}

void monk_synth_process(MonkSynthEngine *s, float *out_l, float *out_r, uint32_t num_samples) {
    if (!s || !out_l || !out_r)
        return;

    /* Any block length is accepted; render in scratch-buffer-sized chunks. */
    while (num_samples > 0) {
        uint32_t n = num_samples < MAX_BUF ? num_samples : MAX_BUF;
        process_chunk(s, out_l, out_r, n);
        out_l += n;
        out_r += n;
        num_samples -= n;
    }
}

/* ---- State query ---- */

int32_t monk_synth_is_active(const MonkSynthEngine *s) {
    if (!s)
        return 0;
    for (int i = 0; i < MAX_UNISON; i++)
        if (monk_voice_is_active(&s->voices[i]))
            return 1;
    return 0;
}

float monk_synth_amplitude(const MonkSynthEngine *s) {
    return s ? monk_voice_amplitude(&s->voices[0]) : 0.0f;
}

/* monk_midi_note_to_freq is defined in voice.c */
