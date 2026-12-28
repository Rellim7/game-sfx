/* SPDX-License-Identifier: MIT */
/* Only in the browser build (app.h APP_WEB: fm1-base's emu_web.c includes this after app.c). */
/* the interactive guide (guide/index.html): what the panel would do now, read from the firmware itself. The order of the
 * numbers is guide/map.js's STATE. */
__attribute__((export_name("gfx_state"), used)) const int32_t *gfx_state(void)
{
    static int32_t v[42];
    uint32_t n = 0;
    v[n++] = ed.on; v[n++] = seq_mode; v[n++] = ui.page; v[n++] = set.bank; v[n++] = set.sel;
    v[n++] = ed.layer; v[n++] = ed.page; v[n++] = ed.kind; v[n++] = ed.wpt; v[n++] = ed.ubank; v[n++] = ed.wshape;
    v[n++] = recording; v[n++] = cue_playing; v[n++] = (int32_t)cue.n; v[n++] = seq_run; v[n++] = set.latch;
    v[n++] = set.c.slowmo; v[n++] = set.c.flyby; v[n++] = set.c.boom; v[n++] = set.c.oldfilm ? 2 : set.c.muffle; v[n++] = set.c.pan;
    v[n++] = set.c.space; v[n++] = set.c.dist; v[n++] = set.c.pitch; v[n++] = set.c.len; v[n++] = set.c.var;
    v[n++] = pat.track; v[n++] = pat.bpm; v[n++] = pat.swing; v[n++] = pat.t[pat.track].vol; v[n++] = pat.t[pat.track].steps;
    v[n++] = (int32_t)(ed.un - ed.ub); v[n++] = (int32_t)(ed.ut - ed.un); v[n++] = ed.dirty; v[n++] = (int32_t)ed.seed;
    v[n++] = ed_snd()->wave[ed.wpt]; v[n++] = ed_snd()->l[ed.layer].src; v[n++] = (int32_t)sfx_voices();
    v[n++] = set_dirty || udirt; v[n++] = shown_snd;
    v[n++] = ed.on == ED_KEEP && ed.leaving; v[n++] = ed.on == ED_KEEP ? ed_target() : -1;
    return v;
}
static const char *gfx_snd(uint32_t b, uint32_t i)      /* "": an empty user slot */
{
    return snd_used(b, i) ? snd_at(b, i)->name : "";
}
__attribute__((export_name("gfx_text"), used)) const char *gfx_text(uint32_t what, uint32_t i)
{
    static char t[16];
    switch (what) {
    case 0: return bank_at(i % NBANKS)->name;
    case 1: return gfx_snd(set.bank, i % NSND);
    case 2: return KIND_NAME[i % NKIND];
    case 3: return GROUP_NAME[i % NGROUP];
    case 4: return SPACE_NAME[i % NSPACE];
    case 5: return PAN_NAME[i % NPAN];
    case 6: return param_name(i % NPARAM);
    case 7: param_text(&ed_snd()->l[ed.layer], i % NPARAM, t); return t;
    case 8: return PAGE_NAME[i % NPAGE];
    case 9: param_text(&ed_snd()->l[i % SFX_NL], P_SRC, t); return t;
    case 10: return ed.name;
    case 11: return gfx_snd(NBANK + ed.ubank, i % NSND);
    case 12: return gfx_snd(pat.t[i % SEQ_TRACKS].bank, pat.t[i % SEQ_TRACKS].snd);
    case 13: return WSHAPE_NAME[i % NWSHAPE];
    case 14: return bank_at(pat.t[i % SEQ_TRACKS].bank)->name;
    case 15: return param_used(&ed_snd()->l[ed.layer], i % NPARAM) ? "1" : "";
    default: return "";
    }
}
