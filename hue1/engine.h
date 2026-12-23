/* HUE-1's sound: 2-operator FM voices, four synthesised drums, a loop sequencer.
 * The main loop calls the eng_* functions; the audio interrupt calls eng_render. They share one event queue
 * (one writer, one reader) and a few word-sized values. */
#pragma once
#include <stdint.h>

typedef struct {
    float ratio;                         /* the shaking wheel's speed against the heard one */
    float index;                         /* how hard it shakes, radians */
    float idec, isus;                    /* the shaking fades to isus (0..1 of index) in about idec seconds */
    float att, dec, sus, rel;            /* loudness: seconds, seconds, 0..1, seconds */
    float gain;
} patch_t;

enum { P_KEYS, P_BELL, P_ORGAN, P_BASS, P_PLUCK, P_FLUTE, P_PAD,
       P_PIANO, P_HARPSI, P_MARIMBA, P_BOX, P_STRINGS, P_BRASS, P_CLARINET, P_GUITAR, P_LEAD, NPATCH };
extern const patch_t PATCH[NPATCH];
extern const char *const PATCH_NAME[NPATCH];

enum { CH_PLAYER, CH_GUIDE, CH_CHORD, CH_BASS, CH_MEL, NCH };
extern patch_t eng_patch[NCH];           /* read live: a knob is heard on a held note */

enum { D_KICK, D_SNARE, D_HAT, D_CLAP, NDRUM, D_CLICK = NDRUM };
#define LOOP_STEPS 64u                   /* four bars of 16 */
typedef struct {
    uint16_t drum[NDRUM];                /* one bar, bit s = step s */
    int8_t bass[16];                     /* one bar: semitones over the chord's root, -1 = rest */
    uint8_t chord[4];                    /* a bar each: 0..6, the triad on that white note of C major; 7 = none */
    uint8_t mel[LOOP_STEPS];             /* MIDI notes, 0 = none */
    uint8_t bpm, rsv[3];
} loop_t;
enum { L_DRUM = 1, L_BASS = 2, L_CHORD = 4, L_MEL = 8, L_CLICK = 16 };

#define APP_BLOCK_MAX 256u              /* the most frames a render asks for */
void eng_init(void);
void eng_note(int ch, int note, float vel);       /* vel 0 = let go */
void eng_chord(int ch, int root, int third, float vel);   /* a triad: root, root + third, root + 7 */
void eng_drum(int d, float vel);
void eng_quiet(void);                    /* every note let go */
void eng_start(const loop_t *l, uint32_t layers, int count_in_bars);   /* l is read as it plays: edit it live */
void eng_stop(void);
void eng_layers(uint32_t layers);
extern volatile float eng_drums;         /* the loop's drums, 0..1 and over: the mixing desk's fader */
int eng_running(void);
int32_t eng_pos(void);                   /* 256ths of a step since step 0; negative in the count-in; as heard (eng_lag) */
void eng_lag(uint32_t ms);               /* Bluetooth headphones play this late: eng_pos and eng_level wait for them */
void eng_render(int32_t *lr, uint32_t n, float gain);
void eng_kill(void);                     /* silence now (the flash is about to be rewritten) */
int triad_note(int degree, int voice);   /* 0..2 of the triad on white note degree, semitones over C */

#define SCOPE_N 1024u                    /* the sound as heard, every other sample */
extern int16_t eng_scope[SCOPE_N];
extern volatile uint32_t eng_scope_w;
extern volatile float eng_level;         /* 0..1, how loud it is now */
