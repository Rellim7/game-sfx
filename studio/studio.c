/* SPDX-License-Identifier: MIT */
/* The firmware's sound engine for the PC studio, in WebAssembly: one sound being designed, rendered whole into a buffer.
 * The same sfx.c, recipes.c and design.c as the FM-1's. */
#include <stdint.h>
#include "sfx.h"
#include "design.h"
#include "link.h"
#define EX __attribute__((used, visibility("default")))
#define MAXF (44100u * 20u)
#define BLK 256u

static sfx_t cur;
static slot_t rec;
static float buf[MAXF * 2u];
static char txt[16];
static uint8_t sx[1024];

EX void st_init(void) { sfx_init(); design_generate(&cur, 0, 1); }
EX uint32_t st_nbank(void) { return NBANK; }
EX uint32_t st_nparam(void) { return NPARAM; }
EX uint32_t st_nkind(void) { return NKIND; }
EX uint32_t st_nspace(void) { return NSPACE; }
EX uint32_t st_nshape(void) { return NWSHAPE; }
EX const char *st_bank_name(uint32_t b) { return BANKS[b].name; }
EX const char *st_snd_name(uint32_t b, uint32_t i) { return BANKS[b].snd[i].name; }
EX const char *st_kind_name(uint32_t k) { return KIND_NAME[k]; }
EX const char *st_group_name(uint32_t k) { return GROUP_NAME[k]; }
EX const char *st_page_name(uint32_t k) { return PAGE_NAME[k]; }
EX const char *st_space_name(uint32_t k) { return SPACE_NAME[k]; }
EX const char *st_shape_name(uint32_t k) { return WSHAPE_NAME[k]; }
EX const char *st_param_name(uint32_t p) { return param_name(p); }

EX void st_load(uint32_t b, uint32_t i) { design_copy(&cur, &BANKS[b].snd[i]); design_clean(&cur); }
EX void st_generate(uint32_t kind, uint32_t seed) { design_generate(&cur, kind, seed); }
EX void st_mutate(float amount, uint32_t seed) { design_mutate(&cur, amount, seed); }
EX float st_get(uint32_t l, uint32_t p) { return param_get(&cur.l[l], p); }
EX void st_set(uint32_t l, uint32_t p, float x)
{
    param_set(&cur.l[l], p, x);
    wave_ready(&cur);
    design_clean(&cur);
}
EX const char *st_text(uint32_t l, uint32_t p) { param_text(&cur.l[l], p, txt); return txt; }
EX int st_used(uint32_t l, uint32_t p) { return param_used(&cur.l[l], p); }
EX int8_t *st_wave(void) { return cur.wave; }
EX void st_wshape(uint32_t s, uint32_t seed) { wave_shape(cur.wave, s, seed); }
EX void st_wsmooth(void) { wave_smooth(cur.wave); }
EX void st_wfold(void) { wave_fold(cur.wave); }
EX int st_holds(void) { return ((cur.l[0].fl | cur.l[1].fl | cur.l[2].fl) & (LF_HOLD | LF_LOOP)) != 0; }

EX float *st_buf(void) { return buf; }
/* the sound as the FM-1 plays it: frames in st_buf (stereo). hold: seconds the key is down; semi: played in pitch */
EX uint32_t st_render(uint32_t seed, float hold, float max_s, float semi, uint32_t vary, uint32_t space, uint32_t dist, int32_t len, float trim)
{
    static int32_t lr[BLK * 2u];
    sfx_conf_t c = {0};
    uint32_t n = 0, i, max = (uint32_t)(max_s * 44100.0f), quiet = 0, last = 0, up = (uint32_t)(hold * 44100.0f);
    int rel = 0;
    if (max > MAXF - BLK)
        max = MAXF - BLK;
    c.len = (uint8_t)len;
    c.var = (uint8_t)vary;
    c.space = (uint8_t)space;
    c.dist = (uint8_t)dist;
    sfx_reset();
    sfx_set(&c);
    for (i = 0; i < 24u; i++)            /* (the master gain glides in; the space's filters settle) */
        sfx_render(lr, BLK, 4096u);
    sfx_reset();
    sfx_seed(seed);
    sfx_key(1, &cur, __builtin_powf(2.0f, semi / 12.0f), 0, 127, trim);
    while (n < max) {
        float pk = 0.0f;
        if (!rel && n >= up) {
            sfx_release(1);
            rel = 1;
        }
        sfx_render(lr, BLK, 4096u);
        for (i = 0; i < BLK * 2u; i++) {
            float x = (float)lr[i] / 7470000.0f;      /* (the render's full scale at MASTER up) */
            buf[n * 2u + i] = x;
            x = x < 0 ? -x : x;
            if (x > pk)
                pk = x;
        }
        n += BLK;
        if (pk > 0.0006f)
            last = n;
        quiet = pk > 0.0006f ? 0 : quiet + BLK;
        if (rel && !sfx_voices() && quiet > 11025u)
            break;
    }
    n = last;
    for (i = 0; n && i < 256u && i < n; i++) {        /* (its last 6 ms down to nothing: no click) */
        float g = (float)i / 256.0f;
        buf[(n - 1u - i) * 2u] *= g;
        buf[(n - 1u - i) * 2u + 1u] *= g;
    }
    return n;
}

/* the record: the studio's library files and the FM-1's slots */
EX uint8_t *st_rec(void) { return (uint8_t *)&rec; }
EX uint32_t st_rec_size(void) { return sizeof rec; }
EX char *st_rec_name(void) { return rec.name; }
EX void st_rec_put(float trim) { char n[16]; uint32_t i; for (i = 0; i < 16u; i++) n[i] = rec.name[i]; n[15] = 0; slot_put(&rec, &cur, n, trim); }
EX float st_rec_get(void) { float t; char n[16]; return slot_get(&rec, &cur, n, &t) ? t : 0.0f; }
/* SysEx: a frame for cmd (with the record for PUT and PLAY) in st_sx; the record out of a GET's answer */
EX uint8_t *st_sx(void) { return sx; }
EX uint32_t st_sx_make(uint32_t cmd, uint32_t slot)
{
    uint32_t n = 0;
    sx[n++] = 0xF0;
    sx[n++] = LK_ID0; sx[n++] = LK_ID1; sx[n++] = LK_ID2; sx[n++] = LK_ID3;
    sx[n++] = (uint8_t)cmd;
    sx[n++] = (uint8_t)slot;
    if (cmd == LK_PUT || cmd == LK_PLAY)
        n += pack7(sx + n, (const uint8_t *)&rec, sizeof rec);
    sx[n++] = 0xF7;
    return n;
}
EX int st_sx_rec(uint32_t n)             /* sx holds a whole F0 .. F7 answer to GET */
{
    return n > 8u && unpack7((uint8_t *)&rec, sizeof rec, sx + 7, n - 8u) == sizeof rec && rec.magic == SLOT_MAGIC;
}
