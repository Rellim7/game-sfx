/* SPDX-License-Identifier: MIT */
/* Sound design: every parameter of a layer by number (the editor's pages and the PC studio's sliders), the generators
 * that roll a new sound of a kind, mutation, the drawn wave, and a sound as a fixed record (a user slot, a SysEx). Shared by
 * the firmware (app.c) and the studio (studio/studio.c); main loop only. */
#pragma once
#include "sfx.h"

/* the parameters, in pages of four (the FM-1's four knobs) */
enum {
    P_SRC, P_GAIN, P_PAN, P_DELAY,
    P_F0, P_F1, P_FT, P_BEND,
    P_JUMP, P_JUMP_T, P_LFO_HZ, P_LFO_PITCH,
    P_ATT, P_DEC, P_SUS, P_LEN,
    P_REL, P_MODE, P_BURSTS, P_BURST_T,
    P_FLT, P_C0, P_C1, P_CT,
    P_Q, P_LFO_FLT, P_LFO_AMP, P_JITTER,
    P_DRIVE, P_CRUSH, P_BITS, P_RING,
    P_WIDTH, P_RATIO, P_INDEX, P_MATERIAL,
    NPARAM
};
#define NPAGE (NPARAM / 4u)
extern const char *const PAGE_NAME[NPAGE];

const char *param_name(uint32_t p);
float param_get(const sfx_layer_t *l, uint32_t p);            /* 0 .. 1 */
void param_set(sfx_layer_t *l, uint32_t p, float x);
void param_step(sfx_layer_t *l, uint32_t p, int32_t d);       /* d detents */
void param_text(const sfx_layer_t *l, uint32_t p, char out[16]);
int param_used(const sfx_layer_t *l, uint32_t p);             /* 0: this source or setting ignores it */

/* the generators: NGROUP groups of 8 kinds */
#define NGROUP 4u
#define NKIND (NGROUP * 8u)
extern const char *const GROUP_NAME[NGROUP];
extern const char *const KIND_NAME[NKIND];
void design_generate(sfx_t *s, uint32_t kind, uint32_t seed);
void design_mutate(sfx_t *s, float amount, uint32_t seed);    /* amount 0 .. 1 */

/* the wave */
enum { WS_SINE, WS_TRI, WS_SAW, WS_SQUARE, WS_PULSE, WS_ORGAN, WS_VOWEL, WS_SPIKES, WS_STEPS, WS_RANDOM, NWSHAPE };
extern const char *const WSHAPE_NAME[NWSHAPE];
void wave_shape(int8_t *w, uint32_t shape, uint32_t seed);
void wave_smooth(int8_t *w);
void wave_fold(int8_t *w);                                    /* brighter: louder, folded back at the edges */
void wave_ready(sfx_t *s);                                    /* a silent wave becomes a sine */

/* a sound as a record */
#define SLOT_MAGIC 0x31584647u           /* "GFX1" */
typedef struct {
    uint32_t magic;
    char name[16];
    float trim;
    sfx_layer_t l[SFX_NL];
    int8_t wave[WAVE_N];
} slot_t;
void design_copy(sfx_t *d, const sfx_t *s);                   /* the sound, not its name */
void design_clean(sfx_t *s);                                  /* every value real and in range */
int slot_get(const slot_t *r, sfx_t *s, char name[16], float *trim);   /* 0: not a sound */
void slot_put(slot_t *r, const sfx_t *s, const char *name, float trim);

/* 8-bit data in SysEx's 7: each 7 bytes after a byte of their top bits */
#define PACK7(n) ((n) + ((n) + 6u) / 7u)
uint32_t pack7(uint8_t *out, const uint8_t *in, uint32_t n);
uint32_t unpack7(uint8_t *out, uint32_t max, const uint8_t *in, uint32_t n);
