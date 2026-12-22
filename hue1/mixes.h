/* The mixes: a tune everyone knows (public domain; "Night Bus" is HUE-1's own) and a style to build around it.
 * Each is a four-bar loop in C major or A minor. app.c turns one into a lesson: hear it, copy the beat, copy the bass,
 * play the chords, play the tune, then balance the four layers. Included after course.h. */
#pragma once

typedef struct {
    const char *name, *style;
    loop_t loop;                         /* mel is left empty: app.c writes the tune into it */
    uint8_t sound;                       /* PATCH_NAME of the tune */
    tune_t tune;                         /* 32 eighths: four bars */
    const char *say, *beat, *bass;       /* what makes this style, in one or two short sentences each */
} mix_t;

static const tnote_t M_ODE[] = {{64, 2}, {64, 2}, {65, 2}, {67, 2}, {67, 2}, {65, 2}, {64, 2}, {62, 2}, {60, 2}, {60, 2}, {62, 2}, {64, 2}, {64, 3}, {62, 1}, {62, 4}};
static const tnote_t M_LARGO[] = {{64, 3}, {67, 1}, {67, 4}, {64, 3}, {62, 1}, {60, 4}, {62, 3}, {64, 1}, {67, 3}, {64, 1}, {62, 8}};
static const tnote_t M_SAKURA[] = {{69, 2}, {69, 2}, {71, 4}, {69, 2}, {69, 2}, {71, 4}, {69, 2}, {71, 2}, {72, 2}, {71, 2}, {69, 2}, {71, 1}, {69, 1}, {65, 4}};
static const tnote_t M_SWAN[] = {{76, 4}, {69, 1}, {71, 1}, {72, 1}, {74, 1}, {76, 3}, {72, 1}, {76, 3}, {72, 1}, {76, 3}, {69, 1}, {72, 1}, {69, 1}, {65, 1}, {72, 1}, {69, 5}, {74, 1}, {72, 1}, {71, 1}};
static const tnote_t M_KORO[] = {{76, 2}, {71, 1}, {72, 1}, {74, 2}, {72, 1}, {71, 1}, {69, 2}, {69, 1}, {72, 1}, {76, 2}, {74, 1}, {72, 1}, {71, 3}, {72, 1}, {74, 2}, {76, 2}, {72, 2}, {69, 2}, {69, 4}};
static const tnote_t M_ELISE[] = {{76, 1}, {75, 1}, {76, 1}, {75, 1}, {76, 1}, {71, 1}, {74, 1}, {72, 1}, {69, 4}, {60, 1}, {64, 1}, {69, 2},
                                  {76, 1}, {75, 1}, {76, 1}, {75, 1}, {76, 1}, {71, 1}, {74, 1}, {72, 1}, {69, 4}, {67, 2}, {71, 2}};
static const tnote_t M_KING[] = {{57, 1}, {59, 1}, {60, 1}, {62, 1}, {64, 1}, {60, 1}, {64, 2}, {63, 1}, {59, 1}, {63, 2}, {62, 1}, {58, 1}, {62, 2},
                                 {57, 1}, {59, 1}, {60, 1}, {62, 1}, {64, 1}, {60, 1}, {64, 1}, {69, 1}, {67, 1}, {64, 1}, {60, 1}, {64, 1}, {67, 4}};
static const tnote_t M_BUS[] = {{64, 1}, {0, 1}, {64, 1}, {67, 1}, {0, 1}, {69, 1}, {67, 2}, {65, 1}, {0, 1}, {65, 1}, {69, 1}, {0, 1}, {67, 1}, {65, 2},
                                {64, 1}, {0, 1}, {64, 1}, {67, 1}, {0, 1}, {72, 1}, {71, 2}, {67, 1}, {0, 1}, {71, 1}, {74, 1}, {0, 1}, {71, 1}, {67, 2}};
#define MT(t, bpm) {CNT(t), bpm, t}
#define __ (-1)

/*   drums: kick, snare, hat, clap (bit s = step s + 1); bass: semitones over the chord's root; chords: 0 C .. 5 A minor */
static const mix_t MIXES[] = {
    {"Ode to Joy", "house",
     {{0x1111u, 0, 0x4444u, 0x1010u}, {__, __, 0, __, __, __, 0, __, __, __, 0, __, __, __, 0, __}, {0, 4, 5, 4}, {0}, 122, {0}}, P_PLUCK, MT(M_ODE, 122),
     "House: Beethoven for a dance floor. Hear the whole mix, then build it.",
     "House is a kick on all four counts. The hat answers in between, the clap falls on 2 and 4.",
     "The bass plays between the kicks, never on them. That makes it bounce."},
    {"Largo", "lo-fi",
     {{0x0481u, 0x1010u, 0x5555u, 0}, {0, __, __, __, __, __, __, 0, __, __, 7, __, __, __, __, __}, {0, 5, 1, 4}, {0}, 76, {0}}, P_KEYS, MT(M_LARGO, 76),
     "Lo-fi: slow, soft and a little lazy. Good for a rainy window.",
     "The kick lands on 1, then late, on 8 and 11. The snare stays on 2 and 4.",
     "Three notes a bar are enough. The empty space is the style."},
    {"Sakura", "chill",
     {{0x0101u, 0x1000u, 0x4444u, 0x0010u}, {0, __, __, __, __, __, 7, __, 12, __, __, __, 7, __, __, __}, {5, 2, 5, 3}, {0}, 84, {0}}, P_BELL, MT(M_SAKURA, 84),
     "Chill: few drums, a bell on top, and a bass that climbs.",
     "Kick on 1 and 3. A clap answers on 2, a snare on 4.",
     "Root, fifth, octave, fifth: a small staircase in every bar."},
    {"Swan Lake", "boom bap",
     {{0x0481u, 0x1010u, 0x5555u, 0}, {0, __, __, __, __, __, __, 0, __, __, 0, __, __, __, 7, __}, {5, 0, 3, 5}, {0}, 88, {0}}, P_FLUTE, MT(M_SWAN, 88),
     "Boom bap: old school hip hop with a swan on top.",
     "Boom is the kick, bap is the snare. Boom on 1, 8 and 11, bap on 5 and 13.",
     "The bass doubles the kick: same steps, one body."},
    {"Night Bus", "eurodance",
     {{0x1111u, 0, 0x4444u, 0x1010u}, {__, __, 0, __, __, __, 0, __, __, __, 0, __, __, __, 0, 12}, {5, 3, 0, 4}, {0}, 124, {0}}, P_ORGAN, MT(M_BUS, 124),
     "Eurodance: sad chords, happy feet. This tune is HUE-1's own.",
     "Four kicks, claps on 2 and 4, hats in the gaps. The dance floor's favourite.",
     "Off the kick again, with one jump up at the end of the bar."},
    {"Korobeiniki", "techno",
     {{0x1111u, 0, 0x4444u, 0x1000u}, {__, __, 0, 0, __, __, 0, 0, __, __, 0, 0, __, __, 0, 0}, {2, 5, 4, 5}, {0}, 136, {0}}, P_PLUCK, MT(M_KORO, 136),
     "Techno: a Russian folk song you may know from falling blocks.",
     "The kick never stops. One clap at the end of the bar is all it needs.",
     "Two quick notes after every kick: the bass gallops."},
    {"Fur Elise", "trap",
     {{0x0441u, 0x0100u, 0x5555u, 0}, {0, __, __, __, __, __, 0, __, __, __, 0, __, __, __, __, __}, {5, 5, 3, 4}, {0}, 140, {0}}, P_BELL, MT(M_ELISE, 140),
     "Trap: Beethoven's bells over half-speed drums.",
     "One snare a bar, right in the middle, makes a fast beat feel slow.",
     "A low bass under the kick: same steps, and long gaps."},
    {"Mountain King", "drum & bass",
     {{0x0401u, 0x1010u, 0x5555u, 0}, {0, __, __, __, __, __, 0, __, __, __, 0, __, __, 7, __, __}, {5, 5, 5, 0}, {0}, 168, {0}}, P_ORGAN, MT(M_KING, 168),
     "Drum and bass: very fast drums, a bass that takes its time.",
     "Kick on 1 and 11, snare on 5 and 13. The late kick is the whole trick.",
     "Few notes, but each one heavy."},
};
#undef __
