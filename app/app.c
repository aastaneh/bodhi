/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 the bodhi authors
 * Based on fm1-base's template (MPL-2.0, Copyright (C) 2026 Charles Vestal). */
/* bodhi: MonkSynth's chanting voice (dsp/monk, MIT) on the FM-1.
 *
 *   keys            play the monk, one voice, the last key held wins (and gliding between them); pressure opens the vowel
 *   OCT- / OCT+     the octave
 *   SELECT          the vowel, at any time (the original's XY pad, up and down)
 *   PRESET          the factory monks
 *   HOME EDIT ENV FX GLO   the page K1..K4 set (VOICE, BREATH, ENVELOPE, ECHO, CHOIR)
 *   LFO, ARP        the SCALE and DRONE pages: scale lock (the keys snap down to the scale) and the drone
 *   REC             the RITUAL page: the percussion's pattern, tempo, rolls and level (ritual.c)
 *   PLAY            the ceremony, the drone and the percussion: start it or stop it (the drone fades, the percussion
 *                   closes with a cadence); held, silence: the notes and the echo
 *   SAVE            store the settings (lit while they have changed)
 *   MIDI in         notes, pitch bend -> vowel (Delay Lama's), channel and key pressure, CC 1 5 7 12 13; channel 10's
 *                   notes play the percussion (36 the drum, 49 the cymbals, 53 the bell, and their neighbours)
 *
 * Part of the unity build (fm1-base device/unity.c, host/plat_host.c), after the platform: gfx.c and announce.c are in
 * scope. The engine runs only in the audio interrupt: the UI hands it notes through a queue and parameters through
 * prm[], which the render compares with what it last applied. */
#include "fastmath.h"
#define MONK_NO_MALLOC 1
#include "synth_internal.h"

/* --------------------------------------------------------------- parameters --- */
enum {
    P_VOWEL, P_HEAD, P_GLIDE, P_VIB, P_VIBRATE, P_BREATH, P_PRESS, P_ATTACK, P_DECAY, P_SUSTAIN, P_RELEASE, P_ECHO,
    P_TIME, P_LEVEL, P_UNISON, P_DETUNE, P_SPREAD,
    P_SCALE, P_ROOT, P_DRONE, P_DVOWEL, P_DOCT, P_DLEVEL,
    P_PATTERN, P_TEMPO, P_ROLL, P_PERC, NP
};
#define NP1 (P_SPREAD + 1)                /* the parameters of bodhi 0.1's settings */
#define NP2 (P_DLEVEL + 1)                /* and 0.2's */
typedef struct {
    const char *name;
    uint8_t max;                         /* values 0..max (UNISON 1..4: min below) */
    uint8_t min;
    const char *const *names;            /* a name for each value (SCALE, ROOT, DRONE, D.OCTAVE), else 0..100 */
} pdesc_t;

/* the scales: which of the 12 notes from ROOT each has (bit n: n semitones up); the keys snap down to one of them */
#define NSCALE 10
static const char *const SCALE_NAME[NSCALE] = {"OFF", "MAJ PENT", "MIN PENT", "IN", "YO",
                                               "BHAIRAV", "MALKAUNS", "YAMAN", "BHAIRAVI", "HIJAZ"};
#define SC(a, b, c, d, e, f, g) (1u << (a) | 1u << (b) | 1u << (c) | 1u << (d) | 1u << (e) | 1u << (f) | 1u << (g))
static const uint16_t SCALE_MASK[NSCALE] = {
    0xFFFu,                              /* OFF: every note */
    SC(0, 2, 4, 7, 9, 0, 0),             /* major pentatonic (China's gong mode) */
    SC(0, 3, 5, 7, 10, 0, 0),            /* minor pentatonic */
    SC(0, 1, 5, 7, 8, 0, 0),             /* Japan's in (miyako-bushi) */
    SC(0, 2, 5, 7, 9, 0, 0),             /* Japan's yo */
    SC(0, 1, 4, 5, 7, 8, 11),            /* raga Bhairav, the dawn */
    SC(0, 3, 5, 8, 10, 0, 0),            /* raga Malkauns, midnight */
    SC(0, 2, 4, 6, 7, 9, 11),            /* raga Yaman, the evening (Lydian) */
    SC(0, 1, 3, 5, 7, 8, 10),            /* raga Bhairavi (Phrygian) */
    SC(0, 1, 4, 5, 7, 8, 10),            /* maqam Hijaz */
};
static const char *const NOTE_NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
/* the drone: off, the root alone, or the root and a fifth, a fourth or the octave above */
#define NDRONE 5
static const char *const DRONE_NAME[NDRONE] = {"OFF", "ROOT", "+5TH", "+4TH", "+OCT"};
static const uint8_t DRONE_UP[NDRONE] = {0, 0, 7, 5, 12};
static const char *const DOCT_NAME[3] = {"LOW", "MID", "HIGH"};   /* the drone's root from C2, C3 or C4 */
extern const char *const PATTERN_NAME[];                            /* ritual.c's */
static const pdesc_t PD[NP] = {
    [P_VOWEL] = {"VOWEL", 127, 0},   [P_HEAD] = {"HEAD", 127, 0},       [P_GLIDE] = {"GLIDE", 127, 0},
    [P_VIB] = {"VIBRATO", 127, 0},   [P_VIBRATE] = {"VIB RATE", 127, 0}, [P_BREATH] = {"BREATH", 127, 0},
    [P_PRESS] = {"PRESSURE", 127, 0}, [P_ATTACK] = {"ATTACK", 127, 0},  [P_DECAY] = {"DECAY", 127, 0},
    [P_SUSTAIN] = {"SUSTAIN", 127, 0}, [P_RELEASE] = {"RELEASE", 127, 0}, [P_ECHO] = {"ECHO", 127, 0},
    [P_TIME] = {"ECHO TIME", 127, 0}, [P_LEVEL] = {"LEVEL", 127, 0},    [P_UNISON] = {"MONKS", MONK_MAX_UNISON, 1},
    [P_DETUNE] = {"DETUNE", 127, 0}, [P_SPREAD] = {"SPREAD", 127, 0},
    [P_SCALE] = {"SCALE", NSCALE - 1, 0, SCALE_NAME}, [P_ROOT] = {"ROOT", 11, 0, NOTE_NAME},
    [P_DRONE] = {"DRONE", NDRONE - 1, 0, DRONE_NAME}, [P_DVOWEL] = {"D.VOWEL", 127, 0},
    [P_DOCT] = {"D.OCTAVE", 2, 0, DOCT_NAME},           [P_DLEVEL] = {"D.LEVEL", 127, 0},
    [P_PATTERN] = {"PATTERN", 5, 0, PATTERN_NAME},      [P_TEMPO] = {"TEMPO", 127, 0},
    [P_ROLL] = {"ROLL", 127, 0},                        [P_PERC] = {"PERC", 127, 0},
};

/* the pages: the button that shows each, and its four knobs */
enum { PG_HOME, PG_EDIT, PG_ENV, PG_FX, PG_GLO, PG_SCALE, PG_DRONE, PG_RITUAL, NPG };
static const struct {
    const char *name;
    uint8_t button;
    uint8_t k[4];
} PAGE[NPG] = {
    [PG_HOME] = {"VOICE", B_HOME, {P_VOWEL, P_HEAD, P_GLIDE, P_ECHO}},
    [PG_EDIT] = {"BREATH", B_EDIT, {P_VIB, P_VIBRATE, P_BREATH, P_PRESS}},
    [PG_ENV] = {"ENVELOPE", B_ENV, {P_ATTACK, P_DECAY, P_SUSTAIN, P_RELEASE}},
    [PG_FX] = {"ECHO", B_FX, {P_ECHO, P_TIME, P_LEVEL, P_HEAD}},
    [PG_GLO] = {"CHOIR", B_GLO, {P_UNISON, P_DETUNE, P_SPREAD, P_GLIDE}},
    [PG_SCALE] = {"SCALE", B_LFO, {P_SCALE, P_ROOT, P_DRONE, P_DLEVEL}},
    [PG_DRONE] = {"DRONE", B_ARP, {P_DRONE, P_DVOWEL, P_DOCT, P_DLEVEL}},
    [PG_RITUAL] = {"RITUAL", B_REC, {P_PATTERN, P_TEMPO, P_ROLL, P_PERC}},
};

/* MonkSynth's factory presets (its presets folder's .vstpreset files, their parameters at 0..127; MONKS as a count),
 * each with bodhi's scale and drone */
#define NPRESET 6
static const struct {
    const char *name;
    uint8_t p[NP];
} PRESET[NPRESET] = {
    /* VOW HEAD GLI VIB VRT BRE PRS ATK DEC SUS REL ECH TIM LVL MNK DET SPR | SCL ROOT DRN DVW DOC DLV | PAT TMP ROL PRC */
    {"RABTEN", {64, 64, 64, 0, 64, 64, 48, 0, 0, 127, 0, 102, 64, 127, 1, 0, 0, 6, 0, 2, 25, 0, 80, 1, 42, 30, 70}},
    {"DORJE", {64, 0, 51, 0, 64, 64, 48, 0, 0, 127, 0, 38, 64, 127, 1, 0, 0, 2, 0, 1, 10, 0, 90, 3, 30, 0, 80}},
    {"JAMYANG", {64, 95, 64, 0, 64, 64, 48, 0, 0, 127, 0, 0, 64, 127, 1, 0, 0, 4, 2, 2, 40, 1, 70, 5, 50, 20, 70}},
    {"NGAWANG", {64, 32, 102, 0, 64, 64, 48, 0, 0, 127, 0, 76, 64, 127, 1, 0, 0, 3, 4, 3, 20, 0, 75, 4, 55, 80, 75}},
    {"TINLEY", {64, 127, 127, 0, 64, 64, 48, 0, 0, 127, 0, 114, 64, 127, 1, 0, 0, 7, 0, 2, 64, 1, 70, 2, 64, 50, 65}},
    {"MONASTARY", {57, 0, 51, 12, 64, 4, 48, 14, 0, 127, 5, 38, 43, 127, 3, 59, 23, 5, 0, 2, 32, 1, 80, 4, 40, 60, 85}},
};

#define SET_MAGIC 0x42444833u            /* "BDH3": the settings record; BDH1 (0.1's) and BDH2 (0.2's) are carried
                                          * over, any other loads the defaults */
#define SET_MAGIC1 0x42444831u
#define SET_MAGIC2 0x42444832u
typedef struct {                         /* bodhi 0.1's settings */
    uint32_t magic;
    uint8_t p[NP1];
    int8_t octave;
    uint8_t preset;
    uint8_t page;
    uint8_t rsv[1];
} settings1_t;
typedef struct {                         /* bodhi 0.2's */
    uint32_t magic;
    uint8_t p[NP2];
    int8_t octave;
    uint8_t preset;
    uint8_t page;
    uint8_t rsv[1];
} settings2_t;
typedef struct {
    uint32_t magic;
    uint8_t p[NP];
    int8_t octave;                       /* -2 .. +2 */
    uint8_t preset;                      /* the factory preset last loaded (shown) */
    uint8_t page;
    uint8_t rsv[1];
} settings_t;
static settings_t set;
static uint8_t set_dirty;                /* changed since the last save: SAVE is lit */

/* ----------------------------------------------------------------- engine --- */
static PLAT_POOL MonkSynthEngine eng;    /* ~200 KB: the voices and the echo's lines (dsp/monk) */
static volatile uint8_t prm[NP];         /* what the UI wants; the render applies what changed */
static uint8_t applied[NP];
static uint8_t applied_ok;               /* 0: apply every parameter at the next block */
static volatile uint8_t press_now;        /* the playing key's pressure (or MIDI's), 0..127 */
static uint8_t press_applied = 0xFF;
static volatile int32_t ui_note = -1;     /* the note the monk sings (shown), -1 none */
static volatile float ui_level;           /* the last block's peak, 0..1 (the mouth) */
static volatile float ui_vowel = 0.5f;    /* the vowel the engine glides to */
static volatile float ui_lead;            /* the played voice's envelope, 0..1 (the mouth sings with it alone) */
static volatile float ui_drone;           /* the drone's envelope, 0..1: its aura and monks come and go with it */
static uint8_t midi_note_map[128];        /* each MIDI note's note as scale lock made it (its note off plays the same) */
static volatile uint8_t drone_run = 1;    /* PLAY: the ceremony is on: the drone sings (when DRONE is not OFF) and the
                                          * percussion plays (when PATTERN is not OFF) */
static volatile uint8_t drone_req;        /* PLAY was pressed: the render starts or stops the drone */
static volatile uint8_t on_speaker;       /* nothing in the headphone jack: the FM-1's speaker plays (the drum is voiced
                                          * for it); read by the UI, plat_headphones */

/* notes from the main loop to the render: a single-producer, single-consumer queue */
#define NQ 32u
static volatile uint32_t q_ev[NQ];
static volatile uint32_t q_w, q_r;
static void q_push(uint32_t ev)          /* main loop */
{
    uint32_t w = q_w;
    if (w - q_r >= NQ)
        return;                          /* full: dropped (32 events in one 5.8 ms block) */
    q_ev[w % NQ] = ev;
    q_w = w + 1u;
}
#define EV_ON(note, vel) (0x100u | (uint32_t)(note) | (uint32_t)(vel) << 16)
#define EV_OFF(note) (uint32_t)(note)
#define EV_ALL_OFF 0x200u

static float unit(uint32_t p) { return (float)applied[p] / 127.0f; }

/* scale lock: the note snapped down to the nearest note of the scale (prm: the UI's, or the render's own copy) */
static int32_t scale_note(int32_t note, uint32_t scale, uint32_t root)
{
    uint32_t mask = SCALE_MASK[scale < NSCALE ? scale : 0u], d = (uint32_t)(note + 120 - (int32_t)root) % 12u;
    while (note > 0 && !(mask >> d & 1u)) {
        note--;
        d = (d + 11u) % 12u;
    }
    return note;
}

/* the drone: its voices at ROOT in D.OCTAVE's octave, and the interval above (render) */
static void drone_apply(void)
{
    float hz[2];
    uint32_t m = applied[P_DRONE] < NDRONE ? applied[P_DRONE] : 0u;
    int32_t root = 36 + 12 * (int32_t)applied[P_DOCT] + (int32_t)applied[P_ROOT];
    hz[0] = monk_midi_note_to_freq((uint8_t)root);
    hz[1] = monk_midi_note_to_freq((uint8_t)(root + DRONE_UP[m]));
    monk_synth_set_drone(&eng, !drone_run || m == 0u ? 0 : m == 1u ? 1 : 2, hz);
}

/* the vowel: the knob plus what the key's pressure adds, PRESSURE deep */
static float vowel_now(void)
{
    float v = unit(P_VOWEL) + (float)press_now / 127.0f * unit(P_PRESS);
    return v > 1.0f ? 1.0f : v;
}

/* the parameters the UI changed, to the engine (render) */
static void apply_params(void)
{
    uint32_t i;
    int vowel = 0, drone = 0;
    for (i = 0; i < NP; i++) {
        uint8_t v = prm[i];
        if (applied_ok && v == applied[i])
            continue;
        applied[i] = v;
        switch (i) {
        case P_VOWEL:
        case P_PRESS: vowel = 1; break;
        case P_HEAD: monk_synth_set_voice(&eng, unit(i)); break;
        case P_GLIDE: monk_synth_set_glide(&eng, unit(i)); break;
        case P_VIB: monk_synth_set_vibrato(&eng, unit(i)); break;
        case P_VIBRATE: monk_synth_set_vibrato_rate(&eng, unit(i)); break;
        case P_BREATH: monk_synth_set_aspiration(&eng, unit(i)); break;
        case P_ATTACK: monk_synth_set_attack(&eng, unit(i) * 5.0f); break;     /* as MonkSynth's: 0..5 s */
        case P_DECAY: monk_synth_set_decay(&eng, unit(i) * 5.0f); break;
        case P_SUSTAIN: monk_synth_set_sustain(&eng, unit(i)); break;
        case P_RELEASE: monk_synth_set_release(&eng, unit(i) * 5.0f); break;
        case P_ECHO: monk_synth_set_delay_mix(&eng, unit(i)); break;
        case P_TIME: monk_synth_set_delay_rate(&eng, unit(i)); break;
        case P_LEVEL: monk_synth_set_level(&eng, unit(i)); break;
        case P_UNISON: monk_synth_set_unison(&eng, v); break;
        case P_DETUNE: monk_synth_set_unison_detune(&eng, unit(i) * 50.0f); break;   /* cents */
        case P_SPREAD: monk_synth_set_unison_voice_spread(&eng, unit(i) * 0.5f); break;
        case P_ROOT:
        case P_DRONE:
        case P_DOCT: drone = 1; break;
        case P_DVOWEL: monk_synth_set_drone_vowel(&eng, unit(i)); break;
        case P_DLEVEL: monk_synth_set_drone_level(&eng, unit(i)); break;
        default: break;
        }
    }
    if (press_now != press_applied) {
        press_applied = press_now;
        vowel = 1;
    }
    if (drone_req) {
        drone_req = 0;
        drone = 1;
    }
    if (drone)
        drone_apply();
    if (vowel || !applied_ok) {
        float v = vowel_now();
        monk_synth_set_vowel(&eng, v);
        ui_vowel = v;
    }
    applied_ok = 1;
}

static volatile uint32_t midi_count;
static void ui_param_set(uint32_t p, int32_t v);
#include "ritual.c"                      /* the percussion: the drum, the cymbals, the bell, and their patterns */
static float tempo_bpm(uint32_t v) { return 30.0f + (float)v * (60.0f / 127.0f); }   /* TEMPO: 30..90 beats a minute */
static void midi_in(void)                /* audio interrupt: the packets that came in */
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu;
        if (st == 0xF8u || st == 0xFEu)  /* clock, active sensing */
            continue;
        midi_count++;
        if ((st & 0xF0u) == 0x90u && (st & 0x0Fu) == 9u) {   /* channel 10: the percussion, by GM's drum notes */
            if (d2) {
                float v = (float)d2 / 127.0f;
                if (d1 == 35u || d1 == 36u || d1 == 41u || d1 == 43u)
                    rt_nga(v);
                else if (d1 == 49u || d1 == 52u || d1 == 55u || d1 == 57u)
                    rt_sil(v, 0);
                else if (d1 == 51u || d1 == 59u)
                    rt_sil(v, 1);
                else if (d1 == 53u || d1 == 80u || d1 == 81u)
                    rt_bell(v);
            }
            continue;
        }
        if ((st & 0xF0u) == 0x80u && (st & 0x0Fu) == 9u)
            continue;
        switch (st & 0xF0u) {
        case 0x90u:                      /* a note on at 0 is a note off; scale lock as for the keys */
            if (d2) {
                midi_note_map[d1] = (uint8_t)scale_note((int32_t)d1, prm[P_SCALE], prm[P_ROOT]);
                monk_synth_note_on(&eng, midi_note_map[d1], (float)d2 / 127.0f);
            } else {
                monk_synth_note_off(&eng, midi_note_map[d1]);
            }
            break;
        case 0x80u: monk_synth_note_off(&eng, midi_note_map[d1]); break;
        case 0xE0u:                      /* the wheel moves the vowel, as Delay Lama's did */
            ui_param_set(P_VOWEL, (int32_t)((d1 | d2 << 7) * 127u / 16383u));
            break;
        case 0xD0u: press_now = (uint8_t)d1; break;   /* channel pressure */
        case 0xA0u: press_now = (uint8_t)d2; break;   /* key pressure */
        case 0xB0u:
            if (d1 == 1u)
                ui_param_set(P_VIB, (int32_t)d2);
            else if (d1 == 5u)
                ui_param_set(P_GLIDE, (int32_t)d2);
            else if (d1 == 7u)
                ui_param_set(P_LEVEL, (int32_t)d2);
            else if (d1 == 12u)
                ui_param_set(P_ECHO, (int32_t)d2);
            else if (d1 == 13u)
                ui_param_set(P_HEAD, (int32_t)d2);
            else if (d1 == 123u)             /* all notes off (and the echo, as PLAY held; not the drone) */
                monk_synth_silence(&eng);
            break;
        default: break;
        }
    }
}

static float gain_now;                   /* glides to MASTER: no step at a block's edge */

/* the output's ceiling: as it was up to 0.7, then bending smoothly to 1 (a drum stroke over a loud chant rounds off
 * instead of clipping) */
#define BOOT_MUTE 30870u                 /* 0.7 s at 44.1 kHz */
#define BOOT_FADE 4410u                  /* 0.1 s */
static inline float soft_knee(float x)
{
    float a = fm_fabsf(x);
    if (a <= 0.7f)
        return x;
    a = 0.7f + 0.3f * fm_tanhf((a - 0.7f) * (1.0f / 0.3f));
    return x < 0.0f ? -a : a;
}
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float bl[APP_BLOCK], br[APP_BLOCK];
    float gain = (float)master_q12 / 4096.0f * 8300000.0f;   /* MASTER, read once a block; full scale ~2^23 */
    /* power-on: fm1-base starts the audio with MASTER at half, and reads the knob only once its main loop runs (~0.45 s
     * later: its waits and Bluetooth's start), so what plays before that is heard whatever MASTER says. Silent for the
     * first 0.7 s, then faded in over 0.1 s (the drone is still swelling; the ritual comes in at 3 s) */
    static uint32_t boot_frames;
    if (boot_frames < BOOT_MUTE + BOOT_FADE) {
        gain *= boot_frames < BOOT_MUTE ? 0.0f : (float)(boot_frames - BOOT_MUTE) / (float)BOOT_FADE;
        boot_frames += n;
    }
    float peak = 0.0f;
    uint32_t i;
    if (n > APP_BLOCK)
        n = APP_BLOCK;
    while (q_r != q_w) {                 /* the keys' notes */
        uint32_t ev = q_ev[q_r % NQ];
        q_r = q_r + 1u;
        if (ev == EV_ALL_OFF)            /* PLAY held: the notes and the echo, not the drone */
            monk_synth_silence(&eng);
        else if (ev & 0x100u)
            monk_synth_note_on(&eng, (uint8_t)(ev & 0x7Fu), (float)((ev >> 16) & 0x7Fu) / 127.0f);
        else
            monk_synth_note_off(&eng, (uint8_t)(ev & 0x7Fu));
    }
    midi_in();
    apply_params();
    monk_synth_process(&eng, bl, br, n);
    {                                    /* the ceremony's percussion: it starts with PLAY, and closes with a cadence */
        uint32_t pat = applied[P_PATTERN];
        int want = drone_run && pat != 0u;
        if (want && !sq.run)
            sq_start();
        else if (!want && sq.run && !sq.stopping)
            sq_stop();
        ritual_render(bl, br, n, pat, tempo_bpm(applied[P_TEMPO]), unit(P_ROLL),
                      unit(P_PERC) * unit(P_PERC) * 0.5f, on_speaker);
    }
    for (i = 0; i < n; i++) {
        float l = soft_knee(bl[i]), r = soft_knee(br[i]);
        float a = fm_fabsf(l) > fm_fabsf(r) ? fm_fabsf(l) : fm_fabsf(r);
        if (a > peak)
            peak = a;
        gain_now += (gain - gain_now) * 0.004f;   /* ~5 ms: turning MASTER does not click */
        lr[2 * i] = (int32_t)(l * gain_now);
        lr[2 * i + 1] = (int32_t)(r * gain_now);
    }
    ui_level = peak;
    ui_lead = eng.voices[0].env_level;
    ui_drone = monk_synth_drone_active(&eng) ? eng.drone[0].env_level : 0.0f;
    ui_note = monk_synth_is_active(&eng) && eng.held_count ? (int32_t)eng.held[eng.held_count - 1u].note : -1;
}

void app_panic(void)
{
    q_r = q_w;
    monk_synth_reset(&eng);
    applied_ok = 0;
}

/* --------------------------------------------------------------- settings --- */
static void preset_load(uint32_t k)
{
    uint32_t i;
    for (i = 0; i < NP; i++)
        set.p[i] = PRESET[k].p[i];
    set.preset = (uint8_t)k;
}

static void settings_defaults(void)
{
    set.magic = SET_MAGIC;
    preset_load(0);
    set.octave = 0;
    set.page = PG_HOME;
}

static int settings_ok(void)
{
    uint32_t i;
    if (set.magic != SET_MAGIC || set.octave < -2 || set.octave > 2 || set.preset >= NPRESET || set.page >= NPG)
        return 0;
    for (i = 0; i < NP; i++)
        if (set.p[i] > PD[i].max || set.p[i] < PD[i].min)
            return 0;
    return 1;
}

static void params_to_engine(void)
{
    uint32_t i;
    for (i = 0; i < NP; i++)
        prm[i] = set.p[i];
}

/* an earlier version's settings (bodhi 0.1's or 0.2's): its knobs, and what it didn't have from its preset */
static void settings_carry(const uint8_t *p, uint32_t np, int8_t octave, uint8_t preset, uint8_t page)
{
    uint32_t i;
    preset_load(preset < NPRESET ? preset : 0u);
    for (i = 0; i < np; i++)
        set.p[i] = p[i];
    set.magic = SET_MAGIC;
    set.octave = octave;
    set.page = page;
}

static void settings_load(void)          /* the saved settings, or the defaults when there are none or they are wrong */
{
    static union {
        settings1_t s1;
        settings2_t s2;
    } old;
    int n = plat_store_load(OBJ_SETTINGS, &set, sizeof set);
    if (n == (int)sizeof old.s1 && set.magic == SET_MAGIC1) {
        memcpy(&old.s1, &set, sizeof old.s1);
        settings_carry(old.s1.p, NP1, old.s1.octave, old.s1.preset, old.s1.page);
    } else if (n == (int)sizeof old.s2 && set.magic == SET_MAGIC2) {
        memcpy(&old.s2, &set, sizeof old.s2);
        settings_carry(old.s2.p, NP2, old.s2.octave, old.s2.preset, old.s2.page);
    } else if (n != (int)sizeof set) {
        set.magic = 0;
    }
    if (!settings_ok())
        settings_defaults();
    params_to_engine();
}

void app_init(void)
{
    monk_synth_init(&eng, 44100.0f);
    applied_ok = 0;                      /* every parameter to the new engine at the first block */
    press_applied = 0xFF;
    q_r = q_w;
    drone_run = 1;                       /* the drone sings from the start (when DRONE is not OFF) */
    drone_req = 0;
    settings_load();
}

/* --------------------------------------------------------------------- UI --- */
static struct {
    char msg[2][24];                     /* a short message over the header */
    uint32_t msg_until;
    uint32_t keys, btn;                  /* held at the last input */
    int32_t key_note[NKEYS];             /* each held key's note (the octave it was pressed in) */
    int32_t last_key;                    /* the key pressed last: its pressure moves the vowel */
    uint8_t sel;                         /* the knob (0..3) turned last: lit */
    uint32_t play_at;                    /* when PLAY went down (0: not held, or its hold already acted) */
    uint8_t hold;                        /* HOLD (SEL + PLAY): the lead's note stays after its key */
    int32_t latched;                     /* with HOLD, the note that stays (-1: none) */
    uint32_t sel_at;
    uint8_t redraw;
} ui;

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static void int_text(int32_t v, char *b)     /* signed, no padding */
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.redraw = 1;
    if (ann_on()) {                          /* and to a screen reader (announce.c, fm1-reader) */
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}

static void octave_text(char *t)
{
    t[0] = set.octave < 0 ? '-' : '+';
    t[1] = (char)('0' + (set.octave < 0 ? -set.octave : set.octave));
    t[2] = 0;
}

static void value_text(uint32_t p, char *t)  /* a parameter's value as shown: 0..100, MONKS as a count, or a name */
{
    if (PD[p].names) {
        t[0] = 0;
        text_cat(t, PD[p].names[set.p[p] <= PD[p].max ? set.p[p] : 0u]);
    } else if (p == P_TEMPO) {           /* beats a minute */
        int_text((int32_t)(tempo_bpm(set.p[p]) + 0.5f), t);
    } else if (p == P_UNISON)
        int_text(set.p[p], t);
    else
        int_text((set.p[p] * 100 + 63) / 127, t);
}

/* a screen reader that has just started listening (or asks) hears the whole screen */
static void speak(void)
{
    char t[160], v[12];
    uint32_t i;
    if (ann_on() && ann_where()) {
        t[0] = 0;
        text_cat(t, APP_NAME ". ");
        text_cat(t, PRESET[set.preset].name);
        text_cat(t, ". ");
        text_cat(t, PAGE[set.page].name);
        for (i = 0; i < 4u; i++) {
            uint32_t p = PAGE[set.page].k[i];
            text_cat(t, ". ");
            text_cat(t, PD[p].name);
            text_cat(t, " ");
            value_text(p, v);
            text_cat(t, v);
        }
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

static void note_name(int32_t note, char *b)
{
    static const char *const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char o[12];
    b[0] = 0;
    text_cat(b, N[note % 12]);
    int_text(note / 12 - 1, o);
    text_cat(b, o);
}

/* a parameter changed by the UI (or by MIDI in, from the render: a byte store each, read once a block) */
static void ui_param_set(uint32_t p, int32_t v)
{
    v = clamp(v, PD[p].min, PD[p].max);
    if (set.p[p] == (uint8_t)v)
        return;
    set.p[p] = (uint8_t)v;
    prm[p] = (uint8_t)v;
    set_dirty = 1;
    ui.redraw = 1;
}

static void param_turn(uint32_t p, int32_t e)
{
    char t[12];
    int32_t step = PD[p].max > 16 ? (e > 1 || e < -1 ? 4 : 2) : 1;   /* a fast turn moves further */
    ui_param_set(p, set.p[p] + e * step);
    value_text(p, t);
    app_say(PD[p].name, t);
}

static void octave_step(int32_t d)
{
    int32_t o = clamp(set.octave + d, -2, 2);
    char t[4];
    if (o == set.octave)
        return;
    set.octave = (int8_t)o;
    set_dirty = 1;
    octave_text(t);
    app_say("OCTAVE", t);
}

static void preset_step(int32_t d)
{
    int32_t k = ((int32_t)set.preset + d % NPRESET + NPRESET) % NPRESET;
    preset_load((uint32_t)k);
    params_to_engine();
    set_dirty = 1;
    app_say("PRESET", PRESET[k].name);
}

static void page_show(uint32_t pg)
{
    if (set.page != pg) {
        set.page = (uint8_t)pg;
        set_dirty = 1;
    }
    app_say("PAGE", PAGE[pg].name);
}

static void lead_off(int32_t note)      /* the lead's note off: the engine and MIDI out */
{
    q_push(EV_OFF(note));
    plat_midi_send(0x08u | 0x80u << 8 | (uint32_t)note << 16, TO_USB);
}

static int key_sings(uint32_t keys, int32_t note)   /* a key held sings this note */
{
    uint32_t j;
    for (j = 0; j < NKEYS; j++)
        if ((keys & 1u << j) && ui.key_note[j] == note)
            return 1;
    return 0;
}

static void input(void)
{
    on_speaker = (uint8_t)(plat_headphones() == 0);   /* (-1, not read yet: as with headphones) */
    uint32_t keys, btn = plat_buttons(), k;
    int32_t e;
    touch_poll();                            /* the sensed keys' presses, velocities and pressure */
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {            /* key 0 is F3 (MIDI 53) */
        uint32_t bit = 1u << k, v;
        if ((keys & bit) && !(ui.keys & bit)) {
            int32_t note = scale_note(clamp(53 + (int32_t)k + 12 * set.octave, 0, 127), set.p[P_SCALE], set.p[P_ROOT]);
            v = touch_vel(k);
            if (v < 1u)
                v = 1u;
            ui.key_note[k] = note;
            ui.last_key = (int32_t)k;
            press_now = 0;
            if (ui.hold) {                   /* HOLD: the new key takes over from the note that stayed */
                if (ui.latched >= 0 && ui.latched != note && !key_sings(keys & ~bit, ui.latched))
                    lead_off(ui.latched);
                ui.latched = note;
            }
            q_push(EV_ON(note, v));
            plat_midi_send(0x09u | 0x90u << 8 | (uint32_t)note << 16 | v << 24, TO_USB);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            uint32_t j, same = 0;            /* scale lock: another key held may sing the same note: it goes on */
            for (j = 0; j < NKEYS; j++)
                if (j != k && (keys & 1u << j) && ui.key_note[j] == ui.key_note[k])
                    same = 1;
            if (same)
                continue;
            if (ui.hold && ui.key_note[k] == ui.latched)   /* HOLD: it stays */
                continue;
            lead_off(ui.key_note[k]);
        } else if ((keys & bit) && (int32_t)k == ui.last_key && touch_pressure(k) != press_now) {
            press_now = (uint8_t)touch_pressure(k);   /* the playing key's pressure: the vowel opens */
            plat_midi_send(0x0Au | 0xA0u << 8 | (uint32_t)ui.key_note[k] << 16 | (uint32_t)press_now << 24, TO_USB);
        }
    }
    if (!keys && ui.keys)
        press_now = 0;
    for (k = 0; k < NB; k++) {               /* a button pressed */
        uint32_t bit = 1u << k, pg;
        if (!(btn & bit) || (ui.btn & bit))
            continue;
        for (pg = 0; pg < NPG; pg++)
            if (PAGE[pg].button == k)
                break;
        if (pg < NPG)
            page_show(pg);
        else if (k == B_OCTDN)
            octave_step(-1);
        else if (k == B_OCTUP)
            octave_step(1);
        else if (k == B_SAVE) {
            if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0) {
                set_dirty = 0;
                app_say("SAVED", "");
            } else {
                app_say("SAVE", "FAILED");
            }
        } else if (k == B_PLAY && (btn & 1u << B_SEL)) {   /* SEL + PLAY: HOLD on or off */
            ui.hold = (uint8_t)!ui.hold;
            if (!ui.hold && ui.latched >= 0 && !key_sings(keys, ui.latched))
                lead_off(ui.latched);
            ui.latched = -1;
            app_say("HOLD", ui.hold ? "ON" : "OFF");
        } else if (k == B_PLAY) {            /* the drone on or off when let go; held, silence (below) */
            ui.play_at = plat_ms();
        }
    }
    if (ui.play_at) {                        /* PLAY: a tap starts or stops the drone; held 0.6 s, silence */
        if (btn & 1u << B_PLAY) {
            if (plat_ms() - ui.play_at >= 600u) {
                ui.play_at = 0;
                q_push(EV_ALL_OFF);
                ui.latched = -1;
                app_say("SILENCE", "");
            }
        } else {
            ui.play_at = 0;
            if (set.p[P_DRONE] == 0u && set.p[P_PATTERN] == 0u) {
                app_say("NO DRONE", "OR RITUAL SET");
            } else {
                drone_run = (uint8_t)!drone_run;
                drone_req = 1;
                app_say("CEREMONY", drone_run ? "ON" : "OFF");
            }
        }
    }
    for (k = 0; k < NE; k++) {
        if ((e = plat_enc((int)k)) == 0)
            continue;
        if (k == EN_SELECT)
            param_turn(P_VOWEL, e);
        else if (k == EN_ALGO)
            param_turn(P_HEAD, e);
        else if (k == EN_PRESET)
            preset_step(e);
        else {
            ui.sel = (uint8_t)(k - EN_K1);
            ui.sel_at = plat_ms();
            param_turn(PAGE[set.page].k[k - EN_K1], e);
        }
    }
    if (keys != ui.keys || btn != ui.btn)
        ui.redraw = 1;
    ui.keys = keys;
    ui.btn = btn;
    plat_glow(1);                            /* the unlit buttons glow, readable in the dark */
    plat_leds(btn | (set_dirty ? 1u << B_SAVE : 0u) | (ui.hold ? 1u << B_SEL : 0u) | (drone_run && (set.p[P_DRONE] || set.p[P_PATTERN]) ? 1u << B_PLAY : 0u) |
                  1u << PAGE[set.page].button, keys);
}

void app_input_only(void) { input(); }

/* ---- drawing ---- */
#include "scene.c"                       /* the monk area: the sky, the aura, the choir, each preset's monk */

/* the boot screen: drawn by tools/splash.py (the Devanagari shaped there), 256 colours; sent a band of rows at a time
 * through the canvas */
#include "splash_img.h"
void app_splash(void)
{
    uint16_t pal[256];
    uint32_t i, y0, band = 40u, x;
    for (i = 0; i < 256u; i++)
        pal[i] = swap16(RGB(SPLASH_PAL[i][0], SPLASH_PAL[i][1], SPLASH_PAL[i][2]));
    for (y0 = 0; y0 < 240u; y0 += band) {
        cv_begin(240, band, 0);
        for (i = 0; i < band * 240u; i++) {
            x = SPLASH_PX[y0 * 240u + i];
            cv_px[i] = pal[x];
        }
        cv_blit(0, y0);
    }
}

static void draw(void)
{
    char t[24];
    int32_t note = ui_note;
    uint32_t i, now = plat_ms();
    /* the header: the name and the preset, the note; or a message for a moment */
    cv_begin(240, 32, C_BLACK);
    if (now < ui.msg_until) {
        int32_t x = cv_text(10, 6, &FONT_B, ui.msg[0], C_WHITE);
        cv_text(x + 8, 6, &FONT_B, ui.msg[1], C_HI);
    } else {
        int32_t x = cv_text(10, 6, &FONT_B, APP_NAME, C_WHITE);
        cv_text(x + 8, 6, &FONT_B, PRESET[set.preset].name, C_HI);
        if (note >= 0) {
            note_name(note, t);
            cv_text(230 - text_w(&FONT_B, t), 6, &FONT_B, t, C_HI);
        } else {
            octave_text(t);
            cv_text(200, 10, &FONT_XS, "OCT", C_GRAY);
            cv_text(222, 10, &FONT_XS, t, C_GRAY);
        }
    }
    cv_blit(0, 0);
    draw_scene();
    /* the page: its name, and its four knobs, each a label, a value and a bar */
    cv_begin(240, 80, C_BLACK);
    cv_text(4, 2, &FONT_XS, PAGE[set.page].name, C_AMB);
    for (i = 0; i < 4u; i++) {
        uint32_t p = PAGE[set.page].k[i];
        int32_t x = 4 + (int32_t)i * 59, w = 55, fill;
        int lit = ui.sel == i && ui.sel_at && now - ui.sel_at < 600u;
        cv_text(x, 22, &FONT_XS, PD[p].name, lit ? C_WHITE : C_GRAY);
        value_text(p, t);
        if (text_w(&FONT_B, t) <= w)         /* a long name (a scale's) in the small letters */
            cv_text(x, 38, &FONT_B, t, lit ? C_WHITE : C_HI);
        else
            cv_text(x, 42, &FONT_XS, t, lit ? C_WHITE : C_HI);
        fill = (int32_t)(set.p[p] - PD[p].min) * w / (int32_t)(PD[p].max - PD[p].min);
        cv_rect(x, 60, w, 4, C_LINE);
        cv_rect(x, 60, fill, 4, lit ? C_WHITE : C_HI);
    }
    cv_blit(0, 160);
}

void app_ui_init(void)
{
    ui.latched = -1;
    touch_on(1);                             /* velocity and pressure: the keys' readings on */
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw = 1;
}

void app_frame(void)
{
    static uint32_t last_note, lit_until;
    uint32_t now = plat_ms();
    input();
    speak();
    if ((uint32_t)ui_note != last_note) {   /* the header shows the note */
        last_note = (uint32_t)ui_note;
        ui.redraw = 1;
    }
    if (ui.sel_at && now - ui.sel_at < 700u)
        lit_until = ui.sel_at + 600u;
    if (lit_until && now >= lit_until) {
        lit_until = 0;
        ui.redraw = 1;
    }
    if (ui.msg_until && now >= ui.msg_until) {
        ui.msg_until = 0;
        ui.redraw = 1;
    }
    if (ui.redraw) {
        ui.redraw = 0;
        draw();
    } else if (scene_due()) {            /* the scene moves on its own: the stars, the aura, the mouth */
        draw_scene();
    }
}

/* ------------------------------------------------------------ companion --- */
/* the computer's side (fm1.toml companion = true: fm1-base docs/COMPANION.md): the saved settings are a file a page can
 * download and send back (app.h APP_FILE_OBJS); the platform checks a file whole before it saves it */
int app_file_busy(void) { return 0; }
void app_file_changed(uint32_t obj)      /* the computer replaced the settings: use them */
{
    if (obj != OBJ_SETTINGS)
        return;
    settings_load();
    set_dirty = 0;
    ui.redraw = 1;
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    uint32_t i;
    if (!strcmp(what, "octave"))
        *got = set.octave;
    else if (!strcmp(what, "hold"))         /* HOLD (SEL + PLAY) */
        *got = ui.hold;
    else if (!strcmp(what, "note"))
        *got = ui_note;
    else if (!strcmp(what, "dirty"))
        *got = set_dirty;
    else if (!strcmp(what, "preset"))
        *got = set.preset;
    else if (!strcmp(what, "page"))
        *got = set.page;
    else if (!strcmp(what, "press"))
        *got = press_now;
    else if (!strcmp(what, "unison"))       /* the engine's, as the render applied it */
        *got = eng.unison_count;
    else if (!strcmp(what, "level"))        /* the last block's peak, in thousandths */
        *got = (int)(ui_level * 1000.0f);
    else if (!strcmp(what, "engine_vowel")) /* the vowel the engine glides to (knob + pressure), in thousandths */
        *got = (int)(ui_vowel * 1000.0f);
    else if (!strcmp(what, "speaker"))      /* the drum voiced for the speaker */
        *got = on_speaker;
    else if (!strcmp(what, "ritual"))       /* the percussion plays */
        *got = sq.run;
    else if (!strcmp(what, "hits"))         /* strokes so far: the drum's, the cymbals' and the bell's */
        *got = (int)(ui_hit_nga + ui_hit_sil + ui_hit_bell);
    else if (!strcmp(what, "hits_nga"))
        *got = (int)ui_hit_nga;
    else if (!strcmp(what, "hits_sil"))
        *got = (int)ui_hit_sil;
    else if (!strcmp(what, "hits_bell"))
        *got = (int)ui_hit_bell;
    else if (!strcmp(what, "drone_voices")) /* the drone's voices singing, as the render applied it */
        *got = eng.drone_count;
    else if (!strcmp(what, "drone_note"))   /* the drone's root, a MIDI note (rounded) */
        *got = (int)(eng.drone[0].target_pitch + 0.5f);
    else {
        for (i = 0; i < NP; i++) {           /* a parameter by its name, lower case, spaces as _ (e.g. vib_rate) */
            const char *a = PD[i].name, *b = what;
            while (*a && *b && (*a == ' ' ? '_' : *a | 0x20) == *b)
                a++, b++;
            if (!*a && !*b) {
                *got = set.p[i];
                return 1;
            }
        }
        return 0;
    }
    return 1;
}
#endif
