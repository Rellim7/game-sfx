/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Patrick Kellogg (aikellogg.com). Built on fm1-base by Charles Vestal (MPL-2.0), from its
 * template. */
/* GAME SFX: sound effects for video games, designed on the FM-1. 19 factory banks, two user banks; every sound is made as
 * it plays. The FM-1 is a USB sound card, so the computer records what you play.
 *
 * PLAY       keys: the bank's sounds (white: its own; black: the bigger one of the white key to its left)
 *   PRESETS, OCT- / OCT+  the bank         SELECT  one sound across the keys, in pitch (back to MAP: a sound a key)
 *   ALGORITHM  the space    KNOB 1 distance  2 pitch  3 length  4 variation
 *   FX slow-mo  LFO flyby  ENV boom  GLO tone (clean, muffled, old film)  SEL pan  ARP latch
 *   REC / PLAY a cue pass   SEQ the sequencer (held: the slate)   HOME the key map, the controls   SAVE keeps it all
 *   EDIT       the sound just played, into the editor
 * EDIT       keys: the sound in pitch (the 5th white key, C: as made)
 *   SELECT the page   KNOB 1-4 its four settings   PRESETS the layer (1-3)   ALGORITHM the layer's source
 *   FX GENERATE a new one   SEL / GLO the kind / its group   LFO MUTATE   OCT- / OCT+ undo / redo
 *   ENV draw the wave   REC the layer off / on   PLAY hear it   SAVE twice, or SAVE and a white key: keep it   EDIT, HOME back
 * WAVE       SELECT the point   KNOB 1 its height   2 smooth / fold   3 shape   4 slide      ENV, HOME back
 * KEEP       white keys: the slot   OCT- / OCT+, PRESETS: user bank A / B   SAVE, HOME: not now */
#include "fastmath.h"
#include "sfx.h"
#include "design.h"
#include "link.h"
/* ---------------------------------------------------------------- settings --- */
#define SET_MAGIC 0x47465831u            /* "GFX1" */
typedef struct {
    uint32_t magic;
    uint8_t bank, sel;                   /* sel 0: MAP, 1..16: that sound across the keys */
    uint8_t latch, rsv;
    sfx_conf_t c;
} settings_t;
static settings_t set;
static uint8_t set_dirty;

/* ---------------------------------------------------------- the user banks --- */
#define NUSER 2u
#define NBANKS (NBANK + NUSER)
#define NSLOT (NUSER * NSND)
#define USER_OBJS 4u                     /* eight sounds an object */
static sfx_bank_t ubank[NUSER];
static char uname[NSLOT][16];
static float utrim[NSLOT];
static uint32_t uused;                   /* a bit a slot: a sound is kept there (silent ones too) */
static uint8_t udirt;                    /* objects not in the flash yet, a bit each */
typedef struct {
    slot_t s[8];
} user_obj_t;
_Static_assert(sizeof(user_obj_t) <= PLAT_STORE_MAX, "eight sounds fit an object");
static user_obj_t uio;

static const sfx_bank_t *bank_at(uint32_t b) { return b < NBANK ? &BANKS[b] : &ubank[b - NBANK]; }
static const sfx_t *snd_at(uint32_t b, uint32_t i) { return &bank_at(b)->snd[i]; }
static float trim_at(uint32_t b, uint32_t i) { return b < NBANK ? SND_TRIM[b][i] : utrim[(b - NBANK) * NSND + i]; }
static int snd_used(uint32_t b, uint32_t i) { return b < NBANK || (uused >> ((b - NBANK) * NSND + i) & 1u); }
static sfx_t *user_snd(uint32_t slot) { return &ubank[slot / NSND].snd[slot % NSND]; }

static void user_empty(uint32_t slot)
{
    static const char E[] = "EMPTY";
    sfx_t *s = user_snd(slot);
    uint32_t i;
    for (i = 0; i < sizeof s->l; i++)
        ((uint8_t *)s->l)[i] = 0;
    for (i = 0; i < 16u; i++)
        uname[slot][i] = i < sizeof E ? E[i] : 0;
    s->name = uname[slot];
    utrim[slot] = 1.0f;
    uused &= ~(1u << slot);
}
static void user_load(uint32_t o)
{
    uint32_t i, ok = plat_store_load(OBJ_USER0 + o, &uio, sizeof uio) == (int)sizeof uio;
    for (i = 0; i < 8u; i++) {
        uint32_t slot = o * 8u + i;
        user_empty(slot);
        if (ok && slot_get(&uio.s[i], user_snd(slot), uname[slot], &utrim[slot]))
            uused |= 1u << slot;
    }
}
static int user_save(void)               /* the changed objects to the flash: 0 = all kept */
{
    uint32_t o, i;
    for (o = 0; o < USER_OBJS; o++) {
        if (!(udirt >> o & 1u))
            continue;
        for (i = 0; i < 8u; i++) {
            uint32_t slot = o * 8u + i;
            slot_put(&uio.s[i], user_snd(slot), uname[slot], utrim[slot]);
            if (!(uused >> slot & 1u))
                uio.s[i].magic = 0;
        }
        if (plat_store_save(OBJ_USER0 + o, &uio, sizeof uio) != 0)
            return -1;
        udirt &= (uint8_t)~(1u << o);
    }
    return 0;
}
static void user_init(void)
{
    static const char *const N[NUSER] = {"USER A", "USER B"};
    static const uint16_t INK[NUSER] = {RGB(255, 255, 255), RGB(160, 200, 255)};
    uint32_t i;
    for (i = 0; i < NUSER; i++) {
        ubank[i].name = N[i];
        ubank[i].ink = INK[i];
    }
    for (i = 0; i < USER_OBJS; i++)
        user_load(i);
}

/* ----------------------------------------------------------------- the cue --- */
#define CUE_MAX 460u
typedef struct {
    uint32_t t;                          /* ms from the start */
    uint8_t key, vel, bank, sel;         /* vel 0: a release */
} cue_ev_t;
typedef struct {
    uint32_t magic, n;
    cue_ev_t ev[CUE_MAX];
} cue_t;
#define CUE_MAGIC 0x43554531u            /* "CUE1" */
static cue_t cue;
static uint8_t recording, cue_playing;
static uint32_t cue_t0, cue_i;

/* ------------------------------------------------------------- the pattern --- */
#define PAT_MAGIC 0x47504131u            /* "GPA1" */
typedef struct {
    uint32_t magic;
    struct { uint8_t bank, snd, big, vol; uint16_t steps, rsv; } t[SEQ_TRACKS];
    uint16_t bpm;
    uint8_t swing, track;
} pat_t;
static pat_t pat;
static uint8_t seq_mode, seq_run;
static void pat_defaults(void)
{
    /* a foley beat: a kick for the bass drum, a slap for the snare, gravel for the hi-hat, a blip, a glitch, a laser */
    static const uint8_t D[SEQ_TRACKS][2] = {{7, 1}, {7, 2}, {5, 2}, {0, 13}, {2, 4}, {1, 0}, {3, 0}, {4, 0}};
    static const uint16_t ST[SEQ_TRACKS] = {0x1111, 0x1010, 0x5555, 0x8080, 0x0800, 0x4000, 0, 0};
    uint32_t t;
    pat.magic = PAT_MAGIC;
    for (t = 0; t < SEQ_TRACKS; t++) {
        pat.t[t].bank = D[t][0];
        pat.t[t].snd = D[t][1];
        pat.t[t].big = 0;
        pat.t[t].vol = 14;
        pat.t[t].steps = ST[t];
        pat.t[t].rsv = 0;
    }
    pat.bpm = 104;
    pat.swing = 4;
    pat.track = 0;
}
static void pat_load(void)
{
    uint32_t t;
    if (plat_store_load(OBJ_PAT, &pat, sizeof pat) != (int)sizeof pat || pat.magic != PAT_MAGIC || pat.track >= SEQ_TRACKS
        || pat.bpm < 40u || pat.bpm > 240u || pat.swing > 20u) {
        pat_defaults();
        return;
    }
    for (t = 0; t < SEQ_TRACKS; t++)
        if (pat.t[t].bank >= NBANKS || pat.t[t].snd >= NSND || pat.t[t].vol > 20u)
            pat_defaults();
}

/* ------------------------------------------------------------------- sound --- */
static const uint8_t WHITE[16] = PLAT_WHITE_KEYS;
static const uint8_t BLACK[11] = PLAT_BLACK_KEYS;
static uint8_t black_of[NKEYS];
static int8_t white_of[NKEYS];           /* key -> its white index (a black key: the white to its left) */
static uint8_t is_black[NKEYS];

static void sound_for(uint32_t key, uint32_t bank, uint32_t sel, const sfx_t **s, float *ratio, int *big)
{
    if (sel) {                           /* one sound in pitch: C4 (key 7) as made */
        *s = snd_at(bank, sel - 1u);
        *ratio = fm_exp2f(((float)key - 7.0f) / 12.0f);
        *big = 0;
    } else {
        *s = snd_at(bank, (uint32_t)white_of[key]);
        *ratio = 1.0f;
        *big = is_black[key];
    }
}

static volatile int32_t shown_snd = -1;  /* the last sound played (for the screen): bank << 8 | index, big << 16 */
static uint32_t latched;                 /* keys latched on */
static uint32_t held_keys;               /* keys down now (the panel's and MIDI's) */

static void play_key(uint32_t key, uint32_t vel, uint32_t bank, uint32_t sel, int from_cue)
{
    const sfx_t *s;
    float ratio;
    int big;
    if (key >= NKEYS)
        return;
    if (set.latch && (latched >> key & 1u) && !from_cue) {   /* LATCH: a latched key pressed again lets go */
        latched &= ~(1u << key);
        sfx_release(key);
        return;
    }
    sound_for(key, bank, sel, &s, &ratio, &big);
    sfx_key(key, s, ratio, big, vel, trim_at(bank, sel ? sel - 1u : (uint32_t)white_of[key]));
    if (set.c.boom)
        sfx_key(32u + key, &SND_BOOM, 1.0f, big, vel, 1.0f);
    if (set.latch)
        latched |= 1u << key;
    shown_snd = (int32_t)(bank << 8 | (sel ? sel - 1u : (uint32_t)white_of[key]) | (uint32_t)(sel ? 0 : big) << 16);
    if (recording && cue.n < CUE_MAX && !from_cue) {
        if (!cue.n)
            cue_t0 = plat_ms();
        cue.ev[cue.n].t = plat_ms() - cue_t0;
        cue.ev[cue.n].key = (uint8_t)key;
        cue.ev[cue.n].vel = (uint8_t)vel;
        cue.ev[cue.n].bank = (uint8_t)bank;
        cue.ev[cue.n].sel = (uint8_t)sel;
        cue.n++;
    }
}

static void release_key(uint32_t key, int from_cue)
{
    if (key >= NKEYS)
        return;
    if (!(set.latch && (latched >> key & 1u)))
        sfx_release(key);
    sfx_release(32u + key);
    if (recording && cue.n && cue.n < CUE_MAX && !from_cue) {
        cue.ev[cue.n].t = plat_ms() - cue_t0;
        cue.ev[cue.n].key = (uint8_t)key;
        cue.ev[cue.n].vel = 0;
        cue.ev[cue.n].bank = set.bank;
        cue.ev[cue.n].sel = set.sel;
        cue.n++;
    }
}

static void pat_dirty(void);
static void seq_push(void)
{
    seq_t q;
    uint32_t t;
    for (t = 0; t < SEQ_TRACKS; t++) {
        q.t[t].s = snd_at(pat.t[t].bank, pat.t[t].snd);
        q.t[t].trim = trim_at(pat.t[t].bank, pat.t[t].snd);
        q.t[t].steps = pat.t[t].steps;
        q.t[t].big = pat.t[t].big;
        q.t[t].vol = pat.t[t].vol;
    }
    q.bpm = pat.bpm;
    q.swing = pat.swing;
    q.run = seq_run;
    sfx_seq(&q);
}
static void track_preview(void)
{
    uint32_t t = pat.track;
    sfx_key(30u, snd_at(pat.t[t].bank, pat.t[t].snd), 1.0f, pat.t[t].big, 100u,
            trim_at(pat.t[t].bank, pat.t[t].snd) * (float)pat.t[t].vol / 14.0f);
    shown_snd = (int32_t)((uint32_t)pat.t[t].bank << 8 | pat.t[t].snd | (uint32_t)pat.t[t].big << 16);
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12) { PLAT_FAR(sfx_render)(lr, n, master_q12); }

void app_panic(void)
{
    sfx_panic();
    latched = 0;
}

/* ---------------------------------------------------------------- settings --- */
static void settings_defaults(void)
{
    uint32_t i;
    for (i = 0; i < sizeof set; i++)
        ((uint8_t *)&set)[i] = 0;
    set.magic = SET_MAGIC;
    set.c.len = 10;
    set.c.var = 6;
    set.c.space = SP_DRY;                /* clean: no room, no effect, until asked for */
}

static void settings_load(void)
{
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC || set.bank >= NBANKS
        || set.sel > NSND || set.c.space >= NSPACE || set.c.pan >= NPAN || set.c.dist > 20u || set.c.len > 20u
        || set.c.var > 20u || set.c.pitch < -12 || set.c.pitch > 12)
        settings_defaults();
}

static void cue_load(void)
{
    if (plat_store_load(OBJ_CUE, &cue, sizeof cue) < 8 || cue.magic != CUE_MAGIC || cue.n > CUE_MAX)
        cue.n = 0;
    cue.magic = CUE_MAGIC;
}

void app_init(void)
{
    uint32_t k, w = 0;
    for (k = 0; k < NKEYS; k++) {
        if (w < 16u && WHITE[w] == k) {
            white_of[k] = (int8_t)w++;
            is_black[k] = 0;
        } else {
            white_of[k] = (int8_t)(w ? w - 1u : 0u);
            is_black[k] = 1;
        }
        black_of[k] = 255;
    }
    for (k = 0; k < 11u; k++)
        black_of[BLACK[k]] = (uint8_t)k;
    sfx_init();
    touch_on(1);                         /* velocity from the keys: a soft tap, a quieter hit */
    user_init();
    settings_load();
    cue_load();
    pat_load();
    sfx_set(&set.c);
    seq_push();
}

/* ---------------------------------------------------------------------- UI --- */
enum { R_HEAD = 1, R_BANK = 2, R_STAGE = 4, R_KEYS = 8, R_FOOT = 16, R_ALL = 31 };
static struct {
    char msg[2][28];
    uint32_t msg_until;
    uint32_t keys, btn;
    uint8_t redraw, page, msg_shown;     /* page 0 play, 1 key map, 2 controls */
    int32_t seen_snd;
    uint32_t seen_level, level_t, seen_keys;
    uint8_t seen_rec, seen_play;
    uint32_t seq_t;                      /* SEQ went down (0: not held) */
    uint8_t seq_held;                    /* its hold already gave the slate */
    int32_t seen_step;
} ui;

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}
static void int_text(int32_t v, char *b)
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
    char t[64];
    for (i = 0; i < 27u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 27u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1500u;
    ui.redraw |= R_HEAD;
    if (ann_on()) {
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}
void app_redraw(void) { ui.redraw = R_ALL; }

static void pat_dirty(void)
{
    set_dirty = 1;
    seq_push();
}
static void track_say(void)
{
    char t[8];
    t[0] = 'T';
    int_text((int32_t)pat.track + 1, t + 1);
    app_say(t, snd_at(pat.t[pat.track].bank, pat.t[pat.track].snd)->name);
}

static void changed(uint8_t bands)
{
    set_dirty = 1;
    sfx_set(&set.c);
    ui.redraw |= bands;
}

static void toggle(uint8_t *f, const char *name)
{
    *f = (uint8_t)!*f;
    changed(R_FOOT);
    app_say(name, *f ? "ON" : "OFF");
}

static void bank_step(int32_t d)
{
    set.bank = (uint8_t)((set.bank + NBANKS + (uint32_t)(d > 0 ? 1 : NBANKS - 1)) % NBANKS);
    set.sel = 0;
    changed(R_ALL);
    app_say("BANK", bank_at(set.bank)->name);
}

static void pct_say(const char *what, uint32_t v)
{
    char t[12];
    int_text((int32_t)(v * 5u), t);
    text_cat(t, "%");
    app_say(what, t);
}

static void cue_play_toggle(void)
{
    if (cue_playing) {
        cue_playing = 0;
        sfx_all_off();
        latched = 0;
        app_say("CUE", "STOPPED");
    } else if (cue.n) {
        if (recording)
            recording = 0;
        sfx_all_off();
        latched = 0;
        cue_playing = 1;
        cue_i = 0;
        cue_t0 = plat_ms();
        app_say("CUE", "PLAYING");
    } else
        app_say("CUE", "EMPTY: PRESS REC");
    ui.redraw |= R_HEAD | R_FOOT;
}

static void cue_tick(void)
{
    uint32_t now = plat_ms() - cue_t0;
    while (cue_playing && cue_i < cue.n && cue.ev[cue_i].t <= now) {
        const cue_ev_t *e = &cue.ev[cue_i++];
        if (e->vel)
            play_key(e->key, e->vel, e->bank, e->sel, 1);
        else
            release_key(e->key, 1);
    }
    if (cue_playing && cue_i >= cue.n && now > (cue.n ? cue.ev[cue.n - 1u].t : 0u) + 1500u) {
        cue_playing = 0;
        sfx_all_off();
        ui.redraw |= R_HEAD | R_FOOT;
        app_say("CUE", "DONE");
    }
}

/* -------------------------------------------------------------- the editor --- */
enum { ED_OFF, ED_EDIT, ED_WAVE, ED_KEEP };
#define NUNDO 8u
#define ED_ID 30u                        /* PLAY's voice; the keys keep their own */
static struct {
    uint8_t on, back;                    /* ED_*; where KEEP goes back to */
    uint8_t layer, page, kind, wpt, wshape, ubank;
    uint8_t leaving;                     /* KEEP asks before the editor closes */
    uint8_t kept;                        /* kept since it was opened: leaving goes to it */
    int8_t slot;                         /* the user slot it came from or went to; -1: none */
    uint8_t cur;                         /* which of the two copies plays */
    float trim;
    char name[16];
    uint32_t seed, count, step_t;
    uint32_t ub, un, ut;                 /* the undo ring: its first, the one shown, past its last */
    uint8_t dirty;                       /* changed since it was kept */
} ed;
static sfx_t ework[2];                   /* a whole new sound goes in the copy that is not playing */
static struct { sfx_t s; float trim; char name[16]; } eundo[NUNDO];

static sfx_t *ed_snd(void) { return &ework[ed.cur]; }
static void name_copy(char *d, const char *s)
{
    uint32_t i;
    for (i = 0; i < 15u && s[i]; i++)
        d[i] = s[i];
    d[i] = 0;
}
static sfx_t *ed_flip(void)              /* the other copy, the same sound, now the one to change */
{
    sfx_t *old = ed_snd();
    sfx_all_off();
    ed.cur ^= 1u;
    design_copy(ed_snd(), old);
    ed_snd()->name = ed.name;
    return ed_snd();
}
static void undo_push(void)              /* the sound as it is now, after a change */
{
    if (ed.un - ed.ub >= NUNDO - 1u)
        ed.ub++;
    ed.un++;
    ed.ut = ed.un;
    design_copy(&eundo[ed.un % NUNDO].s, ed_snd());
    eundo[ed.un % NUNDO].trim = ed.trim;
    name_copy(eundo[ed.un % NUNDO].name, ed.name);
    ed.step_t = 0;
}
static void undo_settle(void)            /* knob turns: one step once they rest */
{
    if (ed.step_t)
        undo_push();
}
static void undo_go(int d)
{
    undo_settle();
    if (d < 0 ? ed.un == ed.ub : ed.un == ed.ut) {
        app_say(d < 0 ? "UNDO" : "REDO", "NO MORE");
        return;
    }
    ed.un += (uint32_t)d;
    ed.dirty = 1;
    design_copy(ed_flip(), &eundo[ed.un % NUNDO].s);
    ed.trim = eundo[ed.un % NUNDO].trim;
    name_copy(ed.name, eundo[ed.un % NUNDO].name);
    app_say(d < 0 ? "UNDO" : "REDO", ed.name);
}
static void ed_play(uint32_t id, float ratio, uint32_t vel) { sfx_key(id, ed_snd(), ratio, 0, vel, ed.trim); }
static void ed_hear(void)
{
    ed_play(ED_ID, 1.0f, 100u);
    ed.dirty = 1;
}
static int ed_target(void)               /* the slot SAVE keeps it in, in the bank shown: its own, else the first free; -1: none */
{
    uint32_t i;
    if (ed.slot >= 0 && (uint32_t)ed.slot / NSND == ed.ubank)
        return ed.slot;
    for (i = 0; i < NSND; i++)
        if (!snd_used(NBANK + ed.ubank, i))
            return (int)(ed.ubank * NSND + i);
    return -1;
}
static void keep_open(int leaving)
{
    ed.back = ed.on;
    ed.on = ED_KEEP;
    ed.leaving = (uint8_t)leaving;
    if (ed.slot >= 0)
        ed.ubank = (uint8_t)((uint32_t)ed.slot / NSND);
    else if (ed_target() < 0) {          /* this bank is full: the other, if it has room */
        ed.ubank ^= 1u;
        if (ed_target() < 0)
            ed.ubank ^= 1u;
    }
    ui.msg_until = 0;
    ui.redraw = R_ALL;
}

static void edit_enter(void)
{
    int32_t s = shown_snd;
    uint32_t bk = s >= 0 ? (uint32_t)s >> 8 & 0xFFu : set.bank, i = s >= 0 ? (uint32_t)s & 0xFFu : 0u;
    const sfx_t *src = snd_at(bk, i);
    int used = snd_used(bk, i);
    if (!ed.seed)
        ed.seed = plat_ms() * 2654435761u | 1u;
    sfx_all_off();
    latched = 0;
    ed.cur ^= 1u;
    if (used) {
        design_copy(ed_snd(), src);
        name_copy(ed.name, src->name);
        ed.trim = trim_at(bk, i);
    } else {
        design_generate(ed_snd(), ed.kind, ed.seed++);
        name_copy(ed.name, KIND_NAME[ed.kind]);
        ed.trim = 0.6f;
    }
    design_clean(ed_snd());
    ed_snd()->name = ed.name;
    ed.slot = -1;
    if (bk >= NBANK) {
        ed.ubank = (uint8_t)(bk - NBANK);
        ed.slot = (int8_t)(ed.ubank * NSND + i);
    }
    ed.leaving = ed.kept = 0;
    ed.on = ED_EDIT;
    ed.layer = 0;
    ed.dirty = 0;
    ed.ub = ed.un = ed.ut = 0;
    undo_push();
    ed.ub = ed.un;
    ui.redraw = R_ALL;
    ui.msg_until = 0;
}
static void edit_leave(void)
{
    undo_settle();
    sfx_all_off();
    ed.on = ED_OFF;
    ui.redraw = R_ALL;
    ui.page = 0;
    if (ed.kept && ed.slot >= 0 && !seq_mode) {      /* to the sound as kept, not the one it was made from */
        uint32_t i = (uint32_t)ed.slot % NSND;
        set.bank = (uint8_t)(NBANK + (uint32_t)ed.slot / NSND);
        set.sel = 0;
        shown_snd = (int32_t)((uint32_t)set.bank << 8 | i);
        set_dirty = 1;
    }
}

static void ed_generate(void)
{
    char n[8];
    undo_settle();
    ed.slot = -1;                        /* a new sound: not over the one it came from */
    design_generate(ed_flip(), ed.kind, ed.seed);
    ed.seed = ed.seed * 1664525u + 1013904223u;
    ed.trim = 0.6f;
    ed.count = ed.count % 99u + 1u;
    int_text((int32_t)ed.count, n);
    name_copy(ed.name, KIND_NAME[ed.kind]);
    {
        uint32_t i = 0;
        while (ed.name[i])
            i++;
        if (i > 12u)
            i = 12u;
        ed.name[i++] = ' ';
        name_copy(ed.name + i, n);
    }
    undo_push();
    app_say("NEW", ed.name);
    ed_hear();
}
static void ed_mutate(void)
{
    undo_settle();
    design_mutate(ed_flip(), 0.35f, ed.seed);
    ed.seed = ed.seed * 1664525u + 1013904223u;
    undo_push();
    app_say("MUTATED", ed.name);
    ed_hear();
}
static void ed_kind(uint32_t k)
{
    ed.kind = (uint8_t)k;
    app_say(GROUP_NAME[k / 8u], KIND_NAME[k]);
}
static void ed_keep(uint32_t slot)
{
    char t[12] = "KEPT A", n[6];
    undo_settle();
    sfx_all_off();
    design_copy(user_snd(slot), ed_snd());
    name_copy(uname[slot], ed.name);
    utrim[slot] = ed.trim;
    udirt |= (uint8_t)(1u << slot / 8u);
    uused |= 1u << slot;
    ed.slot = (int8_t)slot;
    ed.on = ed.back;
    ui.redraw = R_ALL;
    seq_push();
    if (user_save() != 0) {
        app_say("SAVE FAILED", ed.name);
        return;
    }
    ed.dirty = 0;
    ed.kept = 1;
    if (ed.leaving)
        edit_leave();
    t[5] = (char)('A' + slot / NSND);
    int_text((int32_t)(slot % NSND) + 1, n);
    text_cat(t, n);
    app_say(t, ed.name);
}

static void edit_input(uint32_t keys, uint32_t btn)
{
    uint32_t k, hit = btn & ~ui.btn;
    int32_t e;
    sfx_layer_t *l;
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            if (ed.on == ED_KEEP) {
                if (!is_black[k]) {
                    ed_keep((uint32_t)ed.ubank * NSND + (uint32_t)white_of[k]);
                    break;
                }
            } else {
                uint32_t v = touch_vel(k);
                ed_play(k, fm_exp2f(((float)k - 7.0f) / 12.0f), v ? v : 100u);
            }
        } else if (!(keys & bit) && (ui.keys & bit))
            sfx_release(k);
    }
    held_keys = keys;
    if ((ui.btn & ~btn) >> B_PLAY & 1u)
        sfx_release(ED_ID);
    for (k = 0; k < NB && ed.on; k++) {
        if (!(hit >> k & 1u))
            continue;
        ui.redraw = R_ALL;
        if (ed.on == ED_KEEP) {
            if (k == B_SAVE) {
                int to = ed_target();
                if (to >= 0)
                    ed_keep((uint32_t)to);
                else
                    app_say("BANK FULL", "A WHITE KEY REPLACES");
                break;
            }
            if (k == B_HOME || k == B_EDIT)
                ed.on = ed.back;
            else if (k == B_REC && ed.leaving) {
                edit_leave();
                app_say("NOT SAVED", ed.name);
            }
            else if (k == B_OCTDN || k == B_OCTUP)
                ed.ubank = k == B_OCTUP;
            continue;
        }
        switch (k) {
        case B_EDIT:
        case B_HOME:
            if (ed.on == ED_WAVE)
                ed.on = ED_EDIT;
            else if (ed.dirty)
                keep_open(1);            /* (never thrown away unasked) */
            else
                edit_leave();
            break;
        case B_FX: ed_generate(); break;
        case B_LFO: ed_mutate(); break;
        case B_SEL: ed_kind((ed.kind & ~7u) | ((ed.kind + 1u) & 7u)); break;
        case B_GLO: ed_kind((ed.kind + 8u) % NKIND); break;
        case B_ENV: ed.on = ed.on == ED_WAVE ? ED_EDIT : ED_WAVE; break;
        case B_OCTDN: undo_go(-1); break;
        case B_OCTUP: undo_go(1); break;
        case B_PLAY: ed_play(ED_ID, 1.0f, 100u); break;
        case B_REC:                      /* the layer off, and back as it was */
            undo_settle();
            l = &ed_flip()->l[ed.layer];
            if (l->src) {
                l->off = l->src;
                l->src = 0;
            } else {
                l->src = l->off ? l->off : SRC_SINE;
                if (l->g <= 0.0f)
                    l->g = 0.5f;
                design_clean(ed_snd());
            }
            undo_push();
            app_say(l->src ? "LAYER ON" : "LAYER OFF", ed.name);
            ed_hear();
            break;
        case B_SAVE:
            keep_open(0);
            break;
        default: break;
        }
    }
    for (k = 0; k < NE; k++) {
        char t[16];
        if ((e = plat_enc((int)k)) == 0 || !ed.on)
            continue;
        ui.redraw |= R_STAGE | R_BANK | R_FOOT;
        if (ed.on == ED_KEEP) {
            if (k == EN_PRESET)
                ed.ubank = e > 0;
            continue;
        }
        l = &ed_snd()->l[ed.layer];
        if (k == EN_PRESET) {
            ed.layer = (uint8_t)clamp((int32_t)ed.layer + (e > 0 ? 1 : -1), 0, (int32_t)SFX_NL - 1);
            continue;
        }
        if (k == EN_SELECT) {
            if (ed.on == ED_WAVE)
                ed.wpt = (uint8_t)(((int32_t)ed.wpt + e + 64 * (int32_t)WAVE_N) % (int32_t)WAVE_N);
            else
                ed.page = (uint8_t)clamp((int32_t)ed.page + (e > 0 ? 1 : -1), 0, (int32_t)NPAGE - 1);
            continue;
        }
        ed.dirty = 1;
        ed.step_t = plat_ms() | 1u;
        if (k == EN_ALGO) {
            param_step(l, P_SRC, e > 0 ? 1 : -1);
            if (l->src && l->g <= 0.0f)
                l->g = 0.5f;
            design_clean(ed_snd());
            wave_ready(ed_snd());
            param_text(l, P_SRC, t);
            app_say("SOURCE", t);
            continue;
        }
        if (ed.on == ED_WAVE) {
            int8_t *w = ed_snd()->wave;
            wave_ready(ed_snd());
            if (l->src != SRC_WAVE) {    /* the first stroke: this layer plays the drawn wave */
                l->src = SRC_WAVE;
                if (l->g <= 0.0f)
                    l->g = 0.5f;
                design_clean(ed_snd());
                app_say("LAYER SOURCE", "DRAWN WAVE");
            }
            if (k == EN_K1)
                w[ed.wpt] = (int8_t)clamp((int32_t)w[ed.wpt] + 8 * e, -127, 127);
            else if (k == EN_K2) {
                if (e < 0)
                    wave_smooth(w);
                else
                    wave_fold(w);
                app_say(e < 0 ? "SMOOTHER" : "FOLDED", "");
            } else if (k == EN_K3) {
                ed.wshape = (uint8_t)((ed.wshape + NWSHAPE + (e > 0 ? 1u : NWSHAPE - 1u)) % NWSHAPE);
                wave_shape(w, ed.wshape, ed.seed++);
                app_say("SHAPE", WSHAPE_NAME[ed.wshape]);
            } else {
                int8_t v[WAVE_N];
                uint32_t i;
                for (i = 0; i < WAVE_N; i++)
                    v[i] = w[i];
                for (i = 0; i < WAVE_N; i++)
                    w[(i + (e > 0 ? 1u : WAVE_N - 1u)) % WAVE_N] = v[i];
            }
            continue;
        }
        param_step(l, ed.page * 4u + (k - EN_K1), e);
        if (l->src && l->g <= 0.0f && ed.page * 4u + (k - EN_K1) == P_SRC)
            l->g = 0.5f;
        design_clean(ed_snd());
        wave_ready(ed_snd());
    }
    if (ed.step_t && plat_ms() - ed.step_t > 700u)
        undo_push();
    {
        uint32_t pkt;
        int port;
        while (plat_midi_in(&pkt, &port)) {
            uint32_t st = (pkt >> 8) & 0xF0u, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24, key = (d1 + 27u * 4u - 53u) % 27u;
            if (ed.on == ED_KEEP)
                continue;
            if (st == 0x90u && d2)
                ed_play(key, fm_exp2f(((float)d1 - 60.0f) / 12.0f), d2);
            else if (st == 0x80u || st == 0x90u)
                sfx_release(key);
        }
    }
    ui.keys = keys;
    ui.btn = btn;
    {
        uint32_t w, kl = keys, lit = btn | 1u << B_EDIT;
        if (ed.on == ED_WAVE)
            lit |= 1u << B_ENV;
        if (ed.on == ED_KEEP) {          /* the slots taken */
            kl = 0;
            for (w = 0; w < NSND; w++)
                if (snd_used(NBANK + ed.ubank, w))
                    kl |= 1u << WHITE[w];
            lit |= 1u << B_SAVE;
            if (ed.leaving)
                lit |= 1u << B_REC;
        } else if (ed.dirty)
            lit |= 1u << B_SAVE;
        plat_glow(1);
        plat_play_red(0);
        plat_leds(lit, kl);
    }
}

/* the studio's frames (link.h) */
int app_sysex(const uint8_t *p, uint32_t n)
{
    static slot_t r;
    static uint8_t out[LK_HEAD + 3u + PACK7(sizeof(slot_t))];
    static sfx_t live[2];
    static uint32_t which;
    uint32_t cmd, slot, o = 0, got;
    if (n < LK_HEAD || p[0] != LK_ID0 || p[1] != LK_ID1 || p[2] != LK_ID2 || p[3] != LK_ID3)
        return 0;
    cmd = p[4];
    slot = p[5];
    got = cmd == LK_PUT || cmd == LK_PLAY ? unpack7((uint8_t *)&r, sizeof r, p + LK_HEAD, n - LK_HEAD) == sizeof r : 0u;
    out[o++] = 0xF0u;
    out[o++] = LK_ID0;
    out[o++] = LK_ID1;
    out[o++] = LK_ID2;
    out[o++] = LK_ID3;
    out[o++] = (uint8_t)(cmd | LK_REPLY);
    out[o++] = (uint8_t)slot;
    if (cmd == LK_WHO)
        out[o++] = NSLOT;
    else if (cmd == LK_GET && slot < NSLOT) {
        const sfx_t *s = user_snd(slot);
        slot_put(&r, s, uname[slot], utrim[slot]);
        if (!(uused >> slot & 1u))
            r.magic = 0;
        o += pack7(out + o, (const uint8_t *)&r, sizeof r);
    } else if (cmd == LK_PUT && slot < NSLOT && got && r.magic == SLOT_MAGIC) {
        sfx_all_off();
        (void)slot_get(&r, user_snd(slot), uname[slot], &utrim[slot]);
        uused |= 1u << slot;
        udirt |= (uint8_t)(1u << slot / 8u);
        ui.redraw = R_ALL;
        out[o++] = 1;
    } else if (cmd == LK_PLAY && got && r.magic == SLOT_MAGIC) {
        char nm[16];
        float t;
        which ^= 1u;
        (void)slot_get(&r, &live[which], nm, &t);
        sfx_key(29u, &live[which], 1.0f, 0, 110u, t);
        sfx_release(29u);
        out[o++] = 1;
    } else if (cmd == LK_COMMIT)
        out[o++] = user_save() == 0;
    else
        out[o++] = 0;
    out[o++] = 0xF7u;
    (void)plat_sysex_send(out, o);
    return 1;
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k;
    int32_t e;
    touch_poll();
    keys = touch_keys();
    if (ed.on) {
        edit_input(keys, btn);
        return;
    }
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit) && seq_mode) {   /* the sequencer: a step, or a track */
            if (!is_black[k]) {
                uint32_t w = (uint32_t)white_of[k];
                pat.t[pat.track].steps ^= (uint16_t)(1u << w);
                pat_dirty();
                app_say(pat.t[pat.track].steps >> w & 1u ? "STEP ON" : "STEP OFF", snd_at(pat.t[pat.track].bank, pat.t[pat.track].snd)->name);
            } else if (black_of[k] < SEQ_TRACKS) {
                pat.track = black_of[k];
                track_preview();
                track_say();
            }
            ui.redraw |= R_STAGE | R_FOOT;
        } else if (seq_mode) {
            ;                            /* (a key let go: nothing, in the sequencer) */
        } else if ((keys & bit) && !(ui.keys & bit)) {
            uint32_t v = touch_vel(k);
            play_key(k, v ? v : 100u, set.bank, set.sel, 0);   /* (no MIDI note out: a computer's app would answer
                                                                 * it with a piano of its own) */
            ui.redraw |= R_STAGE | R_KEYS;
        } else if (!(keys & bit) && (ui.keys & bit)) {
            release_key(k, 0);
            ui.redraw |= R_KEYS;
        }
    }
    held_keys = keys;
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit))
            continue;
        switch (k) {
        case B_OCTDN:
        case B_OCTUP:
            if (seq_mode) {
                pat.track = (uint8_t)((pat.track + SEQ_TRACKS + (k == B_OCTUP ? 1u : SEQ_TRACKS - 1u)) % SEQ_TRACKS);
                track_preview();
                track_say();
                ui.redraw |= R_STAGE | R_FOOT;
            } else
                bank_step(k == B_OCTUP ? 1 : -1);
            break;
        case B_FX: toggle(&set.c.slowmo, "SLOW-MO"); break;
        case B_LFO: toggle(&set.c.flyby, "FLYBY"); break;
        case B_ENV: toggle(&set.c.boom, "BOOM"); break;
        case B_EDIT: edit_enter(); break;
        case B_GLO: {                    /* the tone: clean, muffled, old film */
            uint32_t t = set.c.oldfilm ? 0u : set.c.muffle ? 2u : 1u;
            set.c.muffle = t == 1u;
            set.c.oldfilm = t == 2u;
            changed(R_FOOT);
            app_say("TONE", t == 1u ? "MUFFLED" : t == 2u ? "OLD FILM" : "CLEAN");
            break;
        }
        case B_SEL:
            set.c.pan = (uint8_t)((set.c.pan + 1u) % NPAN);
            changed(R_FOOT);
            app_say("PAN", PAN_NAME[set.c.pan]);
            break;
        case B_ARP:
            set.latch = (uint8_t)!set.latch;
            if (!set.latch && latched) {   /* latch off: everything latched lets go */
                uint32_t j;
                for (j = 0; j < NKEYS; j++)
                    if (latched >> j & 1u)
                        sfx_release(j);
                latched = 0;
            }
            changed(R_FOOT);
            app_say("LATCH", set.latch ? "ON: PRESS AGAIN TO STOP" : "OFF");
            break;
        case B_SEQ:                      /* a tap: the sequencer in or out (on release); held a second: the slate */
            ui.seq_t = plat_ms();
            ui.seq_held = 0;
            break;
        case B_REC:
            if (seq_mode) {
                pat.t[pat.track].steps = 0;
                pat_dirty();
                app_say("TRACK CLEARED", snd_at(pat.t[pat.track].bank, pat.t[pat.track].snd)->name);
                ui.redraw |= R_STAGE;
                break;
            }
            if (recording) {
                recording = 0;
                {
                    char t[16];
                    int_text((int32_t)cue.n, t);
                    text_cat(t, " EVENTS");
                    app_say("CUE RECORDED", t);
                }
            } else {
                cue_playing = 0;
                recording = 1;
                cue.n = 0;
                app_say("RECORDING", "PLAY YOUR CUE");
            }
            ui.redraw |= R_HEAD | R_FOOT;
            break;
        case B_PLAY:
            if (seq_mode) {
                seq_run = (uint8_t)!seq_run;
                seq_push();
                app_say("SEQUENCER", seq_run ? "PLAYING" : "STOPPED");
                ui.redraw |= R_HEAD | R_STAGE | R_FOOT;
            } else
                cue_play_toggle();
            break;
        case B_HOME:
            ui.page = (uint8_t)((ui.page + 1u) % 3u);
            ui.redraw = R_ALL;
            break;
        case B_SAVE:
            cue.magic = CUE_MAGIC;
            if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0
                && plat_store_save(OBJ_CUE, &cue, 8u + cue.n * sizeof(cue_ev_t)) == 0
                && plat_store_save(OBJ_PAT, &pat, sizeof pat) == 0 && user_save() == 0) {
                set_dirty = 0;
                app_say("SAVED", "EVERYTHING");
            } else
                app_say("SAVE", "FAILED");
            break;
        default:
            break;
        }
    }
    if (ui.seq_t) {                      /* SEQ: held a second, the slate; let go sooner, the sequencer in or out */
        if (btn >> B_SEQ & 1u) {
            if (!ui.seq_held && plat_ms() - ui.seq_t >= 800u) {
                ui.seq_held = 1;
                sfx_key(31u, &SND_SLATE, 1.0f, 0, 120u, 1.0f);
                shown_snd = -2;
                ui.redraw |= R_STAGE;
                app_say("SLATE", "BEEP... CLAP!");
            }
        } else {
            if (!ui.seq_held) {
                seq_mode = (uint8_t)!seq_mode;
                ui.page = 0;
                ui.redraw = R_ALL;
                app_say(seq_mode ? "SEQUENCER" : "KEYS", seq_mode ? "WHITE KEYS: STEPS" : seq_run ? "THE LOOP PLAYS ON" : "A SOUND EACH");
            }
            ui.seq_t = 0;
        }
    }
    for (k = 0; k < NE; k++) {
        char t[20];
        if ((e = plat_enc((int)k)) == 0)
            continue;
        if (seq_mode && (k == EN_PRESET || k == EN_SELECT || k == EN_K1 || k == EN_K2 || k == EN_K3)) {
            uint8_t *bk = &pat.t[pat.track].bank, *sn = &pat.t[pat.track].snd;
            if (k == EN_PRESET) {
                *bk = (uint8_t)((*bk + NBANKS + (e > 0 ? 1u : NBANKS - 1u)) % NBANKS);
                *sn = 0;
                track_preview();
                track_say();
            } else if (k == EN_SELECT) {
                int32_t x = (int32_t)*bk * (int32_t)NSND + *sn + (e > 0 ? 1 : -1);   /* on into the next bank */
                x = (x + (int32_t)(NBANKS * NSND)) % (int32_t)(NBANKS * NSND);
                *bk = (uint8_t)(x / (int32_t)NSND);
                *sn = (uint8_t)(x % (int32_t)NSND);
                track_preview();
                track_say();
            } else if (k == EN_K1) {
                pat.bpm = (uint16_t)clamp((int32_t)pat.bpm + 2 * e, 40, 240);
                int_text((int32_t)pat.bpm, t);
                text_cat(t, " BPM");
                app_say("TEMPO", t);
            } else if (k == EN_K2) {
                pat.swing = (uint8_t)clamp((int32_t)pat.swing + e, 0, 20);
                pct_say("SWING", pat.swing);
            } else {
                pat.t[pat.track].vol = (uint8_t)clamp((int32_t)pat.t[pat.track].vol + e, 0, 20);
                pct_say("TRACK VOLUME", pat.t[pat.track].vol);
            }
            pat_dirty();
            ui.redraw |= R_STAGE | R_FOOT;
            continue;
        }
        switch (k) {
        case EN_PRESET: bank_step(e); break;
        case EN_SELECT:
            set.sel = (uint8_t)clamp((int32_t)set.sel + (e > 0 ? 1 : -1), 0, (int32_t)NSND);
            changed(R_STAGE | R_FOOT | R_KEYS);
            app_say(set.sel ? "IN PITCH" : "KEYS", set.sel ? snd_at(set.bank, set.sel - 1u)->name : "MAP: A SOUND EACH");
            if (set.sel)
                shown_snd = (int32_t)(set.bank << 8 | (set.sel - 1u));
            break;
        case EN_ALGO:
            set.c.space = (uint8_t)((set.c.space + NSPACE + (e > 0 ? 1u : NSPACE - 1u)) % NSPACE);
            changed(R_FOOT);
            app_say("SPACE", SPACE_NAME[set.c.space]);
            break;
        case EN_K1:
            set.c.dist = (uint8_t)clamp((int32_t)set.c.dist + e, 0, 20);
            changed(R_FOOT);
            pct_say("DISTANCE", set.c.dist);
            break;
        case EN_K2:
            set.c.pitch = (int8_t)clamp(set.c.pitch + e, -12, 12);
            changed(R_FOOT);
            t[0] = 0;
            if (set.c.pitch > 0)
                text_cat(t, "+");
            int_text(set.c.pitch, t + (set.c.pitch > 0));
            text_cat(t, set.c.pitch < 0 ? " BIGGER" : set.c.pitch > 0 ? " SMALLER" : " AS MADE");
            app_say("PITCH", t);
            break;
        case EN_K3:
            set.c.len = (uint8_t)clamp((int32_t)set.c.len + e, 0, 20);
            changed(R_FOOT);
            pct_say("LENGTH", set.c.len);
            break;
        case EN_K4:
            set.c.var = (uint8_t)clamp((int32_t)set.c.var + e, 0, 20);
            changed(R_FOOT);
            pct_say("VARIATION", set.c.var);
            break;
        default:
            break;
        }
    }
    {
        uint32_t pkt;
        int port;
        while (plat_midi_in(&pkt, &port)) {   /* MIDI in: notes play the keys (folded onto them), a program the bank */
            uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24;
            uint32_t key = (d1 + 27u * 4u - 53u) % 27u;
            if ((st & 0xF0u) == 0x90u && d2)
                play_key(key, d2, set.bank, set.sel, 0), ui.redraw |= R_STAGE;
            else if ((st & 0xF0u) == 0x80u || (st & 0xF0u) == 0x90u)
                release_key(key, 0);
            else if ((st & 0xF0u) == 0xC0u && d1 < NBANKS) {
                set.bank = (uint8_t)d1;
                set.sel = 0;
                changed(R_ALL);
            }
        }
    }
    cue_tick();
    ui.keys = keys;
    ui.btn = btn;
    {
        uint32_t lit = (cue_playing ? 1u << B_PLAY : 0u) | (recording ? 1u << B_REC : 0u) | (set_dirty || udirt ? 1u << B_SAVE : 0u)
            | (set.c.slowmo ? 1u << B_FX : 0u) | (set.c.flyby ? 1u << B_LFO : 0u) | (set.c.boom ? 1u << B_ENV : 0u)
            | (set.c.muffle || set.c.oldfilm ? 1u << B_GLO : 0u) | (set.c.pan ? 1u << B_SEL : 0u)
            | (set.latch ? 1u << B_ARP : 0u) | (ui.page ? 1u << B_HOME : 0u) | btn;
        plat_glow(1);
        plat_play_red(recording);
        if (seq_mode) {                  /* the sequencer: the track's steps on the white keys, the playhead, the track */
            uint32_t kl = 0, w;
            int32_t st = sfx_seq_step();
            for (w = 0; w < SEQ_STEPS; w++)
                if ((pat.t[pat.track].steps >> w & 1u) ^ (st == (int32_t)w))
                    kl |= 1u << WHITE[w];
            kl |= 1u << BLACK[pat.track];
            lit = (lit & ~(1u << B_PLAY)) | (seq_run ? 1u << B_PLAY : 0u) | 1u << B_SEQ;
            plat_leds(lit, kl | keys);
        } else
            plat_leds(lit | (recording ? 1u << B_PLAY : 0u) | (seq_run ? 1u << B_SEQ : 0u), keys | latched);
    }
}
void app_input_only(void) { input(); }

/* ------------------------------------------------------------------ drawing --- */
#define C_FILM RGB(18, 18, 22)
#define C_HOLE RGB(70, 70, 78)
#define C_AMBER RGB(255, 196, 64)
#define C_CREAM RGB(245, 236, 214)
#define C_RED RGB(230, 40, 40)
#define C_GREEN RGB(60, 210, 90)
#define C_PANEL RGB(32, 32, 38)
#define C_MUTE RGB(120, 120, 130)

/* the sound going by: its level, a column a frame */
#define SCOPE_N 80u
static uint8_t scope[SCOPE_N];
static uint32_t scope_w;
static uint8_t scope_live;               /* columns until it is flat again */
static void scope_tick(void)
{
    uint32_t v = sfx_level();
    scope[scope_w++ % SCOPE_N] = (uint8_t)v;
    if (v > 3u)
        scope_live = SCOPE_N;
    else if (scope_live)
        scope_live--;
}
static void scope_draw(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t ink)
{
    int32_t i, step = w / (int32_t)SCOPE_N;
    cv_rect(x, y + h / 2, w, 1, C_PANEL);
    for (i = 0; i < (int32_t)SCOPE_N; i++) {
        int32_t a = scope[(scope_w + (uint32_t)i) % SCOPE_N] * h / 255;
        if (a > 0)
            cv_rect(x + i * step, y + (h - a) / 2, step > 1 ? step - 1 : 1, a, ink);
    }
}

static void draw_head(void)
{
    uint32_t now = plat_ms();
    cv_begin(240, 24, C_FILM);
    cv_rect(0, 23, 240, 1, C_PANEL);
    if (now < ui.msg_until) {
        int32_t w = text_w(&FONT_XS, ui.msg[0]) + 6 + text_w(&FONT_XS, ui.msg[1]);
        int32_t x0 = (240 - w) / 2 > 2 ? (240 - w) / 2 : 2;
        x0 = cv_text(x0, 4, &FONT_XS, ui.msg[0], C_AMBER);
        cv_text(x0 + 6, 4, &FONT_XS, ui.msg[1], C_CREAM);
    } else {
        const char *t = ed.on == ED_WAVE ? "DRAW THE WAVE" : ed.on == ED_KEEP ? ed.leaving ? "SAVE BEFORE LEAVING?" : "SAVE THE SOUND" : ed.on ? "SOUND EDITOR" : "GAME SFX";
        cv_text((240 - text_w(&FONT_XS, t)) / 2, 4, &FONT_XS, t, C_AMBER);
    }
    if (recording) {                     /* REC: a red dot */
        cv_rect(6, 7, 9, 9, C_RED);
        cv_text(18, 4, &FONT_XS, "REC", C_RED);
    } else if (cue_playing) {
        int32_t i;
        for (i = 0; i < 9; i++)
            cv_rect(6 + i / 2, 7 + i / 2, 1, 9 - 2 * (i / 2), C_GREEN);
        cv_line(6, 7, 6, 15, C_GREEN);
        cv_text(18, 4, &FONT_XS, "CUE", C_GREEN);
    }
    cv_blit(0, 0);
}

static void draw_bank(void)
{
    const sfx_bank_t *b = bank_at(set.bank);
    char t[12], n[6];
    cv_begin(240, 34, C_PANEL);
    cv_rect(0, 0, 5, 34, b->ink);
    cv_text(14, 8, &FONT_B, b->name, b->ink);
    t[0] = 0;
    int_text((int32_t)set.bank + 1, n);
    text_cat(t, n);
    text_cat(t, "/");
    int_text((int32_t)NBANKS, n);
    text_cat(t, n);
    cv_text(236 - text_w(&FONT_XS, t), 10, &FONT_XS, t, C_MUTE);
    cv_blit(0, 24);
}

/* the stage: the sound just played, its picture big and its name */
static void name_lines(const char *s, char *a, char *b)
{
    uint32_t i, sp = 0, n = 0;
    for (i = 0; s[i]; i++)
        if (s[i] == ' ' && i <= 10u)
            sp = i;
    n = i;
    if (n <= 10u || !sp) {
        for (i = 0; i <= n; i++)
            a[i] = s[i];
        b[0] = 0;
        return;
    }
    for (i = 0; i < sp; i++)
        a[i] = s[i];
    a[sp] = 0;
    for (i = sp + 1u; i <= n; i++)
        b[i - sp - 1u] = s[i];
}
static void draw_stage(void)
{
    int32_t s = shown_snd;
    char a[24], b[24];
    cv_begin(240, 96, C_FILM);
    if (s < 0) {
        cv_text(8, 4, &FONT_M, s == -2 ? "SLATE" : "PLAY A KEY", C_CREAM);
        cv_text(8, 30, &FONT_XS, s == -2 ? "a beep, then the clap" : "EDIT: change the sound", C_MUTE);
    } else {
        uint32_t bk = (uint32_t)s >> 8 & 0xFFu, i = (uint32_t)s & 0xFFu, big = (uint32_t)s >> 16 & 1u;
        const char *nm = snd_at(bk, i)->name;
        const felucca_font_t *f = &FONT_M;
        name_lines(nm, a, b);
        if (text_w(f, nm) > 226)
            f = &FONT_B;
        cv_text(8, 4, f, nm, C_CREAM);
        cv_text(8, 30, &FONT_XS, big ? "BIGGER (black key)" : set.sel ? "IN PITCH ACROSS THE KEYS" : bank_at(bk)->name, bank_at(bk)->ink);
    }
    scope_draw(0, 48, 240, 46, s >= 0 ? bank_at((uint32_t)s >> 8 & 0xFFu)->ink : C_AMBER);
    ui.seen_level = sfx_level();
    cv_blit(0, 58);
}

/* the FM-1's 27 keys, each white key in the bank's colour while it sounds */
static void draw_keys(void)
{
    uint32_t k, w = 0;
    const sfx_bank_t *b = bank_at(set.bank);
    uint32_t on = held_keys | latched;
    cv_begin(240, 44, C_FILM);
    for (k = 0; k < NKEYS; k++) {
        if (is_black[k])
            continue;
        cv_rect((int32_t)(w * 15u), 2, 14, 40, (on >> k & 1u) ? b->ink : C_CREAM);
        w++;
    }
    w = 0;
    for (k = 0; k < NKEYS; k++) {
        if (!is_black[k]) {
            w++;
            continue;
        }
        cv_rect((int32_t)(w * 15u) - 5, 2, 9, 24, (on >> k & 1u) ? b->ink : RGB(30, 30, 30));
    }
    ui.seen_keys = on;
    cv_blit(0, 154);
}

static void chip(int32_t x, int32_t y, const char *s, int on)
{
    int32_t w = text_w(&FONT_T, s) + 6;
    cv_rect(x, y, w, 13, on ? C_AMBER : C_PANEL);
    cv_text(x + 3, y, &FONT_T, s, on ? C_FILM : C_MUTE);
}
static void draw_foot(void)
{
    char t[48], n[8];
    int32_t x = 2;
    cv_begin(240, 42, C_FILM);
    chip(x, 2, "SLOW-MO", set.c.slowmo); x += 49;
    chip(x, 2, "FLYBY", set.c.flyby); x += 37;
    chip(x, 2, "BOOM", set.c.boom); x += 33;
    chip(x, 2, set.c.oldfilm ? "OLD FILM" : "MUFFLE", set.c.muffle || set.c.oldfilm); x += 52;
    chip(x, 2, "LATCH", set.latch);
    t[0] = 0;
    text_cat(t, SPACE_NAME[set.c.space]);
    text_cat(t, "  PAN ");
    text_cat(t, PAN_NAME[set.c.pan]);
    if (set.sel)
        text_cat(t, "  IN PITCH");
    cv_text(4, 15, &FONT_T, t, C_CREAM);
    t[0] = 0;
    text_cat(t, "DIST ");
    int_text((int32_t)set.c.dist * 5, n); text_cat(t, n);
    text_cat(t, "  PITCH ");
    if (set.c.pitch > 0) text_cat(t, "+");
    int_text(set.c.pitch, n); text_cat(t, n);
    text_cat(t, "  LEN ");
    int_text((int32_t)set.c.len * 5, n); text_cat(t, n);
    text_cat(t, "  VAR ");
    int_text((int32_t)set.c.var * 5, n); text_cat(t, n);
    if (cue.n) {
        text_cat(t, "  CUE ");
        int_text((int32_t)cue.n, n); text_cat(t, n);
    }
    cv_text(4, 28, &FONT_T, t, C_MUTE);
    cv_blit(0, 198);
}

/* HOME, page 1: the key map: every white key's sound, picture and name, two columns of eight */
static void draw_map(void)
{
    uint32_t half, i;
    const sfx_bank_t *b = bank_at(set.bank);
    for (half = 0; half < 2u; half++) {
        cv_begin(240, 108, C_FILM);
        for (i = 0; i < 8u; i++) {
            uint32_t s = half * 4u + (i % 4u) + (i / 4u) * 8u;   /* left column 1..8, right 9..16 */
            int32_t col = (int32_t)(i / 4u), row = (int32_t)(i % 4u);
            int32_t x = col * 120 + 2, y = row * 27;
            {
                char num[4];
                int_text((int32_t)s + 1, num);
                cv_text(x + 2, y + 6, &FONT_T, num, C_MUTE);
            }
            cv_text(x + 18, y + 6, &FONT_T, b->snd[s].name, s == ((uint32_t)shown_snd & 0xFFu) ? b->ink : C_CREAM);
        }
        cv_blit(0, 24 + half * 108u);
    }
    (void)i;
}

/* HOME, page 2: the controls */
static void draw_help(void)
{
    static const char *const H[] = {
        "KEYS  white: a sound each", "      black: the bigger one",
        "PRESETS / OCT  the bank", "SELECT  one sound in pitch",
        "ALGO  space   K1 distance", "K2 pitch  K3 length  K4 vary",
        "FX slow-mo  LFO flyby  ENV boom", "GLO tone  SEL pan  ARP latch", "SEQ sequencer  REC / PLAY cue",
        "EDIT: change the sound", "SELECT page   K1-K4 settings",
        "PRESETS layer   ALGO source", "FX new   SEL / GLO its kind", "LFO mutate   OCT undo / redo", "ENV draw the wave",
        "REC layer on / off   PLAY hear", "SAVE, SAVE: keep the sound", "EDIT or HOME: back"};
    uint32_t half, i;
    for (half = 0; half < 2u; half++) {
        cv_begin(240, 108, C_FILM);
        for (i = 0; i < 9u; i++) {
            uint32_t k = half * 9u + i;
            if (k < sizeof H / sizeof H[0])
                cv_text(6, (int32_t)(i * 12u), &FONT_T, H[k], k == 0u || k == 9u ? C_AMBER : C_CREAM);
        }
        cv_blit(0, 24 + half * 108u);
    }
}

/* the sequencer: 8 tracks (a picture, 16 steps), the playhead; two bands of four tracks */
static void draw_seq(void)
{
    uint32_t half, r, w;
    int32_t st = sfx_seq_step();
    for (half = 0; half < 2u; half++) {
        cv_begin(240, 80, C_FILM);
        for (r = 0; r < 4u; r++) {
            uint32_t t = half * 4u + r;
            int32_t y = (int32_t)(r * 20u);
            const sfx_bank_t *b = bank_at(pat.t[t].bank);
            if (t == pat.track)
                cv_rect(0, y, 240, 20, C_PANEL);
            {
                char num[4];
                int_text((int32_t)t + 1, num);
                cv_text(8, y + 3, &FONT_XS, num, b->ink);
            }
            for (w = 0; w < SEQ_STEPS; w++) {
                int32_t x = 26 + (int32_t)w * 13;
                uint16_t c = (pat.t[t].steps >> w & 1u) ? b->ink : (w % 4u == 0u ? RGB(62, 62, 70) : RGB(40, 40, 46));
                if (!pat.t[t].vol && (pat.t[t].steps >> w & 1u))
                    c = RGB(90, 90, 96);
                cv_rect(x, y + 3, 11, 14, c);
                if ((int32_t)w == st) {      /* the playhead */
                    cv_rect(x - 1, y + 1, 13, 2, C_CREAM);
                    cv_rect(x - 1, y + 17, 13, 2, C_CREAM);
                }
            }
            if (t == pat.track)
                cv_rect(0, y, 2, 20, b->ink);
        }
        cv_blit(0, 24 + half * 80u);
    }
    ui.seen_step = st;
}
static void draw_seq_foot(void)
{
    char t[48], n[8];
    const sfx_bank_t *b = bank_at(pat.t[pat.track].bank);
    cv_begin(240, 56, C_FILM);
    t[0] = 'T';
    int_text((int32_t)pat.track + 1, t + 1);
    text_cat(t, "  ");
    text_cat(t, b->snd[pat.t[pat.track].snd].name);
    cv_text(4, 1, &FONT_B, t, C_CREAM);
    cv_text(4, 18, &FONT_T, b->name, b->ink);
    t[0] = 0;
    int_text((int32_t)pat.bpm, n); text_cat(t, n);
    text_cat(t, " BPM  SWING ");
    int_text((int32_t)pat.swing * 5, n); text_cat(t, n);
    text_cat(t, "  VOL ");
    int_text((int32_t)pat.t[pat.track].vol * 5, n); text_cat(t, n);
    cv_text(4, 30, &FONT_T, t, C_MUTE);
    cv_text(4, 42, &FONT_T, seq_run ? "PLAYING   SEQ: back to the keys" : "PLAY: start   SEQ: back to the keys",
            seq_run ? C_GREEN : C_MUTE);
    cv_blit(0, 184);
}

/* the editor's screens */
static const uint16_t LAYER_INK[SFX_NL] = {RGB(0, 230, 255), RGB(255, 80, 200), RGB(255, 210, 60)};
static void edit_draw(void)
{
    sfx_t *s = ed_snd();
    sfx_layer_t *l = &s->l[ed.layer];
    uint16_t ink = LAYER_INK[ed.layer];
    char t[24];
    uint32_t i;
    if (ui.redraw & R_BANK) {            /* the name, the three layers */
        cv_begin(240, 34, C_PANEL);
        cv_text(8, 1, &FONT_B, ed.name, C_CREAM);
        for (i = 0; i < SFX_NL; i++) {
            int32_t x = 8 + (int32_t)i * 78;
            param_text(&s->l[i], P_SRC, t);
            if (i == ed.layer)
                cv_rect(x - 3, 18, 76, 15, C_FILM);
            cv_rect(x, 22, 4, 8, s->l[i].src ? LAYER_INK[i] : C_MUTE);
            cv_text(x + 8, 19, &FONT_T, t, i == ed.layer ? C_CREAM : C_MUTE);
        }
        cv_blit(0, 24);
    }
    if (ed.on == ED_KEEP) {
        if (ui.redraw & (R_STAGE | R_BANK)) {
            const sfx_bank_t *b = &ubank[ed.ubank];
            int to = ed_target();
            cv_begin(240, 142, C_FILM);
            for (i = 0; i < NSND; i++) {
                int32_t x = i < 8u ? 6 : 126, y = (int32_t)(i % 8u) * 17 + 3;
                int used = snd_used(NBANK + ed.ubank, i), here = to == (int)(ed.ubank * NSND + i);
                if (here)                /* where SAVE puts it */
                    cv_rect(x - 4, y - 1, 116, 16, C_PANEL);
                int_text((int32_t)i + 1, t);
                cv_text(x, y, &FONT_T, t, here ? C_AMBER : C_MUTE);
                cv_text(x + 16, y, &FONT_T, used ? b->snd[i].name : here ? "SAVE HERE" : "-", here ? C_AMBER : used ? C_CREAM : C_MUTE);
            }
            cv_blit(0, 58);
        }
        if (ui.redraw & R_FOOT) {
            cv_begin(240, 40, C_FILM);
            cv_text(8, 2, &FONT_B, ubank[ed.ubank].name, ubank[ed.ubank].ink);
            cv_text(70, 4, &FONT_T, ed_target() < 0 ? "Bank full: a key replaces" : "SAVE: keep, or a white key", C_CREAM);
            cv_text(8, 23, &FONT_T, ed.leaving ? "REC: don't save    HOME: back to editing" : "OCT: bank A / B    HOME: back", C_MUTE);
            cv_blit(0, 200);
        }
        return;
    }
    if (ed.on == ED_WAVE) {
        if (ui.redraw & (R_STAGE | R_BANK)) {
            cv_begin(240, 112, C_FILM);
            cv_rect(8, 56, 224, 1, C_PANEL);
            for (i = 0; i < WAVE_N; i++) {
                int32_t x = 8 + (int32_t)i * 7, h = s->wave[i] * 52 / 127;
                uint16_t c = i == ed.wpt ? C_CREAM : ink;
                if (i == ed.wpt)
                    cv_rect(x, 0, 6, 112, C_PANEL);
                cv_rect(x, h > 0 ? 56 - h : 56, 6, h > 0 ? h : h < 0 ? -h : 1, c);
            }
            cv_blit(0, 58);
        }
        if (ui.redraw & (R_FOOT | R_STAGE)) {
            static const char *const H[4] = {"HEIGHT", "SMOOTH/FOLD", "SHAPE", "SLIDE"};
            cv_begin(240, 70, C_FILM);
            for (i = 0; i < 4u; i++)
                cv_text(8 + (int32_t)i * 60, 2, &FONT_T, H[i], C_CREAM);
            scope_draw(0, 18, 240, 34, ink);
            cv_text(8, 56, &FONT_T, "SELECT: the point     ENV: back", C_MUTE);
            cv_blit(0, 170);
        }
        return;
    }
    if (ui.redraw & (R_STAGE | R_BANK)) {   /* the page: four settings */
        cv_begin(240, 128, C_FILM);
        for (i = 0; i < NPAGE; i++)
            cv_rect(8 + (int32_t)i * 25, 3, 22, 3, i == ed.page ? ink : C_PANEL);
        cv_text(8, 9, &FONT_XS, PAGE_NAME[ed.page], ink);
        for (i = 0; i < 4u; i++) {
            uint32_t p = ed.page * 4u + i;
            int32_t y = 26 + (int32_t)i * 25;
            int used = param_used(l, p);
            float x = param_get(l, p);
            param_text(l, p, t);
            cv_text(8, y, &FONT_XS, param_name(p), used ? C_CREAM : C_HOLE);
            cv_text(232 - text_w(&FONT_XS, t), y, &FONT_XS, t, used ? ink : C_HOLE);
            cv_rect(8, y + 17, 224, 3, C_PANEL);
            cv_rect(8, y + 17, (int32_t)(x * 224.0f), 3, used ? ink : C_HOLE);
        }
        cv_blit(0, 58);
    }
    if (ui.redraw & (R_FOOT | R_STAGE)) {
        cv_begin(240, 54, C_FILM);
        scope_draw(0, 0, 240, 34, ink);
        t[0] = 0;
        cv_text(8, 38, &FONT_T, "FX: new", C_MUTE);
        cv_text(50, 38, &FONT_T, KIND_NAME[ed.kind], C_AMBER);
        cv_text(128, 38, &FONT_T, "LFO: mutate  SAVE: keep", C_MUTE);
        cv_blit(0, 186);
    }
}

void app_ui_init(void)
{
    lcd_fill(0, 0, 240, 240, C_FILM);
    ui.redraw = R_ALL;
    ui.seen_snd = -3;
}

void app_frame(void)
{
    uint32_t now = plat_ms();
    input();
    if (ann_on() && ann_where()) {
        char t[80];
        t[0] = 0;
        text_cat(t, "GAME SFX. BANK ");
        text_cat(t, bank_at(set.bank)->name);
        text_cat(t, ". SPACE ");
        text_cat(t, SPACE_NAME[set.c.space]);
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(now);
    if (ui.msg_until && now >= ui.msg_until && ui.msg_shown) {
        ui.msg_shown = 0;
        ui.redraw |= R_HEAD;
    }
    if (now < ui.msg_until)
        ui.msg_shown = 1;
    if (recording != ui.seen_rec || cue_playing != ui.seen_play) {
        ui.seen_rec = recording;
        ui.seen_play = cue_playing;
        ui.redraw |= R_HEAD;
    }
    if (shown_snd != ui.seen_snd) {
        ui.seen_snd = shown_snd;
        ui.redraw |= ui.page == 1u ? R_STAGE : R_STAGE;
    }
    if (now - ui.level_t >= 33u) {       /* the sound going by, 30 times a second while there is one */
        ui.level_t = now;
        scope_tick();
        if (scope_live)
            ui.redraw |= R_STAGE;
    }
    if ((held_keys | latched) != ui.seen_keys)
        ui.redraw |= R_KEYS;
    if (ui.redraw & R_HEAD)
        draw_head();
    if (ed.on)
        edit_draw();
    else if (seq_mode && ui.page == 0u) {
        if (sfx_seq_step() != ui.seen_step)
            ui.redraw |= R_STAGE;
        if (ui.redraw & (R_STAGE | R_BANK | R_KEYS))
            draw_seq();
        if (ui.redraw & R_FOOT)
            draw_seq_foot();
    } else if (ui.page == 0u) {
        if (ui.redraw & R_BANK)
            draw_bank();
        if (ui.redraw & R_STAGE)
            draw_stage();
        if (ui.redraw & R_KEYS)
            draw_keys();
        if (ui.redraw & R_FOOT)
            draw_foot();
    } else if (ui.redraw & (R_BANK | R_STAGE | R_FOOT | R_KEYS)) {
        if (ui.page == 1u)
            draw_map();
        else
            draw_help();
    }
    ui.redraw = 0;
}

int app_file_busy(void) { return cue_playing || recording; }
void app_file_changed(uint32_t obj)
{
    if (obj == OBJ_SETTINGS) {
        settings_load();
        sfx_set(&set.c);
    } else if (obj == OBJ_CUE)
        cue_load();
    else if (obj == OBJ_PAT) {
        pat_load();
        seq_push();
    } else if (obj >= OBJ_USER0 && obj < OBJ_USER0 + USER_OBJS)
        user_load(obj - OBJ_USER0);
    ui.redraw = R_ALL;
}

int app_expect(const char *what, int *got)
{
    static const char *const N[] = {"bank", "sel", "space", "voices", "rec", "cue", "playing", "latch", "edit", "layer", "page", "undo", "kind", "wpt"};
    int v[14];
    uint32_t i;
    v[0] = set.bank;
    v[1] = set.sel;
    v[2] = set.c.space;
    v[3] = (int)sfx_voices();
    v[4] = recording;
    v[5] = (int)cue.n;
    v[6] = cue_playing;
    v[7] = set.latch;
    v[8] = ed.on;
    v[9] = ed.layer;
    v[10] = ed.page;
    v[11] = (int)(ed.un - ed.ub);
    v[12] = ed.kind;
    v[13] = ed.wpt;
    for (i = 0; i < 14u; i++) {
        const char *a = N[i], *b = what;
        while (*a && *a == *b)
            a++, b++;
        if (!*a && !*b) {
            *got = v[i];
            return 1;
        }
    }
    return 0;
}
