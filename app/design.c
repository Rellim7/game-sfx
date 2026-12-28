/* SPDX-License-Identifier: MIT */
/* Sound design (design.h): parameters, generators, mutation, the drawn wave, records. */
#include "plat.h"
#include "fastmath.h"
#include "design.h"

/* ------------------------------------------------------------- parameters --- */
enum { K_LIN, K_LOG, K_LOGZ, K_INT, K_ENUM };                 /* K_LOGZ: logarithmic, with 0 (off) at the bottom */
enum { U_NONE, U_HZ, U_S, U_PCT, U_SEMI, U_OCT, U_X };
typedef struct {
    const char *name;
    uint8_t kind, unit;
    uint16_t off;
    float lo, hi;
} param_t;
#define F(m) (uint16_t)__builtin_offsetof(sfx_layer_t, m)
static const param_t PT[NPARAM] = {
    {"SOURCE", K_ENUM, U_NONE, F(src), 0, NSRC - 1},   {"LEVEL", K_LIN, U_PCT, F(g), 0, 2},
    {"PAN", K_LIN, U_PCT, F(pan), -1, 1},              {"DELAY", K_LOGZ, U_S, F(dl), .005f, 3},
    {"PITCH", K_LOG, U_HZ, F(f0), 15, 12000},          {"SWEEP TO", K_LOGZ, U_HZ, F(f1), 15, 12000},
    {"SWEEP TIME", K_LOGZ, U_S, F(ft), .005f, 6},      {"BURST PITCH", K_LIN, U_SEMI, F(bp), -12, 12},
    {"JUMP", K_LIN, U_SEMI, F(aj), -24, 24},           {"JUMP AFTER", K_LOGZ, U_S, F(at), .01f, 2},
    {"LFO SPEED", K_LOGZ, U_HZ, F(lh), .1f, 80},       {"LFO > PITCH", K_LIN, U_SEMI, F(lp), 0, 24},
    {"ATTACK", K_LOG, U_S, F(a), .001f, 3},            {"DECAY", K_LOG, U_S, F(d), .005f, 8},
    {"SUSTAIN", K_LIN, U_PCT, F(s), 0, 1},             {"GATE", K_LOGZ, U_S, F(len), .02f, 6},
    {"RELEASE", K_LOGZ, U_S, F(r), .01f, 5},           {"MODE", K_ENUM, U_NONE, F(fl), 0, 2},
    {"BURSTS", K_INT, U_NONE, F(nb), 1, 24},           {"BURST GAP", K_LOGZ, U_S, F(bi), .01f, 2},
    {"FILTER", K_ENUM, U_NONE, F(flt), 0, NFLT - 1},   {"CUTOFF", K_LOG, U_HZ, F(c0), 20, 18000},
    {"CUTOFF TO", K_LOGZ, U_HZ, F(c1), 20, 18000},     {"CUTOFF TIME", K_LOGZ, U_S, F(ct), .005f, 6},
    {"RESONANCE", K_LOG, U_X, F(q), .5f, 14},          {"LFO > FILTER", K_LIN, U_OCT, F(lc), 0, 4},
    {"LFO > LEVEL", K_LIN, U_PCT, F(la), 0, 1},        {"BURST JITTER", K_LIN, U_PCT, F(bj), 0, 1},
    {"DRIVE", K_LIN, U_X, F(dr), 0, 10},               {"CRUSH RATE", K_LIN, U_PCT, F(cr), 0, 1},
    {"CRUSH BITS", K_LIN, U_PCT, F(bd), 0, 1},         {"RING MOD", K_LOGZ, U_HZ, F(rf), 2, 6000},
    {"PULSE WIDTH", K_LIN, U_PCT, F(pw), .04f, .96f},  {"FM RATIO", K_LIN, U_X, F(ra), .25f, 12},
    {"FM / RING TIME", K_LIN, U_X, F(ix), 0, 12},      {"MATERIAL", K_ENUM, U_NONE, F(md), 0, NMODES - 1},
};
const char *const PAGE_NAME[NPAGE] = {"SOURCE", "PITCH", "WOBBLE", "ENVELOPE", "REPEAT", "FILTER", "MOTION", "DIRT", "TIMBRE"};
static const char *const SRC_NAME[NSRC] = {"OFF", "SINE", "TRIANGLE", "SAW", "PULSE", "NOISE", "RUMBLE", "CRACKLE", "FM",
                                           "RESONATOR", "DRAWN WAVE"};
static const char *const FLT_NAME[NFLT] = {"OFF", "LOW PASS", "HIGH PASS", "BAND PASS"};
static const char *const MODE_NAME[3] = {"ONE SHOT", "HOLD", "LOOP"};
static const char *const MAT_NAME[NMODES] = {"WOOD", "METAL", "GLASS", "BELL", "PLATE", "SKIN", "TINE"};
#define ZB 0.02f                         /* K_LOGZ: the bottom of the travel is 0 */

static inline float *fp(const sfx_layer_t *l, uint32_t p) { return (float *)((uint8_t *)l + PT[p].off); }
static inline uint8_t *bp(const sfx_layer_t *l, uint32_t p) { return (uint8_t *)l + PT[p].off; }
static float unit(float x) { return x > 0.0f ? (x < 1.0f ? x : 1.0f) : 0.0f; }     /* (not a number: 0) */

const char *param_name(uint32_t p) { return p < NPARAM ? PT[p].name : ""; }

float param_get(const sfx_layer_t *l, uint32_t p)
{
    const param_t *t = &PT[p];
    float v;
    if (t->kind >= K_INT) {
        v = (float)*bp(l, p);
        return unit((v - t->lo) / (t->hi - t->lo));
    }
    v = *fp(l, p);
    if (t->kind == K_LIN)
        return unit((v - t->lo) / (t->hi - t->lo));
    if (v <= 0.0f || (t->kind == K_LOG && v <= t->lo))
        return 0.0f;
    v = unit(fm_log2f(fm_maxf(v, t->lo) / t->lo) / fm_log2f(t->hi / t->lo));
    return t->kind == K_LOGZ ? ZB + (1.0f - ZB) * v : v;
}

void param_set(sfx_layer_t *l, uint32_t p, float x)
{
    const param_t *t = &PT[p];
    x = unit(x);
    if (t->kind >= K_INT)
        *bp(l, p) = (uint8_t)(t->lo + x * (t->hi - t->lo) + 0.5f);
    else if (t->kind == K_LIN)
        *fp(l, p) = t->lo + x * (t->hi - t->lo);
    else if (t->kind == K_LOGZ && x < ZB * 0.999f)
        *fp(l, p) = 0.0f;
    else {
        if (t->kind == K_LOGZ)
            x = (x - ZB) / (1.0f - ZB);
        *fp(l, p) = t->lo * fm_exp2f(fm_log2f(t->hi / t->lo) * unit(x));
    }
}

void param_step(sfx_layer_t *l, uint32_t p, int32_t d)
{
    const param_t *t = &PT[p];
    if (t->kind >= K_INT) {
        *bp(l, p) = (uint8_t)clamp((int32_t)*bp(l, p) + d, (int32_t)t->lo, (int32_t)t->hi);
        return;
    }
    if (t->unit == U_SEMI) {             /* whole semitones */
        float v = fm_floorf(*fp(l, p) + 0.5f) + (float)d;
        *fp(l, p) = fm_clampf(v, t->lo, t->hi);
        return;
    }
    {
        float x = param_get(l, p), st = t->kind == K_LIN ? 0.025f : 0.02f;
        if (t->kind == K_LOGZ && x <= 0.0f && d > 0)
            x = ZB + st * (float)(d - 1);
        else
            x += st * (float)d;
        param_set(l, p, x);
    }
}

static char *put_int(char *o, int32_t v)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0)
        *o++ = '-';
    do
        t[n++] = (char)('0' + u % 10u);
    while (u /= 10u);
    while (n)
        *o++ = t[--n];
    return o;
}
static char *put_dec(char *o, float v, uint32_t places)
{
    int32_t m = places == 2u ? 100 : places == 1u ? 10 : 1, i = (int32_t)(v * (float)m + (v < 0.0f ? -0.5f : 0.5f));
    if (i < 0) {
        *o++ = '-';
        i = -i;
    }
    o = put_int(o, i / m);
    if (places) {
        *o++ = '.';
        if (places == 2u)
            *o++ = (char)('0' + i / 10 % 10);
        *o++ = (char)('0' + i % 10);
    }
    return o;
}
static char *put_str(char *o, const char *s)
{
    while (*s)
        *o++ = *s++;
    return o;
}

void param_text(const sfx_layer_t *l, uint32_t p, char out[16])
{
    const param_t *t = &PT[p];
    char *o = out;
    float v;
    if (t->kind == K_ENUM) {
        uint32_t i = *bp(l, p);
        const char *s = p == P_SRC ? SRC_NAME[i < NSRC ? i : 0] : p == P_FLT ? FLT_NAME[i < NFLT ? i : 0]
            : p == P_MODE ? MODE_NAME[i < 3u ? i : 0] : MAT_NAME[i < NMODES ? i : 0];
        *put_str(o, s) = 0;
        return;
    }
    if (t->kind == K_INT) {
        *put_int(o, *bp(l, p) ? *bp(l, p) : 1) = 0;
        return;
    }
    v = *fp(l, p);
    if (t->kind == K_LOGZ && v <= 0.0f) {
        *put_str(o, "OFF") = 0;
        return;
    }
    switch (t->unit) {
    case U_HZ: o = v >= 1000.0f ? put_str(put_dec(o, v / 1000.0f, 1), " kHz") : put_str(put_dec(o, v, v < 10.0f), " Hz"); break;
    case U_S: o = v < 1.0f ? put_str(put_dec(o, v * 1000.0f, 0), " ms") : put_str(put_dec(o, v, 2), " s"); break;
    case U_PCT: o = put_str(put_dec(o, v * 100.0f, 0), "%"); break;
    case U_SEMI: o = put_str(put_dec(o, v, v != fm_floorf(v)), " st"); break;
    case U_OCT: o = put_str(put_dec(o, v, 1), " oct"); break;
    default: o = put_dec(o, v, 2); break;
    }
    *o = 0;
}

int param_used(const sfx_layer_t *l, uint32_t p)
{
    int lfo = l->lh > 0.0f, noise = l->src == SRC_NOISE || l->src == SRC_BROWN;
    int bursts = (l->fl & LF_LOOP) || l->nb > 1u;
    if (p == P_SRC)
        return 1;
    if (!l->src)
        return 0;
    switch (p) {
    case P_F0: case P_F1: return !noise;
    case P_FT: return !noise && l->f1 > 0.0f;
    case P_BEND: return !noise && bursts;
    case P_JUMP: case P_JUMP_T: return !noise;
    case P_LFO_PITCH: return !noise && lfo;
    case P_LFO_AMP: return lfo;
    case P_LFO_FLT: return lfo && l->flt;
    case P_DEC: case P_SUS: case P_LEN: case P_REL: return l->src != SRC_MODAL;
    case P_BURST_T: case P_JITTER: return bursts;
    case P_C0: case P_C1: case P_Q: return l->flt != 0;
    case P_CT: return l->flt && l->c1 > 0.0f;
    case P_WIDTH: return l->src == SRC_SQR;
    case P_RATIO: return l->src == SRC_FM;
    case P_INDEX: return l->src == SRC_FM || l->src == SRC_MODAL;
    case P_MATERIAL: return l->src == SRC_MODAL;
    default: return 1;
    }
}

/* ----------------------------------------------------------------- random --- */
static uint32_t gs = 1;
static void gseed(uint32_t s)
{
    gs = s * 2654435761u ^ 0x5bd1e995u;
    if (!gs)
        gs = 1;
}
static float U(void) { gs ^= gs << 13; gs ^= gs >> 17; gs ^= gs << 5; return (float)(gs >> 8) * (1.0f / 16777216.0f); }
static float R(float lo, float hi) { return lo + (hi - lo) * U(); }
static float X(float lo, float hi) { return lo * fm_exp2f(fm_log2f(hi / lo) * U()); }    /* even in octaves */
static int C(float p) { return U() < p; }
static uint32_t N(uint32_t n) { uint32_t i = (uint32_t)(U() * (float)n); return i < n ? i : n - 1u; }

/* ------------------------------------------------------------- generators --- */
const char *const GROUP_NAME[NGROUP] = {"ARCADE", "CYBERPUNK", "SPELLS", "FANTASY"};
const char *const KIND_NAME[NKIND] = {
    "PICKUP", "JUMP", "LASER", "EXPLOSION", "HIT", "POWER UP", "BLIP", "ANYTHING",
    "PLASMA GUN", "GLITCH", "HACKING", "SERVO", "EMP", "SHIELD", "DRONE", "ALARM",
    "FIRE", "ICE", "LIGHTNING", "ARCANE", "HEAL", "DARK", "EARTH", "PORTAL",
    "SWORD", "ARROW", "BLOCK", "MONSTER", "TREASURE", "POTION", "DOOR", "CRYSTAL",
};

static void osc(sfx_layer_t *l, uint32_t src, float f0, float f1, float ft, float d, float g)
{
    l->src = (uint8_t)src;
    l->f0 = f0;
    l->f1 = f1;
    l->ft = ft;
    l->d = d;
    l->g = g;
}
static void flt(sfx_layer_t *l, uint32_t t, float c0, float c1, float ct, float q)
{
    l->flt = (uint8_t)t;
    l->c0 = c0;
    l->c1 = c1;
    l->ct = ct;
    l->q = q;
}
static void lfo(sfx_layer_t *l, float hz, float pitch, float amp, float cut)
{
    l->lh = hz;
    l->lp = pitch;
    l->la = amp;
    l->lc = cut;
}
static void burst(sfx_layer_t *l, uint32_t n, float gap, float jitter, float step)
{
    l->nb = (uint8_t)n;
    l->bi = gap;
    l->bj = jitter;
    l->bp = step;
}
static void ring(sfx_layer_t *l, uint32_t mat, float f0, float time, float g)
{
    l->src = SRC_MODAL;
    l->md = (uint8_t)mat;
    l->f0 = f0;
    l->ix = time;
    l->g = g * .2f;                      /* (the resonators ring far louder than an oscillator) */
}
static void hold(sfx_layer_t *l, float a, float r)
{
    l->fl = LF_HOLD;
    l->a = a;
    l->d = 0.1f;
    l->s = 1.0f;
    l->r = r;
}
static uint32_t tone(void)
{
    static const uint8_t T[6] = {SRC_SQR, SRC_SQR, SRC_SAW, SRC_TRI, SRC_SINE, SRC_FM};
    return T[N(6)];
}
static void timbre(sfx_layer_t *l)
{
    l->pw = R(.12f, .5f);
    if (l->src == SRC_FM) {
        l->ra = C(.5f) ? (float)(1u + N(5)) : R(.5f, 7.0f);
        l->ix = R(1.0f, 8.0f);
    }
}

void design_generate(sfx_t *s, uint32_t kind, uint32_t seed)
{
    sfx_layer_t *a = &s->l[0], *b = &s->l[1], *c = &s->l[2];
    uint32_t i;
    float f, t, g;
    for (i = 0; i < sizeof s->l; i++)
        ((uint8_t *)s->l)[i] = 0;
    gseed(seed ^ kind * 7919u);
    for (i = 0; i < 4u; i++)
        (void)U();
    if (kind == 7u) {                    /* ANYTHING: another kind, bent hard */
        kind = N(NKIND - 1u);
        design_generate(s, kind >= 7u ? kind + 1u : kind, seed + 1u);
        design_mutate(s, 0.9f, seed);
        return;
    }
    switch (kind) {
    case 0:                              /* pickup */
        osc(a, C(.6f) ? SRC_SQR : tone(), X(500, 1600), 0, 0, X(.15f, .5f), .5f);
        a->at = R(.04f, .11f);
        a->aj = (float)(C(.5f) ? 5 : C(.5f) ? 7 : 12);
        timbre(a);
        if (C(.4f)) {
            osc(b, SRC_SINE, a->f0 * 2.0f, 0, 0, a->d * 1.3f, .25f);
            b->dl = a->at;
        }
        break;
    case 1:                              /* jump */
        f = X(140, 420);
        osc(a, tone(), f, f * R(1.8f, 3.6f), R(.1f, .3f), R(.18f, .4f), .5f);
        timbre(a);
        if (C(.4f)) {
            osc(b, SRC_NOISE, 0, 0, 0, R(.04f, .12f), .3f);
            flt(b, FL_HP, X(2500, 6000), 0, 0, .7f);
        }
        break;
    case 2:                              /* laser */
        f = X(700, 3500);
        osc(a, tone(), f, f * X(.05f, .35f), R(.08f, .4f), R(.12f, .5f), .5f);
        timbre(a);
        if (C(.4f))
            lfo(a, R(15, 60), R(1, 7), 0, 0);
        if (C(.4f))
            a->dr = R(.5f, 4);
        if (C(.5f))
            osc(b, SRC_NOISE, 0, 0, 0, R(.02f, .09f), .5f), flt(b, FL_BP, X(1500, 6000), 0, 0, 1);
        break;
    case 3:                              /* explosion */
        t = X(.4f, 2.5f);
        osc(a, SRC_NOISE, 0, 0, 0, t, 1.2f);
        flt(a, FL_LP, X(2500, 11000), X(80, 400), t * R(.4f, 1), R(.6f, 1.6f));
        a->dr = R(0, 4);
        a->cr = C(.4f) ? R(.3f, .7f) : 0;
        osc(b, SRC_SINE, X(80, 200), X(22, 45), t * .4f, t * .7f, 1.0f);
        if (C(.6f)) {
            osc(c, SRC_CRACKLE, X(40, 400), 0, 0, t * 1.3f, 1.2f);
            flt(c, FL_BP, X(800, 3500), 0, 0, 1);
            c->dl = R(0, .15f);
        }
        break;
    case 4:                              /* hit */
        osc(a, SRC_SINE, X(150, 500), X(35, 90), R(.03f, .12f), R(.08f, .25f), 1.0f);
        osc(b, SRC_NOISE, 0, 0, 0, R(.03f, .15f), .9f);
        flt(b, C(.5f) ? FL_LP : FL_BP, X(700, 5000), 0, 0, 1);
        b->cr = C(.5f) ? R(.2f, .7f) : 0;
        if (C(.5f))
            osc(c, SRC_SQR, X(200, 700), X(50, 150), .12f, R(.08f, .2f), .3f), c->bd = R(.3f, .7f);
        break;
    case 5:                              /* power up */
        f = X(220, 660);
        t = R(.05f, .12f);
        osc(a, tone(), f, 0, 0, R(.12f, .4f), .45f);
        burst(a, 3u + N(5), t, 0, (float)(2u + N(4)));
        timbre(a);
        if (C(.5f)) {
            osc(b, SRC_SINE, f, f * 4.0f, t * 7, t * 9, .3f);
            lfo(b, R(6, 18), R(.3f, 2), 0, 0);
            b->a = .1f;
        }
        break;
    case 6:                              /* blip */
        osc(a, tone(), X(300, 2200), 0, 0, R(.03f, .12f), .5f);
        timbre(a);
        if (C(.4f))
            burst(a, 2, R(.05f, .1f), 0, (float)N(8));
        break;
    case 8:                              /* plasma gun */
        f = X(500, 2200);
        osc(a, C(.6f) ? SRC_SAW : SRC_FM, f, f * X(.06f, .25f), R(.08f, .3f), R(.15f, .45f), .6f);
        timbre(a);
        flt(a, FL_LP, X(4000, 12000), X(300, 1200), R(.1f, .4f), R(1, 5));
        osc(b, SRC_NOISE, 0, 0, 0, R(.03f, .12f), .8f);
        flt(b, FL_BP, X(1500, 5000), 0, 0, 1);
        osc(c, SRC_SINE, X(130, 260), X(35, 70), .1f, R(.1f, .3f), .8f);
        if (C(.4f)) {
            i = 2u + N(3);
            t = R(.06f, .1f);
            burst(a, i, t, 0, 0), burst(b, i, t, 0, 0), burst(c, i, t, 0, 0);
            a->d = b->d = c->d = t;
        }
        if (C(.35f))
            a->rf = X(40, 900);
        break;
    case 9:                              /* glitch */
        osc(a, C(.5f) ? SRC_SQR : SRC_FM, X(200, 2500), 0, 0, R(.02f, .07f), .5f);
        timbre(a);
        burst(a, 4u + N(12), R(.02f, .07f), R(.4f, 1), R(-9, 9));
        a->cr = R(.2f, .8f);
        a->bd = R(0, .7f);
        osc(b, SRC_NOISE, 0, 0, 0, R(.02f, .06f), .7f);
        burst(b, 3u + N(8), R(.03f, .1f), R(.5f, 1), 0);
        b->cr = R(.5f, .95f);
        if (C(.5f)) {
            osc(c, SRC_SAW, X(80, 400), X(800, 4000), R(.2f, .6f), R(.2f, .6f), .3f);
            lfo(c, R(15, 50), R(4, 18), 0, 0);
            c->cr = R(.3f, .8f);
        }
        break;
    case 10:                             /* hacking */
        osc(a, SRC_SQR, X(400, 1500), 0, 0, R(.02f, .05f), .4f);
        burst(a, 6u + N(14), R(.04f, .1f), R(0, .5f), (float)N(8) - 3.0f);
        a->pw = R(.1f, .5f);
        osc(b, SRC_SINE, X(1500, 4000), 0, 0, R(.02f, .05f), .3f);
        burst(b, 4u + N(10), R(.06f, .15f), R(.2f, .7f), (float)N(10) - 5.0f);
        if (C(.6f))
            osc(c, SRC_SAW, X(50, 110), 0, 0, R(.4f, 1.2f), .3f), flt(c, FL_LP, X(300, 900), 0, 0, 2);
        break;
    case 11:                             /* servo */
        f = X(120, 420);
        t = R(.15f, .7f);
        osc(a, C(.7f) ? SRC_SAW : SRC_SQR, f, f * R(.6f, 2.0f), t, .3f, .6f);
        a->s = .8f;
        a->len = t;
        a->a = .02f;
        a->r = .04f;
        flt(a, FL_BP, X(900, 3000), 0, 0, R(2, 5));
        lfo(a, R(30, 75), R(0, 1), R(.2f, .7f), 0);
        ring(b, C(.5f) ? M_METAL : M_PLATE, X(350, 1100), R(.04f, .15f), .7f);
        b->dl = t;
        if (C(.5f))
            osc(c, SRC_NOISE, 0, 0, 0, t, .25f), flt(c, FL_BP, X(2000, 5000), 0, 0, 2);
        break;
    case 12:                             /* EMP */
        t = R(.5f, 1.6f);
        osc(a, SRC_SINE, X(500, 1800), X(20, 45), t * .6f, t, 1.0f);
        a->rf = X(30, 200);
        osc(b, SRC_NOISE, 0, 0, 0, t, .8f);
        flt(b, FL_LP, X(5000, 12000), X(100, 300), t, 1);
        b->cr = R(.3f, .7f);
        osc(c, SRC_CRACKLE, X(80, 600), 0, 0, t * 1.4f, .9f);
        flt(c, FL_HP, X(2000, 5000), 0, 0, .7f);
        c->dl = R(.05f, .3f);
        break;
    case 13:                             /* shield */
        f = X(180, 700);
        t = R(.3f, 1.2f);
        osc(a, SRC_FM, f, f * (C(.5f) ? R(1.3f, 2.5f) : R(.4f, .8f)), t, t * 1.2f, .6f);
        a->ra = R(1.2f, 4.5f);
        a->ix = R(2, 8);
        lfo(a, R(4, 25), 0, R(.2f, .7f), 0);
        osc(b, SRC_NOISE, 0, 0, 0, t * .6f, .4f);
        flt(b, FL_BP, X(3000, 8000), X(1000, 4000), t, 3);
        break;
    case 14:                             /* drone */
        f = X(70, 260);
        osc(a, SRC_SAW, f, 0, 0, 0, .5f);
        hold(a, .2f, .4f);
        flt(a, FL_LP, X(500, 2500), 0, 0, 1.5f);
        lfo(a, X(.5f, 9), R(.2f, 1.2f), 0, R(0, .8f));
        osc(b, C(.5f) ? SRC_SAW : SRC_SQR, f * R(1.45f, 1.55f), 0, 0, 0, .35f);
        hold(b, .2f, .4f);
        flt(b, FL_LP, X(800, 3000), 0, 0, 1);
        lfo(b, X(.5f, 9), R(.2f, 1.2f), 0, 0);
        osc(c, SRC_NOISE, 0, 0, 0, 0, .3f);
        hold(c, .2f, .4f);
        flt(c, FL_BP, X(900, 4000), 0, 0, 1);
        lfo(c, R(15, 60), 0, R(.2f, .8f), 0);
        break;
    case 15:                             /* alarm */
        t = R(.18f, .7f);
        osc(a, C(.6f) ? SRC_SQR : SRC_SAW, X(350, 1100), 0, 0, t * 1.6f, .5f);
        if (C(.5f)) {
            a->at = t * .5f;
            a->aj = (float)(C(.5f) ? 5 : -4);
        } else {
            a->f1 = a->f0 * R(1.3f, 2.2f);
            a->ft = t;
        }
        a->fl = LF_LOOP;
        a->bi = t;
        flt(a, FL_LP, X(1500, 5000), 0, 0, 1);
        *b = *a;
        b->f0 *= .5f;
        b->f1 *= .5f;
        b->g = .3f;
        break;
    case 16:                             /* fire */
        t = X(.4f, 1.8f);
        osc(a, SRC_NOISE, 0, 0, 0, t, 1.2f);
        a->a = R(.01f, .2f);
        if (C(.6f))
            flt(a, FL_BP, X(200, 600), X(1200, 3500), t * .5f, 1.2f);
        else
            flt(a, FL_LP, X(3000, 8000), X(200, 700), t * .7f, 1);
        osc(b, SRC_BROWN, 0, 0, 0, t * 1.1f, 1.2f);
        flt(b, FL_LP, X(500, 1500), 0, 0, .8f);
        lfo(b, R(8, 28), 0, R(.3f, .7f), 0);
        osc(c, SRC_CRACKLE, X(30, 200), 0, 0, t * 1.3f, 1.2f);
        flt(c, FL_BP, X(1500, 4000), 0, 0, 1);
        break;
    case 17:                             /* ice */
        ring(a, C(.7f) ? M_GLASS : M_TINE, X(1200, 3600), R(.3f, 1.4f), .5f);
        burst(a, 2u + N(7), R(.03f, .12f), R(.1f, .6f), (float)N(9) - 4.0f);
        osc(b, SRC_NOISE, 0, 0, 0, R(.2f, .9f), .3f);
        flt(b, FL_HP, X(4500, 9000), 0, 0, .8f);
        b->a = R(.01f, .3f);
        if (C(.6f)) {
            osc(c, SRC_CRACKLE, X(150, 900), 0, 0, R(.3f, 1), 1.1f);
            flt(c, FL_BP, X(2000, 4000), X(5000, 9000), .6f, 2);
        }
        break;
    case 18:                             /* lightning */
        t = X(.25f, 1.2f);
        osc(a, SRC_CRACKLE, X(900, 3500), 0, 0, t * .6f, 1.3f);
        flt(a, C(.5f) ? FL_HP : FL_BP, X(1500, 5000), 0, 0, 1);
        a->dr = R(2, 7);
        osc(b, SRC_NOISE, 0, 0, 0, t, 1.0f);
        flt(b, FL_LP, X(7000, 14000), X(200, 700), t, 1);
        b->dr = R(1, 4);
        burst(b, 2u + N(4), R(.04f, .12f), R(.3f, .8f), 0);
        if (C(.5f))
            osc(c, SRC_SINE, X(70, 130), X(25, 40), .4f, t * 1.3f, 1.0f);
        else {
            osc(c, SRC_SAW, X(900, 3000), X(150, 500), t, t, .25f);
            lfo(c, R(30, 70), R(4, 14), 0, 0);
        }
        break;
    case 19:                             /* arcane */
        f = X(200, 900);
        t = R(.35f, 1.3f);
        osc(a, C(.5f) ? SRC_FM : SRC_SINE, f, f * (C(.5f) ? R(1.5f, 4) : R(.2f, .6f)), t, t * 1.1f, .6f);
        a->ra = R(1.3f, 5);
        a->ix = R(2, 9);
        a->a = C(.4f) ? t * .6f : .005f;
        lfo(a, R(5, 28), R(.3f, 4), R(0, .5f), 0);
        ring(b, C(.5f) ? M_TINE : M_BELL, X(600, 1800), R(.6f, 2), .35f);
        burst(b, 1u + N(5), R(.05f, .12f), R(0, .3f), (float)N(8) - 2.0f);
        osc(c, SRC_NOISE, 0, 0, 0, t, .6f);
        flt(c, FL_BP, X(800, 6000), X(800, 6000), t, R(1.5f, 6));
        c->a = R(.01f, .2f);
        break;
    case 20:                             /* heal */
        f = X(440, 1050);
        ring(a, C(.7f) ? M_TINE : M_BELL, f, R(1, 2.4f), .45f);
        burst(a, 3u + N(5), R(.07f, .16f), 0, (float)(2u + N(4)));
        t = R(.6f, 1.6f);
        osc(b, SRC_SINE, f * .5f, f * (C(.5f) ? 1.0f : .75f), t * .8f, t, .4f);
        b->a = t * .4f;
        lfo(b, R(4, 7), .2f, R(0, .3f), 0);
        osc(c, SRC_NOISE, 0, 0, 0, t, .12f);
        flt(c, FL_HP, X(6000, 10000), 0, 0, .7f);
        c->a = t * .4f;
        break;
    case 21:                             /* dark */
        f = X(45, 130);
        t = R(.8f, 2.4f);
        osc(a, SRC_SAW, f, f * R(.45f, .85f), t, t * 1.2f, .8f);
        a->a = R(.03f, .4f);
        flt(a, FL_LP, X(900, 2800), X(150, 450), t, R(2, 6));
        lfo(a, R(3, 14), R(.4f, 2.5f), 0, 0);
        *b = *a;
        b->f0 *= R(1.01f, 1.08f);
        b->rf = X(20, 160);
        b->g = .5f;
        osc(c, SRC_NOISE, 0, 0, 0, t, .6f);
        flt(c, FL_BP, X(400, 3500), X(250, 900), t, R(4, 9));
        c->a = t * .3f;
        lfo(c, R(1, 5), 0, 0, R(.4f, 1.3f));
        break;
    case 22:                             /* earth */
        t = R(.35f, 1.4f);
        osc(a, SRC_BROWN, 0, 0, 0, t, 1.5f);
        flt(a, FL_LP, X(350, 1100), 0, 0, 1);
        a->dr = R(1, 4);
        osc(b, SRC_CRACKLE, X(80, 500), 0, 0, t * 1.3f, 1.6f);
        flt(b, FL_BP, X(450, 1600), 0, 0, 1.2f);
        osc(c, SRC_SINE, X(55, 110), X(25, 40), R(.1f, .4f), t * .7f, 1.2f);
        break;
    case 23:                             /* portal */
        osc(a, C(.5f) ? SRC_SINE : SRC_FM, X(60, 240), 0, 0, 0, .6f);
        a->ra = R(.5f, 3);
        a->ix = R(1, 5);
        hold(a, .4f, .8f);
        a->rf = X(8, 120);
        lfo(a, X(.4f, 5), R(1, 7), 0, 0);
        osc(b, SRC_NOISE, 0, 0, 0, 0, .8f);
        hold(b, .4f, .8f);
        flt(b, FL_BP, X(500, 2200), 0, 0, R(3, 9));
        lfo(b, X(.3f, 3), 0, 0, R(.6f, 2));
        osc(c, SRC_SINE, X(500, 2000), 0, 0, 0, .15f);
        hold(c, .6f, .8f);
        lfo(c, X(2, 12), R(.5f, 4), R(.3f, 1), 0);
        break;
    case 24:                             /* sword */
        if (C(.5f)) {                    /* a swing */
            t = R(.08f, .22f);
            osc(a, SRC_NOISE, 0, 0, 0, t * 1.3f, 1.2f);
            a->a = t * .4f;
            flt(a, FL_BP, X(600, 1500), X(3000, 8000), t, R(1.5f, 4));
            ring(b, M_METAL, X(2200, 4000), R(.2f, .7f), .15f);
            b->dl = t * .5f;
        } else {                         /* a clash */
            ring(a, M_METAL, X(800, 2200), R(.4f, 1.4f), .6f);
            ring(b, C(.6f) ? M_METAL : M_PLATE, a->f0 * R(1.2f, 1.8f), R(.3f, 1), .45f);
            b->dl = R(.002f, .02f);
            osc(c, SRC_NOISE, 0, 0, 0, R(.02f, .07f), .9f);
            flt(c, FL_HP, X(2000, 5000), 0, 0, .7f);
        }
        break;
    case 25:                             /* arrow */
        ring(a, M_WOOD, X(220, 520), R(.05f, .12f), .8f);
        osc(b, SRC_NOISE, 0, 0, 0, R(.15f, .5f), .7f);
        b->a = .02f;
        flt(b, FL_BP, X(2500, 6000), X(900, 2200), .3f, R(1.5f, 4));
        osc(c, SRC_SAW, X(110, 220), X(80, 140), .12f, R(.1f, .22f), .4f);
        flt(c, FL_BP, X(500, 1200), 0, 0, 3);
        lfo(c, R(30, 60), R(1, 3), 0, 0);
        break;
    case 26:                             /* block */
        ring(a, C(.5f) ? M_WOOD : M_SKIN, X(100, 260), R(.1f, .35f), 1.2f);
        ring(b, C(.6f) ? M_PLATE : M_METAL, X(350, 1000), R(.15f, .7f), .5f);
        osc(c, SRC_NOISE, 0, 0, 0, R(.03f, .08f), .9f);
        flt(c, FL_LP, X(1200, 4000), 0, 0, .7f);
        break;
    case 27:                             /* monster */
        f = X(45, 280);
        t = R(.25f, 1.6f);
        osc(a, SRC_SAW, f, f * R(.45f, 1.2f), t, t * 1.2f, .9f);
        a->a = R(.02f, .15f);
        flt(a, FL_BP, X(350, 1500), X(300, 1000), t, R(1.5f, 4.5f));
        lfo(a, R(18, 45), R(1, 5), 0, 0);
        a->dr = R(1, 7);
        osc(b, C(.5f) ? SRC_NOISE : SRC_BROWN, 0, 0, 0, t * 1.1f, .9f);
        b->a = a->a;
        flt(b, FL_BP, X(500, 2200), X(350, 900), t, R(1, 3));
        lfo(b, R(12, 35), 0, R(.3f, .8f), 0);
        if (C(.35f) && f > 120.0f) {
            i = 2u + N(3);
            burst(a, i, R(.12f, .25f), .3f, R(-3, 3));
            a->d = .15f;
            b->src = 0;
        } else
            osc(c, SRC_SINE, f * .5f, f * .35f, t, t, .6f);
        break;
    case 28:                             /* treasure */
        ring(a, M_METAL, X(2400, 4500), R(.15f, .5f), .4f);
        burst(a, 4u + N(12), R(.03f, .09f), R(.4f, .8f), 0);
        ring(b, C(.5f) ? M_TINE : M_BELL, X(700, 1500), R(.8f, 2), .3f);
        burst(b, 3u + N(4), R(.07f, .12f), 0, (float)(3u + N(3)));
        b->dl = R(0, .4f);
        break;
    case 29:                             /* potion */
        osc(a, SRC_SINE, X(220, 500), X(500, 1300), R(.03f, .09f), R(.05f, .12f), .8f);
        burst(a, 3u + N(7), R(.07f, .18f), R(.1f, .5f), R(-1, 2.5f));
        ring(b, M_GLASS, X(1500, 3000), R(.1f, .5f), .3f);
        if (C(.5f))
            osc(c, SRC_NOISE, 0, 0, 0, R(.2f, .7f), .3f), flt(c, FL_HP, X(3500, 7000), 0, 0, 1);
        break;
    case 30:                             /* door */
        t = R(.3f, 1.3f);
        osc(a, SRC_SAW, X(80, 240), X(100, 320), t, t * 1.2f, .5f);
        a->a = .05f;
        flt(a, FL_BP, X(450, 1200), X(500, 1500), t, R(5, 9));
        lfo(a, R(8, 22), R(.8f, 2.5f), R(.3f, .8f), 0);
        ring(b, C(.7f) ? M_WOOD : M_PLATE, X(55, 160), R(.2f, .5f), 1.2f);
        b->dl = t;
        if (C(.5f))
            osc(c, SRC_BROWN, 0, 0, 0, t, 1.0f), flt(c, FL_LP, X(300, 900), 0, 0, 1);
        break;
    default:                             /* crystal */
        f = X(700, 2400);
        g = R(1, 3);
        ring(a, M_GLASS, f, g, .5f);
        ring(b, M_TINE, f * (C(.5f) ? 1.5f : 2.0f), g, .3f);
        b->dl = R(.02f, .15f);
        osc(c, SRC_SINE, f * .5f, 0, 0, g * .7f, .3f);
        c->a = .15f;
        lfo(c, R(4, 9), .1f, R(.2f, .6f), 0);
        break;
    }
    wave_shape(s->wave, C(.5f) ? WS_VOWEL : WS_ORGAN, seed);
    design_clean(s);
}

void design_mutate(sfx_t *s, float amount, uint32_t seed)
{
    uint32_t k, p, changed = 0;
    amount = unit(amount);
    gseed(seed ^ 0xA5A5u);
    for (k = 0; k < SFX_NL; k++) {
        sfx_layer_t *l = &s->l[k];
        if (!l->src)
            continue;
        for (p = 0; p < NPARAM; p++) {
            const param_t *t = &PT[p];
            float x;
            if (t->kind == K_ENUM || p == P_GAIN || p == P_PAN || !param_used(l, p) || !C(.3f + .3f * amount))
                continue;
            if (t->kind != K_INT && *fp(l, p) == 0.0f && !C(.12f * amount))
                continue;                /* an effect that is off mostly stays off */
            if ((p == P_JUMP_T || p == P_RING || p == P_CRUSH || p == P_BITS) && *fp(l, p) == 0.0f && amount < .5f)
                continue;
            x = param_get(l, p) + (U() + U() - 1.0f) * .35f * amount;
            if (t->kind == K_LOGZ && *fp(l, p) > 0.0f && x < ZB)
                x = ZB;
            param_set(l, p, x);
            changed = 1;
        }
        if (l->src == SRC_WAVE && C(amount)) {
            uint32_t i;
            for (i = 0; i < WAVE_N; i++)
                s->wave[i] = (int8_t)clamp((int32_t)((float)s->wave[i] + (U() - .5f) * 120.0f * amount), -127, 127);
            wave_smooth(s->wave);
            changed = 1;
        }
    }
    if (!changed)
        for (k = 0; k < SFX_NL; k++)
            if (s->l[k].src)
                param_set(&s->l[k], P_DEC, param_get(&s->l[k], P_DEC) + .1f * amount);
    design_clean(s);
}

/* --------------------------------------------------------------- the wave --- */
const char *const WSHAPE_NAME[NWSHAPE] = {"SINE", "TRIANGLE", "SAW", "SQUARE", "PULSE", "ORGAN", "VOWEL", "SPIKES", "STEPS", "RANDOM"};
void wave_shape(int8_t *w, uint32_t shape, uint32_t seed)
{
    uint32_t i, k;
    float v[WAVE_N], pk = 0.001f;
    gseed(seed + shape);
    for (i = 0; i < WAVE_N; i++) {
        float x = (float)i / (float)WAVE_N, a = 6.2831853f * x, y;
        switch (shape) {
        case WS_TRI: y = x < .25f ? 4 * x : x < .75f ? 2 - 4 * x : 4 * x - 4; break;
        case WS_SAW: y = 1.0f - 2.0f * x; break;
        case WS_SQUARE: y = x < .5f ? 1.0f : -1.0f; break;
        case WS_PULSE: y = x < .125f ? 1.0f : -.3f; break;
        case WS_ORGAN: y = fm_sinf(a) + .6f * fm_sinf(2 * a) + .4f * fm_sinf(4 * a) + .3f * fm_sinf(8 * a); break;
        case WS_VOWEL: y = fm_sinf(a) * .5f + (1.0f - x) * fm_sinf(5 * a) + .4f * (1.0f - x) * fm_sinf(9 * a); break;
        case WS_SPIKES: y = i % 8u == 0u ? 1.0f - .22f * (float)(i / 8u) : i % 8u == 4u ? -.5f : 0.0f; break;
        case WS_STEPS: y = i % 4u ? v[i - 1u] : 2.0f * U() - 1.0f; break;
        case WS_RANDOM: y = 2.0f * U() - 1.0f; break;
        default: y = fm_sinf(a); break;
        }
        v[i] = y;
        if (fm_fabsf(y) > pk)
            pk = fm_fabsf(y);
    }
    for (k = 0; k < WAVE_N; k++)
        w[k] = (int8_t)(v[k] / pk * 120.0f);
}
void wave_smooth(int8_t *w)
{
    uint32_t i;
    int32_t first = w[0], prev = w[WAVE_N - 1u];
    for (i = 0; i < WAVE_N; i++) {
        int32_t cur = w[i], next = i + 1u < WAVE_N ? w[i + 1u] : first;
        w[i] = (int8_t)((prev + 2 * cur + next) / 4);
        prev = cur;
    }
}
void wave_fold(int8_t *w)
{
    uint32_t i;
    for (i = 0; i < WAVE_N; i++) {
        int32_t v = (int32_t)w[i] * 5 / 4;
        w[i] = (int8_t)(v > 127 ? 254 - v : v < -127 ? -254 - v : v);
    }
}
void wave_ready(sfx_t *s)
{
    uint32_t i;
    for (i = 0; i < WAVE_N; i++)
        if (s->wave[i])
            return;
    wave_shape(s->wave, WS_SINE, 0);
}

/* ---------------------------------------------------------------- records --- */
void design_copy(sfx_t *d, const sfx_t *s)
{
    uint32_t i;
    for (i = 0; i < SFX_NL; i++)
        d->l[i] = s->l[i];
    for (i = 0; i < WAVE_N; i++)
        d->wave[i] = s->wave[i];
}

void design_clean(sfx_t *s)
{
    uint32_t k, p;
    for (k = 0; k < SFX_NL; k++) {
        sfx_layer_t *l = &s->l[k];
        for (p = 0; p < NPARAM; p++) {
            const param_t *t = &PT[p];
            float v;
            if (t->kind >= K_INT) {
                if (*bp(l, p) > (uint8_t)t->hi)
                    *bp(l, p) = (uint8_t)t->lo;
                continue;
            }
            v = *fp(l, p);
            if (!(v > -1e9f && v < 1e9f))
                v = 0.0f;                /* (not a number, or no number for a sound) */
            if (t->kind == K_LOGZ)
                v = v <= 0.0f ? 0.0f : fm_clampf(v, t->lo, t->hi);
            else if (v != 0.0f)          /* (0 is the engine's default) */
                v = fm_clampf(v, t->lo, t->hi);
            *fp(l, p) = v;
        }
        if (l->src || l->off >= NSRC)
            l->off = 0;
        if (l->fl == LF_LOOP && l->bi <= 0.0f)
            l->bi = .2f;                 /* (a loop with no gap would never repeat) */
        if (l->nb > 1u && l->bi <= 0.0f)
            l->bi = .1f;
        if (l->src && l->src != SRC_NOISE && l->src != SRC_BROWN && l->f0 <= 0.0f)
            l->f0 = 440.0f;
        if (l->flt && l->c0 <= 0.0f)
            l->c0 = 1000.0f;
        if (l->src && l->g <= 0.0f)
            l->g = 0.0f;
        if (l->src && l->q <= 0.0f)
            l->q = .7f;
        if (l->src && l->a <= 0.0f)
            l->a = .001f;
        if (l->src && l->d <= 0.0f)
            l->d = l->fl == LF_HOLD ? .1f : .3f;
        if (l->src == SRC_FM && l->ra <= 0.0f)
            l->ra = 1.0f;
        if (l->src == SRC_MODAL && l->ix <= 0.0f)
            l->ix = .6f;
        if (l->pw <= 0.0f)
            l->pw = .5f;
        if (!l->nb)
            l->nb = 1;
    }
    for (k = 0; k < WAVE_N; k++)
        if (s->wave[k] < -127)
            s->wave[k] = -127;
}

int slot_get(const slot_t *r, sfx_t *s, char name[16], float *trim)
{
    uint32_t i;
    if (r->magic != SLOT_MAGIC)
        return 0;
    for (i = 0; i < SFX_NL; i++)
        s->l[i] = r->l[i];
    for (i = 0; i < WAVE_N; i++)
        s->wave[i] = r->wave[i];
    design_clean(s);
    for (i = 0; i < 15u && r->name[i]; i++)
        name[i] = r->name[i] >= 32 && r->name[i] < 127 ? r->name[i] : '?';
    name[i] = 0;
    *trim = r->trim > .005f && r->trim < 8.0f ? r->trim : 1.0f;
    return 1;
}
void slot_put(slot_t *r, const sfx_t *s, const char *name, float trim)
{
    uint32_t i;
    r->magic = SLOT_MAGIC;
    for (i = 0; i < 16u; i++)
        r->name[i] = 0;
    for (i = 0; i < 15u && name[i]; i++)
        r->name[i] = name[i];
    r->trim = trim;
    for (i = 0; i < SFX_NL; i++)
        r->l[i] = s->l[i];
    for (i = 0; i < WAVE_N; i++)
        r->wave[i] = s->wave[i];
}

uint32_t pack7(uint8_t *out, const uint8_t *in, uint32_t n)
{
    uint32_t i, k, o = 0;
    for (i = 0; i < n; i += 7u) {
        uint8_t *top = &out[o++];
        *top = 0;
        for (k = 0; k < 7u && i + k < n; k++) {
            *top |= (uint8_t)((in[i + k] >> 7) << k);
            out[o++] = in[i + k] & 0x7Fu;
        }
    }
    return o;
}
uint32_t unpack7(uint8_t *out, uint32_t max, const uint8_t *in, uint32_t n)
{
    uint32_t i, k, o = 0;
    for (i = 0; i < n; i += 8u)
        for (k = 1; k < 8u && i + k < n && o < max; k++)
            out[o++] = (uint8_t)(in[i + k] | ((in[i] >> (k - 1u) & 1u) << 7));
    return o;
}
