// SPDX-License-Identifier: MIT
// What every control of the FM-1 does in GAME SFX, for the state the firmware is in; and the walkthroughs.
// Each entry: f = its job in a word or two (drawn on the control), v = its value now, d = the explanation. No f: it does nothing here.
const STATE = ("on seq page bank sel layer epage kind wpt ubank wshape rec cue cueN run latch slowmo flyby boom tone pan space dist pitch len vary " +
  "track bpm swing vol steps undo redo dirty seed wave src voices unsaved shown leaving target").split(" ");
const T = { bank: 0, snd: 1, kind: 2, group: 3, space: 4, pan: 5, pname: 6, ptext: 7, page: 8, src: 9, name: 10, slot: 11, track: 12, shape: 13, tbank: 14, used: 15 };
const BUTTONS = ["FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC", "OCT-", "OCT+"];
const KNOBS = ["SELECT", "ALGORITHM", "PRESETS", "KNOB1", "KNOB2", "KNOB3", "KNOB4"];
const WHITES = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26], BLACKS = [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25];
const NOTE = ["F", "F#", "G", "G#", "A", "A#", "B", "C", "C#", "D", "D#", "E"];
const MODES = { play: "Play sounds", edit: "Sound editor", wave: "Draw the wave", keep: "Keep a sound", seq: "Sequencer" };
const ABOUT = {
  play: "Every key plays a sound. This is where the FM-1 starts.",
  edit: "Change the sound you just played, or roll a new one. SELECT moves through nine pages; KNOB 1 to 4 are that page's settings.",
  wave: "Draw one cycle of a waveform, a point at a time. The layer you are on plays it.",
  keep: "SAVE keeps your sound in the marked slot. Or press a white key to choose one: a lit key already holds a sound, and keeping there replaces it.",
  seq: "A 16-step loop with 8 tracks. The white keys are the steps of the track you are on.",
};
const modeOf = (s) => s.on ? ["", "edit", "wave", "keep"][s.on] : s.seq ? "seq" : "play";
const PARAM = { // what a setting does, in plain words
  SOURCE: "what makes this layer's sound", LEVEL: "how loud this layer is", PAN: "left or right", DELAY: "how long this layer waits before it starts",
};

function describe(s, t) {
  const m = modeOf(s), K = {}, B = {}, pct = (v) => v * 5 + "%", on = (v) => v ? "on" : "off", sg = (v) => (v > 0 ? "+" : "") + v;
  const k = (n, f, v, d) => { K[n] = { f, v: v ?? "", d }; }, b = (n, f, d, v) => { B[n] = { f, v: v ?? "", d }; };
  const lay = `layer ${s.layer + 1}`;
  if (m === "play" || m === "seq") {
    b("FX", "SLOW-MO", `Slow motion: every sound plays slowed down. Now ${on(s.slowmo)}.`);
    b("LFO", "FLYBY", `The sound flies past you, from one side to the other. Now ${on(s.flyby)}.`);
    b("ENV", "BOOM", `Adds a deep boom under every key. Now ${on(s.boom)}.`);
    b("GLO", "TONE", `Steps through clean, muffled and old film. Now ${["clean", "muffled", "old film"][s.tone]}.`);
    b("SEL", "PAN", `Where the sound sits, left to right. Now ${t(T.pan, s.pan).toLowerCase()}.`);
    b("ARP", "LATCH", `A key keeps sounding after you let go; press it again to stop it. Now ${on(s.latch)}.`);
    b("EDIT", "EDITOR", "Opens the sound you last played in the sound editor.");
    b("HOME", ["KEY MAP", "HELP", "BACK"][s.page], ["Shows the names of the sounds on the keys.", "Shows the list of controls on the FM-1's screen.", "Back to the main screen."][s.page]);
    b("SAVE", "SAVE ALL", `Stores your settings, cue, loop and kept sounds, so they are there after power off.${s.unsaved ? " Something is not stored yet." : ""}`);
    k("ALGORITHM", "SPACE", t(T.space, s.space), "The place the sound is heard in: a room, a cave, a radio and so on.");
    k("KNOB4", "VARIATION", pct(s.vary), "How different each press is from the last, so repeats do not sound copied.");
  }
  if (m === "play") {
    b("OCT-", "BANK -", "The bank of sounds before this one."); b("OCT+", "BANK +", "The next bank of sounds.");
    b("SEQ", "SEQUENCER", "Tap: opens the step sequencer. Hold for a second: a film slate's beep and clap, to line up a recording.");
    b("REC", s.rec ? "STOP REC" : "REC CUE", s.rec ? "Stops recording your cue." : "Records what you play on the keys, with its timing (a cue). It replaces the last one.");
    b("PLAY", s.cue ? "STOP CUE" : "PLAY CUE", s.cueN ? "Plays the cue you recorded, or stops it." : "Plays the cue you recorded. There is none yet: press REC first.");
    k("PRESETS", "BANK", t(T.bank, s.bank), "Chooses the bank: 19 factory banks, then your own USER A and USER B.");
    k("SELECT", "KEYS PLAY", s.sel ? t(T.snd, s.sel - 1) : "ALL 16", "Fully left: every white key is a different sound. Turn it right to spread one sound over all the keys, in pitch.");
    k("KNOB1", "DISTANCE", pct(s.dist), "How far away the sound is."); k("KNOB2", "PITCH", sg(s.pitch), "Lower makes it bigger, higher makes it smaller.");
    k("KNOB3", "LENGTH", pct(s.len), "Shorter or longer. 50% is as made.");
  } else if (m === "seq") {
    b("OCT-", "TRACK -", "The track before this one."); b("OCT+", "TRACK +", "The next track.");
    b("SEQ", "LEAVE", "Tap: back to playing sounds. A running loop plays on. Hold for a second: the film slate.");
    b("REC", "CLEAR", `Takes every step off track ${s.track + 1}.`); b("PLAY", s.run ? "STOP" : "START", s.run ? "Stops the loop." : "Starts the loop.");
    k("PRESETS", "TRK BANK", t(T.tbank, s.track), `The bank track ${s.track + 1}'s sound comes from.`); k("SELECT", "TRK SOUND", t(T.track, s.track), `The sound track ${s.track + 1} plays.`);
    k("KNOB1", "TEMPO", s.bpm + " BPM", "The loop's speed."); k("KNOB2", "SWING", pct(s.swing), "How late every second step comes.");
    k("KNOB3", "TRK LEVEL", pct(s.vol), `How loud track ${s.track + 1} is.`);
  } else if (m === "keep") {
    const to = `slot ${s.target % 16 + 1} of user bank ${s.ubank ? "B" : "A"}`, was = s.target < 0 ? "" : t(T.slot, s.target % 16);
    b("SAVE", s.target < 0 ? "BANK FULL" : "SAVE HERE", s.target < 0 ? "Every slot in this bank is taken. Press a white key to replace one, or OCT for the other bank." : `Keeps your sound in ${to}${was ? `, in place of ${was}` : ""}.${s.leaving ? " Then the editor closes." : ""}`);
    for (const n of ["HOME", "EDIT"]) b(n, "BACK", "Back to editing. Nothing is saved, and nothing is lost.");
    if (s.leaving) b("REC", "DON'T SAVE", "Closes the editor without your changes.");
    b("OCT-", "USER A", "Shows the slots of user bank A."); b("OCT+", "USER B", "Shows the slots of user bank B.");
    k("PRESETS", "USER BANK", s.ubank ? "USER B" : "USER A", "User bank A or B.");
  } else {
    b("FX", "NEW", `Makes a brand new ${t(T.kind, s.kind).toLowerCase()} sound, different every time.`);
    b("SEL", "KIND", "The next kind of sound for FX to make.", t(T.kind, s.kind)); b("GLO", "GROUP", "The next group of kinds: arcade, cyberpunk, spells, fantasy.", t(T.group, s.kind >> 3));
    b("LFO", "MUTATE", "Changes the whole sound a little. Press it until you like what you hear.");
    b("OCT-", "UNDO", `Takes back the last change. ${s.undo ? s.undo + " to undo." : "Nothing to undo yet."}`); b("OCT+", "REDO", `Brings back what you undid.${s.redo ? "" : " Nothing to redo."}`);
    b("PLAY", "HEAR IT", "Plays the sound as made."); b("REC", s.src ? "LAYER OFF" : "LAYER ON", `Turns ${lay} ${s.src ? "off, so you can hear the others" : "back on"}.`);
    b("SAVE", "KEEP", "Shows the 16 slots. Press SAVE again to keep the sound in the marked one, or a white key for another.");
    k("PRESETS", "LAYER", s.layer + 1 + " OF 3", "A sound is up to three layers played together. This picks the one you are changing.");
    k("ALGORITHM", "SOURCE", t(T.src, s.layer), `What makes ${lay}'s sound: a wave, noise, a resonator and so on.`);
    if (m === "edit") {
      b("ENV", "DRAW", "Opens the wave drawing page for this layer."); b("EDIT", "LEAVE", s.dirty ? "Back to playing sounds. It asks first whether to save your changes." : "Back to playing sounds."); b("HOME", "LEAVE", B.EDIT.d);
      k("SELECT", "PAGE", t(T.page, s.epage), "Moves through the nine pages of settings.");
      for (let i = 0; i < 4; i++) { const p = s.epage * 4 + i, n = t(T.pname, p), used = t(T.used, p); k("KNOB" + (i + 1), n, t(T.ptext, p), `${n[0] + n.slice(1).toLowerCase()} of ${lay}${PARAM[n] ? ": " + PARAM[n] : ""}.${used ? "" : " It makes no difference with the settings as they are."}`); K["KNOB" + (i + 1)].dim = !used; }
    } else {
      for (const n of ["ENV", "EDIT", "HOME"]) b(n, "BACK", "Back to the editor's settings.");
      k("SELECT", "POINT", s.wpt + 1 + " OF 32", "Moves along the wave, a point at a time."); k("KNOB1", "HEIGHT", sg(s.wave), "Moves this point up or down.");
      k("KNOB2", "SMOOTH/FOLD", "", "Left smooths the wave: softer. Right folds it over: brighter and harsher."); k("KNOB3", "SHAPE", t(T.shape, s.wshape), "Starts again from a ready-made shape. It replaces what you drew.");
      k("KNOB4", "SLIDE", "", "Moves the whole wave left or right.");
    }
  }
  const key = (i) => {
    const w = WHITES.indexOf(i), bl = BLACKS.indexOf(i), left = WHITES.indexOf(i - 1), semi = i - 7, note = NOTE[i % 12];
    const pitch = { f: semi ? note : "AS MADE", d: semi ? `The sound ${Math.abs(semi)} semitone${Math.abs(semi) > 1 ? "s" : ""} ${semi < 0 ? "lower" : "higher"}.` : "The sound at the pitch it was made." };
    if (m === "edit" || m === "wave") return pitch;
    if (m === "keep") return w < 0 ? { d: "" } : { f: `${w + 1} ${t(T.slot, w) || "EMPTY"}`, d: `Keeps your sound in slot ${w + 1} of user bank ${s.ubank ? "B" : "A"}${t(T.slot, w) ? `, in place of ${t(T.slot, w)}` : ""}.` };
    if (m === "seq") return w >= 0 ? { f: `STEP ${w + 1}`, d: `Step ${w + 1} of track ${s.track + 1}: ${s.steps >> w & 1 ? "on. Press to take it off." : "off. Press to put the sound there."}` }
      : bl < 8 ? { f: `TRACK ${bl + 1}`, d: `Goes to track ${bl + 1}, ${t(T.track, bl) || "an empty slot"}.`, here: bl === s.track } : { d: "" };
    if (s.sel) return pitch;
    const n = t(T.snd, w >= 0 ? w : left);
    return !n ? { f: w >= 0 ? "EMPTY" : "", d: "An empty slot. Keep a sound here from the sound editor." } : w >= 0 ? { f: n, d: `Plays ${n}.` } : { f: "BIGGER", d: `A bigger ${n}, the sound of the white key to its left.` };
  };
  for (const n of KNOBS) K[n] ??= { d: "" }; for (const n of BUTTONS) B[n] ??= { d: "" };
  return { mode: m, K, B, key };
}

// the next button on the way from this state to a mode, or null when there
function wayTo(s, to) {
  const m = modeOf(s);
  if (m === to) return !s.on && s.page ? "HOME" : null;
  if (m === "keep") return !s.leaving || to === "edit" || to === "wave" ? "HOME" : s.target < 0 ? "REC" : "SAVE";
  if (m === "wave") return to === "edit" ? "ENV" : to === "keep" ? "SAVE" : "HOME";
  if (m === "edit") return to === "wave" ? "ENV" : to === "keep" ? "SAVE" : "HOME";
  if (m === "seq") return to === "play" ? "SEQ" : "EDIT";
  return to === "seq" ? "SEQ" : "EDIT";
}

// c: the controls to point at. ok(now, atStart): done. go(now): the moves that do it, for "Show me".
const rep = (n, x) => Array.from({ length: Math.max(0, n) }, () => x), W = (n) => "W" + n;
const TOURS = [
  { name: "Play sounds", mode: "play", steps: [
    { c: ["PRESETS"], t: "Turn PRESETS until the screen says SPELLS.", ok: (s) => s.bank === 3, go: (s) => rep(Math.abs(3 - s.bank), ["turn", "PRESETS", s.bank < 3 ? 1 : -1]) },
    { c: [W(1), W(2), W(3), W(4)], t: "Press a few white keys. Each one is a different spell.", ok: (s, a) => s.nw >= a.nw + 3, go: () => [["key", 0], ["key", 2], ["key", 4]] },
    { c: ["K1", "K3"], t: "Press a black key: a bigger version of the sound to its left.", ok: (s, a) => s.nb > a.nb, go: () => [["key", 1]] },
    { c: ["KNOB2"], t: "Turn KNOB 2 down to make everything deeper.", ok: (s) => s.pitch <= -4, go: (s) => rep(s.pitch + 5, ["turn", "KNOB2", -1]) },
    { c: ["ALGORITHM"], t: "Turn ALGORITHM to CAVE, then play a key to hear the space.", ok: (s, a) => s.space === 3 && s.nw + s.nb > a.nw + a.nb, go: (s) => [...rep(Math.abs(3 - s.space), ["turn", "ALGORITHM", s.space < 3 ? 1 : -1]), ["key", 0]] },
    { c: ["KNOB2", "ALGORITHM"], t: "Put them back: PITCH to 0 and SPACE to DRY.", ok: (s) => s.pitch === 0 && s.space === 0, go: (s) => [...rep(Math.abs(s.pitch), ["turn", "KNOB2", s.pitch < 0 ? 1 : -1]), ...rep(s.space, ["turn", "ALGORITHM", -1])] } ] },
  { name: "Make a new spell", mode: "play", steps: [
    { c: ["EDIT"], t: "Press EDIT. The last sound you played opens in the editor.", ok: (s) => s.on === 1, go: () => [["tap", "EDIT"]] },
    { c: ["GLO"], t: "Press GLO until the group says SPELLS.", ok: (s) => s.kind >> 3 === 2, go: (s) => rep((6 - (s.kind >> 3)) % 4, ["tap", "GLO"]) },
    { c: ["SEL"], t: "Press SEL to pick a kind, such as ICE or PORTAL.", ok: (s, a) => s.kind !== a.kind, go: () => [["tap", "SEL"]] },
    { c: ["FX"], t: "Press FX to make a new one. Press it again for another.", ok: (s, a) => s.seed !== a.seed, go: () => [["tap", "FX"]] },
    { c: ["LFO"], t: "Press LFO to mutate it: the same sound, a little different.", ok: (s, a) => s.seed !== a.seed, go: () => [["tap", "LFO"]] },
    { c: ["OCT-"], t: "Didn't like that? OCT- takes it back.", ok: (s, a) => s.undo < a.undo, go: () => [["tap", "OCT-"]] },
    { c: ["SELECT"], t: "Now shape it by hand. Turn SELECT to the PITCH page.", ok: (s) => s.epage === 1, go: (s) => rep(Math.abs(1 - s.epage), ["turn", "SELECT", s.epage < 1 ? 1 : -1]) },
    { c: ["KNOB1", "KNOB2", "KNOB3", "KNOB4"], t: "Turn any of the four knobs, and press PLAY or a key to hear it.", ok: (s, a) => (s.redo < a.redo || s.undo > a.undo) && s.np + s.nw + s.nb > a.np + a.nw + a.nb, go: () => [...rep(4, ["turn", "KNOB2", 1]), ["wait", 900], ["tap", "PLAY"]] } ] },
  { name: "Draw a wave", mode: "edit", steps: [
    { c: ["ENV"], t: "Press ENV to open the drawing page.", ok: (s) => s.on === 2, go: () => [["tap", "ENV"]] },
    { c: ["KNOB3"], t: "Turn KNOB 3 to start from a ready-made shape.", ok: (s, a) => s.wshape !== a.wshape, go: () => [["turn", "KNOB3", 1]] },
    { c: ["SELECT"], t: "Turn SELECT to move along the wave.", ok: (s, a) => s.wpt !== a.wpt, go: () => rep(5, ["turn", "SELECT", 1]) },
    { c: ["KNOB1"], t: "Turn KNOB 1 to push that point up or down.", ok: (s, a) => s.wave !== a.wave, go: (s) => rep(5, ["turn", "KNOB1", s.wave > 0 ? -1 : 1]) },
    { c: [W(5), W(7), W(9)], t: "Play some keys to hear it at different pitches.", ok: (s, a) => s.nw + s.nb >= a.nw + a.nb + 2, go: () => [["key", 7], ["key", 11]] },
    { c: ["ENV"], t: "Press ENV to go back to the settings.", ok: (s) => s.on === 1, go: () => [["tap", "ENV"]] } ] },
  { name: "Keep a sound", mode: "edit", steps: [
    { c: ["SAVE"], t: "Press SAVE. The white keys turn into 16 slots.", ok: (s) => s.on === 3, go: () => [["tap", "SAVE"]] },
    { c: ["SAVE", W(1), W(8), W(16)], t: "Press SAVE again to keep it in the marked slot, or a white key marked EMPTY to choose. A slot with a name would be replaced.", ok: (s) => s.on === 1, go: (s, free) => [["key", WHITES[free]]], full: "Every slot in this bank is taken. Press OCT+ for user bank B, or pick one to replace." },
    { c: ["EDIT"], t: "Press EDIT to leave the editor. You land in the user bank, where your sound is.", ok: (s) => !s.on, go: () => [["tap", "EDIT"]] },
    { c: [W(1)], t: "Your sound is on the key you chose. Play it.", ok: (s, a) => s.nw > a.nw, go: (s, free, used) => [["key", WHITES[used]]] } ] },
  { name: "Make a loop", mode: "play", steps: [
    { c: ["SEQ"], t: "Tap SEQ to open the sequencer.", ok: (s) => s.seq === 1, go: () => [["tap", "SEQ"]] },
    { c: ["PLAY"], t: "Press PLAY to start the loop.", ok: (s) => s.run === 1, go: (s) => s.run ? [] : [["tap", "PLAY"]] },
    { c: ["K1", "K3", "K5", "K8", "K10", "K13", "K15", "K17"], t: "Press a black key to pick another track.", ok: (s, a) => s.track !== a.track, go: (s) => [["key", s.track === 3 ? 10 : 8]] },
    { c: [W(2), W(5), W(9), W(13)], t: "Press white keys to put steps on or take them off.", ok: (s, a) => s.steps !== a.steps, go: () => [["key", 7]] },
    { c: ["SELECT"], t: "Turn SELECT to give the track a different sound.", ok: (s, a) => s.tsnd !== a.tsnd, go: () => [["turn", "SELECT", 1]] },
    { c: ["KNOB1"], t: "Turn KNOB 1 for the tempo.", ok: (s, a) => s.bpm !== a.bpm, go: () => rep(4, ["turn", "KNOB1", 1]) },
    { c: ["PLAY"], t: "Press PLAY to stop.", ok: (s) => !s.run, go: () => [["tap", "PLAY"]] },
    { c: ["SEQ"], t: "Tap SEQ to go back to playing sounds.", ok: (s) => !s.seq, go: () => [["tap", "SEQ"]] } ] },
];
