/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 the bodhi authors */
/* The scene: the 240 x 128 area under the header, redrawn about 30 times a second while it moves. Included by app.c
 * (after its state, before draw()), so it sees set, ui_level, ui_vowel, ui_note and gfx.c's canvas.
 *
 *   the sky        a starfield flying out of the monk's head: ECHO sets how many stars, the voice how fast; a "glow"
 *                  follows the sound and fades slower the more ECHO there is, so the stars race on while echoes ring
 *   the aura       hue-cycling plasma rings around the head, from MONKS 2 up, brighter as the monks sing louder
 *   the ritual     each drum stroke a saffron shockwave out of the monk, each clash of the cymbals a white ring and
 *                  the stars rushing, the bell a slow golden ring of sparks
 *   the choir      MONKS - 1 smaller monks behind the first, singing along; SPREAD sizes their heads apart. With the
 *                  drone on, its monks are there too, humming, and the aura breathes slowly with them
 *   the monk       each factory preset its own: robe, sash, eyes, and extras (sunglasses, a hat, a third eye ...)
 *
 * Everything here runs in the main loop, never in the audio interrupt. */

#define SC_W 240
#define SC_H 128
#define SC_Y 32                          /* its top on the screen, under the header */
#define HEAD_X 120
#define HEAD_Y 60

/* ------------------------------------------------------------------ colour --- */
/* exact division by 255 for x <= 65025 (the largest value the callers pass) */
static inline uint32_t div255(uint32_t x)
{
    return (x + 1u + (x >> 8)) >> 8;
}

/* h 0..1535 (six sectors of 256), s and v 0..255 */
static uint16_t hsv565(uint32_t h, uint32_t s, uint32_t v)
{
    uint32_t f = h & 255u, sec = h >> 8, r, g, b;   /* callers keep h < 1536; cold guard keeps %6 semantics */
    if (sec >= 6u)
        sec %= 6u;
    uint32_t p = div255(v * (255u - s)), q = div255(v * (255u - div255(s * f))),
             t = div255(v * (255u - div255(s * (255u - f))));
    switch (sec) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
    }
    return RGB(r, g, b);
}

static int8_t SIN8[256];                 /* sin, -127..127 over 256 steps */
static void sin8_init(void)
{
    uint32_t i;
    for (i = 0; i < 256u; i++)
        SIN8[i] = (int8_t)(fm_sinf((float)i * (6.2831853f / 256.0f)) * 127.0f);
}

/* ------------------------------------------------------------------ styles --- */
enum { EY_CLOSED, EY_STERN, EY_SHADES, EY_WIDE, EY_SPIRAL };
enum { ST_RAINBOW = 1, ST_THIRD = 2, ST_HAT = 4, ST_MALA = 8, ST_BLINK = 16 };
static const struct {
    uint16_t robe, sash, skin;
    uint8_t eyes, flags;
} STYLE[NPRESET] = {
    /* RABTEN: the first monk, eyes closed in meditation */
    {RGB(200, 90, 20), RGB(240, 180, 40), RGB(222, 170, 120), EY_CLOSED, 0},
    /* DORJE: the vajra, the deep voice: maroon, stern */
    {RGB(125, 20, 30), RGB(220, 170, 40), RGB(200, 150, 105), EY_STERN, ST_BLINK},
    /* JAMYANG: the gentle voice, the crooner: yellow robe, sunglasses */
    {RGB(235, 180, 30), RGB(150, 30, 40), RGB(225, 180, 135), EY_SHADES, 0},
    /* NGAWANG: the power of speech: wide, expressive eyes */
    {RGB(175, 30, 40), RGB(250, 140, 30), RGB(215, 160, 115), EY_WIDE, ST_BLINK},
    /* TINLEY: enlightened activity: rainbow robe, spiral eyes, a third eye */
    {RGB(120, 40, 160), RGB(255, 255, 255), RGB(220, 170, 125), EY_SPIRAL, ST_RAINBOW | ST_THIRD},
    /* MONASTARY: the abbot: the yellow crested hat and his beads */
    {RGB(120, 20, 30), RGB(230, 170, 30), RGB(205, 155, 110), EY_CLOSED, ST_HAT | ST_MALA},
};

/* ------------------------------------------------------------------- state --- */
#define NSTAR 72
static struct {
    float glow;                          /* follows the sound; fades slower with more ECHO */
    uint32_t drawn_at;                   /* when the scene was last drawn */
    uint32_t rng;
    uint8_t ready;
    struct {
        int16_t x, y, z;                 /* x, y -1024..1024; z 1..1024, far to near */
    } star[NSTAR];
} sc;

static int32_t sc_rand(int32_t n)
{
    sc.rng = sc.rng * 1103515245u + 12345u;
    return (int32_t)((sc.rng >> 16) % (uint32_t)n);
}

/* a star at a random place on the screen (most of the sky, not only behind the head), far away or anywhere */
static void star_new(uint32_t i, int far)
{
    int32_t z = far ? 1024 : 48 + sc_rand(976);
    int32_t sx = sc_rand(SC_W) - HEAD_X, sy = sc_rand(SC_H) - HEAD_Y;
    sc.star[i].x = (int16_t)(sx * z / 96);
    sc.star[i].y = (int16_t)(sy * z / 96);
    sc.star[i].z = (int16_t)z;
}

static void scene_init(void)
{
    uint32_t i;
    sin8_init();
    sc.rng = 0x1234567u;
    for (i = 0; i < NSTAR; i++)
        star_new(i, 0);
    sc.ready = 1;
}

/* ----------------------------------------------------------------- shapes --- */
/* a filled ellipse, row by row; c2 every `stripe` columns when stripe > 0; only its upper half when top */
static void ellipse(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t c, uint16_t c2, int32_t stripe, int top)
{
    int32_t y, x;
    if (rx < 1 || ry < 1)
        return;
    for (y = -ry; y <= (top ? 0 : ry); y++) {
        float f = 1.0f - (float)(y * y) / (float)(ry * ry);
        int32_t w = (int32_t)((float)rx * fm_sqrtf(f > 0.0f ? f : 0.0f) + 0.5f);
        cv_rect(cx - w, cy + y, 2 * w + 1, 1, c);
        if (stripe > 0)
            for (x = -w + (w % stripe); x <= w; x += stripe)
                cv_pset(cx + x, cy + y, c2);
    }
}

static void disc(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t c) { ellipse(cx, cy, rx, ry, c, 0, 0, 0); }

static void thick_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    cv_line(x0, y0, x1, y1, c);
    cv_line(x0, y0 + 1, x1, y1 + 1, c);
}

/* the robe: the shoulders below the head, with a sash across them (each row its own hue when rainbow) */
static void robe(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint32_t p, float s, uint32_t t)
{
    int32_t y;
    for (y = -ry; y <= ry; y++) {
        float f = 1.0f - (float)(y * y) / (float)(ry * ry);
        int32_t w = (int32_t)((float)rx * fm_sqrtf(f > 0.0f ? f : 0.0f) + 0.5f);
        int32_t sx = cx - (int32_t)(44.0f * s) + (y + ry), sw = (int32_t)(12.0f * s) + 1, x0, x1;
        uint16_t c = STYLE[p].flags & ST_RAINBOW ? hsv565(((uint32_t)(y + ry) * 24u + t / 4u) % 1536u, 220, 230)
                                                 : STYLE[p].robe;
        cv_rect(cx - w, cy + y, 2 * w + 1, 1, c);
        x0 = sx > cx - w ? sx : cx - w;   /* the sash, kept inside the robe */
        x1 = sx + sw < cx + w ? sx + sw : cx + w;
        if (x1 > x0)
            cv_rect(x0, cy + y, x1 - x0, 1, STYLE[p].sash);
    }
}

/* one eye at (x, y), scale s */
static void eye(uint32_t p, int32_t x, int32_t y, float s, int left, uint32_t t, int blink)
{
    int32_t k;
    switch (blink ? EY_CLOSED : STYLE[p].eyes) {
    case EY_STERN:
        ellipse(x, y, (int32_t)(7 * s) + 1, (int32_t)(4 * s) + 1, C_WHITE, 0, 0, 0);
        disc(x, y + 1, (int32_t)(3 * s) + 1, (int32_t)(3 * s) + 1, C_BLACK);
        break;
    case EY_SHADES:
        disc(x, y + 1, (int32_t)(12 * s) + 1, (int32_t)(8 * s) + 1, RGB(15, 15, 25));
        cv_line(x - (int32_t)(7 * s), y - (int32_t)(3 * s), x - (int32_t)(3 * s), y - (int32_t)(5 * s), RGB(150, 160, 200));
        break;
    case EY_WIDE: {
        /* the pupils glance about, and look up as the note goes up */
        int32_t note = ui_note, gx = SIN8[(t / 9u) & 255u] * 3 / 127,
                gy = note >= 0 ? clamp(-(note - 60) / 6, -4, 4) : 0;
        disc(x, y, (int32_t)(9 * s) + 1, (int32_t)(10 * s) + 1, C_WHITE);
        disc(x + (int32_t)(gx * s), y + (int32_t)(gy * s), (int32_t)(4 * s) + 1, (int32_t)(4 * s) + 1, C_BLACK);
        break;
    }
    case EY_SPIRAL:                      /* rings of colour, flowing inward */
        for (k = (int32_t)(10 * s) + 1; k > 0; k -= 2)
            disc(x, y, k, k, hsv565(((uint32_t)k * 180u + (left ? 0u : 768u) + t * 2u) % 1536u, 255, 255));
        break;
    default:                             /* closed, in meditation */
        cv_rect(x - (int32_t)(8 * s), y, (int32_t)(16 * s) + 1, s < 0.7f ? 1 : 2, C_BLACK);
        break;
    }
}

/* a monk with his head at (cx, cy), scale s; open is how far his mouth opens, mw its half width */
static void monk(uint32_t p, int32_t cx, int32_t cy, float s, int32_t open, int32_t mw, uint32_t t)
{
#define S(v) ((int32_t)((float)(v) * s))
    uint32_t f = STYLE[p].flags;
    int blink = (f & ST_BLINK) && (t + (uint32_t)cx * 37u) % 4100u < 130u;
    int32_t k, ex = S(16), ey = cy - S(9);
    robe(cx, cy + S(90), S(92), S(50), p, s, t);
    if (f & ST_MALA)                     /* prayer beads over the robe */
        for (k = -5; k <= 5; k++)
            disc(cx + S(k * 7), cy + S(56) + S(k * k) / 2, S(3) + 1, S(3) + 1, RGB(235, 200, 140));
    disc(cx, cy, S(44), S(50), STYLE[p].skin);
    disc(cx - S(44), cy + S(2), S(6) + 1, S(10) + 1, STYLE[p].skin);   /* the ears */
    disc(cx + S(44), cy + S(2), S(6) + 1, S(10) + 1, STYLE[p].skin);
    if (f & ST_HAT) {                    /* the yellow crested hat */
        ellipse(cx, cy - S(36), S(50), S(30), RGB(240, 190, 40), RGB(200, 140, 20), S(6) > 2 ? S(6) : 3, 1);
        cv_rect(cx - S(46), cy - S(37), S(92) + 1, S(5) + 1, RGB(200, 140, 20));
    }
    if (STYLE[p].eyes == EY_STERN && !blink) {   /* brows: stern */
        thick_line(cx - S(26), ey - S(12), cx - S(8), ey - S(7), RGB(60, 30, 20));
        thick_line(cx + S(26), ey - S(12), cx + S(8), ey - S(7), RGB(60, 30, 20));
    } else if (STYLE[p].eyes == EY_WIDE) {        /* brows: raised */
        thick_line(cx - S(26), ey - S(14), cx - S(16), ey - S(19), RGB(60, 30, 20));
        thick_line(cx - S(16), ey - S(19), cx - S(6), ey - S(15), RGB(60, 30, 20));
        thick_line(cx + S(26), ey - S(14), cx + S(16), ey - S(19), RGB(60, 30, 20));
        thick_line(cx + S(16), ey - S(19), cx + S(6), ey - S(15), RGB(60, 30, 20));
    }
    eye(p, cx - ex, ey, s, 1, t, blink);
    eye(p, cx + ex, ey, s, 0, t, blink);
    if (STYLE[p].eyes == EY_SHADES)      /* the bridge of the glasses */
        cv_rect(cx - S(5), ey - S(1), S(10) + 1, 2, RGB(15, 15, 25));
    if (f & ST_THIRD)
        disc(cx, cy - S(28), S(3) + 1, S(4) + 1, hsv565((t * 3u) % 1536u, 200, 255));
    cv_rect(cx - S(2), cy - S(4), S(4) + 1, S(14) + 1, RGB(200, 150, 100));   /* the nose */
    if (open > 1)
        disc(cx, cy + S(26), S(mw), S(open / 2 + 1), RGB(70, 20, 20));
    else
        cv_rect(cx - S(mw), cy + S(26), S(2 * mw) + 1, 2, RGB(70, 20, 20));
#undef S
}

/* ---------------------------------------------------------------- the sky --- */
/* the aura: plasma rings out of the head, its brightness 0..255 */
static void aura(uint32_t bright, uint32_t t)
{
    uint16_t pal[64];
    static uint16_t dx2[SC_W];
    static int8_t sx[SC_W];
    uint32_t i, x, y, t1 = t / 23u, t2 = t / 31u, t3 = t / 9u;
    for (i = 0; i < 64u; i++) {          /* the palette: a hue band that turns with time, brightness in waves */
        uint32_t wave = (uint32_t)(SIN8[(i * 8u) & 255u] + 128);
        pal[i] = swap16(hsv565((i * 24u + t / 3u) % 1536u, 230, div255(bright * (80u + div255(wave * 175u)))));
    }
    for (x = 0; x < SC_W; x++) {         /* x-only terms, shared by all rows */
        int32_t dx = (int32_t)x - HEAD_X;
        dx2[x] = (uint16_t)(dx * dx);
        sx[x] = SIN8[(x * 2u + t1) & 255u];
    }
    for (y = 0; y < SC_H; y++) {
        int32_t dy = (int32_t)y - HEAD_Y, dy2 = dy * dy, rowv = SIN8[(y * 3u + t2) & 255u];
        uint16_t *row = cv_px + y * SC_W;
        for (x = 0; x < SC_W; x++) {
            uint32_t r = ((uint32_t)dx2[x] + (uint32_t)dy2) >> 5;
            int32_t v = sx[x] + rowv + 2 * SIN8[(r - t3) & 255u];
            row[x] = pal[((uint32_t)(v + 512) >> 4) & 63u];
        }
    }
}

/* the stars: n of them, moving speed (z units a frame) */
static void stars(uint32_t n, int32_t speed, uint32_t tint)
{
    uint32_t i;
    for (i = 0; i < NSTAR; i++) {
        int32_t z0 = sc.star[i].z, z, x0, y0, x1, y1;
        z = z0 - speed;
        if (z < 8) {
            star_new(i, 1);
            continue;
        }
        sc.star[i].z = (int16_t)z;
        if (i >= n)
            continue;
        x1 = HEAD_X + sc.star[i].x * 96 / z;
        y1 = HEAD_Y + sc.star[i].y * 96 / z;
        if (x1 < -40 || x1 > SC_W + 40 || y1 < -40 || y1 > SC_H + 40) {
            star_new(i, 1);
            continue;
        }
        {
            uint32_t b = 255u - (uint32_t)z / 8u;            /* nearer is brighter */
            uint16_t c = hsv565(tint, 50, b);
            if (speed > 12) {                                 /* fast: streaks */
                x0 = HEAD_X + sc.star[i].x * 96 / z0;
                y0 = HEAD_Y + sc.star[i].y * 96 / z0;
                cv_line(x0, y0, x1, y1, hsv565(tint, 80, b * 3u / 4u));
            }
            cv_rect(x1, y1, z < 500 ? 2 : 1, z < 500 ? 2 : 1, c);
        }
    }
}

/* -------------------------------------------------------------- the ritual --- */
#define NRING 6
static struct {
    uint32_t t0;                         /* when it was struck (0: none) */
    uint8_t kind, v;                     /* 0 drum, 1 cymbals, 2 bell; its strength 0..255 */
} ring[NRING];
static uint32_t seen_nga, seen_sil, seen_bell;
static float rush;                       /* the cymbals' push on the stars, fading */

static void ring_add(uint32_t kind, uint32_t t)
{
    uint32_t i, k = 0, oldest = 0xFFFFFFFFu;
    for (i = 0; i < NRING; i++)          /* a free one, or the oldest */
        if (!ring[i].t0 || ring[i].t0 < oldest)
            oldest = ring[i].t0, k = i;
    ring[k].t0 = t ? t : 1u;
    ring[k].kind = (uint8_t)kind;
    ring[k].v = (uint8_t)(ui_hit_v > 1.0f ? 255u : (uint32_t)(ui_hit_v * 255.0f));
}

static void rings(uint32_t t)
{
    static const uint16_t LIFE[3] = {750, 450, 1400};
    uint32_t i, k;
    if (ui_hit_nga != seen_nga)
        seen_nga = ui_hit_nga, ring_add(0, t);
    if (ui_hit_sil != seen_sil) {
        seen_sil = ui_hit_sil, ring_add(1, t);
        rush = 1.0f;
    }
    if (ui_hit_bell != seen_bell)
        seen_bell = ui_hit_bell, ring_add(2, t);
    for (i = 0; i < NRING; i++) {
        uint32_t age = t - ring[i].t0, kind = ring[i].kind, n, b;
        int32_t rad;
        uint16_t c;
        if (!ring[i].t0)
            continue;
        if (age >= LIFE[kind]) {
            ring[i].t0 = 0;
            continue;
        }
        b = (LIFE[kind] - age) * (96u + div255(ring[i].v * 159u)) / LIFE[kind];   /* fading */
        rad = kind == 0u ? 24 + (int32_t)(age * 3u / 10u)                         /* the drum: slow, wide */
            : kind == 1u ? 30 + (int32_t)(age * 6u / 10u)                         /* the cymbals: fast */
                         : 66 + (int32_t)(age / 20u);                              /* the bell: round the head */
        c = kind == 0u ? hsv565(110, 220, b) : kind == 1u ? hsv565(200, 40, b) : hsv565(170, 90, b * 5u / 4u > 255u ? 255u : b * 5u / 4u);
        n = (uint32_t)rad * 3u / 2u + 16u;                                         /* points round it */
        if (n > 160u)
            n = 160u;
        for (k = 0; k < n; k++) {
            uint32_t a = (k * 256u / n + (kind == 2u ? age / 8u : 0u)) & 255u;
            int32_t x = HEAD_X + SIN8[(a + 64u) & 255u] * rad / 127, y = HEAD_Y + SIN8[a] * rad * 3 / (4 * 127);
            if (kind == 2u && (k & 3u))  /* the bell: sparks, not a line */
                continue;
            cv_rect(x, y, kind == 1u ? 1 : kind == 2u ? 3 : 2, kind == 2u ? 3 : 2, c);
        }
    }
}

/* ----------------------------------------------------------------- the scene --- */
/* the choir's places behind the first monk: x, scale; by how many join him */
static const struct {
    int16_t x;
    uint8_t s100;
} CHOIR[3][3] = {
    {{52, 50}},
    {{52, 50}, {188, 50}},
    {{22, 40}, {52, 50}, {188, 50}},
};

static void draw_scene(void)
{
    uint32_t t = plat_ms(), p = set.preset < NPRESET ? set.preset : 0u, monks = set.p[P_UNISON], i, extra;
    float level = ui_level, vow = ui_vowel, echo = (float)set.p[P_ECHO] / 127.0f;
    float spread = (float)set.p[P_SPREAD] / 127.0f, trip, lead = ui_lead > 1.0f ? 1.0f : ui_lead;
    /* the drone's look follows its sound: its envelope swells in over ~2 s and fades out over ~3 s */
    float dv = ui_drone > 1.0f ? 1.0f : ui_drone;
    uint32_t drone = dv < 0.02f ? 0u : eng.drone_count == 1 || (eng.drone_count == 0 && set.p[P_DRONE] == 1u) ? 1u : 2u,
             hum = 0u;
    float dl = (float)set.p[P_DLEVEL] / 127.0f * dv;
    /* the mouth sings with the played voice alone (the drone's monks hum behind him); the vowel shapes it,
     * rounded and narrow at 0 ("oo"), spread wide at 1 ("ee") */
    int32_t open = (int32_t)(fm_sqrtf(level > 1.0f ? 1.0f : level) * 22.0f * lead), mw = 10 + (int32_t)(vow * 12.0f);
    if (!sc.ready)
        scene_init();
    /* the glow: the sound, held longer the more it echoes */
    {
        float l = level * 1.8f, decay = 0.80f + 0.18f * echo;
        if (l > 1.0f)
            l = 1.0f;
        sc.glow = l > sc.glow * decay ? l : sc.glow * decay;
    }
    trip = monks > 1u ? (float)(monks - 1u) / 3.0f * (0.35f + 0.65f * sc.glow) : 0.0f;
    if (drone) {                         /* the drone: a slow breath under the aura, about 8 s a breath */
        float b = (float)SIN8[(t / 31u) & 255u] / 127.0f;
        trip += dl * (0.22f + 0.10f * b);
        if (trip > 1.0f)
            trip = 1.0f;
        hum = (uint32_t)(dv * (2.0f + dl * 3.0f + b * 1.5f));
    }
    cv_begin(SC_W, SC_H, C_BLACK);
    if (trip > 0.01f)
        aura((uint32_t)(trip * 230.0f), t);
    rush *= 0.85f;                       /* the cymbals' rush, gone in ~0.3 s */
    stars(10u + (uint32_t)(echo * 62.0f) + (uint32_t)(rush * 30.0f), 2 + (int32_t)(sc.glow * 30.0f + echo * 3.0f + rush * 18.0f),
          STYLE[p].flags & ST_RAINBOW ? (t / 2u) % 1536u : 1000u);
    rings(t);
    extra = monks > 1u ? monks - 1u : 0u;
    if (extra < drone)                   /* the drone's monks, when the choir has fewer */
        extra = drone;
    if (extra > 3u)
        extra = 3u;
    for (i = 0; i < extra; i++) {        /* the choir, behind him; SPREAD sizes their heads apart */
        float s = (float)CHOIR[extra - 1u][i].s100 / 100.0f * (1.0f + spread * (i & 1u ? 0.3f : -0.25f));
        int32_t cx = CHOIR[extra - 1u][i].x, o = (int32_t)((float)open * s * 1.6f), sink = 0;
        if (i < drone && (int32_t)hum > o)   /* a drone monk hums, his mouth a little open */
            o = (int32_t)hum;
        if (i >= (monks > 1u ? monks - 1u : 0u))   /* the drone's own monks rise in and sink away with it */
            sink = (int32_t)((1.0f - dv) * 70.0f);
        monk(p, cx, HEAD_Y + (int32_t)((1.0f - s) * 64.0f) + sink, s, o, mw, t + i * 977u);
    }
    monk(p, HEAD_X, HEAD_Y, 1.0f, open, mw, t);
    cv_blit(0, SC_Y);
    sc.drawn_at = t;
}

/* the scene moves on its own: 1 when it is due a frame (about 30 a second while there is sound or an aura or
 * the stars are fast, 15 at rest) */
static int scene_due(void)
{
    uint32_t now = plat_ms(), every = sc.glow > 0.02f || set.p[P_UNISON] > 1u || ui_drone > 0.02f || ritual_run() || rush > 0.02f ||
                                          STYLE[set.preset].flags & ST_RAINBOW
                                          ? 33u : 66u;
    return now - sc.drawn_at >= every;
}
