/*
 * cool-s - Draw the legendary Cool S in your terminal
 *
 * Copyright (C) 2026 Jeremy Bell
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * "Find what you love and let it kill you. Let it drain you of your all.
 *  Let it cling onto your back and weigh you down into eventual nothingness.
 *  Let it kill you and let it devour your remains.
 *  For all things will kill you, both slowly and fastly, but it's much better to be killed by a lover."
 *  - Bukowski
 *
 * Inspired by `sl` (steam locomotive).
 *
 * Build:   cc -O2 -o cool-s src/cool-s.c -lm
 *
 * How it is put together
 * ----------------------
 *  1. Canvas    three layers per frame: `px` (light, 1x2 per cell), `dots`
 *               (braille, 2x4 per cell) and `txt` (characters). compose()
 *               flattens them into `scr`, a plain grid of character + colors.
 *  2. The S     14 segments in unit coordinates, x 0..4 and y 0..10.
 *  3. Effects   one function each, listed in the FX table. Adding one means
 *               writing fx_something(t, dt) and adding a row to the table.
 *  4. App       intro -> flash -> effects, plus the playground and lessons.
 *  5. Outputs   the terminal driver, or (with -DCOOL_S_LIB) the cs_*
 *               functions that the website and scripts/render_media.py use.
 *               Everything above step 5 is the same code in all of them.
 */
#ifndef COOL_S_VERSION
#define COOL_S_VERSION "2.0.0"
#endif

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE
#endif
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ==== 0. Small helpers ==================================================== */
#define PI 3.14159265f
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

typedef struct { float r, g, b; } Col;

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static int   mini(int a, int b) { return a < b ? a : b; }
static int   maxi(int a, int b) { return a > b ? a : b; }
static float fract(float v) { return v - floorf(v); }
static float smooth(float a, float b, float v) {
    v = clampf((v - a) / (b - a), 0, 1);
    return v * v * (3 - 2 * v);
}

static Col rgb(float r, float g, float b) { Col c = { r, g, b }; return c; }
static Col hex(uint32_t h) {
    return rgb((float)(h >> 16 & 255) / 255.f, (float)(h >> 8 & 255) / 255.f, (float)(h & 255) / 255.f);
}
static Col mul(Col c, float k) { return rgb(c.r * k, c.g * k, c.b * k); }
static Col add(Col a, Col b) { return rgb(a.r + b.r, a.g + b.g, a.b + b.b); }
static Col mix(Col a, Col b, float t) { return add(mul(a, 1 - t), mul(b, t)); }
static Col cmax(Col a, Col b) { return rgb(maxf(a.r, b.r), maxf(a.g, b.g), maxf(a.b, b.b)); }
static float luma(Col c) { return c.r * .30f + c.g * .59f + c.b * .11f; }
static Col hue(float h) {
    h = fract(h) * 6;
    return rgb(clampf(fabsf(h - 3) - 1, 0, 1), clampf(2 - fabsf(h - 2), 0, 1), clampf(2 - fabsf(h - 4), 0, 1));
}
static const Col WHITE = { 1, 1, 1 };

static uint32_t rng_state = 0x5C001;
static uint32_t rnd_u32(void) {
    rng_state ^= rng_state << 13; rng_state ^= rng_state >> 17; rng_state ^= rng_state << 5;
    return rng_state;
}
static float rnd(void) { return (float)(rnd_u32() >> 8) / 16777216.f; }           /* 0..1  */
static float rnds(void) { return rnd() * 2 - 1; }                                 /* -1..1 */
static int   rndi(int n) { return n > 0 ? (int)(rnd_u32() % (uint32_t)n) : 0; }

static float hash2(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) >> 8) / 16777216.f;
}
static float noise2(float x, float y) {
    float fx = floorf(x), fy = floorf(y);
    int ix = (int)fx, iy = (int)fy;
    x -= fx; y -= fy;
    x = x * x * (3 - 2 * x); y = y * y * (3 - 2 * y);
    float a = hash2(ix, iy), b = hash2(ix + 1, iy), c = hash2(ix, iy + 1), d = hash2(ix + 1, iy + 1);
    return (a + (b - a) * x) * (1 - y) + (c + (d - c) * x) * y;
}

/* ==== Options shared by every output ====================================== */
enum { STYLE_NEON, STYLE_MARKER, STYLE_CLASSIC, N_STYLES };
static const char *const STYLE_NAME[N_STYLES] = { "neon", "marker", "classic" };

static struct {
    int   style;       /* STYLE_* */
    int   theme;
    float scale;       /* rows per unit, 0 = fit the terminal */
    float unit_time;   /* seconds of pen travel per unit of line */
    int   sparks;
    int   colors;      /* 0 = none, 16, 256, 1 << 24 */
    int   utf8;
    int   solid;       /* paint black instead of leaving the terminal's own background */
    float speed;
    char  tag[64];
} O = { STYLE_NEON, 0, 0, .12f, 1, 1 << 24, 1, 0, 1, "" };

/* ==== Themes: seven colors, one per construction stage ==================== */
typedef struct { const char *name; uint32_t c[7]; } Theme;
static const Theme THEMES[] = {
    { "classic",   { 0xffffff, 0xffffff, 0x3df5ff, 0xffe94a, 0x5dff6b, 0xff5df0, 0xff4d4d } },
    { "neon",      { 0xff2d95, 0xff5fd2, 0xb56bff, 0x5b8cff, 0x2de2ff, 0x5b8cff, 0xb56bff } },
    { "vapor",     { 0xff71ce, 0xff9ad8, 0xb967ff, 0x01cdfe, 0x05ffa1, 0xfffb96, 0xff9a76 } },
    { "hotrod",    { 0xfff3b0, 0xffd23f, 0xff9f1c, 0xff6b0a, 0xf2350c, 0xff6b0a, 0xffb627 } },
    { "matrix",    { 0xd6ffd9, 0x8dff9a, 0x39ff5a, 0x12d940, 0x0aa82f, 0x12d940, 0x7dff8c } },
    { "ice",       { 0xffffff, 0xd8f6ff, 0x9be7ff, 0x5cc8ff, 0x3d8bff, 0x5cc8ff, 0xb8f0ff } },
    { "handheld",  { 0xe0f8cf, 0xc4e8a0, 0x9bcf6a, 0x86c06c, 0x5a9a5a, 0x86c06c, 0xc4e8a0 } },
    { "bloodmoon", { 0xffffff, 0xffc9c9, 0xff6b6b, 0xff1f3d, 0xb3001b, 0xff1f3d, 0xff8f8f } },
    { "bubblegum", { 0xffe3f1, 0xffb3d9, 0xff7ac0, 0xff4fa3, 0xc77dff, 0xff7ac0, 0xffc2e2 } },
    { "goldchain", { 0xfff8dc, 0xffe58a, 0xffcf40, 0xe0a526, 0xb8801a, 0xe0a526, 0xffe07a } },
    { "slime",     { 0xf4ff9c, 0xd9ff3d, 0xa6ff00, 0x5ee000, 0x9b30ff, 0x5ee000, 0xccff66 } },
    { "santeria",  { 0xffe66d, 0xffb347, 0xff7b54, 0xf6416c, 0xa3339c, 0x3fc1c9, 0xffd56b } },
    { "ballpoint", { 0x6f8dff, 0x5b7cff, 0x4a6bff, 0x3f5dff, 0x5b7cff, 0x7c96ff, 0x93a8ff } },
    { "mono",      { 0xffffff, 0xf0f0f0, 0xd0d0d0, 0xb8b8b8, 0x9a9a9a, 0xc8c8c8, 0xf0f0f0 } },
};
#define N_THEMES COUNT(THEMES)

static Col stage_col(int stage) { return hex(THEMES[O.theme].c[(stage - 1) % 7]); }
static Col grad(float t) {                       /* the seven colors as a loop */
    t = fract(t) * 7;
    int i = (int)t;
    return mix(hex(THEMES[O.theme].c[i % 7]), hex(THEMES[O.theme].c[(i + 1) % 7]), t - (float)i);
}

/* ==== 1. Canvas =========================================================== */
#define MAXW 400
#define MAXH 160
typedef struct { uint32_t ch, fg, bg; } Cell;    /* colors 0xRRGGBB, NOBG = leave alone */
#define NOBG 0xff000000u

static int W = 80, H = 24;                       /* cells */
#define DW (W * 2)                               /* braille dots */
#define DH (H * 4)
static Cell     scr[MAXW * MAXH];
static Col      px[MAXW * MAXH * 2];
static uint8_t  dots[MAXW * MAXH];
static Col      ink[MAXW * MAXH];
static uint32_t txt[MAXW * MAXH];
static Col      txt_col[MAXW * MAXH];
static int      ink_additive;                    /* overlapping strokes add up (VHS color split) */
static int      px_is_backdrop;                  /* px holds scenery: leave it out when there is no color */

static void canvas_clear(void) {
    size_t n = (size_t)(W * H);
    memset(px, 0, n * 2 * sizeof px[0]);
    memset(dots, 0, n);
    memset(ink, 0, n * sizeof ink[0]);
    memset(txt, 0, n * sizeof txt[0]);
    ink_additive = 0;
    px_is_backdrop = 0;
}

static void dot(int x, int y, Col c) {
    static const uint8_t BIT[4][2] = { { 1, 8 }, { 2, 16 }, { 4, 32 }, { 64, 128 } };
    if (x < 0 || y < 0 || x >= DW || y >= DH) return;
    int i = (y >> 2) * W + (x >> 1);
    ink[i] = ink_additive && dots[i] ? cmax(ink[i], c) : c;
    dots[i] |= BIT[y & 3][x & 1];
}
static void light(int x, int y, Col c) {         /* additive */
    if (x < 0 || y < 0 || x >= W || y >= H * 2) return;
    px[y * W + x] = add(px[y * W + x], c);
}
static void paint(int x, int y, Col c, float a) { /* opaque */
    if (x < 0 || y < 0 || x >= W || y >= H * 2) return;
    px[y * W + x] = mix(px[y * W + x], c, clampf(a, 0, 1));
}
static void put(int x, int y, uint32_t ch, Col c) {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    txt[y * W + x] = ch;
    txt_col[y * W + x] = c;
}
static void text(int x, int y, const char *s, Col c) {
    for (; *s; s++, x++) put(x, y, (uint8_t)*s, c);
}
static void text_mid(int y, const char *s, Col c) { text((W - (int)strlen(s)) / 2, y, s, c); }

static uint32_t pack(Col c) {
    int r = (int)(clampf(c.r, 0, 1) * 255 + .5f), g = (int)(clampf(c.g, 0, 1) * 255 + .5f),
        b = (int)(clampf(c.b, 0, 1) * 255 + .5f);
    return (uint32_t)(r << 16 | g << 8 | b);
}
/* Backgrounds are rounded so slow fades do not repaint every cell on every frame. */
static uint32_t pack_bg(Col c) {
    uint32_t v = pack(c);
    if (O.solid ? 0 : (v >> 16) < 7 && (v >> 8 & 255) < 7 && (v & 255) < 7) return NOBG;
    return v & 0xfcfcfc;
}

static void compose(void) {
    static const char RAMP[] = " .:-=+*#%@";
    int glow = O.colors >= 256;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int i = y * W + x;
            Col a = px[2 * y * W + x], b = px[(2 * y + 1) * W + x];
            Cell c = { ' ', 0xffffff, O.solid && O.colors ? 0 : NOBG };
            if (glow) c.bg = pack_bg(mul(add(a, b), .5f));
            if (txt[i]) {
                c.ch = txt[i]; c.fg = pack(txt_col[i]);
            } else if (dots[i]) {
                c.fg = pack(ink[i]);
                if (O.utf8) c.ch = 0x2800u + dots[i];
                else {
                    int n = 0;
                    for (int d = dots[i]; d; d &= d - 1) n++;
                    c.ch = (uint32_t)(n > 4 ? '#' : n > 2 ? '*' : n > 1 ? ':' : '.');
                }
            } else if (glow) {
                uint32_t pa = pack_bg(a), pb = pack_bg(b);
                if (O.utf8 && pa != pb) {
                    if (pa == NOBG)      { c.ch = 0x2584; c.fg = pb; c.bg = NOBG; }   /* lower half */
                    else                 { c.ch = 0x2580; c.fg = pa; c.bg = pb; }     /* upper half */
                } else c.bg = O.utf8 ? pa : c.bg;
            } else if (!px_is_backdrop) {
                float l = luma(mul(add(a, b), .5f));
                if (l > .08f) {
                    c.ch = (uint32_t)RAMP[mini(9, (int)(l * 10))];
                    c.fg = pack(mul(add(a, b), .5f / maxf(l, .3f)));
                }
            }
            scr[i] = c;
        }
}

/* ==== Lines, particles ==================================================== */
/* Distance from a point to a segment; *t is where along it, 0..1. */
static float seg_dist(float px_, float py_, float ax, float ay, float bx, float by, float *t) {
    float dx = bx - ax, dy = by - ay, l = dx * dx + dy * dy;
    float k = l > 1e-6f ? clampf(((px_ - ax) * dx + (py_ - ay) * dy) / l, 0, 1) : 0;
    float ex = px_ - ax - dx * k, ey = py_ - ay - dy * k;
    *t = k;
    return sqrtf(ex * ex + ey * ey);
}

typedef Col (*Shade)(float t, const void *arg);
static Col shade_flat(float t, const void *arg) { (void)t; return *(const Col *)arg; }

/* One stroke in dot coordinates, in the current style. */
static void stroke(float ax, float ay, float bx, float by, float thick, float glow, float alpha,
                   int style, Shade sh, const void *arg) {
    float x0 = minf(ax, bx), x1 = maxf(ax, bx), y0 = minf(ay, by), y1 = maxf(ay, by), t;
    if (x1 < -200 || y1 < -200 || x0 > DW + 200 || y0 > DH + 200) return;

    if (glow > 0 && O.colors >= 256) {
        float R = thick * 2.2f + 7, k = glow * alpha;
        int X0 = maxi(0, (int)((x0 - R) / 2)), X1 = mini(W - 1, (int)((x1 + R) / 2));
        int Y0 = maxi(0, (int)((y0 - R) / 2)), Y1 = mini(H * 2 - 1, (int)((y1 + R) / 2));
        for (int y = Y0; y <= Y1; y++)
            for (int x = X0; x <= X1; x++) {
                float d = seg_dist((float)x * 2 + 1, (float)y * 2 + 1, ax, ay, bx, by, &t);
                if (d >= R) continue;
                d = 1 - d / R;
                int i = y * W + x;
                px[i] = cmax(px[i], mul(sh(t, arg), d * d * k));
            }
    }
    if (style == STYLE_MARKER) {
        float hw = maxf(thick * 1.25f, 1.6f);
        int X0 = maxi(0, (int)((x0 - hw) / 2) - 1), X1 = mini(W - 1, (int)((x1 + hw) / 2) + 1);
        int Y0 = maxi(0, (int)((y0 - hw) / 2) - 1), Y1 = mini(H * 2 - 1, (int)((y1 + hw) / 2) + 1);
        for (int y = Y0; y <= Y1; y++)
            for (int x = X0; x <= X1; x++) {
                float d = seg_dist((float)x * 2 + 1, (float)y * 2 + 1, ax, ay, bx, by, &t);
                float cov = clampf((hw - d) * .5f + .5f, 0, 1);
                if (cov > 0) paint(x, y, sh(t, arg), cov * alpha);
            }
        return;
    }
    if (style == STYLE_CLASSIC) {
        float dx = bx - ax, dy = by - ay;
        int n = (int)(maxf(fabsf(dx) / 2, fabsf(dy) / 4) * 2) + 1;
        char g = fabsf(dy) > 2.2f * fabsf(dx) ? '|' : fabsf(dx) > 2.2f * fabsf(dy) ? '-' : dx * dy > 0 ? '\\' : '/';
        for (int i = 0; i <= n; i++) {
            float k = (float)i / (float)n;
            put((int)floorf((ax + dx * k) / 2), (int)floorf((ay + dy * k) / 4), (uint32_t)g, mul(sh(k, arg), alpha));
        }
        return;
    }
    float hw = maxf(thick * .5f, .71f);
    int X0 = maxi(0, (int)floorf(x0 - hw)), X1 = mini(DW - 1, (int)ceilf(x1 + hw));
    int Y0 = maxi(0, (int)floorf(y0 - hw)), Y1 = mini(DH - 1, (int)ceilf(y1 + hw));
    for (int y = Y0; y <= Y1; y++)
        for (int x = X0; x <= X1; x++)
            if (seg_dist((float)x + .5f, (float)y + .5f, ax, ay, bx, by, &t) <= hw)
                dot(x, y, mul(sh(t, arg), alpha));
}
static void line(float ax, float ay, float bx, float by, float thick, float glow, Col c) {
    stroke(ax, ay, bx, by, thick, glow, 1, O.style == STYLE_CLASSIC ? STYLE_CLASSIC : STYLE_NEON, shade_flat, &c);
}

typedef struct { float x, y, vx, vy, life, max, grav, drag; Col c; char ch; } Part;
#define MAX_PARTS 1600
static Part parts[MAX_PARTS];
static int  part_next;

static Part *spawn(float x, float y, float vx, float vy, float life, float grav, Col c) {
    Part *p = &parts[part_next];
    part_next = (part_next + 1) % MAX_PARTS;
    memset(p, 0, sizeof *p);
    p->x = x; p->y = y; p->vx = vx; p->vy = vy;
    p->life = p->max = life; p->grav = grav; p->drag = .6f; p->c = c;
    return p;
}
static void burst(float x, float y, int n, float speed, Col c) {
    if (!O.sparks) return;
    for (int i = 0; i < n; i++) {
        float a = rnd() * 2 * PI, v = speed * (.3f + rnd());
        spawn(x, y, cosf(a) * v, sinf(a) * v - speed * .4f, .35f + rnd() * .8f, 45, mix(c, WHITE, rnd() * .6f));
    }
}
static void parts_clear(void) { memset(parts, 0, sizeof parts); }
static void parts_step(float dt) {
    static const char SC[] = "`'.+*";
    for (int i = 0; i < MAX_PARTS; i++) {
        Part *p = &parts[i];
        if (p->life <= 0) continue;
        p->life -= dt;
        p->vy += p->grav * dt;
        p->vx -= p->vx * p->drag * dt; p->vy -= p->vy * p->drag * dt;
        p->x += p->vx * dt; p->y += p->vy * dt;
        if (p->life <= 0 || p->x < -20 || p->x > DW + 20 || p->y > DH + 20) { p->life = 0; continue; }
        float k = clampf(p->life / p->max, 0, 1);
        Col c = mul(p->c, .35f + .65f * k);
        int cx = (int)floorf(p->x / 2), cy = (int)floorf(p->y / 4);
        if (p->ch) put(cx, cy, (uint8_t)p->ch, c);
        else if (O.style == STYLE_CLASSIC || !O.utf8) {
            if (cx >= 0 && cy >= 0 && cx < W && cy < H && !txt[cy * W + cx]) put(cx, cy, (uint8_t)SC[(int)(k * 4.9f)], c);
        } else {
            dot((int)p->x, (int)p->y, c);
            light(cx, (int)floorf(p->y / 2), mul(c, .22f * k));
        }
    }
}

/* ==== 2. The Cool S ======================================================= */
/*
 *        2        unit coordinates: x 0..4 across, y 0..10 down
 *      /   \      y 2..4   top bars       y 6..8   bottom bars
 *     0  2  4     y 4..6   the crossing   y 0..2 / 8..10  the points
 *
 * f0..f1 is where each segment sits along the ribbon. Follow the pen from one
 * loose end to the other and the S turns out to be two identical chains of
 * seven segments, each the other one rotated 180 degrees. That is what lets
 * light run around it forever.
 */
typedef struct { float x0, y0, x1, y1; int stage; float f0, f1; } Seg;
#define FL 15.899f                               /* length of one chain, in units */
static const Seg SEGS[14] = {
    { 0, 2, 0, 4,  1,  6.828f / FL,  4.828f / FL },
    { 2, 2, 2, 4,  1,  0,            2.000f / FL },
    { 4, 2, 4, 4,  1, 12.485f / FL, 14.485f / FL },
    { 0, 6, 0, 8,  2, 14.485f / FL, 12.485f / FL },
    { 2, 6, 2, 8,  2,  2.000f / FL,  0           },
    { 4, 6, 4, 8,  2,  4.828f / FL,  6.828f / FL },
    { 0, 4, 2, 6,  3,  4.828f / FL,  2.000f / FL },
    { 2, 4, 4, 6,  3,  2.000f / FL,  4.828f / FL },
    { 0, 2, 2, 0,  4,  6.828f / FL,  9.657f / FL },
    { 4, 2, 2, 0,  4, 12.485f / FL,  9.657f / FL },
    { 0, 8, 2, 10, 5, 12.485f / FL,  9.657f / FL },
    { 4, 8, 2, 10, 5,  6.828f / FL,  9.657f / FL },
    { 0, 6, 1, 5,  6, 14.485f / FL,  1           },
    { 4, 4, 3, 5,  7, 14.485f / FL,  1           },
};
static const float OUTLINE[12][2] = {
    { 2, 0 }, { 4, 2 }, { 4, 4 }, { 3, 5 }, { 4, 6 }, { 4, 8 }, { 2, 10 }, { 0, 8 }, { 0, 6 }, { 1, 5 }, { 0, 4 }, { 0, 2 }
};

enum { C_STAGE, C_FLOW, C_RAINBOW, C_SOLID, C_WHITEHOT };
typedef struct {
    float cx, cy, u;                             /* center and dots per unit */
    float rot, yaw, pitch, z;                    /* radians; z in units */
    float prog;                                  /* how many of the 14 segments are drawn */
    float phase, alpha, glow, thick;             /* thick 0 = automatic */
    int   mode, style;
    Col   col;
} S;

static float fit_unit(void) {
    float u = minf((float)(DH - 14) / 10.4f, (float)(DW - 8) / 5.f);
    if (O.scale > 0) u = minf(u, O.scale * 4);
    return maxf(u, 1.2f);
}
static S main_s(void) {
    S s;
    memset(&s, 0, sizeof s);
    s.cx = (float)DW / 2; s.cy = (float)(DH - 8) / 2;
    s.u = fit_unit();
    if (O.style == STYLE_CLASSIC && s.u >= 4) {  /* ASCII lives on whole cells */
        s.u = floorf(s.u / 4) * 4;
        s.cx = floorf(s.cx / 2) * 2; s.cy = floorf(s.cy / 4) * 4;
    }
    s.prog = 14; s.alpha = 1; s.glow = .62f;
    s.style = O.style;
    return s;
}

typedef struct { const S *s; const Seg *g; } SegArg;
static Col shade_seg(float t, const void *arg) {
    const S *s = ((const SegArg *)arg)->s;
    const Seg *g = ((const SegArg *)arg)->g;
    float f = g->f0 + (g->f1 - g->f0) * t;
    switch (s->mode) {
    case C_FLOW: {
        float d = fract(s->phase - f);           /* 0 at the head, growing along the tail */
        float k = d < .45f ? 1 - d / .45f : d > .97f ? (d - .97f) / .03f : 0;
        return mix(mul(grad(f * .9f - s->phase * .2f), .55f + .45f * k), WHITE, k * k * k * .9f);
    }
    case C_RAINBOW: return hue(f * .8f - s->phase);
    case C_SOLID:   return s->col;
    case C_WHITEHOT: return mix(stage_col(g->stage), WHITE, s->phase);
    default:        return stage_col(g->stage);
    }
}

static void project(const S *s, float x, float y, float *ox, float *oy) {
    float X = x - 2, Y = y - 5, Z = s->z, k;
    k = X * cosf(s->yaw) + Z * sinf(s->yaw); Z = -X * sinf(s->yaw) + Z * cosf(s->yaw); X = k;
    k = Y * cosf(s->pitch) - Z * sinf(s->pitch); Z = Y * sinf(s->pitch) + Z * cosf(s->pitch); Y = k;
    k = X * cosf(s->rot) - Y * sinf(s->rot); Y = X * sinf(s->rot) + Y * cosf(s->rot); X = k;
    k = s->u * 16 / (16 + Z);
    *ox = s->cx + X * k;
    *oy = s->cy + Y * k;
}
static float s_thick(const S *s) { return s->thick > 0 ? s->thick : maxf(1.6f, s->u * .24f); }

/* Upright ASCII S on whole cells, n rows per unit, 8n columns by 10n rows. */
static void classic_s(int ox, int oy, int n, const S *s) {
    for (int i = 0; i < 14; i++) {
        const Seg *g = &SEGS[i];
        SegArg arg = { s, g };
        float p = clampf(s->prog - (float)i, 0, 1);
        if (p <= 0) continue;
        int down = g->y1 > g->y0, rows = (int)fabsf(g->y1 - g->y0) * n, top = (int)minf(g->y0, g->y1) * n;
        int slope = g->x0 == g->x1 ? 0 : (g->x1 > g->x0) == down ? 1 : -1;
        int xtop = (int)(down ? g->x0 : g->x1) * 2 * n;
        for (int r = 0; r < rows; r++) {
            float t = ((float)r + .5f) / (float)rows;
            if (!down) t = 1 - t;
            if (t > p) continue;
            int x = slope > 0 ? xtop + 2 * r : slope < 0 ? xtop - 2 - 2 * r : (int)g->x0 * (4 * n - 1) / 2;
            char c = slope > 0 ? '\\' : slope < 0 ? '/' : '|';
            Col k = mul(shade_seg(t, &arg), s->alpha);
            put(ox + x, oy + top + r, (uint8_t)c, k);
            put(ox + x + 1, oy + top + r, (uint8_t)c, k);
        }
    }
}

static void draw_s(const S *s) {
    int flat = s->rot == 0 && s->yaw == 0 && s->pitch == 0 && s->z == 0;
    if (s->style == STYLE_CLASSIC && flat && s->u >= 3.9f) {
        int n = (int)(s->u / 4 + .02f);
        classic_s((int)(s->cx / 2) - 4 * n, (int)floorf(s->cy / 4) - 5 * n, n, s);
        return;
    }
    for (int i = 0; i < 14; i++) {
        float p = clampf(s->prog - (float)i, 0, 1), ax, ay, bx, by;
        if (p <= 0) continue;
        const Seg *g = &SEGS[i];
        Seg cut = *g;
        cut.x1 = g->x0 + (g->x1 - g->x0) * p; cut.y1 = g->y0 + (g->y1 - g->y0) * p;
        cut.f1 = g->f0 + (g->f1 - g->f0) * p;
        SegArg arg = { s, &cut };
        project(s, cut.x0, cut.y0, &ax, &ay);
        project(s, cut.x1, cut.y1, &bx, &by);
        stroke(ax, ay, bx, by, s_thick(s), s->glow, s->alpha, s->style, shade_seg, &arg);
    }
}
/* A random point on the drawn S, in dots. */
static void point_on_s(const S *s, float *x, float *y) {
    const Seg *g = &SEGS[rndi(14)];
    float t = rnd();
    project(s, g->x0 + (g->x1 - g->x0) * t, g->y0 + (g->y1 - g->y0) * t, x, y);
}
static void pen_tip(const S *s, float *x, float *y) {
    int i = mini(13, maxi(0, (int)s->prog));
    float t = clampf(s->prog - (float)i, 0, 1);
    project(s, SEGS[i].x0 + (SEGS[i].x1 - SEGS[i].x0) * t, SEGS[i].y0 + (SEGS[i].y1 - SEGS[i].y0) * t, x, y);
}
static int inside_s(float x, float y) {
    int in = 0;
    for (int i = 0, j = 11; i < 12; j = i++) {
        const float *a = OUTLINE[i], *b = OUTLINE[j];
        if ((a[1] > y) != (b[1] > y) && x < (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) + a[0]) in = !in;
    }
    return in;
}

/* ==== 3. Effects ========================================================== */
/*
 * Every effect is fx_name(t, dt): t is seconds since it started and is 0 on
 * the first call, which is when it should set itself up. It draws into an
 * already cleared canvas. Effects with a length end by themselves; the others
 * run until a key is pressed.
 */
static struct { float x, y; int down; } mouse = { -1, -1, 0 };
static int  post_shift[MAXH];                    /* sideways row shift applied after compose() */
static char quip_text[80] = "~ the Cool S ~";

static const char *const QUIPS[] = {
    "~ the Cool S ~",
    "no adult invented it",
    "14 lines, zero rules",
    "taught by kids, to kids, forever",
    "this will be on the test",
    "see me after class",
    "be kind, rewind",
    "borrowed pen, never returned",
    "rotate 180 degrees. you're welcome.",
    "your old desk remembers",
    "nobody knows. that's the thing.",
    "drawn during a math test, probably",
    "do not pass this note",
    "possibly invented by medieval monks",
    "ask your mom to get off the phone first",
    "question authority, sharpen pencils",
};
static void new_quip(void) {
    snprintf(quip_text, sizeof quip_text, "%s", O.tag[0] ? O.tag : QUIPS[rndi(COUNT(QUIPS))]);
}
static void tagline(float t) {                   /* typed out under the S */
    int n = (int)strlen(quip_text), shown = mini(n, (int)(t * 28));
    char buf[80];
    memcpy(buf, quip_text, (size_t)shown);
    buf[shown] = 0;
    text((W - n) / 2, H - 2, buf, grad(.45f));
}

static void fx_flow(float t, float dt) {
    S s = main_s();
    s.mode = C_FLOW; s.phase = t * .32f;
    draw_s(&s);
    if (O.sparks && rnd() < dt * 7) {
        float x, y;
        point_on_s(&s, &x, &y);
        spawn(x, y, rnds() * 6, -8 - rnd() * 12, .5f + rnd() * .6f, 0, mix(grad(rnd()), WHITE, .4f));
    }
    tagline(t);
}

static void fx_rainbow(float t, float dt) {
    (void)dt;
    for (int k = 0; k < 7; k++) {
        float e = fract(t * .16f + (float)k / 7);
        S s = main_s();
        s.u *= 1 + e * e * 6;
        s.thick = 1.5f; s.glow = 0; s.alpha = powf(1 - e, 1.3f) * .75f * smooth(0, .12f, e);
        s.mode = C_RAINBOW; s.phase = t * .25f - e * 1.2f;
        if (s.style == STYLE_CLASSIC) s.style = STYLE_NEON;
        draw_s(&s);
    }
    S s = main_s();
    s.mode = C_RAINBOW; s.phase = t * .45f; s.glow = .8f;
    draw_s(&s);
    tagline(t);
}

/* The old DOOM fire trick, with the S as the firewood. */
static float heat[MAXW * MAXH * 2];
static void fx_fire(float t, float dt) {
    static float acc;
    int h = H * 2;
    if (t == 0) { memset(heat, 0, sizeof heat); acc = 0; }
    S s = main_s();
    s.mode = C_SOLID; s.glow = 0;
    s.col = O.theme ? mix(hex(THEMES[O.theme].c[1]), WHITE, .6f) : rgb(1, .93f, .7f);
    float cool = 1.35f / (float)h;
    for (acc += dt; acc > 0; acc -= 1.f / 40) {
        for (int x = 0; x < W; x++)
            heat[(h - 1) * W + x] = .55f + .45f * noise2((float)x * .13f, t * 1.7f);
        for (int i = 0; i < W; i++) {            /* embers along the strokes */
            float x, y;
            point_on_s(&s, &x, &y);
            int cx = (int)(x / 2), cy = (int)(y / 2);
            if (cx >= 0 && cx < W && cy >= 0 && cy < h) heat[cy * W + cx] = maxf(heat[cy * W + cx], .55f + rnd() * .35f);
        }
        for (int y = 0; y < h - 1; y++)
            for (int x = 0; x < W; x++) {
                float k = rnd();                 /* mostly straight up, a little sideways */
                int from = maxi(0, mini(W - 1, x + (k < .22f ? -1 : k > .78f ? 1 : 0)));
                heat[y * W + x] = maxf(0, heat[(y + 1) * W + from] - rnd() * 2 * cool);
            }
    }
    for (int i = 0; i < W * h; i++) {
        int x = i % W, y = i / W;                /* soften, or it looks like static */
        float v = heat[i] * .28f + (heat[x ? i - 1 : i] + heat[x < W - 1 ? i + 1 : i]) * .16f
                + (heat[y ? i - W : i] + heat[y < h - 1 ? i + W : i]) * .20f;
        Col c;
        if (O.theme == 0) c = rgb(clampf(v * 2.6f, 0, 1), clampf(v * 2.4f - .75f, 0, 1), clampf(v * 3 - 2.1f, 0, 1));
        else {
            const uint32_t *k = THEMES[O.theme].c;
            c = v < .4f ? mul(hex(k[4]), v / .4f) : v < .75f ? mix(hex(k[4]), hex(k[2]), (v - .4f) / .35f)
                                                  : mix(hex(k[2]), hex(k[0]), (v - .75f) / .25f);
        }
        px[i] = mul(c, smooth(.04f, .2f, v));
    }
    draw_s(&s);
    if (O.sparks && rnd() < dt * 20)
        spawn(rnd() * (float)DW, (float)DH - 4, rnds() * 14, -30 - rnd() * 50, 1 + rnd(), -8, rgb(1, .7f, .25f));
}

static void fx_matrix(float t, float dt) {
    static float head[MAXW], speed[MAXW], lit[MAXW * MAXH], acc;
    static uint8_t glyph[MAXW * MAXH];
    static const char G[] = "0123456789ABCDEFSSS$#%&*+=<>:;[]{}|/\\";
    if (t == 0) {
        memset(lit, 0, sizeof lit);
        acc = 0;
        for (int x = 0; x < MAXW; x++) { head[x] = -rnd() * (float)H * 1.3f; speed[x] = 7 + rnd() * 16; }
        for (int i = 0; i < MAXW * MAXH; i++) glyph[i] = (uint8_t)G[rndi(COUNT(G) - 1)];
    }
    Col base = O.theme ? hex(THEMES[O.theme].c[3]) : rgb(.1f, .95f, .3f), hot = mix(base, WHITE, .75f);
    S s = main_s();
    s.mode = C_SOLID; s.col = base; s.glow = .5f * smooth(.5f, 4, t); s.style = STYLE_NEON;
    s.thick = maxf(2.4f, s.u * .3f);
    draw_s(&s);
    for (acc += dt; acc > .05f; acc -= .05f)
        for (int k = 0; k < W * H / 50 + 1; k++) glyph[rndi(W * H)] = (uint8_t)G[rndi(COUNT(G) - 1)];
    for (int x = 0; x < W; x++) {
        int from = (int)head[x];
        head[x] += speed[x] * dt;
        for (int y = maxi(0, from); y <= (int)head[x] && y < H; y++) lit[y * W + x] = 1;
        if (head[x] > (float)H + 8) { head[x] = -rnd() * (float)H * .6f; speed[x] = 7 + rnd() * 16; }
        for (int y = 0; y < H; y++) {
            int i = y * W + x, on_s = dots[i] != 0;
            dots[i] = 0;
            lit[i] = maxf(0, lit[i] - dt * (on_s ? .09f : 1.1f));
            if (lit[i] < .06f) continue;
            Col c = y == (int)head[x] ? hot : on_s ? mix(base, hot, .35f + .5f * lit[i]) : mul(base, lit[i] * .62f);
            put(x, y, glyph[i], c);
        }
    }
}

static void starfield(float t, float dim) {
    for (int i = 0; i < W * H / 26; i++) {
        float tw = .35f + .65f * fabsf(sinf(t * (.5f + hash2(i, 3)) + (float)i));
        dot((int)(hash2(i, 1) * (float)DW), (int)(hash2(i, 2) * (float)DH), mul(rgb(.8f, .85f, 1), tw * dim));
    }
}

/* Extruded and spinning over a grid that goes on forever. */
static void fx_spin(float t, float dt) {
    (void)dt;
    S s = main_s();
    s.cy = (float)DH * .47f; s.u *= .88f;
    int hz = (int)((float)H * 2 * .68f);
    starfield(t, .5f);
    for (int i = hz / 2 * W; i < W * H; i++) dots[i] = 0;           /* no stars below the horizon */
    for (int y = hz; y < H * 2; y++) {
        float z = 1 / ((float)(y - hz) + .6f), depth = clampf((float)(y - hz) / (float)(H * 2 - hz), 0, 1);
        float gz = fract(z * 14 + t * .9f), wz = 14 * z * z;
        float row = wz > .5f ? .5f : gz < wz ? 1 : 0;
        for (int x = 0; x < W; x++) {
            float gx = fract(((float)x - (float)W / 2) * z * 1.1f + .5f), wx = clampf(z * 1.1f, 0, .5f);
            float v = maxf(row * .8f, fabsf(gx - .5f) > .5f - wx * .55f ? .75f : 0);
            light(x, y, mul(grad(.12f), .05f + v * (.22f + .4f * depth)));
        }
    }
    s.yaw = t * 1.2f - .38f * sinf(t * 2.4f);    /* lingers when it faces you */
    s.pitch = sinf(t * .6f) * .22f;
    s.thick = maxf(1.6f, s.u * .2f);
    float zf = .55f, side = cosf(s.yaw) >= 0 ? 1.f : -1.f;
    S back = s;
    back.z = zf * side; back.mode = C_SOLID; back.col = mul(grad(.5f), .5f); back.glow = .2f; back.thick = 1.5f;
    s.z = -zf * side; s.mode = C_FLOW; s.phase = t * .3f;
    if (s.style == STYLE_CLASSIC) back.style = s.style = STYLE_NEON;
    draw_s(&back);
    for (int i = 0; i < 12; i++) {
        float ax, ay, bx, by;
        project(&back, OUTLINE[i][0], OUTLINE[i][1], &ax, &ay);
        project(&s, OUTLINE[i][0], OUTLINE[i][1], &bx, &by);
        Col c = mul(grad(.4f + (float)i / 24), .55f);
        stroke(ax, ay, bx, by, 1.5f, 0, 1, STYLE_NEON, shade_flat, &c);
    }
    draw_s(&s);
}

/* The sl homage: the S train, right to left, like it should be. */
#define N_CARS 5
static float train_u(void) { return maxf(1.3f, minf((float)DH * .55f / 10, (float)DW / 14)); }
static float train_len(void) { return train_u() * 9 * N_CARS; }
static float train_speed(void) { return maxf(38, (float)DW * .30f); }
static void fx_train(float t, float dt) {
    float u = train_u(), ground = (float)(DH - 10), x0 = (float)DW + u * 4 - train_speed() * t;
    starfield(t * .5f, .35f);
    for (int x = 0; x < W; x++) {
        put(x, H - 2, '=', rgb(.62f, .58f, .55f));
        if (x % 4 == 0) put(x, H - 1, '#', rgb(.42f, .29f, .18f));
    }
    for (int i = 0; i < N_CARS; i++) {
        float cx = x0 + (float)i * u * 9, r = u * .85f, deck = ground - r * 2, bob = sinf(t * 9 + (float)i * 2) * .5f;
        if (cx < -u * 8 || cx > (float)DW + u * 8) continue;
        Col body = grad((float)i / N_CARS), steel = rgb(.7f, .74f, .8f);
        float l = cx - u * 3.7f, w = cx + u * 3.7f;
        line(l, deck, w, deck, 2.2f, .25f, body);
        line(l, deck + r * .8f, w, deck + r * .8f, 1.5f, 0, mul(body, .7f));
        line(l, deck, l, deck + r * .8f, 1.5f, 0, body);
        line(w, deck, w, deck + r * .8f, 1.5f, 0, body);
        if (i) line(l - u * 1.6f, deck + r * .4f, l, deck + r * .4f, 1.5f, 0, steel);
        for (int k = -1; k <= 1; k += 2) {
            float wx = cx + (float)k * u * 2.2f, wy = ground - r, a = -train_speed() * t / r;
            for (int j = 0; j < 14; j++) {
                float p = (float)j * PI / 7, q = p + PI / 7;
                line(wx + cosf(p) * r, wy + sinf(p) * r, wx + cosf(q) * r, wy + sinf(q) * r, 1.5f, 0, steel);
            }
            for (int j = 0; j < 2; j++) {
                float p = a + (float)j * PI / 2;
                line(wx - cosf(p) * r, wy - sinf(p) * r, wx + cosf(p) * r, wy + sinf(p) * r, 1.42f, 0, mul(steel, .8f));
            }
        }
        S s = main_s();
        s.u = i ? u * .88f : u;
        s.cx = cx; s.cy = deck - s.u * 5 - 1.5f + bob;
        s.mode = i ? C_SOLID : C_FLOW; s.col = body; s.phase = t * .6f;
        if (s.style == STYLE_CLASSIC) s.style = STYLE_NEON;
        if (i == 0) {                            /* the engine: headlight, cowcatcher, steam */
            line(l, deck, l - u * 1.5f, ground - 1, 1.8f, 0, steel);
            line(l - u * 1.5f, ground - 1, l, ground - 1, 1.8f, 0, steel);
            for (int x = 0; x < (int)(l / 2); x++)
                for (int y = 0; y < H * 2; y++) {
                    float d = l / 2 - (float)x, off = fabsf((float)y - (deck / 2 + d * .10f));
                    if (off < d * .20f + 1) light(x, y, mul(rgb(1, .92f, .6f), .30f * (1 - off / (d * .20f + 1)) * clampf(1 - d / ((float)W * .6f), 0, 1)));
                }
            if (rnd() < dt * 16) {
                Part *p = spawn(cx, s.cy - s.u * 5 - 3, 12 + rnd() * 16, -12 - rnd() * 14, 1.6f + rnd() * 1.6f, -3, rgb(.85f, .87f, .92f));
                p->ch = "sssSS~"[rndi(6)];
            }
        }
        draw_s(&s);
    }
}
static float train_dur(void) { return ((float)DW + train_len() + train_u() * 4) / train_speed(); }

/* Draw the S, leave it in the sun, watch it run. */
static void fx_melt(float t, float dt) {
    static uint8_t wet[MAXW * 2][MAXH * 4];
    (void)dt;
    float c = fmodf(t, 8.5f), m = c - 1.6f;
    S s = main_s();
    s.mode = C_FLOW; s.phase = t * .3f;
    if (s.style != STYLE_NEON) { s.style = STYLE_NEON; s.thick = maxf(2.2f, s.u * .34f); }
    if (m > 0) s.glow = 0;
    if (c < 1) s.prog = 14 * smooth(0, 1, c);
    draw_s(&s);
    if (m <= 0) return;
    for (int x = 0; x < DW; x++)
        for (int y = 0; y < DH; y++) {
            static const uint8_t BIT[4][2] = { { 1, 8 }, { 2, 16 }, { 4, 32 }, { 64, 128 } };
            wet[x][y] = (dots[(y >> 2) * W + (x >> 1)] & BIT[y & 3][x & 1]) != 0;
        }
    memset(dots, 0, (size_t)(W * H));
    float top = s.cy - s.u * 5;
    for (int x = 0; x < DW; x++) {
        float n = noise2((float)x * .16f, floorf(t / 8.5f) * 9), run = noise2((float)x * .55f, 40);
        float d = maxf(0, m - n * 2.2f), fall = d * d * (5 + 14 * n);
        for (int y = 0; y < DH; y++) {
            if (!wet[x][y]) continue;
            Col k = grad(((float)y - top) / (s.u * 10) * .8f + .1f);
            int to = y + (int)fall;
            if (run > .52f) for (int j = maxi(y, to - 26); j < to; j++) dot(x, j, mul(k, .75f));
            dot(x, to, k);
            for (int j = -1; j <= 1; j++) light(x / 2 + j, to / 2, mul(k, j ? .045f : .09f));
        }
    }
}

/* A tape that has been recorded over too many times. */
static void fx_vhs(float t, float dt) {
    (void)dt;
    float jerk = noise2(t * 3, 5) > .74f ? 1.f : 0, band = fract(t * .13f) * (float)(H + 10) - 5;
    float off = 1.6f + jerk * 5 + sinf(t * 2.1f);
    float clock = t - 10;                        /* seconds past midnight, 1999-12-31 */
    int y2k = clock >= 0;
    for (int y = 0; y < H * 2; y++) {
        float d = fabsf((float)y / 2 - band);
        for (int x = 0; x < W; x++) {
            float n = hash2(x + rndi(4096), y);
            Col c = mul(rgb(.07f, .08f, .16f), (y & 1 ? .8f : 1) * (.8f + .4f * n));
            if (d < 2.2f && n > .55f) c = mul(WHITE, n * .55f * (1 - d / 2.2f));
            px[y * W + x] = c;
        }
    }
    px_is_backdrop = 1;
    ink_additive = 1;
    S s = main_s();
    s.mode = C_SOLID; s.glow = .5f;
    if (s.style == STYLE_CLASSIC) s.style = STYLE_NEON;
    if (s.style == STYLE_MARKER) { s.style = STYLE_NEON; s.thick = maxf(2.2f, s.u * .36f); }
    float cx = s.cx;
    s.col = rgb(1, .12f, .2f); s.cx = cx - off; draw_s(&s);
    s.col = rgb(.1f, .45f, 1); s.cx = cx + off; draw_s(&s);
    s.col = rgb(.8f, 1, .85f); s.cx = cx; s.glow = .25f; draw_s(&s);
    ink_additive = 0;
    for (int y = 0; y < H; y++) {
        float d = fabsf((float)y - band);
        post_shift[y] = (int)((d < 2 ? rnds() * 6 : 0) + (jerk > 0 ? sinf((float)y * .9f + t * 40) * 3 : 0)
                              + (y2k && clock < 1.2f ? rnds() * 14 : 0));
    }
    Col osd = rgb(.92f, .96f, 1);
    char b[48];
    text(3, 1, y2k ? "STOP" : "PLAY >", osd);
    snprintf(b, sizeof b, "SP %d:%02d:%02d", (int)t / 3600, (int)t / 60 % 60, (int)t % 60);
    text(W - 14, 1, b, osd);
    if (y2k) snprintf(b, sizeof b, "JAN  1 1900  AM 12:00:%02d", (int)clock % 60);
    else snprintf(b, sizeof b, "DEC 31 1999  PM 11:59:%02d", 50 + (int)t);
    text(3, H - 2, b, y2k && fract(clock) < .5f ? rgb(1, .3f, .3f) : osd);
}

/* NYC, 1973. Jon Naar is around here somewhere with a camera. */
static void fx_graffiti(float t, float dt) {
    static struct { float x, y, len, max, v; Col c; } drip[40];
    static int nd;
    if (t == 0) nd = 0;
    px_is_backdrop = 1;
    for (int y = 0; y < H * 2; y++)
        for (int x = 0; x < W; x++) {
            int row = y / 4, bx = x + (row & 1) * 6, brick = bx / 12;
            float g = .82f + .3f * hash2(x, y), tone = .75f + .4f * hash2(brick, row);
            Col c = y % 4 == 3 || bx % 12 == 11 ? rgb(.17f, .15f, .15f) : mul(rgb(.36f, .15f, .12f), tone);
            px[y * W + x] = mul(c, g * (.72f + .28f * noise2((float)x * .05f, (float)y * .08f)));
        }
    S s = main_s();
    float fill = clampf(t / 2.4f, 0, 1), fade = 1.6f;
    for (int y = 0; y < H * 2; y++)
        for (int x = 0; x < W; x++) {
            float ux = ((float)x * 2 + 1 - s.cx) / s.u + 2, uy = ((float)y * 2 + 1 - s.cy) / s.u + 5;
            if (ux < -1 || ux > 5 || uy < -1 || uy > 11) continue;
            float edge = 99, k;
            for (int i = 0, j = 11; i < 12; j = i++)
                edge = minf(edge, seg_dist(ux, uy, OUTLINE[i][0], OUTLINE[i][1], OUTLINE[j][0], OUTLINE[j][1], &k));
            float in = inside_s(ux, uy) ? 1 : clampf(1 - edge * 1.5f, 0, 1) * .45f * hash2(x, y);
            float sweep = clampf((fill * (10 + 2 * fade) - uy) / fade + noise2((float)x * .3f, (float)y * .3f) - .4f, 0, 1);
            paint(x, y, grad(uy / 10 * .7f), in * sweep);
        }
    s.prog = 14 * clampf((t - 2.3f) / 3, 0, 1);
    s.style = O.style == STYLE_CLASSIC ? STYLE_CLASSIC : STYLE_MARKER;
    s.mode = C_SOLID; s.glow = 0; s.col = rgb(.04f, .03f, .06f); s.thick = maxf(1.6f, s.u * .26f);
    if (O.colors < 256) { s.style = STYLE_NEON; s.mode = C_STAGE; }
    draw_s(&s);
    if (s.prog >= 14) {                          /* highlight */
        S h = s;
        h.style = STYLE_NEON; h.col = WHITE; h.thick = 1.42f; h.cx -= s.u * .13f; h.cy -= s.u * .13f;
        h.prog = 14 * clampf((t - 5.4f) / .8f, 0, 1);
        draw_s(&h);
    }
    float x, y;
    if (t < 5.3f && O.sparks) {
        if (t < 2.4f) { x = s.cx + sinf(t * 17) * s.u * 2; y = s.cy + (fill * 10 - 5) * s.u; }
        else pen_tip(&s, &x, &y);
        for (int i = 0; i < 4; i++)
            spawn(x + rnds() * 5, y + rnds() * 5, rnds() * 24, rnds() * 24, .18f, 0, t < 2.4f ? grad(fill * .7f) : rgb(.5f, .5f, .55f));
        if (nd < COUNT(drip) && rnd() < dt * 7) {
            drip[nd].x = x; drip[nd].y = y; drip[nd].len = 0; drip[nd].max = s.u * (.8f + rnd() * 3);
            drip[nd].v = 3 + rnd() * 8; drip[nd].c = t < 2.4f ? grad(fill * .7f) : s.col; nd++;
        }
    }
    for (int i = 0; i < nd; i++) {
        drip[i].len = minf(drip[i].max, drip[i].len + drip[i].v * dt * (1.2f - drip[i].len / drip[i].max));
        for (float d = 0; d < drip[i].len; d += 1) paint((int)(drip[i].x / 2), (int)((drip[i].y + d) / 2), drip[i].c, .85f);
    }
    if (t > 5.6f) {
        const char *tag = O.tag[0] ? O.tag : "CLASSIC S OF GRAFF";
        text((W - (int)strlen(tag)) / 2, H - 2, tag, WHITE);
    }
}

/* An S made of S's made of S's. */
static void fx_fractal(float t, float dt) {
    (void)dt;
    const float k = .16f, px0 = -1 / (1 - k);     /* child on segment 7's midpoint; fixed point of the zoom */
    float z = powf(1 / k, fract(t * .22f)), u = fit_unit() * 1.05f;
    int first = -1, deep = (int)floorf(t * .22f);
    for (int l = first; l <= 1; l++) {
        S p = main_s();
        float sc = powf(k, (float)l) * z;
        p.u = u * sc;
        p.cx = (float)DW / 2 + u * (px0 - px0 * sc);
        p.mode = C_FLOW; p.phase = t * .3f; p.glow = .35f;
        p.style = STYLE_NEON;
        p.thick = clampf(p.u * .12f, 1.42f, 5);
        p.alpha = clampf((float)DH * 1.1f / (p.u * 2.4f), .12f, 1);
        if (p.u * 10 < 5) continue;
        draw_s(&p);
        for (int i = 0; i < 14; i++) {
            if (i == 6) continue;                /* that one is drawn as the next level */
            S c = p;
            c.u = p.u * k;
            if (c.u * 10 < 5) continue;
            c.cx = p.cx + ((SEGS[i].x0 + SEGS[i].x1) / 2 - 2) * p.u;
            c.cy = p.cy + ((SEGS[i].y0 + SEGS[i].y1) / 2 - 5) * p.u;
            c.thick = clampf(c.u * .16f, 1.42f, 5);
            c.glow = .12f; c.alpha *= .85f; c.mode = C_SOLID; c.col = grad((float)i / 14 + (float)(deep + l) * .2f);
            draw_s(&c);
        }
    }
}

/* Everyone in the meeting is watching this and nobody is watching the slides. */
static void fx_bounce(float t, float dt) {
    static float x, y, vx, vy;
    static int hits, corners, color;
    float u = clampf(fit_unit() * .34f, 1.2f, 9), hw = u * 2.4f, hh = u * 5.3f;
    float L = hw, R = (float)DW - hw, T = hh, B = (float)(DH - 4) - hh;
    if (t == 0) {
        x = L + rnd() * (R - L) * .5f; y = T + rnd() * (B - T); hits = corners = 0; color = rndi(7);
        vx = 26 + (float)DW * .09f; vy = vx * .62f;
    }
    if (R <= L || B <= T) { S s = main_s(); s.mode = C_FLOW; s.phase = t; draw_s(&s); return; }
    x += vx * dt; y += vy * dt;
    int hx = 0, hy = 0;
    if ((x < L && vx < 0) || (x > R && vx > 0)) { vx = -vx; x = clampf(x, L, R); hx = 1; }
    if ((y < T && vy < 0) || (y > B && vy > 0)) { vy = -vy; y = clampf(y, T, B); hy = 1; }
    if (hx || hy) {
        hits++; color++;
        burst(x + (hx ? (vx > 0 ? -hw : hw) : 0), y + (hy ? (vy > 0 ? -hh : hh) : 0), 14, 30, stage_col(color % 7 + 1));
        int near_corner = (hx && (y < T + 2 || y > B - 2)) || (hy && (x < L + 2 || x > R - 2));
        if (near_corner) {
            corners++; hits = 0;
            for (int i = 0; i < 260 && O.sparks; i++) spawn(x, y, rnds() * 110, rnds() * 90 - 20, 1 + rnd() * 2, 40, hue(rnd()));
        } else if (hits % 7 == 6 && hy) {        /* shhh. it was never random. */
            float tx = vx > 0 ? R - x : x - L, ty = B - T;
            if (tx > ty * .45f && tx < ty * 4) vy = (vy > 0 ? 1.f : -1.f) * fabsf(vx) * ty / tx;
        } else if (hits % 7 == 0) vy = (vy > 0 ? 1.f : -1.f) * fabsf(vx) * (.5f + rnd() * .35f);
    }
    S s = main_s();
    s.u = u; s.cx = x; s.cy = y; s.mode = C_SOLID; s.col = stage_col(color % 7 + 1); s.glow = .8f;
    if (s.style == STYLE_CLASSIC) s.style = STYLE_NEON;
    draw_s(&s);
    char b[40];
    snprintf(b, sizeof b, "corner hits: %d", corners);
    text_mid(H - 1, b, mul(s.col, corners ? 1 : .55f));
}

static void fx_warp(float t, float dt) {
    static float st[420][3];
    int n = mini(420, W * H / 7);
    if (t == 0) for (int i = 0; i < 420; i++) { st[i][0] = rnds(); st[i][1] = rnds(); st[i][2] = .05f + rnd(); }
    float boost = .35f + 1.5f * smooth(.5f, 1, sinf(t * .5f - .6f)), cx = (float)DW / 2, cy = (float)(DH - 8) / 2;
    for (int i = 0; i < n; i++) {
        float z0 = st[i][2], z1 = z0 - boost * dt - boost * .035f, f = (float)DW * .45f;
        st[i][2] -= boost * dt;
        if (st[i][2] < .04f) { st[i][0] = rnds(); st[i][1] = rnds(); st[i][2] = 1; continue; }
        if (z1 < .03f) z1 = .03f;
        Col c = mix(grad(hash2(i, 9)), WHITE, .45f);
        line(cx + st[i][0] * f / z0 * .5f, cy + st[i][1] * f / z0 * .5f, cx + st[i][0] * f / z1 * .5f, cy + st[i][1] * f / z1 * .5f,
             1.42f, 0, mul(c, clampf(1.15f - z0, .12f, 1)));
    }
    S s = main_s();
    s.u *= .82f + .05f * sinf(t * 2.2f) + .10f * boost * .5f;
    s.rot = sinf(t * .7f) * .09f;
    s.mode = C_FLOW; s.phase = t * (.3f + boost * .2f); s.glow = .5f + boost * .2f;
    if (s.style == STYLE_CLASSIC) s.style = STYLE_NEON;
    draw_s(&s);
}

/* College ruled. Four-color pen. Third period. */
static void fx_notebook(float t, float dt) {
    static struct { float x, y, u, rot; int pen; } d[90];
    static int n;
    static int for_w, for_h;
    static const uint32_t PEN[] = { 0x1f3fae, 0x16181f, 0xc4182b, 0x147a43, 0x6b2fa0 };
    (void)dt;
    px_is_backdrop = 1;
    int margin = maxi(6, W / 9);
    for (int y = 0; y < H * 2; y++)
        for (int x = 0; x < W; x++) {
            Col c = mul(rgb(.955f, .95f, .90f), .985f + .03f * hash2(x, y));
            if (y % 6 == 5) c = mix(c, rgb(.45f, .66f, .90f), .55f);
            if (x == margin) c = mix(c, rgb(.90f, .30f, .38f), .7f);
            for (int k = 1; k <= 5; k += 2) {    /* three-hole punch */
                float hx = ((float)x - (float)margin * .42f), hy = (float)y - (float)(H * 2 * k) / 6;
                if (hx * hx + hy * hy < 3.2f) c = rgb(.16f, .16f, .18f);
            }
            px[y * W + x] = c;
        }
    S s = main_s();
    s.cx = (float)(DW + margin * 2) / 2; s.u *= .92f;
    s.glow = 0; s.mode = C_SOLID; s.col = hex(PEN[0]); s.thick = maxf(1.6f, s.u * .2f);
    s.prog = 14 * clampf(t / 3, 0, 1);
    if (O.colors < 256) { s.mode = C_STAGE; }
    if (t == 0 || for_w != W || for_h != H) {    /* plan the doodles so none of them overlap */
        n = 0; for_w = W; for_h = H;
        for (int tries = 0; tries < 900 && n < COUNT(d); tries++) {
            float u = 1.5f + rnd() * rnd() * 2.6f, r = u * 5.2f;
            float x = (float)margin * 2 + 4 + r * .5f + rnd() * ((float)(DW - margin * 2) - r - 10), y = r + rnd() * ((float)DH - 2 * r);
            if (y < r || fabsf(x - s.cx) < s.u * 2.5f + r * .6f) continue;
            int ok = x < (float)DW - 34 || y > 30 + r; /* room for the grade */
            for (int i = 0; i < n && ok; i++) {
                float dx = fabsf(x - d[i].x), dy = fabsf(y - d[i].y);
                if (dx < (u + d[i].u) * 2.7f && dy < (u + d[i].u) * 5.3f) ok = 0;
            }
            if (!ok) continue;
            d[n].x = x; d[n].y = y; d[n].u = u; d[n].rot = rnds() * .3f; d[n].pen = rndi(5); n++;
        }
    }
    draw_s(&s);
    for (int i = 0; i < n; i++) {
        float k = clampf((t - 3.4f - (float)i * .28f) / .5f, 0, 1);
        if (k <= 0) break;
        S c = s;
        c.cx = d[i].x; c.cy = d[i].y; c.u = d[i].u; c.rot = d[i].rot; c.prog = 14 * k; c.thick = 1.42f;
        c.col = hex(PEN[d[i].pen]); c.style = STYLE_NEON;
        if (O.colors < 256) { c.mode = C_SOLID; c.col = stage_col(d[i].pen + 1); }
        draw_s(&c);
    }
    if (t > 3.4f + (float)n * .28f) {
        const char *g = O.tag[0] ? O.tag : "see me after class";
        Col red = hex(0xc4182b);
        float gx = (float)DW - 26, gy = 5, k = clampf((t - 3.4f - (float)n * .28f) * 2.5f, 0, 1);
        text(W - (int)strlen(g) - 3, 5, g, red);
        line(gx, gy + 12, gx + 5 * k, gy + 12 - 12 * k, 1.8f, 0, red);      /* A+ */
        if (k >= 1) {
            line(gx + 5, gy, gx + 10, gy + 12, 1.8f, 0, red);
            line(gx + 2, gy + 8, gx + 8, gy + 8, 1.5f, 0, red);
            line(gx + 13, gy + 4, gx + 20, gy + 4, 1.8f, 0, red);
            line(gx + 16.5f, gy, gx + 16.5f, gy + 8, 1.8f, 0, red);
        }
    }
}

/* FINISH IT. */
static void fx_shatter(float t, float dt) {
    static struct { float x, y, vx, vy, a, va, hl; } p[14];
    static int order[14], popped;
    S s = main_s();
    if (t == 0) {
        popped = 0;
        for (int i = 0; i < 14; i++) order[i] = i;
        for (int i = 13; i > 0; i--) { int j = rndi(i + 1), k = order[i]; order[i] = order[j]; order[j] = k; }
        for (int i = 0; i < 14; i++) {
            const Seg *g = &SEGS[i];
            p[i].x = s.cx + ((g->x0 + g->x1) / 2 - 2) * s.u; p[i].y = s.cy + ((g->y0 + g->y1) / 2 - 5) * s.u;
            p[i].a = atan2f(g->y1 - g->y0, g->x1 - g->x0); p[i].hl = hypotf(g->x1 - g->x0, g->y1 - g->y0) * s.u / 2;
            p[i].vx = p[i].vy = p[i].va = 0;
        }
    }
    int want = mini(14, maxi(0, (int)((t - 1.8f) / .17f)));
    while (popped < want) {
        int i = order[popped++];
        p[i].vx = rnds() * s.u * 9; p[i].vy = -s.u * (3 + rnd() * 6); p[i].va = rnds() * 9;
        burst(p[i].x, p[i].y, 22, s.u * 7, stage_col(SEGS[i].stage));
    }
    float hit = clampf(1 - (t - 1.8f - (float)want * .17f) / .17f, 0, 1) * (want > 0 && want < 14);
    for (int i = 0; i < 14; i++) {
        int loose = 0;
        for (int k = 0; k < popped; k++) loose |= order[k] == i;
        if (loose) { p[i].vy += s.u * 16 * dt; p[i].x += p[i].vx * dt; p[i].y += p[i].vy * dt; p[i].a += p[i].va * dt; }
        float shake = loose ? 0 : hit * s.u * .16f, ox = rnds() * shake, oy = rnds() * shake;
        float cx = cosf(p[i].a) * p[i].hl, cy = sinf(p[i].a) * p[i].hl;
        Col c = mix(stage_col(SEGS[i].stage), WHITE, loose ? 0 : hit * .8f);
        stroke(p[i].x - cx + ox, p[i].y - cy + oy, p[i].x + cx + ox, p[i].y + cy + oy, s_thick(&s), .6f, 1,
               O.style, shade_flat, &c);
    }
    char b[32];
    if (t < 1.8f) text_mid(1, "FINISH  IT!", mix(rgb(1, .1f, .1f), rgb(1, .8f, .1f), .5f + .5f * sinf(t * 7)));
    else {
        snprintf(b, sizeof b, "%d HIT COMBO", maxi(1, want));
        text(3, H / 3, b, rgb(1, .85f, .2f));
        if (want == 14) text_mid(H / 2, "C O O L A L I T Y", mix(rgb(1, .1f, .1f), rgb(1, .8f, .1f), .5f + .5f * sinf(t * 7)));
    }
}

/* Trinity, July 16, 1945. One flash, no strobe. */
#define T0 1.6f
static void fx_oppenheimer(float t, float dt) {
    static int blown;
    S s = main_s();
    float e = t - T0, cx = (float)W / 2, ground = (float)H * 2 - 3;
    if (t == 0) blown = 0;
    if (e < 0) {
        float k = t / T0;
        s.cx += rnds() * k * k * 2.5f; s.mode = C_WHITEHOT; s.phase = k; s.glow = .6f + k * k * 1.2f;
        draw_s(&s);
        char b[24];
        snprintf(b, sizeof b, "%d", 3 - (int)(k * 3));
        text_mid(H - 2, b, rgb(1, .8f, .3f));
        return;
    }
    if (!blown) {
        blown = 1;
        for (int i = 0; i < 1100 && O.sparks; i++) {
            float x, y;
            point_on_s(&s, &x, &y);
            float a = atan2f(y - s.cy, x - s.cx) + rnds() * .5f, v = (float)DH * (.2f + rnd() * 1.1f);
            Part *p = spawn(x, y, cosf(a) * v * 1.5f, sinf(a) * v, 1 + rnd() * 2.2f, (float)DH * .35f, mix(rgb(1, .55f, .15f), WHITE, rnd()));
            p->drag = 1.1f;
        }
    }
    float rise = smooth(.3f, 5, e), out = 1 - smooth(6.2f, 8.4f, e);
    float top = ground - (float)H * 1.35f * rise, R = (float)H * (.20f + .34f * rise), stem = (float)H * .10f;
    if (e > .25f && out > 0)
        for (int y = 0; y < H * 2; y++)
            for (int x = 0; x < W; x++) {
                float dx = (float)x + .5f - cx, dy = (float)y - top, side = fabsf(dx);
                float n = noise2(dx * .16f + 50, (float)y * .16f + e * 1.6f) * .65f + noise2(dx * .4f + 9, (float)y * .4f + e * 3) * .35f;
                float cap = 1 - (dx * dx / (R * R * 1.5f) + dy * dy / (R * R * (dy > 0 ? .30f : .75f)));
                float col = (float)y > top ? 1 - side / (stem * (1 + .7f * smooth(.75f, 1, (float)y / ground) + .5f * n)) : -1;
                float skirt = 1 - (dx * dx / (R * R * 2.4f) + ((float)y - ground) * ((float)y - ground) / 14);
                float v = maxf(cap, maxf(col, skirt * .8f)) + (n - .5f) * .95f;
                if (v <= 0) continue;
                float hot = clampf(1.25f - e * .20f + (v - .5f) * .5f - (dy > 0 ? .1f : 0), 0, 1.3f);
                Col c = hot > .7f ? mix(rgb(1, .62f, .15f), rgb(1, .97f, .8f), clampf((hot - .7f) / .5f, 0, 1))
                                  : mix(rgb(.30f, .26f, .26f), rgb(1, .45f, .1f), clampf(hot / .7f, 0, 1));
                paint(x, y, mul(c, .55f + .6f * n), smooth(0, .3f, v) * smooth(.25f, .8f, e) * out);
            }
    float ring = e * (float)DW * .33f;           /* shock wave */
    if (e < 3.2f)
        for (int i = 0; i < 260; i++) {
            float a = (float)i * 2 * PI / 260;
            dot((int)(s.cx + cosf(a) * ring), (int)(s.cy + sinf(a) * ring * .8f), mul(rgb(1, .9f, .7f), clampf(1.2f - e * .38f, 0, 1)));
        }
    float flash = expf(-e * 1.9f);
    if (flash > .02f) for (int i = 0; i < W * H * 2; i++) px[i] = mix(px[i], WHITE, clampf(flash, 0, 1));
    if (e > 3 && O.sparks && rnd() < dt * 26) {  /* fallout */
        Part *p = spawn(rnd() * (float)DW, -2, rnds() * 5, 9 + rnd() * 8, 6, 0, mul(WHITE, .55f));
        p->drag = 0;
    }
    if (e > 4) {
        static const char Q[] = "Now I am become death, the destroyer of S's.";
        char b[64];
        int n = mini((int)sizeof Q - 1, (int)((e - 4) * 22));
        memcpy(b, Q, (size_t)n); b[n] = 0;
        if (e < 9.5f) text((W - (int)sizeof Q + 1) / 2, H - 2, b, rgb(.95f, .9f, .82f));
    }
    if (e > 7.5f) {                              /* cockroaches, Keith Richards, and this */
        s.mode = C_SOLID; s.col = rgb(.45f, 1, .55f); s.alpha = smooth(7.5f, 10, e) * (.8f + .2f * sinf(e * 4)); s.glow = .5f;
        draw_s(&s);
        if (e > 9.5f) text_mid(H - 2, "(you can't kill it. nobody ever has.)", rgb(.45f, 1, .55f));
    }
}

typedef struct { const char *name, *desc; void (*frame)(float, float); float dur; } Fx;
static const Fx FX[] = {
    { "flow",        "light runs around the ribbon forever",          fx_flow,        0 },
    { "rainbow",     "S's inside S's, every color (this is -r)",      fx_rainbow,     0 },
    { "fire",        "DOOM fire, S-shaped firewood",                  fx_fire,        0 },
    { "matrix",      "the rain remembers the shape",                  fx_matrix,      0 },
    { "spin",        "extruded, over an endless grid",                fx_spin,        0 },
    { "train",       "the S train, an sl homage",                     fx_train,       -1 },
    { "melt",        "left on the dashboard in July",                 fx_melt,        0 },
    { "vhs",         "recorded over, 10 seconds to Y2K",              fx_vhs,         0 },
    { "graffiti",    "wet paint on brick",                            fx_graffiti,    0 },
    { "fractal",     "an S made of S's, falling in forever",          fx_fractal,     0 },
    { "bounce",      "will it hit the corner?",                       fx_bounce,      0 },
    { "warp",        "second star to the right",                      fx_warp,        0 },
    { "notebook",    "you did not take any notes",                    fx_notebook,    0 },
    { "shatter",     "FINISH IT! 14 hit combo",                       fx_shatter,     6.5f },
    { "oppenheimer", "now I am become death (this is -o)",            fx_oppenheimer, 13.5f },
};
#define N_FX COUNT(FX)
enum { FX_FLOW = 0, FX_RAINBOW = 1, FX_TRAIN = 5, FX_SHATTER = 13, FX_OPPENHEIMER = 14 };

static float fx_length(int i) { return i == FX_TRAIN ? train_dur() : FX[i].dur; }

static int find_name(const char *s, int what) {  /* 0 effect, 1 theme, 2 style; prefixes are fine */
    int n = what == 0 ? N_FX : what == 1 ? N_THEMES : N_STYLES, hit = -1;
    size_t l = strlen(s);
    if (!l) return -1;
    if (!strcmp(s, "random")) return rndi(n);
    if (what == 0 && !strcmp(s, "sl")) return FX_TRAIN;
    if (what == 0 && (!strcmp(s, "finish-him") || !strcmp(s, "finish"))) return FX_SHATTER;
    for (int i = 0; i < n; i++) {
        const char *c = what == 0 ? FX[i].name : what == 1 ? THEMES[i].name : STYLE_NAME[i];
        if (!strcmp(c, s)) return i;
        if (!strncmp(c, s, l)) hit = hit == -1 ? i : -2;
    }
    return hit < 0 ? -1 : hit;
}

/* ==== 4. App ============================================================== */
enum { PH_DRAW, PH_FLASH, PH_FX, PH_DONE };
#define MELT_TIME 1.0f
static struct {
    int   phase, fx, queue[24], nq, qi;
    float t, prog;
    int   play, show, learn, paused, help, hint;  /* play = playground keys are live */
    float lesson_t, hud, trans;
    int   web;
} A;
static Cell  old_scr[MAXW * MAXH];
static float melt_delay[MAXW];

static const char *const LESSON[7] = {
    "Three short vertical lines. Evenly spaced.",
    "Three more, right below. Leave a gap.",
    "Top left to bottom middle. Top middle to bottom right.",
    "Pointy hat.",
    "Pointy chin.",
    "Close up the left. Stop at the diagonal, do not cross it.",
    "Close up the right. That's the whole secret.",
};

static void begin(int phase) {
    A.phase = phase; A.t = -1;                   /* -1: the next frame is second zero */
    if (phase == PH_DRAW) { A.prog = 0; A.lesson_t = 0; }
}
static void start_fx(int fx, int melt) {
    if (melt) {
        memcpy(old_scr, scr, sizeof(Cell) * (size_t)(W * H));
        for (int x = 0; x < W; x++) melt_delay[x] = noise2((float)x * .22f, rnd() * 99) * .45f;
        A.trans = .0001f;
    }
    parts_clear();
    memset(post_shift, 0, sizeof post_shift);
    A.fx = fx;
    begin(PH_FX);
}
static void next_in_show(void) {
    int f;
    do f = rndi(N_FX); while (f == A.fx);
    O.theme = rndi(3) ? rndi(N_THEMES) : 0;
    new_quip();
    start_fx(f, 1);
}
static void next_fx(void) {
    if (A.show) next_in_show();
    else if (++A.qi < A.nq) start_fx(A.queue[A.qi], 1);
    else if (A.play || A.web) start_fx(FX_FLOW, 0);
    else A.phase = PH_DONE;
}

static void app_resize(int w, int h) {
    w = maxi(1, mini(MAXW, w)); h = maxi(1, mini(MAXH, h));
    if (w == W && h == H && scr[0].ch) return;
    W = w; H = h;
    A.trans = 0;
    for (int i = 0; i < W * H; i++) { scr[i].ch = ' '; scr[i].fg = 0; scr[i].bg = NOBG; }
    memset(heat, 0, sizeof heat);
}

static void draw_help(void) {
    static const char *const L[] = {
        "space, right   next effect", "left           previous effect", "t / T          next / previous theme",
        "s              line style",  "r              surprise me",      "d              draw it again",
        "b              blow it up",  "f              freeze",           "+ / -          faster / slower",
        "click, drag    make sparks", "q, Esc         quit",
    };
    int n = COUNT(L), w = 44, x = (W - w) / 2, y = (H - n - 2) / 2;
    for (int j = 0; j < n + 2; j++)
        for (int i = 0; i < w; i++) {
            int edge = j == 0 || j == n + 1 ? '-' : i == 0 || i == w - 1 ? '|' : ' ';
            if ((j == 0 || j == n + 1) && (i == 0 || i == w - 1)) edge = '+';
            put(x + i, y + j, (uint32_t)edge, grad(.45f));
        }
    for (int j = 0; j < n; j++) text(x + 3, y + 1 + j, L[j], WHITE);
    for (int j = 0; j < n + 2; j++)
        for (int i = 0; i < w; i++) { paint(x + i, 2 * (y + j), rgb(.05f, .05f, .09f), 1); paint(x + i, 2 * (y + j) + 1, rgb(.05f, .05f, .09f), 1); }
}

static void app_frame(float dt) {
    static float prev_mx, prev_my;
    dt = clampf(dt, 0, .1f) * O.speed;
    if (A.paused) dt = 0;
    if (A.t < 0) A.t = 0;
    canvas_clear();
    memset(post_shift, 0, sizeof post_shift);
    float t = A.t;

    if (A.phase == PH_DRAW) {
        S s = main_s();
        float len, before = A.prog;
        int i = mini(13, (int)A.prog), wait = 0;
        len = hypotf(SEGS[i].x1 - SEGS[i].x0, SEGS[i].y1 - SEGS[i].y0);
        if (A.learn && A.prog >= 1 && A.prog == floorf(A.prog) && A.prog < 14
            && SEGS[i].stage != SEGS[i - 1].stage) {
            A.lesson_t += dt;
            wait = A.lesson_t < 60;
        }
        if (!wait) {
            A.lesson_t = 0;
            A.prog += dt / maxf(O.unit_time * (A.learn ? 1.6f : 1), 1e-4f) / len;
            if ((int)A.prog > (int)before) {     /* reached a corner: stop there and throw sparks */
                A.prog = (float)((int)before + 1);
                s.prog = A.prog - .001f;
                float x, y;
                pen_tip(&s, &x, &y);
                burst(x, y, 12, s.u * 3 + 12, stage_col(SEGS[i].stage));
            }
        }
        s.prog = A.prog;
        if (A.learn) {
            S g = s;
            g.prog = 14; g.mode = C_SOLID; g.col = rgb(.22f, .22f, .27f); g.glow = 0; g.thick = 1.42f; g.style = STYLE_NEON;
            draw_s(&g);
            int st = SEGS[wait ? i - 1 : i].stage;
            char b[96];
            snprintf(b, sizeof b, "%d. %s", st, LESSON[st - 1]);
            text_mid(H - 2, b, stage_col(st));
            if (wait) text_mid(H - 1, "[ space: next step ]", mul(WHITE, .5f));
        }
        draw_s(&s);
        if (!wait && A.prog < 14 && O.sparks && !A.paused) {
            float x, y;
            pen_tip(&s, &x, &y);
            Col c = stage_col(SEGS[mini(13, (int)A.prog)].stage);
            for (int k = 0; k < 2; k++)
                spawn(x, y, rnds() * 26, -rnd() * 34, .2f + rnd() * .5f, 70, mix(c, WHITE, rnd()));
            for (int y1 = -3; y1 <= 3; y1++)
                for (int x1 = -3; x1 <= 3; x1++)
                    light((int)(x / 2) + x1, (int)(y / 2) + y1, mul(mix(c, WHITE, .5f), .5f * maxf(0, 1 - hypotf((float)x1, (float)y1) / 3.5f)));
        }
        if (A.prog >= 14) begin(PH_FLASH);
    } else if (A.phase == PH_FLASH) {
        S s = main_s();
        s.mode = C_WHITEHOT; s.phase = t < .12f ? t / .12f : 1 - smooth(.35f, .8f, t); s.glow = .62f + s.phase * .7f;
        for (int k = 0; k < 2; k++) {            /* a ripple the shape of the S */
            S r = main_s();
            float e = t / .8f - (float)k * .18f;
            if (e <= 0) continue;
            r.u *= 1 + e * 1.6f; r.alpha = maxf(0, 1 - e) * .8f; r.glow = 0; r.thick = 1.42f; r.style = STYLE_NEON;
            draw_s(&r);
        }
        draw_s(&s);
        if (t > .8f) {
            if (A.nq) { A.qi = 0; A.fx = A.queue[0]; }
            begin(PH_FX);
        }
    } else if (A.phase == PH_FX) {
        FX[A.fx].frame(t, dt);
        float len = fx_length(A.fx), limit = len > 0 ? len : A.show ? 11 : A.qi + 1 < A.nq ? 7 : 0;
        if (limit > 0 && t > limit && A.trans <= 0) next_fx();
    }

    if (mouse.x >= 0) {                          /* sparks from the pointer */
        if (mouse.down == 1) burst(mouse.x, mouse.y, 40, 46, grad(rnd()));
        else if (mouse.down == 2 && hypotf(mouse.x - prev_mx, mouse.y - prev_my) > .5f)
            for (int k = 0; k < 6 && O.sparks; k++)
                spawn(mouse.x, mouse.y, rnds() * 18, rnds() * 18 - 8, .4f + rnd() * .7f, 40, grad(rnd()));
        if (mouse.down == 1) mouse.down = 2;
        prev_mx = mouse.x; prev_my = mouse.y;
    }
    parts_step(dt);

    A.hud = maxf(0, A.hud - dt);
    if (A.play && !A.web && !A.learn && A.phase == PH_FX) {
        char b[128];
        if (A.hud > 0 || A.paused) {
            snprintf(b, sizeof b, " %s | %s | %s%s ", FX[A.fx].name, THEMES[O.theme].name, STYLE_NAME[O.style], A.paused ? " | frozen" : "");
            text(1, 0, b, WHITE);
        }
        text(W - 9, 0, "? = help", mul(WHITE, .45f));
        if (A.help) draw_help();
    } else if (A.hint && A.phase == PH_FX && A.t > 1.5f && !A.show)
        text_mid(H - 1, "[ any key exits, p to play ]", mul(WHITE, .42f));
    if (A.t >= 0) A.t += dt;
    compose();

    for (int y = 0; y < H; y++)
        if (post_shift[y]) {
            static Cell row[MAXW];
            memcpy(row, &scr[y * W], sizeof(Cell) * (size_t)W);
            for (int x = 0; x < W; x++) scr[y * W + x] = row[((x + post_shift[y]) % W + W) % W];
        }
    if (A.trans > 0) {                           /* the old picture melts off the new one */
        A.trans += dt;
        for (int x = 0; x < W; x++) {
            float k = clampf((A.trans - melt_delay[x]) / (MELT_TIME - .45f), 0, 1);
            int off = (int)(k * k * (float)(H + 1));
            for (int y = off; y < H; y++) scr[y * W + x] = old_scr[(y - off) * W + x];
        }
        if (A.trans >= MELT_TIME) A.trans = 0;
    }
}

enum { K_LEFT = 1000, K_RIGHT };
/* Returns 0 when the key means "leave". */
static int app_key(int k) {
    if (k == 'q' || k == 'Q' || k == 27 || k == 3) return 0;
    if (A.learn && A.phase == PH_DRAW) { A.lesson_t = 1e6f; return 1; }
    if (!A.play) {
        if (k != 'p') return 0;
        A.play = 1; A.show = 0; A.hud = 4;
        return 1;
    }
    A.hud = 4;
    int moved = 0;
    switch (k) {
    case ' ': case 'n': case '\r': case '\n': case K_RIGHT: moved = 1; break;
    case 'b' - 'a' + 1: case 'p': case 127: case 8: case K_LEFT: moved = -1; break;
    case 't': O.theme = (O.theme + 1) % N_THEMES; break;
    case 'T': O.theme = (O.theme + N_THEMES - 1) % N_THEMES; break;
    case 's': case 'S': O.style = (O.style + 1) % N_STYLES; break;
    case 'r': next_in_show(); A.nq = 0; break;
    case 'd': begin(PH_DRAW); A.nq = 0; break;
    case 'b': case 'o': start_fx(FX_OPPENHEIMER, 0); A.nq = 0; break;
    case 'f': A.paused = !A.paused; break;
    case '+': case '=': O.speed = minf(4, O.speed * 1.25f); break;
    case '-': case '_': O.speed = maxf(.2f, O.speed / 1.25f); break;
    case '?': case 'h': A.help = !A.help; break;
    default: break;
    }
    if (moved) {
        int from = A.phase == PH_FX ? A.fx : 0;
        A.nq = A.qi = 0; A.paused = 0;
        new_quip();
        start_fx((from + moved + N_FX) % N_FX, 1);
    }
    return 1;
}

/* ==== 5a. Library output (website, screenshots) =========================== */
#ifdef COOL_S_LIB
#ifdef __wasm__
#define API(name) __attribute__((export_name(#name))) name
#else
#define API(name) name
#endif
void API(cs_boot)(int w, int h, uint32_t seed) {
    rng_state = seed ? seed : 1;
    A.web = A.play = 1;
    app_resize(w, h);
    begin(PH_DRAW);
}
void API(cs_resize)(int w, int h) { app_resize(w, h); }
void API(cs_frame)(float dt) { app_frame(dt); }
const Cell *API(cs_cells)(void) { return scr; }
void API(cs_play)(int fx, int intro) {
    A.show = A.learn = A.paused = 0;
    A.queue[0] = fx; A.nq = 1; A.qi = 0;
    new_quip();
    if (intro) { A.fx = fx; parts_clear(); begin(PH_DRAW); } else start_fx(fx, 1);
}
void API(cs_learn)(void) { A.learn = 1; A.nq = 0; parts_clear(); begin(PH_DRAW); }
void API(cs_show)(void) { next_in_show(); A.show = 1; }
int  API(cs_key)(int k) { return app_key(k); }
void API(cs_pointer)(float x, float y, int down) {
    mouse.x = x * 2; mouse.y = y * 4;
    mouse.down = !down ? 0 : mouse.down ? 2 : 1;
}
void API(cs_theme)(int i) { if (i >= 0 && i < N_THEMES) O.theme = i; }
void API(cs_style)(int i) { if (i >= 0 && i < N_STYLES) O.style = i; }
void API(cs_speed)(float s) { O.speed = clampf(s, .1f, 5); }
void API(cs_sparks)(int on) { O.sparks = on; }
void API(cs_scale)(float s) { O.scale = s; }
char *API(cs_tag)(void) { return O.tag; }            /* write up to 63 bytes, then call cs_play */
int  API(cs_get)(int what) {
    switch (what) {
    case 0: return A.phase == PH_FX ? A.fx : -1;
    case 1: return O.theme;
    case 2: return O.style;
    case 3: return N_FX;
    case 4: return N_THEMES;
    case 5: return N_STYLES;
    default: return W << 16 | H;
    }
}
const char *API(cs_name)(int what, int i) {
    return what == 0 ? FX[i].name : what == 1 ? THEMES[i].name : what == 2 ? STYLE_NAME[i]
         : what == 3 ? FX[i].desc : COOL_S_VERSION;
}
uint32_t API(cs_theme_color)(int theme, int i) { return THEMES[theme].c[i % 7]; }

/* ==== 5b. Terminal ======================================================== */
#else
#include <errno.h>
#include <getopt.h>
#include <langinfo.h>
#include <locale.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/time.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t got_quit, got_stop, got_winch;
static void on_quit(int s) { got_quit = s; }
static void on_stop(int s) { (void)s; got_stop = 1; }
static void on_winch(int s) { (void)s; got_winch = 1; }

static char  *obuf;
static size_t olen, ocap;
static int    out_dead;
static void o_put(const char *s, size_t n) {
    if (olen + n > ocap) {
        ocap = (olen + n) * 2 + 4096;
        obuf = realloc(obuf, ocap);
        if (!obuf) abort();
    }
    memcpy(obuf + olen, s, n);
    olen += n;
}
static void o_str(const char *s) { o_put(s, strlen(s)); }
static void o_flush(void) {
    size_t off = 0;
    while (off < olen && !out_dead) {
        ssize_t n = write(STDOUT_FILENO, obuf + off, olen - off);
        if (n > 0) off += (size_t)n;
        else if (errno == EAGAIN) { usleep(2000); if (got_quit) break; }
        else if (errno != EINTR) out_dead = 1;
    }
    olen = 0;
}
static void o_utf8(uint32_t c) {
    char b[3];
    if (c < 0x80) { b[0] = (char)c; o_put(b, 1); return; }
    b[0] = (char)(0xe0 | c >> 12); b[1] = (char)(0x80 | (c >> 6 & 63)); b[2] = (char)(0x80 | (c & 63));
    o_put(b, 3);
}

static int cube(int v) { return v < 48 ? 0 : v < 115 ? 1 : (v - 35) / 40; }
static int to_256(uint32_t c) {
    static const int L[6] = { 0, 95, 135, 175, 215, 255 };
    int r = (int)(c >> 16 & 255), g = (int)(c >> 8 & 255), b = (int)(c & 255);
    int qr = cube(r), qg = cube(g), qb = cube(b), avg = (r + g + b) / 3;
    int gi = maxi(0, mini(23, (avg - 3) / 10)), gv = 8 + gi * 10;
    int dc = (L[qr] - r) * (L[qr] - r) + (L[qg] - g) * (L[qg] - g) + (L[qb] - b) * (L[qb] - b);
    int dg = (gv - r) * (gv - r) + (gv - g) * (gv - g) + (gv - b) * (gv - b);
    return dg < dc ? 232 + gi : 16 + 36 * qr + 6 * qg + qb;
}
static int to_16(uint32_t c) {                   /* by hue, so dim colors stay colored */
    int r = (int)(c >> 16 & 255), g = (int)(c >> 8 & 255), b = (int)(c & 255), m = maxi(r, maxi(g, b)), lo = mini(r, mini(g, b));
    int code = m < 40 ? 0 : m - lo < m / 4 ? 7 : (r > m * 5 / 8 ? 1 : 0) | (g > m * 5 / 8 ? 2 : 0) | (b > m * 5 / 8 ? 4 : 0);
    if (code == 0) return 90;
    return m > 150 ? 90 + code : code == 7 && m < 110 ? 90 : 30 + code;
}
static uint32_t cur_fg, cur_bg;
#define UNSET 0xfe000000u
static void o_color(uint32_t c, int bg) {
    char b[32];
    uint32_t *cur = bg ? &cur_bg : &cur_fg;
    if (*cur == c || O.colors == 0) return;
    *cur = c;
    if (bg && c == NOBG) { o_str("\033[49m"); return; }
    if (O.colors > 256) snprintf(b, sizeof b, "\033[%d;2;%d;%d;%dm", bg ? 48 : 38, (int)(c >> 16 & 255), (int)(c >> 8 & 255), (int)(c & 255));
    else if (O.colors == 256) snprintf(b, sizeof b, "\033[%d;5;%dm", bg ? 48 : 38, to_256(c));
    else if (bg) snprintf(b, sizeof b, "\033[40m");
    else snprintf(b, sizeof b, "\033[%dm", to_16(c));
    o_str(b);
}
static void o_cell(const Cell *c) {
    o_color(c->bg, 1);
    if (c->ch != ' ') o_color(c->fg, 0);
    o_utf8(c->ch);
}
static void o_reset(void) { if (O.colors) o_str("\033[0m"); cur_fg = cur_bg = UNSET; }

static Cell shown[MAXW * MAXH];
static int  full_repaint = 1;
static int same(const Cell *a, const Cell *b) {
    return a->ch == b->ch && a->bg == b->bg && (a->ch == ' ' || a->fg == b->fg);
}
static void present(void) {
    char b[32];
    o_str("\033[?2026h");                        /* synchronized update: no tearing where supported */
    if (full_repaint) { o_reset(); o_str("\033[0m\033[2J"); cur_fg = cur_bg = UNSET; }
    for (int y = 0; y < H; y++) {
        int at = -2;
        for (int x = 0; x < W; x++) {
            int i = y * W + x;
            if (!full_repaint && same(&scr[i], &shown[i])) continue;
            if (at != x) { snprintf(b, sizeof b, "\033[%d;%dH", y + 1, x + 1); o_str(b); }
            o_cell(&scr[i]);
            shown[i] = scr[i];
            at = x + 1;
        }
    }
    full_repaint = 0;
    o_reset();
    o_str("\033[?2026l");
    o_flush();
}

static struct termios tty_old;
static int tty_in, tty_saved, ui_on, mouse_on;
static void ui_enter(void) {
    if (tty_in && tcgetattr(STDIN_FILENO, &tty_old) == 0) {
        struct termios t = tty_old;
        tty_saved = 1;
        t.c_lflag &= ~(tcflag_t)(ICANON | ECHO);
        t.c_cc[VMIN] = 0; t.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &t);
    }
    o_str("\033[?1049h\033[?25l\033[?7l");       /* alternate screen, no cursor, no wrapping */
    o_flush();
    ui_on = 1; full_repaint = 1;
}
static void ui_leave(void) {
    if (!ui_on) return;
    ui_on = 0;
    if (mouse_on) o_str("\033[?1002l\033[?1006l");
    mouse_on = 0;
    o_str("\033[0m\033[?7h\033[?25h\033[?1049l");
    o_flush();
    if (tty_saved) { tcflush(STDIN_FILENO, TCIFLUSH); tcsetattr(STDIN_FILENO, TCSANOW, &tty_old); }
}

static int read_size(int *w, int *h) {
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) != 0 || ws.ws_col == 0 || ws.ws_row == 0) return 0;
    *w = ws.ws_col; *h = ws.ws_row;
    return 1;
}
static double maxd(double a, double b) { return a > b ? a : b; }
static double now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

/* Handles everything waiting on stdin. Returns 0 to quit. */
static int read_keys(void) {
    unsigned char b[256];
    ssize_t n = read(STDIN_FILENO, b, sizeof b);
    if (n == 0) { tty_in = 0; return 0; }        /* terminal went away */
    for (ssize_t i = 0; i < n; i++) {
        int k = b[i];
        if (k == 27 && i + 1 < n && (b[i + 1] == '[' || b[i + 1] == 'O')) {
            char seq[40];
            int l = 0;
            i += 2;
            while (i < n && l < 38) { seq[l++] = (char)b[i]; if (b[i] >= 0x40 && b[i] != '[') break; i++; }
            seq[l] = 0;
            char end = l ? seq[l - 1] : 0;
            int btn, mx, my;
            if (seq[0] == '<' && sscanf(seq + 1, "%d;%d;%d", &btn, &mx, &my) == 3) {
                if ((btn & 3) == 0 && btn < 64) {
                    mouse.x = (float)mx * 2 - 1; mouse.y = (float)my * 4 - 2;
                    mouse.down = end == 'm' ? 0 : btn & 32 ? 2 : 1;
                }
                continue;
            }
            k = end == 'C' ? K_RIGHT : end == 'D' ? K_LEFT : 0;
            if (!k && A.play) continue;
            if (!k) k = 1;
        }
        if (!app_key(k)) return 0;
    }
    return 1;
}

static int run_ui(double fps, double duration) {
    struct sigaction sa;
    int w = 80, h = 24;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_quit;
    sigaction(SIGINT, &sa, NULL); sigaction(SIGTERM, &sa, NULL); sigaction(SIGHUP, &sa, NULL); sigaction(SIGQUIT, &sa, NULL);
    sa.sa_handler = on_stop; sigaction(SIGTSTP, &sa, NULL);
    sa.sa_handler = on_winch; sigaction(SIGWINCH, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);
    tty_in = isatty(STDIN_FILENO);
    read_size(&w, &h);
    app_resize(w, h);
    ui_enter();
    double start = now(), last = start, next = start;
    while (!got_quit && !out_dead && A.phase != PH_DONE) {
        double t = now();
        if (duration > 0 && t - start > duration) break;
        if (got_winch) {
            got_winch = 0;
            if (read_size(&w, &h)) app_resize(w, h);
            full_repaint = 1;
        }
        if (got_stop) {                          /* Ctrl-Z: hand the terminal back properly */
            got_stop = 0;
            ui_leave();
            raise(SIGSTOP);
            ui_enter();
            last = next = now();
            got_winch = 1;
            continue;
        }
        if (A.play && !mouse_on && tty_in) { o_str("\033[?1002h\033[?1006h"); mouse_on = 1; }
        app_frame((float)(t - last));
        last = t;
        present();
        next = maxd(next, t - .1) + 1 / fps;
        for (;;) {
            double left = next - now();
            fd_set in;                           /* select, because poll on macOS cannot watch /dev/tty */
            struct timeval tv = { 0, left > 0 ? (int)(minf((float)left, .9f) * 1e6f) + 1 : 0 };
            FD_ZERO(&in);
            if (tty_in) FD_SET(STDIN_FILENO, &in);
            if (got_quit || got_stop || got_winch) break;
            if (select(1, &in, NULL, NULL, &tv) > 0) { if (!read_keys()) got_quit = SIGINT; }
            else if (now() >= next) break;
        }
    }
    ui_leave();
    if (got_quit && got_quit != SIGINT) return 128 + got_quit;
    return 0;
}

/* The finished S, printed where the cursor is. No clearing, no cursor tricks. */
static void print_static(int rainbow, int is_tty) {
    int tw = 80, th = 24, n = O.scale > 0 ? (int)O.scale : is_tty ? 3 : 2;
    if (is_tty && read_size(&tw, &th)) while (n > 1 && (10 * n > th - 2 || 8 * n + 4 > tw)) n--;
    app_resize(8 * n + 4, 10 * n + (O.tag[0] ? 2 : 0));
    O.scale = 0;
    canvas_clear();
    S s = main_s();
    s.u = (float)n * 4; s.cy = (float)n * 20;
    s.mode = rainbow ? C_RAINBOW : C_STAGE; s.phase = .2f; s.glow = .5f;
    if (s.style != STYLE_CLASSIC) s.u -= .35f;   /* keeps the round line ends inside the box */
    draw_s(&s);
    if (O.tag[0]) text_mid(H - 1, O.tag, grad(.45f));
    compose();
    for (int y = 0; y < H; y++) {
        int end = W;
        while (end > 0 && scr[y * W + end - 1].ch == ' ' && scr[y * W + end - 1].bg == NOBG) end--;
        cur_fg = cur_bg = UNSET;
        for (int x = 0; x < end; x++) o_cell(&scr[y * W + x]);
        o_reset();
        o_str("\n");
    }
    o_flush();
}

static void detect_terminal(int is_tty) {
    const char *term = getenv("TERM"), *ct = getenv("COLORTERM"), *nc = getenv("NO_COLOR");
    if (!term) term = "";
    setlocale(LC_CTYPE, "");
    O.utf8 = !strcmp(nl_langinfo(CODESET), "UTF-8") && strcmp(term, "linux") != 0;
    if ((nc && *nc) || !is_tty || !strcmp(term, "dumb") || !*term) O.colors = 0;
    else if (ct && (!strcmp(ct, "truecolor") || !strcmp(ct, "24bit"))) O.colors = 1 << 24;
    else if (strstr(term, "direct") || strstr(term, "kitty") || strstr(term, "ghostty") || strstr(term, "alacritty")) O.colors = 1 << 24;
    else if (strstr(term, "256")) O.colors = 256;
    else O.colors = 16;
}

static void usage(FILE *f) {
    fputs(
        "Usage: cool-s [OPTIONS]\n\n"
        "Draw the legendary Cool S in your terminal.\n\n"
        "What to watch\n"
        "  -x, --fx NAME[,NAME]  Play these effects after the S is drawn (see --list)\n"
        "  -r, --rainbow         Rainbow finale, same as --fx rainbow\n"
        "  -o, --oppenheimer     Detonate the S at the end, same as --fx oppenheimer\n"
        "      --sl              All aboard the S train\n"
        "  -p, --play            Playground: change everything live, press ? for keys\n"
        "      --show            Screensaver: every effect, shuffled, until a key is pressed\n"
        "      --learn           Learn to draw it, one step at a time\n\n"
        "How it looks\n"
        "  -t, --theme NAME      Color theme, or \"random\"\n"
        "      --style NAME      neon, marker or classic\n"
        "  -s, --scale N         Rows per unit, 1-15 (default: fit the terminal)\n"
        "      --tag TEXT        Your own words under the S\n"
        "      --solid           Paint a black background instead of the terminal's own\n"
        "      --no-sparks       No spark particles\n"
        "      --plain           ASCII only, no color\n"
        "      --ascii           No Unicode, color is fine\n"
        "      --color MODE      auto, never, 16, 256 or truecolor\n\n"
        "Timing\n"
        "  -f, --fast            Skip the drawing: print the finished S and exit\n"
        "  -d, --delay USECS     Pen speed, microseconds per step (default: 40000)\n"
        "      --speed X         Effect speed, 0.2 to 4 (default: 1)\n"
        "      --fps N           Frames per second, 5-120 (default: 30)\n"
        "      --duration SECS   Exit by itself after this long\n"
        "      --seed N          Same number, same randomness\n\n"
        "  -l, --list            List effects, themes and styles\n"
        "  -V, --version         Print the version\n"
        "  -h, --help            Show this help\n\n"
        "Examples\n"
        "  cool-s                        buy the ticket, take the ride\n"
        "  cool-s -f                     just print one (made for .bashrc)\n"
        "  cool-s --fx fire -t ice       cold fire\n"
        "  cool-s -x spin,graffiti,o     a triple feature\n"
        "  cool-s --show --theme random  leave it on at the office party\n", f);
}

static double number(const char *opt, const char *s, double lo, double hi) {
    char *end;
    double v = strtod(s, &end);
    if (end == s || *end || !(v >= lo && v <= hi)) {
        fprintf(stderr, "cool-s: %s wants a number from %g to %g, not \"%s\"\n", opt, lo, hi, s);
        exit(1);
    }
    return v;
}
static int pick(const char *s, int what) {
    static const char *const K[] = { "effect", "theme", "style" };
    int i = find_name(s, what);
    if (i < 0) {
        fprintf(stderr, "cool-s: no %s called \"%s\". Try: cool-s --list\n", K[what], s);
        exit(1);
    }
    return i;
}

int main(int argc, char *argv[]) {
    enum { L_SL = 256, L_SHOW, L_LEARN, L_STYLE, L_TAG, L_SOLID, L_NOSPARKS, L_PLAIN, L_ASCII, L_COLOR,
           L_SPEED, L_FPS, L_DURATION, L_SEED };
    static const struct option LONG[] = {
        { "fx", 1, 0, 'x' }, { "rainbow", 0, 0, 'r' }, { "oppenheimer", 0, 0, 'o' }, { "sl", 0, 0, L_SL },
        { "play", 0, 0, 'p' }, { "show", 0, 0, L_SHOW }, { "screensaver", 0, 0, L_SHOW }, { "learn", 0, 0, L_LEARN },
        { "theme", 1, 0, 't' }, { "style", 1, 0, L_STYLE }, { "scale", 1, 0, 's' }, { "tag", 1, 0, L_TAG },
        { "solid", 0, 0, L_SOLID }, { "no-sparks", 0, 0, L_NOSPARKS }, { "plain", 0, 0, L_PLAIN },
        { "ascii", 0, 0, L_ASCII }, { "color", 1, 0, L_COLOR }, { "fast", 0, 0, 'f' }, { "delay", 1, 0, 'd' },
        { "speed", 1, 0, L_SPEED }, { "fps", 1, 0, L_FPS }, { "duration", 1, 0, L_DURATION }, { "seed", 1, 0, L_SEED },
        { "list", 0, 0, 'l' }, { "version", 0, 0, 'V' }, { "help", 0, 0, 'h' }, { 0, 0, 0, 0 }
    };
    int is_tty = isatty(STDOUT_FILENO), fast = 0, rainbow_only = 1, style = -1, ascii = 0, plain = 0, c;
    double fps = 30, duration = 0;
    const char *color = "auto", *theme = NULL, *fx_arg[24];
    int n_arg = 0;

    rng_state = (uint32_t)time(NULL) * 2654435761u ^ (uint32_t)getpid();
    if (!rng_state) rng_state = 1;
    while ((c = getopt_long(argc, argv, "x:ropt:s:fd:lVh", LONG, NULL)) != -1) {
        switch (c) {
        case 'x':
            for (char *p = strtok(optarg, ","); p; p = strtok(NULL, ",")) if (n_arg < 24) fx_arg[n_arg++] = p;
            rainbow_only = 0;
            break;
        case 'r': if (n_arg < 24) fx_arg[n_arg++] = "rainbow"; break;
        case 'o': if (n_arg < 24) fx_arg[n_arg++] = "oppenheimer"; rainbow_only = 0; break;
        case L_SL: if (n_arg < 24) fx_arg[n_arg++] = "train"; fast = 1; rainbow_only = 0; break;
        case 'p': A.play = 1; break;
        case L_SHOW: A.show = 1; break;
        case L_LEARN: A.learn = 1; break;
        case 't': theme = optarg; break;
        case L_STYLE: style = pick(optarg, 2); break;
        case 's': O.scale = (float)(int)number("--scale", optarg, 1, 15); break;
        case L_TAG: {                            /* one cell per character, so printable ASCII only */
            int k = 0;
            for (const char *p = optarg; *p && k < (int)sizeof O.tag - 1; p++)
                if ((unsigned char)*p < 0x80) O.tag[k++] = *p >= ' ' && *p < 127 ? *p : ' ';
                else if (((unsigned char)*p & 0xc0) == 0xc0) O.tag[k++] = '?';
            O.tag[k] = 0;
            break;
        }
        case L_SOLID: O.solid = 1; break;
        case L_NOSPARKS: O.sparks = 0; break;
        case L_PLAIN: plain = 1; break;
        case L_ASCII: ascii = 1; break;
        case L_COLOR: color = optarg; break;
        case 'f': fast = 1; break;
        case 'd': O.unit_time = (float)(number("--delay", optarg, 0, 10e6) * 3 / 1e6); break;
        case L_SPEED: O.speed = (float)number("--speed", optarg, .2, 4); break;
        case L_FPS: fps = number("--fps", optarg, 5, 120); break;
        case L_DURATION: duration = number("--duration", optarg, 0, 1e7); break;
        case L_SEED: rng_state = (uint32_t)number("--seed", optarg, 0, 4294967295.0) * 2654435761u ^ 0x5C001u; if (!rng_state) rng_state = 1; break;
        case 'l':
            printf("Effects (--fx)\n");
            for (int i = 0; i < N_FX; i++) printf("  %-12s %s\n", FX[i].name, FX[i].desc);
            printf("\nThemes (--theme)\n ");
            for (int i = 0; i < N_THEMES; i++) printf("%s %s", i == 7 ? "\n " : "", THEMES[i].name);
            printf("\n\nStyles (--style)\n ");
            for (int i = 0; i < N_STYLES; i++) printf(" %s", STYLE_NAME[i]);
            printf("\n\nThe start of a name is enough, and \"random\" works for all three.\n");
            return 0;
        case 'V': printf("cool-s %s\n", COOL_S_VERSION); return 0;
        case 'h': usage(stdout); return 0;
        default: fprintf(stderr, "Try: cool-s --help\n"); return 1;
        }
    }
    if (optind < argc) {
        fprintf(stderr, "cool-s: did not expect \"%s\". Try: cool-s --help\n", argv[optind]);
        return 1;
    }
    if (theme) O.theme = pick(theme, 1);
    for (int i = 0; i < n_arg; i++) A.queue[A.nq++] = pick(fx_arg[i], 0);

    detect_terminal(is_tty);
    if (!strcmp(color, "never") || !strcmp(color, "none")) O.colors = 0;
    else if (!strcmp(color, "16")) O.colors = 16;
    else if (!strcmp(color, "256")) O.colors = 256;
    else if (!strcmp(color, "truecolor") || !strcmp(color, "always")) O.colors = 1 << 24;
    else if (strcmp(color, "auto") != 0) { fprintf(stderr, "cool-s: --color is auto, never, 16, 256 or truecolor\n"); return 1; }
    if (plain) { O.colors = 0; ascii = 1; }
    if (ascii) O.utf8 = 0;
    O.style = style >= 0 ? style : O.utf8 && O.colors ? STYLE_NEON : STYLE_CLASSIC;
    if (O.style == STYLE_MARKER && O.colors < 256) O.style = O.utf8 ? STYLE_NEON : STYLE_CLASSIC;

    int moving = A.play || A.show || A.learn || (A.nq && !rainbow_only);
    if (!is_tty || (fast && !moving)) {
        print_static(A.nq && A.queue[0] == FX_RAINBOW, is_tty);
        return out_dead;
    }
    if (O.tag[0]) new_quip();
    A.hint = isatty(STDIN_FILENO);
    if (!A.hint && duration <= 0 && !A.show) duration = 20;   /* nobody can press a key */
    if (A.show) next_in_show();
    else if (fast && A.nq) { A.fx = A.queue[0]; begin(PH_FX); }
    else if (fast) begin(PH_FX);
    else begin(PH_DRAW);
    A.trans = 0;
    A.hud = 4;
    return run_ui(fps, duration);
}
#endif
