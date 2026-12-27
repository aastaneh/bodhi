#include "delay.h"
#include "monk_math.h"
#include "voice.h" /* monk_sanitize_sample_rate */
#include <string.h>

/*
 * Stereo delay effect with feedback.
 *
 * Two independent delay lines at different tap times create a wide stereo
 * image. The left and right channels each feed back into themselves (no
 * cross-feedback). The mix parameter controls how much signal enters the
 * delay lines — at mix=0 the output is dry only, at mix=1 it's full wet.
 * Output is always dry + wet (not crossfaded).
 *
 * The rate parameter scales both tap times together: 0.5 = original timing,
 * 0 = very short slapback, 1 = long spacious echo.
 */

/* Base delay times in samples at 44100 Hz (~310ms left, ~398ms right) */
/* NaN-safe: NaN fails both comparisons and maps to lo. */
static inline float clampf(float x, float lo, float hi) { return x > lo ? (x < hi ? x : hi) : lo; }

#define DELAY_TIME_L_44100 13653
#define DELAY_TIME_R_44100 17570

/* Recalculate target delay times (in samples). The actual read positions
 * are smoothly interpolated toward these targets in the process loop. */
static void recalc_taps(MonkDelay *d) {
    float scale = d->sample_rate / 44100.0f;
    float rate_scale = 0.1f + d->rate * 1.9f;

    float delay_l = DELAY_TIME_L_44100 * scale * rate_scale;
    float delay_r = DELAY_TIME_R_44100 * scale * rate_scale;

    /* the read interpolates with the next sample: keep both inside the line */
    if (delay_l >= MONK_DELAY_LINE_SIZE - 2)
        delay_l = MONK_DELAY_LINE_SIZE - 2;
    if (delay_r >= MONK_DELAY_LINE_SIZE - 2)
        delay_r = MONK_DELAY_LINE_SIZE - 2;

    d->target_delay_l = delay_l;
    d->target_delay_r = delay_r;
}

void monk_delay_init(MonkDelay *d, float sample_rate) {
    sample_rate = monk_sanitize_sample_rate(sample_rate);
    memset(d->buffer_l, 0, sizeof(d->buffer_l));
    memset(d->buffer_r, 0, sizeof(d->buffer_r));
    d->write_pos = 0;
    d->sample_rate = sample_rate;
    d->smooth_coeff = 1.0f / (0.05f * sample_rate); /* ~50ms smoothing */
    d->rate = 0.5f;
    d->feedback = 0.5f;
    d->mix = 0.5f;
    recalc_taps(d);
    d->current_delay_l = d->target_delay_l;
    d->current_delay_r = d->target_delay_r;
}

void monk_delay_set_sample_rate(MonkDelay *d, float sample_rate) {
    sample_rate = monk_sanitize_sample_rate(sample_rate);
    d->sample_rate = sample_rate;
    d->smooth_coeff = 1.0f / (0.05f * sample_rate);
    memset(d->buffer_l, 0, sizeof(d->buffer_l));
    memset(d->buffer_r, 0, sizeof(d->buffer_r));
    d->write_pos = 0;
    recalc_taps(d);
    d->current_delay_l = d->target_delay_l;
    d->current_delay_r = d->target_delay_r;
}

void monk_delay_set_mix(MonkDelay *d, float mix) { d->mix = clampf(mix, 0.0f, 1.0f); }

void monk_delay_set_rate(MonkDelay *d, float rate) {
    d->rate = clampf(rate, 0.0f, 1.0f);
    recalc_taps(d);
}

void monk_delay_reset(MonkDelay *d) {
    memset(d->buffer_l, 0, sizeof(d->buffer_l));
    memset(d->buffer_r, 0, sizeof(d->buffer_r));
}

/* FM-1 port: the lines' 16-bit samples */
#define TO_LINE (32767.0f / MONK_DELAY_SCALE)
#define FROM_LINE (MONK_DELAY_SCALE / 32767.0f)
static inline int16_t to_line(float x) {
    x *= TO_LINE;
    if (!(x > -32767.0f)) /* NaN too */
        return -32767;
    if (x > 32767.0f)
        return 32767;
    return (int16_t)(x < 0.0f ? x - 0.5f : x + 0.5f);
}
static inline uint32_t wrap_index(int32_t i) {
    return (uint32_t)i & (MONK_DELAY_LINE_SIZE - 1);
}
static inline uint32_t next_index(uint32_t i) { return (i + 1u) & (MONK_DELAY_LINE_SIZE - 1); }

void monk_delay_process(MonkDelay *d, const float *mono_in, float *out_l, float *out_r,
                        uint32_t n) {
    const float coeff = d->smooth_coeff;
    const float target_l = d->target_delay_l, target_r = d->target_delay_r;
    const float feedback = d->feedback, mix = d->mix;
    float current_l = d->current_delay_l, current_r = d->current_delay_r;
    uint32_t write_pos = d->write_pos;

    for (uint32_t i = 0; i < n; i++) {
        float input = mono_in[i];

        /* Smooth delay time toward target */
        current_l += coeff * (target_l - current_l);
        current_r += coeff * (target_r - current_r);

        /* Read with linear interpolation for fractional positions. Split
         * into integer and fraction before wrapping: adding the line size
         * to a tiny negative float can round to exactly the size, one past
         * the end. The delay is under the line's size, so the index is at
         * most one line below 0 (FM-1 port: a compare instead of %). */
        float rd_l = (float)write_pos - current_l;
        int32_t il = (int32_t)monk_floorf(rd_l);
        float frac_l = rd_l - (float)il;
        uint32_t idx_l = wrap_index(il);
        float tap_l = ((float)d->buffer_l[idx_l] * (1.0f - frac_l) +
                       (float)d->buffer_l[next_index(idx_l)] * frac_l) * FROM_LINE;

        float rd_r = (float)write_pos - current_r;
        int32_t ir = (int32_t)monk_floorf(rd_r);
        float frac_r = rd_r - (float)ir;
        uint32_t idx_r = wrap_index(ir);
        float tap_r = ((float)d->buffer_r[idx_r] * (1.0f - frac_r) +
                       (float)d->buffer_r[next_index(idx_r)] * frac_r) * FROM_LINE;

        d->buffer_l[write_pos] = to_line((tap_l * feedback + input) * mix);
        d->buffer_r[write_pos] = to_line((tap_r * feedback + input) * mix);

        out_l[i] = input + tap_l;
        out_r[i] = input + tap_r;

        write_pos = next_index(write_pos);
    }
    d->current_delay_l = current_l;
    d->current_delay_r = current_r;
    d->write_pos = write_pos;
}
