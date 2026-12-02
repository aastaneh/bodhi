#ifndef MONK_DELAY_H
#define MONK_DELAY_H

#include <stdint.h>

/* FM-1 port: the lines hold 32768 16-bit samples, MONK_DELAY_SCALE to full scale (the engine's sum peaks near 6 with
 * 4 unison voices), instead of 96000 floats each (750 KB). The longest tap at 44.1 kHz (17570 * 2.0 = 35140
 * samples, ~0.8 s) is held at the line's end, ~0.74 s: the top ~7% of the rate knob (bodhi: 2 x 8 KB less than 0.1's
 * 36864, for the drone). At 48 kHz the longest taps are held there too. */
#define MONK_DELAY_LINE_SIZE 32768
#define MONK_DELAY_SCALE 16.0f

typedef struct {
    int16_t buffer_l[MONK_DELAY_LINE_SIZE];
    int16_t buffer_r[MONK_DELAY_LINE_SIZE];
    uint32_t write_pos;
    float target_delay_l; /* target delay in samples */
    float target_delay_r;
    float current_delay_l; /* smoothed delay in samples */
    float current_delay_r;
    float smooth_coeff; /* one-pole coefficient for delay smoothing */
    float sample_rate;
    float rate; /* 0-1 normalized, scales delay time */
    float feedback;
    float mix;
} MonkDelay;

void monk_delay_init(MonkDelay *d, float sample_rate);
void monk_delay_set_sample_rate(MonkDelay *d, float sample_rate);
void monk_delay_set_mix(MonkDelay *d, float mix);
void monk_delay_set_rate(MonkDelay *d, float rate);
void monk_delay_reset(MonkDelay *d);
void monk_delay_process(MonkDelay *d, const float *mono_in, float *out_l, float *out_r, uint32_t n);

#endif
