/* HUE-1's course: 8 worlds of 4 lessons, each a list of steps. All the teaching is here, as data; app.c plays it.
 * Lesson ids (world * 4 + n) are fixed: saves, tests and the web page use them (DESIGN.md). */
#pragma once
#include "engine.h"

enum {
    S_SAY,                               /* read, look, listen; PLAY goes on */
    S_FREE,                              /* play any a notes */
    S_ZONE,                              /* a notes on the b side (0 left / low, 1 right / high) */
    S_EAR,                               /* a questions of kind b (EAR_*): left or right half of the keys */
    S_KNOB,                              /* p knob_t[a]: turn each into its zone */
    S_TAP,                               /* p tap_t: hit in time */
    S_GRID,                              /* b 1: p int8_t[16], copy that bass. p uint16_t[4]: copy that beat; p 0: make one, at least a hits */
    S_KEY,                               /* p uint8_t[a] pitch classes, any octave; b 1: no light until a mistake */
    S_SEQ,                               /* p tune_t; b 0 it waits for you, 1 in time, at a % of its speed (0: 100) */
    S_DUO,                               /* p tune_t, the song's left hand under it; b 0 it waits, 1 in time (a %), 2 the left alone */
    S_CHORD,                             /* p uint8_t[a] chords (CH code); b 1: over the beat, one a bar */
    S_JAM,                               /* a bars over the band; b 1: play two bars, rest two */
    S_ECHO,                              /* a phrases to copy by ear and eye */
    S_MIX,                               /* the four faders of a mix (app.c) */
    S_EDIT                               /* a = the track's layer: 0 beat, 1 bass, 2 chords, 3 melody */
};
enum { EAR_HIGH, EAR_LOUD, EAR_MOOD };
/* what the picture shows */
enum { V_WAVE, V_HUM, V_HILO, V_LOUD, V_SHAPES, V_PULSE, V_RING, V_PAIRS, V_LADDER, V_WHEEL, V_FM, V_ENV, V_FALL, V_MIX };

typedef struct {
    uint8_t type, vis, a, b;
    const char *txt;
    const void *p;
    const void *demo;                    /* tune_t the guide plays at the start and on REC */
} step_t;
typedef struct { const char *name; uint8_t n; const step_t *s; } lesson_t;
typedef struct { uint8_t note, len; } tnote_t;   /* len in eighths. note 0 rest; 100+d the triad on white note d; 111 C minor */
typedef struct { uint8_t n, bpm; const tnote_t *t; } tune_t;
typedef struct { uint8_t lanes, bars, bpm, band; uint16_t hit[2]; } tap_t;   /* band: the drums the band plays, bit D_* */
enum { K_INDEX, K_RATIO, K_ATT, K_DEC };
typedef struct { uint8_t param, target; const char *name; } knob_t;   /* target 0..100 */

#define CNT(a) (uint8_t)(sizeof(a) / sizeof((a)[0]))
#define TUNE(name, bpm, ...) static const tnote_t name##_t[] = {__VA_ARGS__}; static const tune_t name = {CNT(name##_t), bpm, name##_t}

enum { C4 = 60, D4 = 62, E4 = 64, F4 = 65, G4 = 67, A4 = 69, B4 = 71, C5 = 72 };

TUNE(T_LOWHIGH, 90, {53, 4}, {0, 1}, {77, 4});
TUNE(T_CLIMB, 160, {C4, 2}, {D4, 2}, {E4, 2}, {F4, 2}, {G4, 2}, {A4, 2}, {B4, 2}, {C5, 4});
TUNE(T_CDE, 110, {C4, 2}, {D4, 2}, {E4, 4});
TUNE(T_OCT, 100, {C4, 3}, {C5, 3}, {C4, 3}, {C5, 3});
TUNE(T_LONE, 90, {C4, 6});
TUNE(T_STACK, 90, {C4, 2}, {E4, 2}, {G4, 2}, {100, 6});
TUNE(T_MOOD, 80, {100, 5}, {0, 1}, {111, 5});
TUNE(T_FOUR, 90, {100, 4}, {104, 4}, {105, 4}, {103, 4});
TUNE(T_SAFE, 140, {C4, 2}, {D4, 2}, {E4, 2}, {G4, 2}, {A4, 2}, {C5, 4});
TUNE(T_LONGSHORT, 100, {C4, 1}, {0, 1}, {C4, 1}, {0, 1}, {C4, 4});

TUNE(JINGLE, 104, {E4, 2}, {E4, 2}, {E4, 4}, {E4, 2}, {E4, 2}, {E4, 4}, {E4, 2}, {G4, 2}, {C4, 3}, {D4, 1}, {E4, 8});
TUNE(MARY, 100, {E4, 2}, {D4, 2}, {C4, 2}, {D4, 2}, {E4, 2}, {E4, 2}, {E4, 4}, {D4, 2}, {D4, 2}, {D4, 4}, {E4, 2}, {G4, 2},
     {G4, 4}, {E4, 2}, {D4, 2}, {C4, 2}, {D4, 2}, {E4, 2}, {E4, 2}, {E4, 2}, {E4, 2}, {D4, 2}, {D4, 2}, {E4, 2}, {D4, 2}, {C4, 8});
TUNE(ODE, 104, {E4, 2}, {E4, 2}, {F4, 2}, {G4, 2}, {G4, 2}, {F4, 2}, {E4, 2}, {D4, 2}, {C4, 2}, {C4, 2}, {D4, 2}, {E4, 2},
     {E4, 3}, {D4, 1}, {D4, 4}, {E4, 2}, {E4, 2}, {F4, 2}, {G4, 2}, {G4, 2}, {F4, 2}, {E4, 2}, {D4, 2}, {C4, 2}, {C4, 2},
     {D4, 2}, {E4, 2}, {D4, 3}, {C4, 1}, {C4, 4});
TUNE(TWINKLE, 104, {C4, 2}, {C4, 2}, {G4, 2}, {G4, 2}, {A4, 2}, {A4, 2}, {G4, 4}, {F4, 2}, {F4, 2}, {E4, 2}, {E4, 2}, {D4, 2},
     {D4, 2}, {C4, 4}, {G4, 2}, {G4, 2}, {F4, 2}, {F4, 2}, {E4, 2}, {E4, 2}, {D4, 4}, {C4, 2}, {C4, 2}, {G4, 2}, {G4, 2},
     {A4, 2}, {A4, 2}, {G4, 4}, {F4, 2}, {F4, 2}, {E4, 2}, {E4, 2}, {D4, 2}, {D4, 2}, {C4, 4});

/* steps are bits: step 1 is bit 0 */
#define BEAT4 0x1111u                    /* 1, 5, 9, 13 */
static const tap_t TAP_PULSE = {1, 4, 90, 1u << D_KICK, {BEAT4, 0}};
static const tap_t TAP_KICK = {1, 2, 88, 1u << D_HAT, {0x0101u, 0}};
static const tap_t TAP_BOTH = {2, 4, 88, 1u << D_HAT, {0x0101u, 0x1010u}};
static const tap_t TAP_LONG = {1, 4, 96, 1u << D_HAT, {0x0111u, 0}};
static const uint16_t BEAT_ROCK[4] = {0x0101u, 0x1010u, 0x5555u, 0};

static const uint8_t K_C[] = {0, 0, 0, 0}, K_CDE[] = {0, 2, 4, 2, 0, 4, 2, 0}, K_FGAB[] = {5, 7, 9, 11, 9, 7, 5, 11};
static const uint8_t K_HUNT[] = {0, 7, 4, 9, 2, 11, 5, 0, 9, 4, 7, 2};
/* a chord: the white note it stands on (0 C .. 6 B); 16 = C minor */
static const uint8_t CH_C[] = {0, 0}, CH_TWO[] = {0, 16, 0, 16}, CH_FOUR[] = {0, 4, 5, 3}, CH_LOOP[] = {0, 4, 5, 3, 0, 4, 5, 3};

static const knob_t KN_BEND[] = {{K_INDEX, 60, "Amount"}}, KN_CALM[] = {{K_INDEX, 6, "Amount"}};
static const knob_t KN_RATIO[] = {{K_RATIO, 50, "Ratio"}}, KN_BELL[] = {{K_RATIO, 43, "Ratio"}, {K_INDEX, 30, "Amount"}};
static const knob_t KN_SLOW[] = {{K_ATT, 80, "Attack"}}, KN_SHORT[] = {{K_ATT, 4, "Attack"}, {K_DEC, 20, "Decay"}};
static const knob_t KN_MATCH[] = {{K_RATIO, 21, "Ratio"}, {K_INDEX, 46, "Amount"}, {K_ATT, 6, "Attack"}, {K_DEC, 46, "Decay"}};

/* ------------------------------------------------------------ 0 Sound --- */
static const step_t L0[] = {
    {S_SAY, V_HUM, 0, 0, "Hi, I'm Hum! Sound is air shaking. When it shakes, I sing.", 0, &T_LONE},
    {S_FREE, V_WAVE, 6, 0, "Press any key, one at a time. This line is the air shaking.", 0, 0},
    {S_SAY, V_WAVE, 0, 0, "This box is a synth: a machine that draws the wave, and you hear it.", 0, &T_LONE},
};
static const step_t L1[] = {
    {S_SAY, V_HILO, 0, 0, "Slow shaking sounds low. Fast shaking sounds high.", 0, &T_LOWHIGH},
    {S_ZONE, V_WAVE, 3, 0, "Low lives on the left. Play 3 low notes: wide waves.", 0, 0},
    {S_ZONE, V_WAVE, 3, 1, "High lives on the right. Play 3 high notes: tight waves.", 0, 0},
    {S_EAR, V_HUM, 5, EAR_HIGH, "Two notes. Did the second go lower or higher?", 0, 0},
};
static const step_t L2[] = {
    {S_SAY, V_LOUD, 0, 0, "A tall wave is loud. A flat wave is soft. Same note, more air.", 0, &T_LONE},
    {S_FREE, V_WAVE, 6, 0, "Tap a key softly, then firmly. Watch the wave's height.", 0, 0},
    {S_EAR, V_HUM, 5, EAR_LOUD, "Same note twice. Was the second softer or louder?", 0, 0},
};
static const step_t L3[] = {
    {S_SAY, V_SHAPES, 0, 0, "Flute, bell, bass: same note, different outline. That is a sound's character.", 0, &T_LONE},
    {S_FREE, V_SHAPES, 8, 0, "Turn PRESETS to change the outline, and play. Find one you like.", 0, 0},
    {S_SAY, V_WAVE, 0, 0, "High or low. Loud or soft. Which outline. Every sound is those three.", 0, &T_CLIMB},
};
/* ------------------------------------------------------------- 1 Beat --- */
static const step_t L4[] = {
    {S_SAY, V_PULSE, 0, 0, "Music has a heartbeat, always even. It is called the pulse.", 0, 0},
    {S_TAP, V_FALL, 0, 0, "Tap any key when a dot lands on the line. Four clicks first.", &TAP_PULSE, 0},
};
static const step_t L5[] = {
    {S_SAY, V_PULSE, 0, 0, "The kick is the low thump. The snare is the sharp crack that answers.", 0, 0},
    {S_TAP, V_FALL, 0, 0, "Kick only: tap any key on the left half.", &TAP_KICK, 0},
    {S_TAP, V_FALL, 0, 0, "Left half: kick. Right half: snare. Boom, crack, boom, crack.", &TAP_BOTH, 0},
};
static const step_t L6[] = {
    {S_SAY, V_RING, 0, 0, "A beat is a circle of 16 steps. One full turn is called a bar.", BEAT_ROCK, 0},
    {S_GRID, V_RING, 0, 0, "Your 16 white keys are the 16 steps. Fill the glowing ones. KNOB1 picks the drum.", BEAT_ROCK, 0},
};
static const step_t L7[] = {
    {S_SAY, V_RING, 0, 0, "Count 1 2 3 4: kick on 1 and 3, snare on 2 and 4. On the keys that is 1, 9 and 5, 13.", BEAT_ROCK, 0},
    {S_GRID, V_RING, 8, 0, "Now yours. KNOB1 picks the drum. At least 8 hits, then PLAY.", 0, 0},
};
/* ------------------------------------------------------------ 2 Notes --- */
static const step_t L8[] = {
    {S_SAY, V_PAIRS, 0, 0, "Look at the upper keys: groups of 2 and 3. They are your map.", 0, 0},
    {S_SAY, V_PAIRS, 1, 0, "C sits just left of every pair. C is red.", 0, &T_LONE},
    {S_KEY, V_LADDER, 4, 0, "Play a C. The lit key shows you where.", K_C, 0},
    {S_SAY, V_LADDER, 0, 0, "Two Cs: one low, one high, same name, same colour. That jump is an octave.", 0, &T_OCT},
};
static const step_t L9[] = {
    {S_SAY, V_LADDER, 0, 0, "From C, walk right: C, D, E. Three steps up.", 0, &T_CDE},
    {S_KEY, V_LADDER, 8, 0, "Play the note you see.", K_CDE, 0},
    {S_KEY, V_LADDER, 8, 1, "Again, without the light. It comes back if you need it.", K_CDE, 0},
};
static const step_t L10[] = {
    {S_SAY, V_LADDER, 0, 0, "Keep walking: F, G, A, B. Then C again. Seven names, that's all.", 0, &T_CLIMB},
    {S_KEY, V_LADDER, 8, 0, "Play the note you see.", K_FGAB, 0},
    {S_KEY, V_LADDER, 8, 1, "Again, without the light.", K_FGAB, 0},
};
static const step_t L11[] = {
    {S_KEY, V_LADDER, 12, 1, "Note hunt: all seven names, any octave. Take your time.", K_HUNT, 0},
};
/* ------------------------------------------------------------ 3 Songs --- */
static const step_t L12[] = {
    {S_SAY, V_FALL, 0, 0, "Notes fall onto their key. A longer block is held for longer.", 0, &T_LONGSHORT},
    {S_TAP, V_FALL, 0, 0, "Short, short, long. Tap when each lands, and hold the one with a tail.", &TAP_LONG, 0},
    {S_SEQ, V_FALL, 0, 0, "Jingle Bells. It waits for you, so no rush.", &JINGLE, 0},
};
static const step_t L13[] = {
    {S_SAY, V_FALL, 0, 0, "Mary Had a Little Lamb: only four different notes. Listen.", 0, &MARY},
    {S_SEQ, V_FALL, 0, 0, "Your turn. It waits for you.", &MARY, 0},
    {S_SEQ, V_FALL, 0, 1, "Now in time, with the pulse. A miss is fine, just keep going.", &MARY, 0},
};
static const step_t L14[] = {
    {S_SAY, V_FALL, 0, 0, "Ode to Joy walks up and down like stairs. Listen.", 0, &ODE},
    {S_SEQ, V_FALL, 0, 0, "One note at a time. It waits for you.", &ODE, 0},
    {S_SEQ, V_FALL, 0, 1, "In time now.", &ODE, 0},
};
static const step_t L15[] = {
    {S_SAY, V_FALL, 0, 0, "Twinkle opens with a jump, C to G. Hear the leap.", 0, &TWINKLE},
    {S_SEQ, V_FALL, 0, 0, "One note at a time. It waits for you.", &TWINKLE, 0},
    {S_SEQ, V_FALL, 0, 1, "In time now.", &TWINKLE, 0},
};
/* ----------------------------------------------------------- 4 Chords --- */
static const step_t L16[] = {
    {S_SAY, V_WHEEL, 0, 0, "A chord is notes played together. Play one, skip one, play one.", 0, &T_STACK},
    {S_CHORD, V_WHEEL, 2, 0, "Hold C, E and G together.", CH_C, 0},
};
static const step_t L17[] = {
    {S_SAY, V_WHEEL, 0, 0, "Move the middle note one key left: bright turns sad. Major, minor.", 0, &T_MOOD},
    {S_CHORD, V_WHEEL, 4, 0, "Bright, sad, bright, sad. Only the middle note moves.", CH_TWO, 0},
    {S_EAR, V_HUM, 6, EAR_MOOD, "Listen: is this chord sad or bright?", 0, 0},
};
static const step_t L18[] = {
    {S_SAY, V_WHEEL, 0, 0, "Four chords carry hundreds of songs: C, G, A minor, F.", 0, &T_FOUR},
    {S_CHORD, V_WHEEL, 4, 0, "Same hand shape each time, just slide it. Hold all three.", CH_FOUR, 0},
};
static const step_t L19[] = {
    {S_SAY, V_WHEEL, 0, 0, "Now a drummer joins. A new chord every bar, on the 1.", 0, &T_FOUR},
    {S_CHORD, V_WHEEL, 8, 1, "Change when the line at the bottom fills up. Get ready early.", CH_LOOP, 0},
};
/* -------------------------------------------------------------- 5 Jam --- */
static const step_t L20[] = {
    {S_SAY, V_LADDER, 1, 0, "Leave out F and B and nothing can clash. Five safe notes.", 0, &T_SAFE},
    {S_JAM, V_WAVE, 8, 0, "The band plays. Lit keys are safe. Play anything!", 0, 0},
};
static const step_t L21[] = {
    {S_SAY, V_HUM, 0, 0, "Music is a chat. I say something, you say it back.", 0, &T_CDE},
    {S_ECHO, V_HUM, 5, 0, "Listen, then copy me.", 0, 0},
};
static const step_t L22[] = {
    {S_SAY, V_PULSE, 0, 0, "Silence is part of music. Good players leave holes.", 0, 0},
    {S_JAM, V_WAVE, 8, 1, "Play for two bars, then rest for two. The screen tells you.", 0, 0},
};
static const step_t L23[] = {
    {S_SAY, V_LADDER, 1, 0, "Start with 3 notes. Repeat an idea. Change its ending. That is a solo.", 0, &T_SAFE},
    {S_JAM, V_WAVE, 16, 0, "Sixteen bars, all yours.", 0, 0},
};
/* ------------------------------------------------------------ 6 Synth --- */
static const step_t L24[] = {
    {S_SAY, V_FM, 0, 0, "FM: one hidden wheel shakes the wheel you hear. That bends the wave.", 0, &T_LONE},
    {S_KNOB, V_FM, 1, 0, "Turn KNOB1 up. More shaking, more edge.", KN_BEND, 0},
    {S_KNOB, V_FM, 1, 0, "Turn it nearly off: a pure, round tone.", KN_CALM, 0},
};
static const step_t L25[] = {
    {S_SAY, V_FM, 0, 0, "Ratio is how fast the hidden wheel spins. Whole numbers ring true.", 0, &T_LONE},
    {S_KNOB, V_FM, 1, 0, "Turn KNOB1 to ratio 4.", KN_RATIO, 0},
    {S_KNOB, V_FM, 2, 0, "Between whole numbers, like 3.5, it clangs like metal. Build a bell.", KN_BELL, 0},
};
static const step_t L26[] = {
    {S_SAY, V_ENV, 0, 0, "A sound has a life. Attack is how it arrives, decay is how it fades.", 0, &T_LONE},
    {S_KNOB, V_ENV, 1, 0, "Slow attack: it swells in, like a bow on a string.", KN_SLOW, 0},
    {S_KNOB, V_ENV, 2, 0, "Fast attack, short decay: a pluck.", KN_SHORT, 0},
};
static const step_t L27[] = {
    {S_SAY, V_FM, 0, 0, "You now know four knobs. Real sound designers use the same four.", 0, &T_LONE},
    {S_KNOB, V_FM, 4, 0, "Match my sound. REC plays it. Bring every bar into its box.", KN_MATCH, 0},
};
/* ------------------------------------------------------------ 7 Track --- */
static const step_t L28[] = {
    {S_SAY, V_RING, 0, 0, "Your own track, one layer at a time. It is saved for you.", BEAT_ROCK, 0},
    {S_EDIT, V_RING, 0, 0, "White keys switch steps. KNOB1 picks the drum, KNOB3 the speed. PLAY when happy.", 0, 0},
};
static const step_t L29[] = {
    {S_SAY, V_WAVE, 0, 0, "Bass plays the chord's own note, the root. Its fifth and octave are close friends that always fit.", 0, 0},
    {S_EDIT, V_RING, 1, 0, "White keys place bass steps, KNOB1 picks the note. Start on the kick. PLAY when happy.", 0, 0},
};
static const step_t L30[] = {
    {S_SAY, V_WHEEL, 0, 0, "Chords are the track's weather. One per bar, four bars.", 0, &T_FOUR},
    {S_EDIT, V_WHEEL, 2, 0, "KNOB1 to KNOB4 choose each bar's chord. They all fit. PLAY when happy.", 0, 0},
};
static const step_t L31[] = {
    {S_SAY, V_LADDER, 1, 0, "Last layer: a tune on top. Use the safe notes, leave holes.", 0, &T_SAFE},
    {S_EDIT, V_LADDER, 3, 0, "Every note you play is kept and comes round again. KNOB4: sound. REC twice: wipe.", 0, 0},
};

#define NLESSON 32u
#define NWORLD 8u
static const char *const WORLD[NWORLD] = {"Sound", "Beat", "Notes", "Songs", "Chords", "Jam", "Synth", "Track"};
static const lesson_t LESSONS[NLESSON] = {
    {"Wiggle", CNT(L0), L0}, {"High and low", CNT(L1), L1}, {"Loud and soft", CNT(L2), L2}, {"Sound shapes", CNT(L3), L3},
    {"The pulse", CNT(L4), L4}, {"Kick and snare", CNT(L5), L5}, {"The grid", CNT(L6), L6}, {"Your first beat", CNT(L7), L7},
    {"Find C", CNT(L8), L8}, {"C D E", CNT(L9), L9}, {"F G A B", CNT(L10), L10}, {"Note hunt", CNT(L11), L11},
    {"Long and short", CNT(L12), L12}, {"Mary's lamb", CNT(L13), L13}, {"Ode to Joy", CNT(L14), L14}, {"Twinkle", CNT(L15), L15},
    {"Skip a key", CNT(L16), L16}, {"Bright or sad", CNT(L17), L17}, {"Four chords", CNT(L18), L18}, {"Chords in time", CNT(L19), L19},
    {"Five safe notes", CNT(L20), L20}, {"Copy me", CNT(L21), L21}, {"Leave space", CNT(L22), L22}, {"Solo", CNT(L23), L23},
    {"Bend the wave", CNT(L24), L24}, {"The ratio", CNT(L25), L25}, {"Shape in time", CNT(L26), L26}, {"Match the sound", CNT(L27), L27},
    {"Lay the beat", CNT(L28), L28}, {"Add bass", CNT(L29), L29}, {"Add chords", CNT(L30), L30}, {"Add melody", CNT(L31), L31},
};

/* the band behind the jams and the timed chords */
static const loop_t BAND = {
    {0x0501u, 0x1010u, 0x5555u, 0}, {0, -1, -1, 0, -1, -1, 0, -1, 0, -1, -1, 0, -1, -1, 7, -1}, {0, 4, 5, 3}, {0}, 92, {0}};
