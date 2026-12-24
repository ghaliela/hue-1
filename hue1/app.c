/* HUE-1: learn music from zero on the FM-1. The lessons are data (course.h); this plays them.
 *
 * Three screens: the map (pick a lesson), a lesson (its steps, one after another), the result (stars).
 * PLAY goes on, HOME goes back, REC plays it again, everywhere. Part of the unity build: gfx.c is in scope. */
#include "fastmath.h"
#include "engine.h"
#include "course.h"
#include <stddef.h>
#include "mixes.h"
typedef struct { const char *name, *by; tune_t tune; uint8_t drums, level, sound, bar; tune_t left; } song_t;
/* sound: the one it starts with. drums: 0 a tick, 1 a beat, 2 a slow beat. bar: its length, in the tune's units. left: the
 * left hand's chords, note 1 + root + 12 when minor, 0 nothing */
#include "songs.h"
#if __has_include("my_songs.h")
#include "my_songs.h"                    /* the player's own, from songs/make.py --add: never published */
#else
#define MY_SONG_ROWS
#endif
static const song_t SONGS[] = {SONG_ROWS MY_SONG_ROWS};
#define NSONG ((int32_t)(sizeof SONGS / sizeof SONGS[0]))
#define NMIX ((int32_t)(sizeof MIXES / sizeof MIXES[0]))
/* one number for everything that can be played: 0..31 the lessons, 32.. the songs, 96.. the mixes */
enum { SONG0 = 32, USB0 = 88, MIX0 = 96, NPLAY = 128 };      /* USB0..: the songs sent from the web page */
#include "usong.h"
static const song_t *song(int id) { return id >= USB0 ? &us_song[id - USB0] : &SONGS[id - SONG0]; }
#include "draw.c"

#define SAVE_MAGIC 0x31455548u           /* "HUE1" */
typedef struct {
    uint32_t magic;
    uint8_t stars[NLESSON];              /* 0 not done, 1..3 (web/device.js reads them at byte 4) */
    uint8_t last, sound, bt, lag;        /* bt: BT_*; lag: how late the headphones play, 10 ms each, 0 not set (older saves: both 0) */
    loop_t trk;                          /* the player's own track */
    uint8_t more[NPLAY - SONG0];         /* the songs' and the mixes' stars (an older save ends before them) */
    uint8_t fav[NPLAY - SONG0];          /* the sound the player gave each, + 1; 0: its own (the same) */
} save_t;
static save_t sv;

enum { SC_MAP, SC_STEP, SC_RESULT, SC_BOOK, SC_HELP, SC_LINK };
enum { BT_ON = 1, BT_EARS = 2, SV_STAFF = 4 };       /* Bluetooth on; headphones to connect at power-on; songs as real notes */
static struct {
    uint8_t scr;
    uint32_t keys, btn, hit, t0, now;         /* held; when the screen or step began; this pass */
    int32_t sel;                         /* the lesson picked on the map, or running */
    char msg[28];
    uint32_t msg_until;
    int hue;                             /* the last note's colour, 0..11 */
    uint32_t dirty_b;                    /* what the lower strip showed: drawn again when it changes */
    int stars, best, rank_up;            /* the result */
    int at[2];                           /* the song and the mix last looked at */
    int snd, snd_id;                     /* the sound picked for lesson, song or mix snd_id; -1: each step's own */
    int back;                            /* the screen under the help */
    int one;                             /* DUO: the left hand plays one note a chord */
    uint32_t lag;                        /* ms the sound comes late: Bluetooth headphones playing; else 0 */
    int big;                             /* playing on a MIDI keyboard: the screen shows a piano */
} ui;

#define TAPMAX 64u
static struct {                          /* the step being played */
    const lesson_t *l;
    int skip;                            /* OCT+ passed a step over */
    const step_t *s;
    int step, good, miss;                /* over the whole lesson */
    int n, slip;                         /* done in this step; a mistake on this target: show the light */
    uint32_t acted, done_t;              /* the last thing the learner did; the step was completed */
    int sel;                             /* K1's choice */
    int answer, wait;                    /* EAR: 0 left, 1 right; wait: until then the next one waits */
    uint32_t wait_t;
    float fall;                          /* SEQ: the first step on the line */
    uint8_t tap[2][TAPMAX];              /* 0 to come, 1 missed, 2 good, 3 perfect */
    int32_t kv[4];                       /* KNOB: 0..100 each */
    uint32_t in_t, note_t;
    uint8_t phrase[5];
    int plen, listen;
    int ln, lgot;                        /* DUO: the left hand's place in its chords, and the notes of this one played, bit 0..2 */
    int pend, pend_step;                 /* EDIT: a melody note written once its step has passed */
    const char *fb;
    uint16_t fb_c;
    uint32_t fb_t;
    uint32_t wipe_t;                     /* EDIT: REC pressed once on the melody */
} r;
static struct {                          /* practising a song: KNOB2 one part of it, again and again; KNOB1 how fast */
    int part, speed;                     /* 0 the whole song; 0 the step's own speed, else % */
    int on, good, miss;                  /* the step under way is practice: the counts before it, back after it */
    step_t s;
    tune_t cut;
} pr;
static uint32_t edit_t;                  /* the track changed then and is not saved yet; 0 saved */
static loop_t work;                      /* the loop a step plays */
static float late_ms;                    /* the learner's usual lateness (and the speaker's): taken out of the judging */

static uint32_t rnd_s = 7u;
static uint32_t rnd(uint32_t n)
{
    rnd_s = rnd_s * 1103515245u + 12345u + ui.now;
    return (rnd_s >> 12) % n;
}
static int bits(uint32_t v)
{
    int n = 0;
    for (; v; v &= v - 1u)
        n++;
    return n;
}
static int white_at(uint32_t k)          /* key k as a white key 0..15, -1 a black one */
{
    int i;
    for (i = 0; i < 16; i++)
        if (WHITE_K[i] == k)
            return i;
    return -1;
}
#define LEFT 0x00000FFFu                 /* F3..E4: "the left half" */
#define RIGHT 0x07FF8000u                /* G#4..G5: a gap between, so no one lands on the border */
static int half_of(uint32_t k) { return k < 13u ? 0 : 1; }

/* ------------------------------------------------------------ the guide's tunes --- */
static struct { const tune_t *t; int i, on, tail; uint32_t next; } demo;   /* tail: played, not all heard yet */
static struct { uint32_t t[16], w, r; uint8_t code[16]; int now; } heard;  /* its notes wait here until they are heard */
static tnote_t dyn_t[8];
static tune_t dyn = {0, 90, dyn_t};
static float dyn_vel[8];

static void code_play(int code, float vel)
{
    if (code >= 100) {
        int minor = code == 111, d = minor ? 0 : code - 100, root = 60 + triad_note(d, 0);
        eng_chord(CH_GUIDE, root, minor ? 3 : triad_note(d, 1) - triad_note(d, 0), vel);
    } else if (code) {
        eng_note(CH_GUIDE, code, vel);
    }
}
static void heard_run(void)              /* the guide's note on the screen when it reaches the ear */
{
    while (heard.r != heard.w && (heard.w - heard.r > 15u || (int32_t)(ui.now - heard.t[heard.r % 16u]) >= 0)) {
        int c = heard.now = heard.code[heard.r++ % 16u];
        if (c)
            ui.hue = (c == 111 ? 60 : c >= 100 ? 60 + triad_note(c - 100, 0) : c) % 12;
    }
}
static void heard_add(int code)
{
    heard.t[heard.w % 16u] = ui.now + ui.lag;
    heard.code[heard.w++ % 16u] = (uint8_t)code;
    heard_run();
}
static void midi_release(void);          /* every note a MIDI keyboard holds let go: a pulled cable never says so */
static void demo_stop(void)
{
    if (demo.t && demo.on)
        code_play(demo.on, 0.0f);
    demo.t = 0;
    demo.on = demo.tail = 0;
    heard.r = heard.w;
    heard.now = 0;
}
static void demo_start(const tune_t *t)
{
    demo_stop();
    demo.t = t;
    demo.i = 0;
    demo.next = ui.now + 250u;
}
static void demo_run(void)
{
    heard_run();
    if (!demo.t || (int32_t)(ui.now - demo.next) < 0)
        return;
    if (demo.on)
        code_play(demo.on, 0.0f);
    demo.on = 0;
    if (demo.i >= demo.t->n) {
        if (!demo.tail) {
            heard_add(0);
            demo.tail = 1;
            demo.next = ui.now + ui.lag;
            if (ui.lag)
                return;
        }
        demo.t = 0;
        return;
    }
    demo.on = demo.t->t[demo.i].note;
    code_play(demo.on, demo.t == &dyn ? dyn_vel[demo.i] : 0.8f);
    heard_add(demo.on);
    demo.next = ui.now + demo.t->t[demo.i].len * 30000u / demo.t->bpm;
    demo.i++;
}
static int demo_code(void) { return demo.t ? heard.now : 0; }

/* ----------------------------------------------------------------- saving --- */
static int trk_ok(const loop_t *l)
{
    uint32_t i, ok = l->bpm >= 60u && l->bpm <= 180u;
    for (i = 0; i < 16u; i++)
        ok &= l->bass[i] >= -1 && l->bass[i] <= 12;
    for (i = 0; i < 4u; i++)
        ok &= l->chord[i] <= 7u;
    for (i = 0; i < LOOP_STEPS; i++)
        ok &= l->mel[i] == 0 || (l->mel[i] >= KEY0 && l->mel[i] < KEY0 + 27u);
    return (int)ok;
}
static void trk_clear(loop_t *l)
{
    uint32_t i;
    for (i = 0; i < NDRUM; i++)
        l->drum[i] = 0;
    for (i = 0; i < 16u; i++)
        l->bass[i] = -1;
    for (i = 0; i < 4u; i++)
        l->chord[i] = BAND.chord[i];
    for (i = 0; i < LOOP_STEPS; i++)
        l->mel[i] = 0;
    l->bpm = 92;
    l->rsv[0] = l->rsv[1] = l->rsv[2] = 0;
}
static void load(void)
{
    uint32_t i;
    int got = plat_store_load(OBJ_SAVE, &sv, sizeof sv);
    int base = (int)offsetof(save_t, more), ok = (got == (int)sizeof sv || got == base || got == base + (int)sizeof sv.more) && sv.magic == SAVE_MAGIC && sv.last < NLESSON
             && trk_ok(&sv.trk);
    if (sv.sound >= NPATCH)
        sv.sound = 0;
    if (sv.bt > (BT_ON | BT_EARS | SV_STAFF))
        sv.bt = 0;
    if (sv.lag > 50u)
        sv.lag = 0;
    for (i = 0; ok && i < NLESSON; i++)
        ok = sv.stars[i] <= 3u;
    for (i = 0; i < sizeof sv.more; i++)
        if (!ok || got == base || sv.more[i] > 3u)
            sv.more[i] = 0;
    for (i = 0; i < sizeof sv.fav; i++)
        if (!ok || got != (int)sizeof sv || sv.fav[i] > NPATCH)
            sv.fav[i] = 0;
    if (ok)
        return;
    sv.magic = SAVE_MAGIC;
    for (i = 0; i < NLESSON; i++)
        sv.stars[i] = 0;
    sv.last = sv.sound = sv.bt = sv.lag = 0;
    trk_clear(&sv.trk);
}
static void say(const char *t)
{
    uint32_t i;
    for (i = 0; t[i] && i < sizeof ui.msg - 1u; i++)
        ui.msg[i] = t[i];
    ui.msg[i] = 0;
    ui.msg_until = ui.now + 1800u;
    if (ann_on())
        ann_say(t, 0, ANN_NOW);
}
void app_say(const char *a, const char *b) { say(a && a[0] ? a : b); }
static void pend_flush(void)             /* the melody note still waiting for its step to pass */
{
    if (r.pend)
        sv.trk.mel[r.pend_step % (int)LOOP_STEPS] = (uint8_t)r.pend;
    r.pend = 0;
}
static void dirty(void) { edit_t = ui.now ? ui.now : 1u; }
static void save(void)
{
    pend_flush();
    edit_t = 0;
    if (plat_store_save(OBJ_SAVE, &sv, sizeof sv) != 0)
        say("Could not save");
}
static void keep(void)                   /* only what changed: each save wears the flash */
{
    if (edit_t)
        save();
}

static uint8_t *star_of(int id) { return id < SONG0 ? &sv.stars[id] : &sv.more[id - SONG0]; }
static const char *const RANK[] = {"Listener", "Tapper", "Player", "Jammer", "Maker", "Producer"};
_Static_assert(offsetof(save_t, more) == 136 && offsetof(save_t, fav) == 232 && sizeof(save_t) == 328, "older saves are read by these sizes");
static int star_sum(void)
{
    uint32_t i;
    int n = 0;
    for (i = 0; i < NLESSON; i++)
        n += sv.stars[i];
    return n;
}
static int rank_of(int stars) { return stars >= 90 ? 5 : stars >= 68 ? 4 : stars >= 46 ? 3 : stars >= 24 ? 2 : stars >= 8 ? 1 : 0; }

/* ---------------------------------------------------------- feedback, scoring --- */
static void feedback(const char *t, uint16_t c)
{
    r.fb = t;
    r.fb_c = c;
    r.fb_t = ui.now;
}
#define GOOD_C HUE[5]
#define SOFT_C HUE[2]
static void good(const char *t)
{
    r.good++;
    feedback(t, GOOD_C);
}
static void oops(const char *t)          /* a mistake: noted kindly, nothing stops */
{
    r.miss++;
    r.slip = 1;
    feedback(t, SOFT_C);
}
static const char *praise(void)
{
    static const char *const P[] = {"Yes!", "Nice", "That's it", "Lovely", "Got it"};
    return P[rnd(5)];
}
static void step_done(void)
{
    if (!r.done_t)
        r.done_t = ui.now ? ui.now : 1u;
}

/* ------------------------------------------------------------ step helpers --- */
static int ms_per_step(void) { return 15000 / work.bpm; }
static void loop_copy(loop_t *d, const loop_t *s)
{
    uint32_t i;
    for (i = 0; i < sizeof *d; i++)
        ((uint8_t *)d)[i] = ((const uint8_t *)s)[i];
}
static uint32_t chord_keys(int c)        /* the three keys of chord c (course.h CH_*) */
{
    int d = c == 16 ? 0 : c, a = triad_note(d, 0), b = c == 16 ? 3 : triad_note(d, 1), e = triad_note(d, 2), o = 60 - KEY0;
    if (c >= 3 && c < 7)
        o -= 12;                         /* near the hand: F3 A3 C4, G3 B3 D4, A3 C4 E4 */
    return 1u << (a + o) | 1u << (b + o) | 1u << (e + o);
}
static const char *chord_name(int c)
{
    static const char *const CN[7] = {"C", "D minor", "E minor", "F", "G", "A minor", "B dim"};
    return c == 16 ? "C minor" : c < 7 ? CN[c] : "none";
}
static int safe_pc(uint32_t pc) { return pc == 0 || pc == 2 || pc == 4 || pc == 7 || pc == 9; }
static uint32_t pc_keys(uint32_t pc)
{
    uint32_t k, m = 0;
    for (k = 0; k < NKEYS; k++)
        if ((KEY0 + k) % 12u == pc)
            m |= 1u << k;
    return m;
}
static uint32_t safe_keys(void) { return pc_keys(0) | pc_keys(2) | pc_keys(4) | pc_keys(7) | pc_keys(9); }

static int32_t ratio_halves(int32_t v) { return 1 + (14 * v + 50) / 100; }   /* the ratio knob: 0.5, 1, 1.5 .. 7.5 */
static int knob_in(const knob_t *k, int32_t v)       /* close enough to the target */
{
    int32_t w = k->param == K_RATIO ? 3 : 6;
    return v - k->target <= w && k->target - v <= w;
}
static void knob_apply(patch_t *p, int param, int32_t v)
{
    float x = (float)v / 100.0f;
    if (param == K_INDEX)
        p->index = 7.0f * x;
    else if (param == K_RATIO)
        p->ratio = 0.5f * (float)ratio_halves(v);
    else if (param == K_ATT)
        p->att = 0.002f * fm_exp2f(8.8f * x);
    else
        p->dec = 0.06f * fm_exp2f(5.3f * x);
}
static void knob_patch(patch_t *p, int guide)
{
    const knob_t *k = r.s->p;
    int i, dec = 0;
    static const patch_t BASE = {1.0f, 1.6f, 1.0f, 1.0f, 0.004f, 0.8f, 0.75f, 0.15f, 0.9f};
    *p = BASE;
    for (i = 0; r.s->type == S_KNOB && i < r.s->a; i++) {
        knob_apply(p, k[i].param, guide ? k[i].target : r.kv[i]);
        dec |= k[i].param == K_DEC;
    }
    if (dec)
        p->sus = 0.0f;                   /* the decay is heard to its end */
}

static void ear_ask(void)                /* a new question, or the same again (r.n unchanged, r.slip) */
{
    int kind = r.s->b, i;
    if (!r.slip)
        r.answer = (int)rnd(2);
    dyn.bpm = 90;
    dyn_vel[0] = dyn_vel[2] = 0.7f;
    dyn_vel[1] = 0.0f;
    if (kind == EAR_MOOD) {
        static const uint8_t BRIGHT[3] = {100, 103, 104}, SAD[3] = {111, 105, 101};
        if (!r.slip)
            r.sel = (int)rnd(3);
        dyn.n = 1;
        dyn_t[0].note = r.answer ? BRIGHT[r.sel] : SAD[r.sel];
        dyn_t[0].len = 6;
    } else {
        if (!r.slip)
            r.sel = 60 + (int)rnd(5);
        i = kind == EAR_LOUD ? 0 : 10 - 2 * r.n;   /* closer together as you go */
        dyn.n = 3;
        dyn_t[0].note = (uint8_t)r.sel;
        dyn_t[0].len = 3;
        dyn_t[1].note = 0;
        dyn_t[1].len = 1;
        dyn_t[2].note = (uint8_t)(r.sel + (r.answer ? i : -i) + (kind == EAR_HIGH && !r.answer && r.sel - i < 48 ? 12 : 0));
        dyn_t[2].len = 4;
        if (kind == EAR_LOUD) {
            dyn_vel[0] = 0.42f;
            dyn_vel[2] = r.answer ? 1.0f : 0.12f;
        }
    }
    demo_start(&dyn);
}
static void echo_ask(int fresh)
{
    static const uint8_t PENTA[5] = {60, 62, 64, 67, 69};
    int i, at;
    if (fresh) {
        r.plen = r.n < 2 ? 3 : r.n < 4 ? 4 : 5;
        at = (int)rnd(3);
        for (i = 0; i < r.plen; i++) {               /* neighbours, mostly: a tune, not a riddle */
            r.phrase[i] = PENTA[at];
            at = clamp(at + (int)rnd(3) - 1 + (rnd(4) == 0), 0, 4);
        }
    }
    for (i = 0; i < r.plen; i++) {
        dyn_t[i].note = r.phrase[i];
        dyn_t[i].len = 2;
        dyn_vel[i] = 0.8f;
    }
    dyn.n = (uint8_t)r.plen;
    dyn.bpm = 110;
    r.listen = 0;
    demo_start(&dyn);
}

static uint32_t track_layers(int layer)  /* the layers up to this one, and those already made */
{
    uint32_t m = 0;
    int i;
    for (i = 0; i < 4; i++)
        if (i <= layer || sv.stars[28 + i])
            m |= 1u << i;
    return m;
}

/* ------------------------------------------------------ songs and mixes as lessons --- */
static const mix_t *mix;                 /* the mix being built, or 0 */
static loop_t mix_loop;                  /* it, with its tune written in */
static const uint8_t MARK[4] = {80, 70, 45, 75};     /* a good balance: drums, bass, chords, tune */
_Static_assert(NLESSON <= SONG0 && sizeof SONGS / sizeof SONGS[0] <= USB0 - SONG0 && US_N <= MIX0 - USB0 && sizeof MIXES / sizeof MIXES[0] <= NPLAY - MIX0, "the numbers of the lessons, songs and mixes overlap");
static int play_ok(int id)
{
    return (id >= 0 && id < (int)NLESSON) || (id >= SONG0 && id < SONG0 + NSONG) || (id >= USB0 && id < USB0 + (int)US_N && us_at((uint32_t)(id - USB0))->used) || (id >= MIX0 && id < MIX0 + NMIX);
}
static const char *play_name(int id) { return id >= MIX0 ? MIXES[id - MIX0].name : id >= SONG0 ? song(id)->name : LESSONS[id].name; }
/* ------------------------------------------------------------- the sound picked --- */
static int own_sound(int id)
{
    return sv.fav[id - SONG0] ? sv.fav[id - SONG0] - 1 : id >= MIX0 ? MIXES[id - MIX0].sound : song(id)->sound;
}
static void sound_pick(void)             /* another song starts with its own sound; the same one keeps what was picked */
{
    if (ui.snd_id == ui.sel)
        return;
    ui.snd_id = ui.sel;
    ui.snd = ui.sel >= SONG0 ? own_sound(ui.sel) : -1;
}
static int tune_sound(void) { return ui.snd >= 0 ? ui.snd : mix ? mix->sound : P_KEYS; }
static void faders(void)                 /* r.kv (0..100 each) and the mutes in r.sel to the sound */
{
    static const uint8_t CH[4] = {0, CH_BASS, CH_CHORD, CH_MEL}, P[4] = {0, P_BASS, P_PAD, 0};
    int i;
    for (i = 0; i < 4; i++) {
        float g = r.sel >> i & 1 ? 0.0f : (float)r.kv[i] / (float)MARK[i];
        if (i)
            eng_patch[CH[i]].gain = PATCH[i == 3 ? tune_sound() : P[i]].gain * g;
        else
            eng_drums = g;
    }
}
static void faders_off(void)
{
    eng_patch[CH_BASS] = PATCH[P_BASS];
    eng_patch[CH_CHORD] = PATCH[P_PAD];
    eng_drums = 1.0f;
}
static lesson_t made;                    /* a song's or a mix's steps */
static int is_song(void) { return ui.sel >= SONG0 && ui.sel < MIX0; }
static void grow(void)                   /* a MIDI keyboard was played: a song goes on with both hands */
{
    if (!ui.big && is_song() && r.l == &made && song((int)ui.sel)->left.n)
        made.n = 7;
    ui.big = 1;
}
static const lesson_t *lesson_make(int id)
{
    static step_t s[7];
    static char intro[112];
    static uint8_t chords[8];
    uint32_t i, j, at;
    mix = 0;
    if (id < SONG0)
        return &LESSONS[id];
    made.s = s;
    made.name = play_name(id);
    if (id < MIX0) {
        const song_t *g = song(id);
        static const char *const END = ". Listen first. PRESETS changes the sound. PLAY when ready.";
        for (i = 0; g->by[i] && i < 45u; i++)
            intro[i] = g->by[i];
        for (j = 0; END[j]; j++)
            intro[i++] = END[j];
        intro[i] = 0;
        s[0] = (step_t){S_SAY, V_FALL, 0, 0, intro, 0, &g->tune};
        s[1] = (step_t){S_SEQ, V_FALL, 0, 0, "One note at a time. It waits for you.", &g->tune, 0};
        s[2] = (step_t){S_SEQ, V_FALL, 60, 1, "Now slowly, with the pulse. A miss is fine, keep going.", &g->tune, 0};
        s[3] = (step_t){S_SEQ, V_FALL, 100, 1, "Full speed. You know this one.", &g->tune, 0};
        s[4] = (step_t){S_DUO, V_FALL, 0, 2, "Left hand now, below middle C. It waits for you.", &g->tune, 0};
        s[5] = (step_t){S_DUO, V_FALL, 0, 0, "Both hands. It waits for you.", &g->tune, 0};
        s[6] = (step_t){S_DUO, V_FALL, 60, 1, "Both hands, slowly in time.", &g->tune, 0};
        made.n = ui.big && g->left.n ? 7 : 4;        /* (both hands need more keys than the FM-1 has) */
        return &made;
    }
    mix = &MIXES[id - MIX0];
    loop_copy(&mix_loop, &mix->loop);
    for (i = at = 0; i < mix->tune.n; i++) {
        mix_loop.mel[at % LOOP_STEPS] = mix->tune.t[i].note;
        at += mix->tune.t[i].len * 2u;
    }
    for (i = 0; i < 8u; i++)
        chords[i] = mix->loop.chord[i & 3u];
    s[0] = (step_t){S_SAY, V_MIX, 0, 0, mix->say, 0, 0};
    s[1] = (step_t){S_GRID, V_RING, 0, 0, mix->beat, mix->loop.drum, 0};
    s[2] = (step_t){S_GRID, V_RING, 0, 1, mix->bass, mix->loop.bass, 0};
    s[3] = (step_t){S_CHORD, V_WHEEL, 8, 1, "Your chords over it, one a bar. Change when the line fills up.", chords, 0};
    s[4] = (step_t){S_SEQ, V_FALL, 0, 0, "The tune on top. First without hurry: it waits for you.", &mix->tune, 0};
    /* (six new notes a second is no lesson: the band slows to 120 here, the mix itself does not) */
    s[5] = (step_t){S_SEQ, V_FALL, mix->loop.bpm > 120u ? 12000u / mix->loop.bpm : 100, 1, "Now with the whole band behind you.", &mix->tune, 0};
    s[6] = (step_t){S_MIX, V_MIX, 0, 0, "The mix. KNOB1 to KNOB4 bring each layer to its line. Keys mute it. PLAY when it sounds right.", 0, 0};
    made.n = 7;
    return &made;
}

static uint32_t bass_mask(const int8_t *b)
{
    uint32_t i, m = 0;
    for (i = 0; i < 16u; i++)
        if (b[i] >= 0)
            m |= 1u << i;
    return m;
}
static int32_t seq_start(int n);
static void left_rests(void);
static int32_t duo_at(void);
static void seq_rests(void)              /* a tune's rests are not played: on to its next note */
{
    const tune_t *t = r.s->p;
    while (r.n < t->n && !t->t[r.n].note)
        r.n++;
}

static void sound_apply(void)
{
    const step_t *s = r.s;
    if (ui.snd < 0 || (ui.scr == SC_STEP && (s->type == S_KNOB || s->type == S_EDIT || s->vis == V_SHAPES || s->vis == V_FM || s->vis == V_ENV)))
        return;
    eng_patch[CH_PLAYER] = eng_patch[CH_GUIDE] = PATCH[ui.snd];
    if (mix && ui.scr == SC_STEP && s->vis == V_MIX)
        faders();
    else if (mix)
        eng_patch[CH_MEL] = PATCH[ui.snd];
}
static void name_say(int p, const char *tail)        /* "Piano" and what follows */
{
    char t[28];
    uint32_t i = 0, j;
    for (j = 0; PATCH_NAME[p][j]; j++)
        t[i++] = PATCH_NAME[p][j];
    for (j = 0; tail[j] && i < sizeof t - 1u; j++)
        t[i++] = tail[j];
    t[i] = 0;
    say(t);
}
static int in_song(void)                 /* a song's own steps that are played: they can be practised */
{
    return ui.scr == SC_STEP && ui.sel >= SONG0 && ui.sel < MIX0 && r.s->type == S_SEQ;
}
static int in_duo(void) { return ui.scr == SC_STEP && is_song() && r.s->type == S_DUO; }
static int staff(void)                   /* this step shows real notes */
{
    return (sv.bt & SV_STAFF) && ui.scr == SC_STEP && is_song();
}
static int parts(void)                   /* of about 16 notes */
{
    int n = song((int)ui.sel)->tune.n;
    return n < 24 ? 1 : (n + 8) / 16;
}
static void practice_end(void)           /* practice is not scored, for better or worse */
{
    if (!pr.on)
        return;
    r.good = pr.good;
    r.miss = pr.miss;
    r.skip = 1;
    pr.on = 0;
}
static const step_t *practice(const step_t *s)       /* step s, or the part of it and the speed picked */
{
    const tune_t *t = s->p;
    int n = t->n, k = parts(), from;
    int part = s->type == S_SEQ ? pr.part : 0;       /* (both hands: the whole song) */
    if (part > k)
        part = pr.part = 0;
    if (!part && (!pr.speed || s->b != 1u))
        return s;
    pr.cut = *t;
    if (part) {
        from = (part - 1) * n / k;
        pr.cut.t = t->t + from;
        pr.cut.n = (uint8_t)(part * n / k - from);
    }
    pr.s = *s;
    pr.s.p = &pr.cut;
    if (pr.speed && s->b == 1u)
        pr.s.a = (uint8_t)pr.speed;
    pr.on = 1;
    pr.good = r.good;
    pr.miss = r.miss;
    return &pr.s;
}
static void step_enter(int i)
{
    const step_t *s = &r.l->s[i];
    uint32_t j;
    practice_end();
    if (i != r.step)
        pr.speed = 0;                    /* (each step has its own) */
    if (is_song() && (s->type == S_SEQ || s->type == S_DUO))
        s = practice(s);
    demo_stop();
    eng_stop();
    eng_quiet();
    r.s = s;
    r.step = i;
    r.n = r.slip = r.sel = r.ln = r.lgot = 0;
    r.wait = r.listen = 0;
    r.done_t = r.in_t = 0;
    r.acted = r.note_t = ui.t0 = ui.now;
    r.fall = -6.0f;
    pend_flush();
    midi_release();
    r.wipe_t = 0;
    r.fb = 0;
    for (j = 0; j < TAPMAX; j++)
        r.tap[0][j] = r.tap[1][j] = 0;
    ui.dirty_b = 0;
    loop_copy(&work, mix ? &mix_loop : &BAND);
    faders_off();
    eng_patch[CH_PLAYER] = eng_patch[CH_GUIDE] = PATCH[P_KEYS];
    eng_patch[CH_MEL] = PATCH[sv.sound];
    if (s->type == S_SAY || s->type == S_FREE || s->type == S_KNOB) {
        if (s->vis == V_FM || s->vis == V_ENV || s->type == S_KNOB) {
            for (j = 0; s->type == S_KNOB && j < s->a; j++)
                r.kv[j] = ((const knob_t *)s->p)[j].target < 50u ? 86 : 10;
            knob_patch(&eng_patch[CH_PLAYER], 0);
            knob_patch(&eng_patch[CH_GUIDE], 1);
        }
        if (s->vis == V_PULSE || (s->vis == V_RING && s->p)) {
            for (j = 0; j < NDRUM; j++)
                work.drum[j] = s->vis == V_RING ? ((const uint16_t *)s->p)[j] : 0;
            if (s->vis == V_PULSE) {
                work.drum[D_KICK] = ui.sel == 4 ? BEAT4 : 0x0101u;
                work.drum[D_SNARE] = ui.sel == 4 ? 0 : 0x1010u;
            }
            eng_start(&work, L_DRUM, 0);
        }
    }
    if (s->vis == V_MIX) {
        for (j = 0; j < 4u; j++)
            r.kv[j] = s->type == S_MIX ? 0 : MARK[j];
        eng_patch[CH_MEL] = PATCH[tune_sound()];
        faders();
        eng_start(&work, L_DRUM | L_BASS | L_CHORD | L_MEL, 0);
    }
    if (s->type == S_TAP) {
        const tap_t *t = s->p;
        for (j = 0; j < NDRUM; j++)
            work.drum[j] = t->band >> j & 1u ? (j == D_KICK ? BEAT4 : 0x5555u) : 0;
        work.bpm = t->bpm;
        eng_start(&work, L_DRUM, 1);
    } else if (s->type == S_GRID && s->b) {
        for (j = 0; j < 16u; j++)
            work.bass[j] = -1;
        eng_start(&work, L_DRUM | L_BASS, 0);
    } else if (s->type == S_GRID) {
        for (j = 0; j < NDRUM; j++)
            work.drum[j] = 0;
        eng_start(&work, L_DRUM | L_CLICK, 0);
    } else if ((s->type == S_SEQ && s->b) || (s->type == S_DUO && s->b == 1u)) {
        work.bpm = (uint8_t)clamp((int32_t)(((const tune_t *)s->p)->bpm * (s->a ? s->a : 100u) / 100u), 20, 240);
        if (is_song() && song((int)ui.sel)->drums != 1u) {
            int slow = song((int)ui.sel)->drums == 2u;
            work.drum[D_KICK] = slow ? 0x0001u : 0;
            work.drum[D_SNARE] = slow ? 0x0100u : 0;
            work.drum[D_HAT] = BEAT4;
        }
        eng_start(&work, mix ? L_DRUM | L_BASS | L_CHORD : L_DRUM, 1);
    } else if (s->type == S_CHORD && s->b) {
        work.bpm = !mix ? 72 : mix_loop.bpm > 96u ? 96 : mix_loop.bpm;
        eng_start(&work, mix ? L_DRUM | L_BASS : L_DRUM, 1);
    } else if (s->type == S_JAM) {
        eng_patch[CH_PLAYER] = PATCH[P_PLUCK];
        eng_start(&work, L_DRUM | L_BASS | L_CHORD, 1);
    } else if (s->type == S_EDIT) {
        if (s->a && !(sv.trk.drum[0] | sv.trk.drum[1] | sv.trk.drum[2] | sv.trk.drum[3]))
            for (j = 0; j < NDRUM; j++)              /* straight to a later layer: something to play over */
                sv.trk.drum[j] = BEAT_ROCK[j], dirty();
        eng_patch[CH_PLAYER] = PATCH[sv.sound];
        eng_start(&sv.trk, track_layers(s->a) | (s->a == 0 ? L_CLICK : 0), 0);
    } else if (s->type == S_EAR) {
        ear_ask();
    } else if (s->type == S_ECHO) {
        echo_ask(1);
    }
    if (s->type == S_SEQ) {
        if (mix)
            eng_patch[CH_PLAYER] = PATCH[tune_sound()];
        seq_rests();
        r.fall = s->b ? r.fall : (float)seq_start(r.n) - 6.0f;
    }
    if (s->type == S_DUO) {
        if (s->b == 2u)
            r.n = ((const tune_t *)s->p)->n;
        seq_rests();
        left_rests();
        r.fall = s->b == 1u ? r.fall : (float)duo_at() - 6.0f;
    }
    sound_apply();
    if (s->demo)
        demo_start(s->demo);
    if (ann_on())
        ann_say(s->txt, 0, ANN_NOW);
}

static void go_map(void)
{
    midi_release();
    demo_stop();
    eng_stop();
    eng_quiet();
    eng_patch[CH_PLAYER] = PATCH[sv.sound];
    faders_off();
    ui.scr = SC_MAP;
    if (ui.sel >= SONG0)
        ui.sel = sv.last;
    ui.t0 = ui.now;
    ui.dirty_b = 0;
    if (ann_on())
        ann_say(LESSONS[ui.sel].name, 0, ANN_NOW);
}
static int book_first(void) { return ui.sel >= MIX0 ? MIX0 : SONG0; }
static int book_n(void)
{
    int i, n = NSONG;
    for (i = 0; i < (int)US_N; i++)
        n += play_ok(USB0 + i);
    return ui.sel >= MIX0 ? NMIX : n;
}
static int book_id(int k)                /* line k of the list */
{
    int id = book_first() + k;
    if (ui.sel >= MIX0 || k < NSONG)
        return id;
    for (id = USB0, k -= NSONG; id < USB0 + (int)US_N; id++)
        if (play_ok(id) && !k--)
            return id;
    return SONG0;
}
static int book_line(int id)
{
    int i, k = NSONG;
    if (id >= MIX0 || id < USB0)
        return id - book_first();
    for (i = USB0; i < id; i++)
        k += play_ok(i);
    return k;
}
static void go_book(int id)              /* the list of songs, or of mixes, at this one */
{
    if (!play_ok(id))
        id = SONG0;                      /* (it was taken out) */
    go_map();
    ui.sel = id;
    ui.at[id >= MIX0] = id;
    ui.scr = SC_BOOK;
    sound_pick();
    sound_apply();
    if (ann_on())
        ann_say(play_name(id), 0, ANN_NOW);
}
static void lesson_start(int l)
{
    ui.sel = play_ok(l) ? l : 0;
    if (ui.sel < SONG0)
        sv.last = (uint8_t)ui.sel;
    r.l = lesson_make(ui.sel);
    sound_pick();
    if (ui.lag)
        say("Bluetooth sound is late");
    r.good = r.miss = r.skip = 0;
    pr.part = pr.speed = pr.on = 0;
    r.step = 0;
    ui.scr = SC_STEP;
    step_enter(0);
}
static int stars_now(void)
{
    int all, pct, tried = pr.on;
    practice_end();
    all = r.good + r.miss;
    pct = tried ? 0 : all ? r.good * 100 / all : r.skip ? 0 : 100;    /* (ended in practice: one star) */
    return pct >= 95 ? 3 : pct >= 80 ? 2 : 1;
}
static void bank(void)                   /* a song's tune is finished: its stars are kept, whatever becomes of the left hand */
{
    int n;
    if (ui.scr != SC_STEP || !is_song() || r.step != 3 || !r.done_t || pr.on || (n = stars_now()) <= *star_of(ui.sel))
        return;
    *star_of(ui.sel) = (uint8_t)n;
    save();
}
static void lesson_end(void)
{
    int was = rank_of(star_sum());
    ui.stars = stars_now();
    demo_stop();
    if (ui.sel != (int32_t)NLESSON - 1 && !mix) {    /* (a finished track or mix plays on under its stars) */
        eng_stop();
        eng_quiet();
    }
    eng_patch[CH_GUIDE] = PATCH[P_BELL];
    ui.best = *star_of(ui.sel);
    if (ui.stars > ui.best)
        *star_of(ui.sel) = (uint8_t)ui.stars;
    ui.rank_up = rank_of(star_sum()) > was;
    ui.scr = SC_RESULT;
    ui.t0 = ui.now;
    ui.dirty_b = 0;
    r.n = 0;
    save();
    if (ann_on())
        ann_say(ui.stars == 3 ? "THREE STARS" : ui.stars == 2 ? "TWO STARS" : "ONE STAR", 0, ANN_NOW);
}
static void next_step(void)
{
    if (r.step + 1 < r.l->n) {
        bank();
        step_enter(r.step + 1);
    } else
        lesson_end();
}

/* ----------------------------------------------------------- what to light --- */
static const tnote_t *seq_note(void) { return &((const tune_t *)r.s->p)->t[r.n]; }
static int waited(void) { return ui.now - r.acted > 6000u; }   /* stuck a while: help */
static int tells(void) { return !staff() || r.slip || waited(); }      /* reading: no light until it is needed */
static int duo_right(void);
static uint32_t targets(void)
{
    const step_t *s = r.s;
    uint32_t i, m = 0;
    if (r.done_t)
        return 0;
    switch (s->type) {
    case S_SAY:
        if (s->vis == V_PAIRS)
            return s->a ? pc_keys(0) : 0;
        if (s->vis == V_LADDER && s->a)
            return safe_keys();
        if (demo_code() >= KEY0 && demo_code() < 80)
            return 1u << (demo_code() - KEY0);
        return 0;
    case S_ZONE: return s->b ? RIGHT : LEFT;
    case S_EAR: return demo.t || r.wait ? 0 : LEFT | RIGHT;
    case S_KEY: return s->b && !r.slip && !waited() ? 0 : pc_keys(((const uint8_t *)s->p)[r.n]);
    case S_SEQ: return r.n < ((const tune_t *)s->p)->n && tells() ? 1u << (seq_note()->note - KEY0) : 0;
    case S_DUO: return duo_right() && tells() ? 1u << (seq_note()->note - KEY0) : 0;
    case S_CHORD: return chord_keys(((const uint8_t *)s->p)[r.n]);
    case S_JAM: return s->b && (eng_pos() >> 13 & 1) ? 0 : safe_keys();   /* two bars of 16 x 256 */
    case S_ECHO:
        if (demo.t)
            return demo_code() ? 1u << (demo_code() - KEY0) : 0;
        return r.slip || waited() ? 1u << (r.phrase[r.listen] - KEY0) : safe_keys() & 0x000FFF80u;
    case S_EDIT: return s->a == 3 ? safe_keys() : 0;
    case S_GRID:                         /* the white keys still to switch on */
        for (i = 0; s->p && i < 16u; i++)
            if ((s->b ? bass_mask(s->p) & ~bass_mask(work.bass) : (uint32_t)(((const uint16_t *)s->p)[r.sel] & ~work.drum[r.sel])) >> i & 1u)
                m |= 1u << WHITE_K[i];
        return m;
    default: return 0;
    }
}

/* the row of steps the white keys show, or -1 when they are notes */
static int32_t step_row(void)
{
    const step_t *s = r.s;
    if (ui.scr != SC_STEP)
        return -1;
    if (s->type == S_GRID)
        return s->b ? (int32_t)bass_mask(work.bass) : work.drum[r.sel];
    if (s->type != S_EDIT || s->a > 1)
        return -1;
    if (s->a == 0)
        return sv.trk.drum[r.sel];
    return (int32_t)bass_mask(sv.trk.bass);
}

/* ----------------------------------------------------------------- playing --- */
static int32_t pos_ms(void)              /* where the learner is, ms since step 0, their lateness taken out */
{
    return eng_pos() * ms_per_step() / 256 - (int32_t)late_ms;
}
static void learn_late(int32_t err)
{
    late_ms = fm_clampf(late_ms + (float)err * 0.15f, 0.0f, 140.0f);
}

static void tap_hit(uint32_t k)
{
    const tap_t *t = r.s->p;
    uint32_t lane = t->lanes > 1u ? (uint32_t)half_of(k) : 0, i;
    int32_t at = pos_ms(), best = 999, bi = -1;
    eng_drum(lane ? D_SNARE : D_KICK, 1.0f);
    for (i = 0; i < t->bars * 16u; i++) {
        int32_t e = at - (int32_t)i * ms_per_step();
        if ((t->hit[lane] >> (i & 15u) & 1u) && !r.tap[lane][i] && (e < 0 ? -e : e) < (best < 0 ? -best : best)) {
            best = e;
            bi = (int)i;
        }
    }
    if (bi < 0 || best > 190 || best < -190) {
        if (eng_pos() > -512)            /* (tapping along with the count-in is fine) */
            feedback(best < 0 && bi >= 0 ? "Wait for it" : "Follow the dots", SOFT_C);
        return;
    }
    learn_late(best);
    r.tap[lane][bi] = best > -75 && best < 75 ? 3u : 2u;
    good(r.tap[lane][bi] == 3u ? "Perfect" : best < 0 ? "A bit early" : "A bit late");
}
static void tap_run(void)
{
    const tap_t *t = r.s->p;
    uint32_t i, l;
    int32_t at = pos_ms();
    if (r.done_t)
        return;
    for (l = 0; l < t->lanes; l++)
        for (i = 0; i < t->bars * 16u; i++)
            if ((t->hit[l] >> (i & 15u) & 1u) && !r.tap[l][i] && at - (int32_t)i * ms_per_step() > 190) {
                r.tap[l][i] = 1;
                oops("Next one!");
            }
    if (eng_pos() >= (int32_t)t->bars * 16 * 256)
        step_done();
}

static int32_t seq_start(int n)          /* step the tune's note n starts on */
{
    const tune_t *t = r.s->p;
    int32_t s = 0;
    int i;
    for (i = 0; i < n; i++)
        s += t->t[i].len * 2;
    return s;
}
static void seq_key(uint32_t k)
{
    const tune_t *t = r.s->p;
    int32_t e;
    if (r.n >= t->n)
        return;
    if (!r.s->b) {
        if (KEY0 + k == seq_note()->note) {
            good(r.n + 1 == t->n ? "You played it!" : 0);
            r.slip = 0;
            r.n++;
            seq_rests();
            if (r.n == t->n)
                step_done();
        } else {
            oops("Follow the light");
        }
        return;
    }
    e = pos_ms() - seq_start(r.n) * ms_per_step();
    if (e < -260)
        return;                          /* (before its time: practice, not a mistake) */
    if (KEY0 + k == seq_note()->note) {
        r.slip = 0;
        if (e < 200)
            learn_late(e);
        good(e > -90 && e < 90 ? "Perfect" : e < 0 ? "A bit early" : "A bit late");
        r.n++;
        seq_rests();
    } else {
        feedback("Other key", SOFT_C);
    }
}
/* ---- both hands: the tune above middle C, a chord below it. Each hand has its own place, r.n and r.ln */
#define SPLIT 60
static const tune_t *left(void) { return &song((int)ui.sel)->left; }
static int32_t left_start(int n)
{
    const tune_t *t = left();
    int32_t s = 0;
    int i;
    for (i = 0; i < n; i++)
        s += t->t[i].len * 2;
    return s;
}
static void left_rests(void)
{
    const tune_t *t = left();
    while (r.ln < t->n && !t->t[r.ln].note)
        r.ln++;
}
static int left_note(int code, int i)    /* the chord's notes from the lowest up, E2 to A#3: under the split */
{
    int root = 40 + (code - 1 - 40 % 12 + 24) % 12;      /* E2 .. D#3 */
    return root + (i == 0 ? 0 : i == 1 ? 4 - (code > 12) : 7);
}
static int up(void)                      /* 12 when the tune would reach under the split: the right hand plays it an octave up */
{
    const tune_t *t = &song((int)ui.sel)->tune;
    int i;
    for (i = 0; i < t->n; i++)
        if (t->t[i].note && t->t[i].note < SPLIT)
            return 12;
    return 0;
}
static int32_t duo_at(void)              /* waiting: the step of the next thing to play */
{
    int32_t a = r.n < ((const tune_t *)r.s->p)->n ? seq_start(r.n) : 1 << 30, b = r.ln < left()->n ? left_start(r.ln) : 1 << 30;
    int32_t m = a < b ? a : b;
    return m == 1 << 30 ? left_start(left()->n) : m;
}
static int duo_right(void) { return r.n < ((const tune_t *)r.s->p)->n && (r.s->b == 1u || seq_start(r.n) == duo_at()); }
static int duo_left(void) { return r.ln < left()->n && (r.s->b == 1u || left_start(r.ln) == duo_at()); }
static void left_next(void)
{
    r.ln++;
    r.lgot = 0;
    left_rests();
}
static void duo_key(int note)
{
    int timed = r.s->b == 1u, i, code;
    int32_t e;
    if (note >= SPLIT) {
        if (!duo_right()) {
            if (!timed && r.s->b != 2u)
                feedback("Left hand first", SOFT_C);
            return;
        }
        e = timed ? pos_ms() - seq_start(r.n) * ms_per_step() : 0;
        if (e < -260)
            return;
        if (note % 12 != seq_note()->note % 12) {
            if (timed)
                feedback("Other key", SOFT_C);
            else
                oops("Follow the light");
            return;
        }
        if (timed && e < 200)
            learn_late(e);
        good(!timed ? 0 : e > -90 && e < 90 ? "Perfect" : e < 0 ? "A bit early" : "A bit late");
        r.slip = 0;
        r.n++;
        seq_rests();
        return;
    }
    if (!duo_left())
        return;                          /* (more left hand than asked for is no mistake) */
    if (timed && pos_ms() - left_start(r.ln) * ms_per_step() < -260)
        return;
    code = left()->t[r.ln].note;
    for (i = 0; i < 3; i++)
        if (left_note(code, i) % 12 == note % 12)
            break;
    if (i == 3 || (ui.one && i)) {
        if (timed)
            feedback("Other key", SOFT_C);
        else
            oops(ui.one ? "The lowest note" : "Look at the chord");
        return;
    }
    r.lgot |= 1 << i;
    if (r.lgot == (ui.one ? 1 : 7)) {
        good(0);
        r.slip = 0;
        left_next();
    }
}
static void duo_run(void)
{
    const tune_t *t = r.s->p;
    int timed = r.s->b == 1u;
    float want = timed ? (float)(pos_ms() * 16 / ms_per_step()) / 16.0f : (float)duo_at();
    int32_t end;
    r.fall = timed ? want : r.fall + (want - r.fall) * 0.22f;
    if (!timed && r.n >= t->n && r.ln >= left()->n)
        step_done();
    if (!timed || r.done_t)
        return;
    while (r.n < t->n && pos_ms() - seq_start(r.n) * ms_per_step() > 300) {
        oops("Keep going");
        r.n++;
        seq_rests();
    }
    while (r.ln < left()->n && pos_ms() - left_start(r.ln) * ms_per_step() > 450) {      /* (a chord takes a moment more) */
        oops("Keep going");
        left_next();
    }
    end = left_start(left()->n) > seq_start(t->n) ? left_start(left()->n) : seq_start(t->n);
    if (r.n >= t->n && r.ln >= left()->n && eng_pos() > end * 256)
        step_done();
}
static uint64_t duo_keys(void)           /* what to press now, bit 0 = C2 of the drawn piano */
{
    uint64_t m = 0;
    int i;
    if (r.done_t || !tells())
        return 0;
    if (duo_right())
        m |= 1ull << (seq_note()->note + up() - 36);
    if (duo_left())
        for (i = 0; i < (ui.one ? 1 : 3); i++)
            if (!(r.lgot >> i & 1))
                m |= 1ull << (left_note(left()->t[r.ln].note, i) - 36);
    return m;
}
static void seq_run(void)
{
    const tune_t *t = r.s->p;
    float want = r.s->b ? (float)(pos_ms() * 16 / ms_per_step()) / 16.0f : (float)seq_start(r.n);
    r.fall = r.s->b ? want : r.fall + (want - r.fall) * 0.22f;
    if (!r.s->b && r.n >= t->n)
        step_done();
    if (!r.s->b || r.done_t)
        return;
    while (r.n < t->n && pos_ms() - seq_start(r.n) * ms_per_step() > 300) {
        oops("Keep going");
        r.n++;
        seq_rests();
    }
    if (r.n >= t->n && eng_pos() > seq_start(t->n) * 256)
        step_done();
}

static uint32_t pcs(uint32_t keys)       /* the note names among these keys, whatever their octave */
{
    uint32_t k, m = 0;
    for (k = 0; k < NKEYS; k++)
        if (keys >> k & 1u)
            m |= 1u << (KEY0 + k) % 12u;
    return m;
}
static void chord_run(uint32_t held)     /* held changed, or time passed */
{
    const uint8_t *c = r.s->p;
    int hit = r.n < r.s->a && bits(held) == 3 && pcs(held) == pcs(chord_keys(c[r.n]));
    if (r.done_t)
        return;
    if (!r.s->b) {
        if (hit) {
            good(chord_name(c[r.n]));
            r.slip = 0;
            if (++r.n >= r.s->a)
                step_done();
        } else if (bits(held) == 3 && !r.slip) {
            oops("Close. Check the lights");
        }
        return;
    }
    if (hit && !r.slip && eng_pos() >= r.n * 4096 - 1024) {   /* a beat early is on time */
        good(chord_name(c[r.n]));
        r.slip = 1;                      /* this bar's is in */
    }
    if (eng_pos() >= (r.n + 1) * 4096 - 1024) {
        if (!r.slip)
            oops("Next chord!");
        r.slip = 0;
        if (++r.n >= r.s->a)
            step_done();
    }
}

static void toggle(uint32_t i)           /* white key i: a step of the row on or off */
{
    const step_t *s = r.s;
    if (s->type == S_EDIT && s->a == 1) {
        static const int8_t B[3] = {0, 7, 12};
        sv.trk.bass[i] = sv.trk.bass[i] == B[r.sel] ? -1 : B[r.sel];
        dirty();
        return;
    }
    if (s->type == S_EDIT) {
        sv.trk.drum[r.sel] ^= (uint16_t)(1u << i);
        dirty();
        return;
    }
    if (s->b) {                          /* copy the bass: the step is yours, the note comes with it */
        const int8_t *w = s->p;
        int on = work.bass[i] >= 0;
        work.bass[i] = on ? -1 : w[i] >= 0 ? w[i] : 0;
        if (on == (w[i] >= 0))
            oops(on ? "Keep that one" : "Not that step");
        else
            good(0);
        if (bass_mask(work.bass) == bass_mask(w)) {
            feedback("That's the bass!", GOOD_C);
            step_done();
        }
        return;
    }
    work.drum[r.sel] ^= (uint16_t)(1u << i);
    if (s->p) {
        const uint16_t *want = s->p;
        uint32_t d, same = 1;
        if ((work.drum[r.sel] ^ want[r.sel]) >> i & 1u)
            oops("Not that step");
        else
            good(0);
        for (d = 0; d < NDRUM; d++)
            same &= work.drum[d] == want[d];
        if (same) {
            feedback("That's the beat!", GOOD_C);
            step_done();
        } else if (work.drum[r.sel] == want[r.sel]) {
            feedback("Row done. Turn KNOB1", GOOD_C);
        }
    }
}

static void ear_key(uint32_t k)
{
    if (r.wait || demo.t)
        return;
    if (half_of(k) == r.answer) {
        good(praise());
        r.slip = 0;
        r.n++;
    } else {
        oops("Listen once more");
    }
    r.wait = 1;
    r.wait_t = ui.now + 900u;
    if (r.n >= r.s->a)
        step_done();
}

static int midi_play;                    /* the note a MIDI keyboard really played, while key_down runs; else 0 */
static void key_down(uint32_t k, uint32_t vel)
{
    int note = (int)(KEY0 + k), w = white_at(k);
    const step_t *s = r.s;
    uint32_t pc = (uint32_t)note % 12u;
    r.acted = ui.now;
    ui.hue = (int)pc;
    if (step_row() >= 0) {               /* the white keys are steps now */
        if (w >= 0 && !r.done_t)
            toggle((uint32_t)w);
        return;
    }
    if (ui.scr == SC_STEP && s->type == S_MIX) {     /* a quarter of the white keys mutes each layer */
        if (w >= 0) {
            r.sel ^= 1 << (w / 4);
            faders();
        }
        return;
    }
    if (ui.scr == SC_STEP && s->type == S_TAP) {
        if (!r.done_t)
            tap_hit(k);
        return;
    }
    if (ui.scr == SC_STEP && s->type == S_EAR) {
        if (!r.done_t)
            ear_key(k);
        return;
    }
    if (ui.scr == SC_STEP && (s->type == S_ECHO || s->type == S_KNOB) && demo.t)
        demo_stop();
    eng_note(CH_PLAYER, midi_play ? midi_play : note, 0.18f + 0.82f * (float)vel / 127.0f);
    if (ui.scr != SC_STEP || r.done_t)
        return;
    switch (s->type) {
    case S_FREE:
        good(0);
        if (++r.n >= s->a)
            step_done();
        break;
    case S_ZONE:
        if ((s->b ? RIGHT : LEFT) >> k & 1u) {
            good(praise());
            if (++r.n >= s->a)
                step_done();
        } else {
            oops(s->b ? "Further right" : "Further left");
        }
        break;
    case S_KEY:
        if (pc == ((const uint8_t *)s->p)[r.n]) {
            good(praise());
            r.slip = 0;
            if (++r.n >= s->a)
                step_done();
        } else {
            static char t[16];
            uint32_t i;
            const char *a = "That was ";
            for (i = 0; a[i]; i++)
                t[i] = a[i];
            t[i++] = NOTE[pc][0];
            if (NOTE[pc][1])
                t[i++] = NOTE[pc][1];
            t[i] = 0;
            oops(t);
        }
        break;
    case S_SEQ: seq_key(k); break;
    case S_DUO: duo_key(midi_play ? midi_play : note); break;
    case S_JAM:
        if (eng_pos() < 0)
            break;
        if (s->b && (eng_pos() >> 13 & 1)) {
            oops("Rest...");
            break;
        }
        r.n++;
        if (safe_pc(pc))
            r.sel++;
        else
            feedback("Spicy! Slide next door", SOFT_C);
        break;
    case S_ECHO:
        if (note == r.phrase[r.listen]) {
            good(0);
            r.slip = 0;
            if (++r.listen >= r.plen) {
                feedback(praise(), GOOD_C);
                r.wait = 1;
                r.wait_t = ui.now + 900u;
                r.listen = 0;
                if (++r.n >= s->a)
                    step_done();
            }
        } else if (!r.wait) {
            oops("Follow the light");    /* it goes on from here: no starting over (REC plays it again) */
        }
        break;
    case S_EDIT:
        if (s->a == 3) {                 /* kept on the nearest step, written once that step has passed */
            int32_t p = eng_pos() + 128;
            pend_flush();
            r.pend = note;
            dirty();
            r.pend_step = p < 0 ? 0 : p >> 8;
        }
        break;
    default: break;
    }
}
static void key_up(uint32_t k) { eng_note(CH_PLAYER, (int)(KEY0 + k), 0.0f); }

static int edit_full(void)               /* the layer has something in it */
{
    uint32_t i, m = 0;
    if (r.s->a == 0)
        return bits(sv.trk.drum[0]) + bits(sv.trk.drum[1]) + bits(sv.trk.drum[2]) + bits(sv.trk.drum[3]) >= 3;
    if (r.s->a == 1)
        return step_row() != 0;
    for (i = 0; i < LOOP_STEPS; i++)
        m += sv.trk.mel[i] != 0;
    return r.s->a == 2 || m >= 3u;
}

static void help(int on)                 /* the controls, over any screen; a step starts again after it */
{
    if (on) {
        keep();
        ui.back = ui.scr;
        demo_stop();
        eng_stop();
        eng_quiet();
        ui.scr = SC_HELP;
        if (ann_on())
            ann_say("Controls", 0, ANN_NOW);
    } else {
        ui.scr = (uint8_t)ui.back;
        ui.dirty_b = 0;
        if (ui.scr == SC_STEP)
            step_enter(r.step);
    }
}
static void link_close(void);           /* the Connect screen: below */
static void link_play(void);
static void link_look(void);
static int bt_up(void);
static int ears_busy(void);
static void link_turn(int e, int32_t d);
static void leave(void)                  /* HOME: back to the list this came from; there, the next tab */
{
    bank();
    keep();
    if (ui.scr == SC_LINK)
        link_close();
    else if (ui.scr == SC_HELP)
        help(0);
    else if (ui.scr == SC_MAP)
        go_book(ui.at[0]);
    else if (ui.scr == SC_BOOK && ui.sel < MIX0)
        go_book(ui.at[1]);
    else if (ui.scr != SC_BOOK && ui.sel >= SONG0)
        go_book(ui.sel);
    else
        go_map();
}
static void jump(int d)                  /* OCT in a lesson: a part back, or on */
{
    bank();
    keep();
    if (r.step + d >= r.l->n) {
        leave();
        return;
    }
    r.skip |= d > 0;
    step_enter(r.step + d < 0 ? 0 : r.step + d);
}
static void press_play(void)
{
    if (ui.scr == SC_LINK) {
        link_play();
        return;
    }
    if (ui.scr == SC_HELP) {
        help(0);
        return;
    }
    if (ui.scr == SC_MAP || ui.scr == SC_BOOK) {
        lesson_start(ui.sel);
    } else if (ui.scr == SC_RESULT) {
        if (ui.sel >= SONG0 && book_line((int)ui.sel) + 1 < book_n())
            lesson_start(book_id(book_line((int)ui.sel) + 1));
        else if (ui.sel < SONG0 && play_ok(ui.sel + 1))
            lesson_start(ui.sel + 1);
        else if (ui.sel >= SONG0)
            go_book(book_first());
        else
            go_map();
    } else if (r.s->type == S_MIX && !r.done_t) {
        if (r.kv[0] >= 20 && r.kv[1] >= 20 && r.kv[2] >= 20 && r.kv[3] >= 20 && !r.sel) {
            good("That's a mix");
            step_done();
        } else {
            say(r.sel ? "Something is still muted" : "Bring in all four first");
        }
    } else if (r.s->type == S_SAY || r.done_t) {
        next_step();
    } else if (r.s->type == S_GRID && !r.s->p) {
        if (bits(work.drum[0]) + bits(work.drum[1]) + bits(work.drum[2]) + bits(work.drum[3]) >= r.s->a) {
            uint32_t j;
            if (!(sv.trk.drum[0] | sv.trk.drum[1] | sv.trk.drum[2] | sv.trk.drum[3]))
                for (j = 0; j < NDRUM; j++)          /* your first beat opens your track */
                    sv.trk.drum[j] = work.drum[j];
            next_step();
        } else {
            say("A few more hits first");
        }
    } else if (r.s->type == S_EDIT) {
        if (edit_full())
            next_step();
        else
            say("Add a little more first");
    }
}
static void press_rec(void)
{
    uint32_t i;
    if (ui.scr == SC_LINK) {
        if (bt_up() && ears_busy())
            say("Disconnect them first");
        else
            link_look();
        return;
    }
    if (ui.scr == SC_HELP) {
        help(0);
        return;
    }
    if (ui.scr == SC_RESULT) {
        lesson_start(ui.sel);
        return;
    }
    if (ui.scr == SC_BOOK) {             /* hear it from the list; again: stop */
        int on = demo.t || eng_running();
        demo_stop();
        eng_stop();
        eng_quiet();
        if (!on && ui.sel < MIX0) {
            demo_start(&song((int)ui.sel)->tune);
        } else if (!on) {
            lesson_make(ui.sel);
            eng_patch[CH_MEL] = PATCH[tune_sound()];
            eng_start(&mix_loop, L_DRUM | L_BASS | L_CHORD | L_MEL, 0);
        }
        return;
    }
    if (ui.scr != SC_STEP || r.done_t)
        return;
    r.acted = ui.now;
    if (r.s->type == S_EDIT && r.s->a == 3) {
        if (!r.wipe_t || ui.now - r.wipe_t > 1800u) {
            r.wipe_t = ui.now ? ui.now : 1u;
            say("REC again to wipe it");
            return;
        }
        for (i = 0; i < LOOP_STEPS; i++)
            sv.trk.mel[i] = 0;
        r.pend = 0;
        r.wipe_t = 0;
        dirty();
        say("Melody wiped");
    } else if (r.s->type == S_EAR) {
        demo_start(&dyn);
    } else if (r.s->type == S_ECHO) {
        r.wait = 0;
        echo_ask(0);
    } else if (r.s->type == S_KNOB) {
        demo_start(&T_LONE);
    } else if (r.s->type == S_SEQ && !r.s->b) {
        demo_start(r.s->p);
    } else if (r.s->demo) {
        demo_start(r.s->demo);
    } else if (r.s->type == S_TAP || r.s->type == S_SEQ || r.s->type == S_DUO || (r.s->type == S_CHORD && r.s->b)) {
        step_enter(r.step);              /* in time: from the top */
    }
}

static void preset(int32_t d)            /* the PRESETS knob: another sound, for the player and for the tune */
{
    int up = d > 0 ? 1 : NPATCH - 1;
    if (ui.scr == SC_MAP || (ui.scr == SC_STEP && r.s->type == S_EDIT)) {
        sv.sound = (uint8_t)((sv.sound + up) % NPATCH);
        eng_patch[CH_PLAYER] = PATCH[sv.sound];
        dirty();
        if (ui.scr == SC_STEP)
            eng_patch[CH_MEL] = PATCH[sv.sound];
        say(PATCH_NAME[sv.sound]);
        return;
    }
    if (ui.scr == SC_STEP && r.s->type == S_KNOB)
        return;                          /* (here the player builds the sound) */
    ui.snd = (tune_sound() + up) % NPATCH;
    ui.snd_id = ui.sel;
    sound_apply();
    name_say(ui.snd, ui.sel >= SONG0 && ui.snd != own_sound(ui.sel) ? "  SAVE keeps it" : "");
}
static void turn(int e, int32_t d)
{
    const step_t *s = r.s;
    int k = e - EN_K1;
    if (ui.scr == SC_LINK)
        link_turn(e, d);
    if (ui.scr == SC_LINK || ui.scr == SC_HELP)
        return;
    if (ui.scr == SC_STEP && (e == EN_SELECT || (e == EN_PRESET && s->vis == V_SHAPES)))
        k = 0;                           /* SELECT picks what KNOB1 picks */
    else if (e == EN_PRESET) {
        preset(d);
        return;
    }
    if (ui.scr == SC_MAP) {
        int32_t was = ui.sel;
        ui.sel = clamp(ui.sel + (d > 0 ? 1 : -1), 0, (int32_t)NLESSON - 1);
        if (was != ui.sel && ann_on())
            ann_say(LESSONS[ui.sel].name, 0, ANN_NOW);
        return;
    }
    if (ui.scr == SC_BOOK) {
        int id = book_id(clamp(book_line((int)ui.sel) + (d > 0 ? 1 : -1), 0, book_n() - 1));
        if (id != ui.sel)
            go_book(id);
        return;
    }
    if (ui.scr != SC_STEP)
        return;
    r.acted = ui.now;
    if (is_song() && k == 3) {           /* the notes fall, or stand on a staff */
        sv.bt ^= SV_STAFF;
        dirty();
        ui.dirty_b = 0;
        say(sv.bt & SV_STAFF ? "Real notes" : "Falling notes");
        return;
    }
    if ((in_song() || in_duo()) && r.done_t && !pr.on)
        return;                          /* (just finished: its stars are on their way) */
    if (in_duo() && k == 2) {
        ui.one = d < 0;
        r.lgot = 0;
        ui.dirty_b = 0;
        say(ui.one ? "Left hand: one note" : "Left hand: whole chords");
    } else if (in_duo() && k == 1) {
        say("The whole song here");
    } else if ((in_song() || in_duo()) && k == 0) {
        int own = r.l->s[r.step].a;      /* 60 or 100 */
        char t[16] = "Speed ";
        if (s->b != 1u) {
            say("It waits for you here");
            return;
        }
        pr.speed = clamp((pr.speed ? pr.speed : own) + (d > 0 ? 5 : -5), 40, 120);
        put_int(t + 6, pr.speed);
        for (k = 6; t[k]; k++)
            ;
        t[k] = '%';
        t[k + 1] = 0;
        if (pr.speed == own)
            pr.speed = 0;
        step_enter(r.step);
        say(t);
    } else if (in_song() && k == 1) {
        char t[24] = "Part ";
        int was = pr.part;
        pr.part = parts() < 2 ? 0 : clamp(pr.part + (d > 0 ? 1 : -1), 0, parts());
        if (pr.part != was)
            step_enter(r.step);
        put_int(t + 5, pr.part);
        for (k = 5; t[k]; k++)
            ;
        t[k++] = ' ';
        t[k++] = 'o';
        t[k++] = 'f';
        t[k++] = ' ';
        put_int(t + k, parts());
        say(pr.part ? t : "The whole song");
    } else if (s->type == S_MIX && e >= EN_K1) {
        r.kv[k] = clamp(r.kv[k] + 4 * d, 0, 100);
        faders();
    } else if (s->type == S_KNOB && e >= EN_K1 && k < s->a) {
        r.kv[k] = clamp(r.kv[k] + 2 * d, 0, 100);
        knob_patch(&eng_patch[CH_PLAYER], 0);
    } else if (s->vis == V_SHAPES && k == 0) {
        r.sel = (r.sel + (d > 0 ? 1 : NPATCH - 1)) % NPATCH;
        eng_patch[CH_PLAYER] = eng_patch[CH_GUIDE] = PATCH[r.sel];
    } else if (s->type == S_GRID && k == 0) {
        r.sel = s->b ? 0 : clamp(r.sel + (d > 0 ? 1 : -1), 0, s->p && !((const uint16_t *)s->p)[3] ? 2 : 3);
    } else if (s->type == S_EDIT) {
        if (k == 2 && s->a != 2) {
            char t[16] = "Speed ";
            dirty();
            sv.trk.bpm = (uint8_t)clamp(sv.trk.bpm + 2 * d, 60, 180);
            put_int(t + 6, sv.trk.bpm);
            say(t);
        } else if (s->a == 0 && k == 0) {
            r.sel = clamp(r.sel + (d > 0 ? 1 : -1), 0, 3);
        } else if (s->a == 1 && k == 0) {
            r.sel = clamp(r.sel + (d > 0 ? 1 : -1), 0, 2);
        } else if (s->a == 2 && e >= EN_K1) {
            dirty();
            sv.trk.chord[k] = (uint8_t)((sv.trk.chord[k] % 6u + (d > 0 ? 1u : 5u)) % 6u);   /* C..Am: B dim left out */
        } else if (s->a == 3 && k == 3) {
            dirty();
            sv.sound = (uint8_t)((sv.sound + (d > 0 ? 1 : NPATCH - 1)) % NPATCH);
            eng_patch[CH_PLAYER] = eng_patch[CH_MEL] = PATCH[sv.sound];
            say(PATCH_NAME[sv.sound]);
        }
    }
}

#ifdef PLAT_HOST
static int bot;                          /* the tests' player: 1 plays right, 2 makes a mistake on every other target */
static uint32_t bot_keys(void);
#endif

/* ------------------------------------------------------- a keyboard over MIDI --- */
/* From the MIDI IN jack, a computer, or a keyboard on the USB port (the help turns that on). The audio interrupt reads
 * the port into mq; here each note becomes one of the FM-1's keys, so every lesson works as it does on the panel. */
#define MQN 64u
static volatile uint32_t mq[MQN], mq_w, mq_r;
static volatile uint8_t mq_lost;         /* it was full: a release may be among the lost */
static uint8_t midi_k[128];              /* note n held: the key it stands for, + 1 */
static int white_of(int n) { static const int8_t W[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6}; return W[n % 12] < 0 ? -1 : n / 12 * 7 + W[n % 12]; }
static int midi_key(int n)               /* the key note n plays now, or -1 */
{
    const step_t *s = r.s;
    if (ui.scr == SC_STEP && !r.done_t) {
        if (step_row() >= 0 || s->type == S_MIX) {   /* steps, faders: white keys from C3 up */
            int w = white_of(n) - white_of(48);
            return white_of(n) >= 0 && w >= 0 && w < 16 ? WHITE_K[w] : -1;
        }
        if (s->type == S_TAP || s->type == S_EAR)    /* left and right of middle C */
            return n < 60 ? 2 : 20;
        if (s->type == S_ZONE && (n < KEY0 || n >= KEY0 + (int)NKEYS))
            return n < KEY0 ? 0 : (int)NKEYS - 1;
        if (s->type == S_SEQ || (s->type == S_ECHO && !demo.t)) {
            int want = s->type == S_ECHO ? r.phrase[r.listen] : r.n < ((const tune_t *)s->p)->n ? seq_note()->note : 0;
            if (want && want % 12 == n % 12)         /* the right note counts in any octave */
                return want - KEY0;
        }
    }
    while (n < KEY0)
        n += 12;
    while (n >= KEY0 + (int)NKEYS)
        n -= 12;
    return n - KEY0;
}
static uint32_t midi_mask(void)
{
    uint32_t i, m = 0;
    for (i = 0; i < 128u; i++)
        if (midi_k[i])
            m |= 1u << (midi_k[i] - 1u);
    return m;
}
static uint32_t midi_sum(void)           /* changes with the notes held */
{
    uint32_t i, m = 0;
    for (i = 0; i < 128u; i++)
        if (midi_k[i])
            m += (i + 1u) * 2654435761u >> 7;
    return m;
}
static void midi_off(int n)
{
    if (!midi_k[n])
        return;
    midi_k[n] = 0;
    eng_note(CH_PLAYER, n, 0.0f);
    ui.keys &= midi_mask() | touch_keys();
}
static void midi_release(void)
{
    int n;
    for (n = 0; n < 128; n++)
        midi_off(n);
}
static uint32_t out_keys, out_t[NKEYS];  /* the FM-1's keys held, as sent, and when */
static void midi_out(uint32_t keys)      /* they play a computer too, by Bluetooth or cable (not a keyboard on the USB port) */
{
    uint32_t k, d = keys ^ out_keys, to = TO_BLE | (plat_usb_host_state() == USBH_OFF ? TO_USB : 0u);
    for (k = 0; d && k < NKEYS; k++)
        if (d >> k & 1u) {
            uint32_t v = touch_vel(k) ? touch_vel(k) : 100u;
            out_t[k] = ui.now | 1u;
            plat_midi_send((keys >> k & 1u ? 0x9009u | v << 24 : 0x8008u) | (KEY0 + k) << 16, to);
        }
    out_keys = keys;
}
static int midi_run(void)                /* 1: a key went down or up */
{
    int any = 0, n, k;
    if (plat_usb_lost())
        midi_release();
    switch (plat_usb_host_msg()) {
    case USBH_MSG_MIDI: say("Keyboard connected"); break;
    case USBH_MSG_LOST: say("Keyboard unplugged"); break;
    case USBH_MSG_NOMIDI: case USBH_MSG_LOW: say("Not a MIDI keyboard"); break;
    default: break;
    }
    for (; mq_r != mq_w; mq_r++) {
        uint32_t p = mq[mq_r % MQN], st = p >> 8 & 0xF0u, v = p >> 24 & 127u;
        n = (int)(p >> 16 & 127u);
        if (st == 0x90u && v && n >= KEY0 && n < KEY0 + (int)NKEYS && (out_keys >> (n - KEY0) & 1u || (out_t[n - KEY0] && ui.now - out_t[n - KEY0] < 300u)))
            continue;                    /* our own key, sent back by the computer: heard and counted already */
        any = 1;
        if (st == 0xB0u) {               /* all notes off */
            midi_release();
        } else if (st == 0x80u || !v) {
            midi_off(n);
        } else if ((k = midi_key(n)) >= 0) {
            midi_off(n);
            midi_k[n] = (uint8_t)(k + 1);
            midi_play = n;
            key_down((uint32_t)k, v);
            midi_play = 0;
            ui.keys |= 1u << k;          /* (heard already: not again below) */
            grow();
        }
    }
    if (mq_lost) {
        mq_lost = 0;
        midi_release();
    }
    return any;
}

/* ------------------------------------------------------------ the Connect screen --- */
/* GLO, twice: a keyboard on the USB port, Bluetooth, the headphones it finds. SELECT moves, PLAY switches. Bluetooth is
 * off until asked for; the platform leaves it off for one start after a crash with it on, so ask bt_up, not sv.bt. */
static struct { int sel, beat, ears, pc, next; uint32_t t; } lk;     /* next: to do once the link before is let go */
enum { NEXT_LOOK = 1, NEXT_KNOWN = 2, NEXT_FOUND = 32 };
enum { LK_USB, LK_BT, LK_DEV };          /* its lines; from LK_DEV on, the headphones */
int hue_bt_on(void) { return sv.bt & BT_ON; }
static int bt_up(void) { return plat_ble_state() != BLE_OFF; }
static uint32_t lag_set(void) { return sv.lag ? sv.lag * 10u : 200u; }
static int ears_busy(void)               /* connecting or playing: the first of the known ones */
{
    int st = plat_bta_state();
    return st == PLAT_BTA_PAGING || st == PLAT_BTA_LINKED || st == PLAT_BTA_SETUP || st == PLAT_BTA_STREAMING;
}
static int ears_link(void) { return ears_busy() || plat_bta_state() == PLAT_BTA_REFUSED; }   /* (refused: still linked) */
static void ears_do(int next)
{
    lk.next = 0;
    if (next >= NEXT_FOUND)
        plat_bta_pick(next - NEXT_FOUND);
    else if (next >= NEXT_KNOWN)
        plat_bta_reconnect(next - NEXT_KNOWN);
    else
        plat_bta_scan(1);
}
static void ears_next(int next)          /* a link cut without a word leaves headphones deaf for 20 s: let go, then go on */
{
    if (!ears_link()) {
        ears_do(next);
        return;
    }
    plat_bta_hangup();
    lk.next = next;
    lk.t = ui.now;
}
static int same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
static int lk_dev(int i, char name[18], int *known)      /* line i of the headphones: its number in its list, or -1 */
{
    char u[18];
    int j, k, n = 0;
    *known = 1;
    if (!bt_up() || i < 0)
        return -1;
    for (; plat_bta_known(n, name); n++)
        if (n == i)
            return n;
    *known = 0;
    for (i -= n, j = 0; plat_bta_found(j, name); j++) {
        for (k = 0; k < n && plat_bta_known(k, u) && !same(name, u); k++)
            ;
        if (k == n && !i--)
            return j;
    }
    return -1;
}
static int lk_lines(void)
{
    char t[18];
    int n = 0, known;
    while (n < 16 && lk_dev(n, t, &known) >= 0)
        n++;
    return LK_DEV + n;
}
static void link_look(void)              /* REC, and by itself when the screen opens */
{
    if (!bt_up())
        say("Bluetooth is off");
    else if (!ears_busy() && plat_bta_state() != PLAT_BTA_SCANNING) {
        plat_bta_on(1);
        ears_next(NEXT_LOOK);
    }
}
static void link_open(void)              /* from the help: what was under it stays there */
{
    ui.scr = SC_LINK;
    lk.sel = 0;
    if (bt_up())
        link_look();
    if (ann_on())
        ann_say("Connect", 0, ANN_NOW);
}
static void link_close(void)
{
    if (lk.beat) {
        eng_stop();
        lk.beat = 0;
    }
    help(0);
}
static void bt_set(int on)
{
#ifdef PLAT_WEB
    if (on) {
        say("Only on a real FM-1");
        return;
    }
#endif
    sv.bt = on ? sv.bt | BT_ON : sv.bt & SV_STAFF;
    dirty();
    if (on) {
        plat_ble_enable(1);
        link_look();
    } else {
        lk.next = 0;
        plat_bta_on(0);
        plat_ble_enable(0);
    }
}
static void link_play(void)
{
    char name[18];
    int known, i;
    if (lk.sel == LK_USB) {
        plat_usb_host(plat_usb_host_state() == USBH_OFF);
        return;
    }
    if (lk.sel == LK_BT) {
        bt_set(!bt_up());
        return;
    }
    if ((i = lk_dev(lk.sel - LK_DEV, name, &known)) < 0)
        return;
    dirty();
    lk.next = 0;
    if (known && !i && ears_busy()) {
        sv.bt &= (uint8_t)~BT_EARS;
        plat_bta_hangup();
        return;
    }
    sv.bt |= BT_EARS;
    ears_next(known ? NEXT_KNOWN + i : NEXT_FOUND + i);
    lk.sel = LK_DEV;                     /* (it becomes the first of the known ones) */
}
static void link_forget(void)            /* SEL */
{
    char name[18];
    int known, i = lk_dev(lk.sel - LK_DEV, name, &known);
    if (i < 0 || !known)
        return;
    lk.next = 0;
    if (!i) {
        plat_bta_hangup();
        sv.bt &= (uint8_t)~BT_EARS;
        dirty();
    }
    plat_bta_forget(i);
    say("Forgotten");
}
static void link_turn(int e, int32_t d)
{
    if (e == EN_SELECT)
        lk.sel = clamp(lk.sel + (d > 0 ? 1 : -1), 0, lk_lines() - 1);
    else if (e == EN_K1 && lk.ears) {
        sv.lag = (uint8_t)clamp((int32_t)lag_set() / 10 + d, 1, 50);
        dirty();
    }
}
static void link_run(void)               /* every frame, on every screen */
{
    int st = plat_bta_state(), ears = st == PLAT_BTA_STREAMING, pc = plat_ble_connected(), on, i, n;
    if (pc != lk.pc) {
        lk.pc = pc;
        say(pc ? "Computer connected" : "Computer disconnected");
        if (!pc)
            midi_release();              /* (it will not say so for the notes it held) */
    }
    if (ears != lk.ears) {
        lk.ears = ears;
        say(ears ? "Headphones connected" : "Headphones disconnected");
    }
    ui.lag = ears && plat_bta_out_device() ? lag_set() : 0u;
    eng_lag(ui.lag);
    if (lk.next && (!ears_link() || ui.now - lk.t > 1500u))
        ears_do(lk.next);
    if (ui.scr != SC_LINK && st == PLAT_BTA_SCANNING)
        plat_bta_scan(0);
    if (ui.scr == SC_LINK && lk.sel >= (n = lk_lines()))
        lk.sel = n - 1;
    on = ears && ui.scr == SC_LINK;      /* a beat to set KNOB1 by */
    if (on == lk.beat)
        return;
    lk.beat = on;
    if (on) {
        for (i = 0; i < NDRUM; i++)
            work.drum[i] = 0;
        work.drum[D_KICK] = BEAT4;
        work.bpm = 80;
        faders_off();
        eng_start(&work, L_DRUM, 0);
    } else if (ui.scr == SC_LINK) {
        eng_stop();
    }
}

/* all 0: from inside a drawing, so that a note sounds at once. A button is then only remembered and a knob left alone:
 * they change the screen, and the drawing under way would go on with half of each */
static void input(int all)
{
    int played;
    uint32_t keys, btn = plat_buttons(), hit, k;
    int32_t e, d;
    ui.now = plat_ms();
    touch_poll();
    keys = touch_keys();
#ifdef PLAT_HOST
    if (bot)
        keys = bot_keys();
#endif
    if (keys)
        ui.big = 0;
    midi_out(keys);
    played = midi_run();
    keys |= midi_mask();
    for (k = 0; k < NKEYS; k++) {
        uint32_t b = 1u << k;
        if ((keys & b) && !(ui.keys & b))
            key_down(k, touch_vel(k) ? touch_vel(k) : 100u);
        else if (!(keys & b) && (ui.keys & b))
            key_up(k);
    }
    if (ui.scr == SC_STEP && r.s->type == S_CHORD && (played || keys != ui.keys || r.s->b))
        chord_run(keys);
    ui.keys = keys;
    ui.hit |= btn & ~ui.btn;
    ui.btn = btn;
    if (!all)
        return;
    hit = ui.hit;
    ui.hit = 0;
    if (hit >> B_PLAY & 1u)
        press_play();
    else if (hit >> B_REC & 1u)
        press_rec();
    else if (hit >> B_HOME & 1u) {
        leave();
    } else if (ui.scr == SC_LINK) {
        if (hit >> B_SEL & 1u)
            link_forget();
        else if (hit)
            leave();
    } else if (ui.scr == SC_HELP) {
        if (hit >> B_GLO & 1u)
            link_open();
        else if (hit)
            help(0);
    } else if (ui.scr != SC_STEP && (hit & (1u << B_SEQ | 1u << B_ARP))) {
        go_book(ui.at[hit >> B_SEQ & 1u ? 0 : 1]);
    } else if (ui.scr != SC_MAP && ui.sel >= SONG0 && hit >> B_SEL & 1u) {
        ui.snd = own_sound(ui.sel);
        sound_apply();
        name_say(ui.snd, ", its own sound");
    } else if (ui.scr != SC_MAP && ui.sel >= SONG0 && hit >> B_SAVE & 1u) {
        if (sv.fav[ui.sel - SONG0] != tune_sound() + 1) {
            sv.fav[ui.sel - SONG0] = (uint8_t)(tune_sound() + 1);
            save();
        }
        name_say(tune_sound(), " is its sound now");
    } else if (ui.scr == SC_STEP && (hit & (1u << B_OCTDN | 1u << B_OCTUP))) {
        jump(hit >> B_OCTUP & 1u ? 1 : -1);
    } else if (ui.scr == SC_BOOK && (hit & (1u << B_OCTDN | 1u << B_OCTUP))) {
        go_book(book_id(clamp(book_line((int)ui.sel) + (hit >> B_OCTUP & 1u ? 5 : -5), 0, book_n() - 1)));
    } else if (ui.scr == SC_MAP && (hit & (1u << B_OCTDN | 1u << B_OCTUP))) {
        d = hit >> B_OCTUP & 1u ? 1 : -1;            /* a world at a time */
        ui.sel = clamp((ui.sel / 4 + d) * 4, 0, (int32_t)NLESSON - 4);
    } else if (hit & ~(1u << B_OCTDN | 1u << B_OCTUP)) {
        help(1);                         /* a button with no job here answers with what the others do */
    }
    for (e = 0; e < NE; e++)
        if ((d = plat_enc((int)e)) != 0)
            turn((int)e, d);
}

#ifdef PLAT_HOST
static uint32_t mid_b;                   /* the tests: a button to press while a screen is being drawn, */
static int mid_n;                        /* at its n-th strip */
static uint32_t mk_s, mk_home, mk_calm;          /* the tests' monkey (monkey SEED MS): anything at any moment, mid-drawing too */
static uint32_t mk(uint32_t n) { mk_s ^= mk_s << 13; mk_s ^= mk_s >> 17; mk_s ^= mk_s << 5; return mk_s % n; }
static void monkey_poke(uint32_t odds)
{
    static int32_t blk[2 * APP_BLOCK];
    if (!mk_s)
        return;
    if (!mk(held_btn ? odds : odds * mk_calm)) {
        uint32_t b = mk(14);
        held_btn = held_btn && mk(4) ? 0u : ((b == B_HOME || b == B_GLO || mk_calm > 1u) && mk(mk_home)) ? 1u << B_PLAY : 1u << b | (mk(5) ? 0u : 1u << mk(14));
    }
    if (!mk(odds))
        held_keys = mk(3) ? held_keys ^ 1u << mk(27) : mk(4) ? 0u : (mk_s ^ mk_s >> 9) & 0x07FFFFFFu;
    if (!mk(odds * 2u))
        enc_acc[mk(NE)] += (int32_t)mk(9) - 4;
    if (!mk(odds)) {                     /* notes in, whole bursts at times: the queue overflows */
        uint32_t i, c = mk(6) ? 1u : 100u;
        static const uint8_t ST[4] = {0x90, 0x90, 0x80, 0xB0};
        for (i = 0; i < c && mq_w - mq_r < MQN; i++, mq_w++)
            mq[mq_w % MQN] = (uint32_t)ST[mk(4)] << 8 | mk(128) << 16 | mk(128) << 24;
    }
    if (!mk(odds * 4u)) {                /* songs over the cable: whole, damaged, out of order, for any place */
        uint8_t f[160] = {0x7D, 0x48, 0x55, (uint8_t)(mk(5) ? 5u : 1u + mk(8)), (uint8_t)mk(mk(9) ? 8 : 128)};
        uint32_t i, n = 7, sum = 0, len = US_HEAD + 2u * (30u + 8u);
        if (!mk(3)) {
            for (i = 0; i < len; i++)
                us_in[i] = 0;
            us_in[0] = (uint8_t)(40u + mk(80)), us_in[2] = 8, us_in[4] = 1, us_in[5] = (uint8_t)mk(NPATCH), us_in[6] = 30, us_in[8] = 8, us_in[9] = 'A';
            for (i = 0; i < 38u; i++)
                us_in[US_HEAD + 2u * i] = (uint8_t)(i < 30u ? (mk(6) ? 53u + mk(27) : 0u) : mk(25)), us_in[US_HEAD + 2u * i + 1u] = (uint8_t)(1u + mk(8));
            if (!mk(3))
                us_in[mk(len)] = (uint8_t)mk(128);
            us_len = us_have = len;
        }
        for (i = 0; i < us_have; i++)
            sum = (sum * 3u + us_in[i]) & 0x3FFFu;
        f[5] = (uint8_t)(sum & 127u), f[6] = (uint8_t)(sum >> 7);
        if (!mk(4))
            for (n = 1u + mk(sizeof f), i = 4; i < n; i++)
                f[i] = (uint8_t)mk(128);
        (void)app_sysex(f, n);
    }
    if (!mk(8))                          /* the audio interrupt, between any two lines */
        app_render(blk, APP_BLOCK, mk(4097));
}
#endif
static void input_in_draw(void)          /* draw.c calls it after each strip it sends */
{
#ifdef PLAT_HOST
    int scr = ui.scr, sel = (int)ui.sel, step = r.step;
    monkey_poke(60);
    if (mid_n && !--mid_n)
        held_btn |= mid_b;
#endif
    input(0);
#ifdef PLAT_HOST
    if (scr != ui.scr || sel != ui.sel || step != r.step) {
        printf("FAIL the screen changed while it was drawn (screen %d, buttons %x)\n", scr, held_btn);
        exit(1);
    }
#endif
}

static void step_run(void)               /* what happens by itself */
{
    const step_t *s = r.s;
    demo_run();
    if (r.done_t) {
        if (ui.now - r.done_t > 1300u) {
            if (in_song() && pr.part)
                step_enter(r.step);      /* (the part again, until OCT+ or PLAY) */
            else
                next_step();
        }
        return;
    }
    if (r.wait && (int32_t)(ui.now - r.wait_t) >= 0) {
        r.wait = 0;
        if (s->type == S_EAR)
            ear_ask();
        else
            echo_ask(1);
    }
    if (s->type == S_TAP)
        tap_run();
    else if (s->type == S_SEQ)
        seq_run();
    else if (s->type == S_DUO)
        duo_run();
    else if (s->type == S_JAM && eng_pos() >= (int32_t)s->a * 4096) {
        int want = s->b ? s->a / 2 : s->a;           /* a note for each bar played is a solo; more is welcome, not scored */
        r.good += r.sel < want ? r.sel : want;
        r.miss += r.sel < want ? want - r.sel : 0;
        step_done();
    } else if (s->type == S_KNOB) {
        const knob_t *k = s->p;
        int i, in = 1;
        for (i = 0; i < s->a; i++)
            in &= knob_in(&k[i], r.kv[i]);
        if (!in)
            r.in_t = 0;
        else if (!r.in_t)
            r.in_t = ui.now;
        else if (ui.now - r.in_t > 700u) {
            good("That's the sound");
            step_done();
        }
        if (!ui.keys && !demo.t) {       /* a note by itself, so a turn is heard */
            uint32_t t = ui.now - r.note_t;
            if (t > 1500u) {
                eng_note(CH_PLAYER, C4, 0.8f);
                ui.hue = 0;
                r.note_t = ui.now;
            } else if (t > 1000u && t < 1100u) {
                eng_note(CH_PLAYER, C4, 0.0f);
            }
        }
    }
    if (r.pend && eng_pos() >= (r.pend_step + 1) * 256) {
        sv.trk.mel[r.pend_step % (int)LOOP_STEPS] = (uint8_t)r.pend;
        r.pend = 0;
    }
}

static void result_run(void)             /* the stars ring in, one after another */
{
    static const uint8_t RING[3] = {72, 76, 79};
    if (r.n < ui.stars && ui.now - ui.t0 > 500u + 420u * (uint32_t)r.n) {
        eng_note(CH_GUIDE, RING[r.n], 0.9f);
        ui.hue = RING[r.n] % 12;
        r.n++;
    }
}

/* ---------------------------------------------------------------- pictures --- */
static uint16_t note_c(void) { return HUE[ui.hue]; }

static void pic_ladder(int fade_unsafe, int want)   /* C to C as stairs; want: the note asked for, 0..11, or -1 */
{
    static const uint8_t S[8] = {0, 2, 4, 5, 7, 9, 11, 0};
    int i, at = -1;
    uint32_t played = ui.keys;
    int code = demo_code();
    for (i = 0; i < 8; i++) {
        float x = 22.0f + 28.0f * (float)i, y = 124.0f - 9.5f * (float)i;
        int on = (code && code < 100 && code % 12 == S[i] && (code >= 72) == (i == 7)) || (played & pc_keys(S[i]) && i < 7);
        uint16_t c = HUE[S[i]];
        if (fade_unsafe && !safe_pc(S[i]))
            c = mixc(INK, c, 4u);
        cv_rect((int32_t)x - 13, (int32_t)y + 12, 26, 144 - (int32_t)y - 12, mixc(INK, c, 3u));
        if (on)
            at = i;
        disc(x, y, on ? 13.0f : 11.0f, on ? mixc(c, C_WHITE, 5u) : c);
        text_mid((int32_t)x, (int32_t)y - 8, &FONT_B, NOTE[S[i]], INK);
    }
    if (want >= 0) {
        glow(60.0f, 56.0f, 34.0f, HUE[want]);
        disc(60.0f, 56.0f, 25.0f, HUE[want]);
        text_mid(60, 44, &FONT_M, NOTE[want], INK);
    } else if (at >= 0) {
        hum(22.0f + 28.0f * (float)at, 88.0f - 9.5f * (float)at + 8.0f, 13.0f, HUE[S[at]], eng_level, 1, ui.now);
    }
}

static void pic_pairs(int show_c)        /* an octave and a half of keys, the black ones in their twos and threes */
{
    int i;
    static const uint8_t PC[11] = {0, 2, 4, 5, 7, 9, 11, 0, 2, 4, 5};
    static const uint8_t B[8] = {0, 1, 3, 4, 5, 7, 8, 10};
    for (i = 0; i < 11; i++) {
        int c = show_c && PC[i] == 0;
        pill(6 + i * 21, 66, 18, 60, c ? HUE[0] : EDGE);
        if (c)
            text_mid(15 + i * 21, 100, &FONT_B, "C", INK);
    }
    for (i = 0; i < 7; i++) {
        int two = B[i] == 0 || B[i] == 1 || B[i] >= 7;
        pill(18 + B[i] * 21, 34, 16, 44, two ? TEXT : MUTED);
    }
    text_mid(45, 19, &FONT_XS, "pair", TEXT);
    text_mid(110, 19, &FONT_XS, "three", MUTED);
    text_mid(192, 19, &FONT_XS, "pair", TEXT);
}

static void pic_wheel(uint32_t keys, int code, uint32_t want)   /* the 12 colours round a circle, the notes sounding joined up */
{
    uint32_t on = 0, ask = 0, k, i;
    float px[12], py[12];
    int last = -1, first = -1;
    for (k = 0; k < NKEYS; k++)
        if (keys >> k & 1u)
            on |= 1u << (KEY0 + k) % 12u;
    for (k = 0; k < NKEYS; k++)
        if (want >> k & 1u)
            ask |= 1u << (KEY0 + k) % 12u;
    if (code >= 100) {
        int d = code == 111 ? 0 : code - 100;
        on |= 1u << triad_note(d, 0) % 12 | 1u << (code == 111 ? 3 : triad_note(d, 1) % 12) | 1u << triad_note(d, 2) % 12;
    } else if (code) {
        on |= 1u << code % 12;
    }
    for (i = 0; i < 12u; i++) {
        px[i] = 120.0f + 50.0f * fm_sin_turns((float)i / 12.0f);
        py[i] = 82.0f - 50.0f * fm_sin_turns((float)i / 12.0f + 0.25f);
    }
    for (i = 0; i < 12u; i++)
        if (on >> i & 1u) {
            if (last >= 0)
                thick(px[last], py[last], px[i], py[i], 2.5f, mixc(HUE[last], C_WHITE, 6u));
            else
                first = (int)i;
            last = (int)i;
        }
    if (first >= 0 && last != first)
        thick(px[last], py[last], px[first], py[first], 2.5f, mixc(HUE[last], C_WHITE, 6u));
    for (i = 0; i < 12u; i++) {
        int lit = on >> i & 1u;
        if (lit)
            glow(px[i], py[i], 19.0f, HUE[i]);
        if (!lit && ask >> i & 1u)
            disc(px[i], py[i], 14.0f, HUE[i]);
        disc(px[i], py[i], lit || ask >> i & 1u ? 12.0f : 8.0f, lit ? HUE[i] : mixc(INK, HUE[i], ask >> i & 1u ? 4u : 7u));
        if (lit || ask >> i & 1u || NOTE[i][1] == 0)
            text_mid((int32_t)px[i], (int32_t)py[i] - 7, &FONT_XS, NOTE[i], lit ? INK : TEXT);
    }
}

static const char *const DRUM_NAME[NDRUM] = {"Kick", "Snare", "Hat", "Clap"};
/* drums have no note, so they have no colour: white to slate */
static const uint16_t DRUM_C[NDRUM] = {RGB(255, 255, 255), RGB(188, 194, 232), RGB(128, 136, 186), RGB(88, 95, 146)};
static void pic_ring(const loop_t *l, const uint16_t *want, int row, int bass)
{
    uint32_t s, d;
    int now = eng_running() && eng_pos() >= 0 ? eng_pos() >> 8 & 15 : -1;
    for (s = 0; s < 16u; s++) {
        float a = (float)s / 16.0f, sx = fm_sin_turns(a), sy = -fm_sin_turns(a + 0.25f);
        if ((int)s == now)
            thick(76.0f + sx * 14.0f, 82.0f + sy * 14.0f, 76.0f + sx * 58.0f, 82.0f + sy * 58.0f, 3.0f, EDGE);
        for (d = 0; d < NDRUM; d++) {
            float rr = 54.0f - 11.0f * (float)d, x = 76.0f + sx * rr, y = 82.0f + sy * rr, z = 5.0f - 0.7f * (float)d;
            uint16_t c = DRUM_C[bass ? 0 : d];
            int on = bass ? d == 0 && l->bass[s] >= 0 : l->drum[d] >> s & 1u;
            if (bass && d)
                break;
            if (!bass && row >= 0 && (int)d != row)
                c = mixc(INK, c, 9u);
            if (on && (int)s == now)
                glow(x, y, z + 7.0f, c);
            if (want && (want[d] >> s & 1u) && !on)
                disc(x, y, z + 1.0f, mixc(c, C_WHITE, 3u));
            disc(x, y, on ? z : want && want[d] >> s & 1u ? z - 1.2f : 2.0f, on ? c : want && want[d] >> s & 1u ? INK : EDGE);
        }
    }
    for (d = 0; d < NDRUM && !bass; d++) {
        int32_t y = 40 + (int32_t)d * 24;
        if ((int)d == row)
            pill(150, y - 3, 84, 22, RAISED);
        disc(162.0f, (float)y + 8.0f, 5.0f, DRUM_C[d]);
        cv_text(174, y, &FONT_B, DRUM_NAME[d], (int)d == row || row < 0 ? TEXT : MUTED);
    }
    if (bass) {
        static const char *const BN[3] = {"Root", "Fifth", "Octave"};
        for (d = 0; d < 3u; d++) {
            int32_t y = 46 + (int32_t)d * 26;
            if ((int)d == row)
                pill(150, y - 3, 84, 22, RAISED);
            cv_text(164, y, &FONT_B, BN[d], (int)d == row ? TEXT : MUTED);
        }
    }
}

static void pic_taps(void)
{
    const tap_t *t = r.s->p;
    float at = (float)pos_ms() / (float)ms_per_step();
    uint32_t l, i;
    int32_t left = -(eng_pos() >> 8);
    cv_rect(0, 122, 240, 3, EDGE);
    for (l = 0; l < t->lanes; l++) {
        float x = t->lanes > 1u ? 60.0f + 120.0f * (float)l : 120.0f;
        uint16_t c = DRUM_C[l];
        disc(x, 123.0f, 15.0f, RAISED);
        disc(x, 123.0f, 11.0f, INK);
        if (t->lanes > 1u)
            text_mid((int32_t)x, 22, &FONT_XS, l ? "Snare: right" : "Kick: left", c);
        for (i = 0; i < t->bars * 16u; i++) {
            float y = 123.0f - ((float)i - at) * 9.5f;
            uint8_t st = r.tap[l][i];
            if (!(t->hit[l] >> (i & 15u) & 1u) || y < 30.0f || y > 150.0f)
                continue;
            if (st >= 2u) {
                if (y < 142.0f)
                    glow(x, 123.0f, 14.0f + (y > 123.0f ? y - 123.0f : 0.0f), GOOD_C);
            } else {
                if (t == &TAP_LONG && (i & 15u) == 8u)
                    pill((int32_t)x - 4, (int32_t)y - 57 < 18 ? 18 : (int32_t)y - 57, 9, (int32_t)y - 57 < 18 ? (int32_t)y - 18 : 57, mixc(INK, c, 9u));
                disc(x, y, 10.0f, st ? mixc(INK, c, 6u) : c);
            }
        }
    }
    if (eng_pos() < 0) {
        char n[4];
        put_int(n, (left + 3) / 4);
        text_mid(t->lanes > 1u ? 120 : 60, 50, &FONT_L, n, TEXT);
    }
}

static int32_t seq_len(const tune_t *t)
{
    int32_t s = 0;
    int i;
    for (i = 0; i < t->n; i++)
        s += t->t[i].len * 2;
    return s;
}
/* the step on the line now: the learner's, or the guide's while it plays */
static float fall_at(const tune_t *t)
{
    float at = r.fall;
    if (r.s->type != S_SEQ && r.s->type != S_DUO)
        at = demo.t ? (float)0 : -6.0f;
    if (r.s->type != S_SEQ && r.s->type != S_DUO && demo.t && demo.i) {    /* the guide plays: the notes fall as it does */
        int j;
        float len = (float)t->t[demo.i - 1].len * 2.0f, ms = fm_maxf((float)(t->t[demo.i - 1].len * 30000u / t->bpm), 1.0f);
        for (j = 0; j < demo.i - 1; j++)
            at += (float)t->t[j].len * 2.0f;
        at += demo.tail ? len : len * (1.0f - fm_clampf((float)(int32_t)(demo.next - ui.now) / ms, 0.0f, 1.0f));
        at -= (float)(demo.tail ? (int32_t)(demo.next - ui.now) : (int32_t)ui.lag) * (float)t->bpm / 15000.0f;   /* (as heard) */
    }
    return at;
}
static void count_in(void)               /* 4 3 2 1 */
{
    char n[4];
    if (eng_pos() >= 0)
        return;
    put_int(n, (-(eng_pos() >> 8) + 3) / 4);
    text_mid(36, 50, &FONT_L, n, TEXT);
}
#include "staff.h"
static void pic_fall(void)
{
    const tune_t *t = r.s->type == S_SEQ ? r.s->p : r.s->demo;
    float at = fall_at(t);
    int i;
    int32_t st = 0;
    for (i = 0; i < 16; i++)
        cv_rect(i * 15 + 7, 18, 1, 114, RGB(20, 23, 44));
    for (i = 0; i < t->n; i++) {
        int32_t n = t->t[i].note, h = t->t[i].len * 12 - 3, y = 132 - (int32_t)(((float)st - at) * 6.0f), x;
        st += t->t[i].len * 2;
        if (!n || n >= 100 || y < 18 || y - h > 143)
            continue;
        x = key_x(n - KEY0);
        if (r.s->type == S_SEQ && i < r.n)
            continue;
        if (y - h < 18)
            h = y - 18;
        if (h > 3)
            pill(x - 7, y - h, 15, h, r.s->type == S_SEQ && i == r.n ? mixc(HUE[n % 12], C_WHITE, 4u) : HUE[n % 12]);
        if (h > 16)
            text_mid(x, y - 16, &FONT_XS, NOTE[n % 12], INK);
    }
    cv_rect(0, 132, 240, 12, INK);
    cv_rect(0, 132, 240, 2, EDGE);
    if (r.s->type == S_SEQ && r.s->b)
        count_in();
}
static void pic_duo(void)                /* both hands fall on a whole piano */
{
    const tune_t *t = r.s->p, *l = left();
    int32_t st = 0, sh = up();
    int i, k;
    cv_rect(12 + 2 * 42 - 1, 18, 1, 114, EDGE);      /* middle C: the hands' border */
    for (i = 0; i < t->n && r.s->b != 2u; i++) {
        int n = t->t[i].note;
        if (n && i >= r.n)
            lane(big_x(n + sh), st, t->t[i].len, 7, HUE[n % 12], i == r.n && duo_right());
        st += t->t[i].len * 2;
    }
    for (i = 0, st = 0; i < l->n; i++) {
        int code = l->t[i].note;
        for (k = 0; code && i >= r.ln && k < (ui.one ? 1 : 3); k++)
            lane(big_x(left_note(code, k)), st, l->t[i].len, 7, HUE[left_note(code, k) % 12], i == r.ln && duo_left());
        st += l->t[i].len * 2;
    }
    cv_rect(0, 132, 240, 12, INK);
    cv_rect(0, 132, 240, 2, EDGE);
    if (r.s->b == 1u)
        count_in();
}

static void pic_fm(void)                 /* the hidden wheel shakes the one you hear; its height draws the wave */
{
    const patch_t *p = &eng_patch[demo.t ? CH_GUIDE : CH_PLAYER];
    float ph = (float)(ui.now % 6000u) / 6000.0f, m = ph * p->ratio, idx = p->index * 0.159f;
    float a = ph + idx * fm_sin_turns(m), x, y;
    int16_t w[120];
    int32_t i;
    uint16_t c = note_c();
    disc(34.0f, 48.0f, 19.0f, RAISED);
    disc(34.0f + 14.0f * fm_sin_turns(m + 0.25f), 48.0f - 14.0f * fm_sin_turns(m), 4.0f + p->index * 0.5f, HUE[7]);
    text_mid(34, 70, &FONT_XS, "hidden", MUTED);
    thick(56.0f, 58.0f, 62.0f, 64.0f, 1.0f + p->index * 0.4f, HUE[7]);
    disc(84.0f, 88.0f, 30.0f, RAISED);
    x = 84.0f + 24.0f * fm_sin_turns(a + 0.25f);
    y = 88.0f - 24.0f * fm_sin_turns(a);
    disc(x, y, 6.0f, c);
    text_mid(84, 121, &FONT_XS, "heard", MUTED);
    for (i = 0; i < 120; i++) {          /* the wave runs away to the right from the wheel */
        float q = ph - (float)i / 60.0f + 4.0f;
        w[i] = (int16_t)(88.0f - 24.0f * fm_sin_turns(q + idx * fm_sin_turns(q * p->ratio)));
    }
    wave_line(w, 120, 120, c);
    for (i = (int32_t)x + 8; i < 120; i += 5)
        cv_rect(i, (int32_t)y, 2, 1, MUTED);
}

static void pic_env(void)
{
    const patch_t *p = &eng_patch[demo.t ? CH_GUIDE : CH_PLAYER];
    float e = 0.0f, dt = 2.0f / 220.0f, now = -1.0f;
    int16_t y[220];
    int32_t i, att = 1;
    for (i = 0; i < 220; i++) {
        if (att) {
            e += dt / fm_maxf(p->att, 0.004f);
            if (e >= 1.0f) {
                e = 1.0f;
                att = 0;
            }
        } else {
            e = p->sus + (e - p->sus) * fm_expf(-dt / (p->dec * 0.5f));
        }
        y[i] = (int16_t)(130.0f - 84.0f * e);
        cv_rect(10 + i, y[i], 1, 131 - y[i], mixc(INK, note_c(), 4u));
    }
    wave_line(y, 10, 220, note_c());
    if (!ui.keys && !demo.t)
        now = (float)(ui.now - r.note_t) / 2000.0f * 220.0f;
    if (now >= 0.0f && now < 110.0f)
        disc(10.0f + now, (float)y[(int32_t)now], 6.0f, C_WHITE);
    text_mid(40, 22, &FONT_XS, "arrives", MUTED);
    text_mid(170, 22, &FONT_XS, "fades", MUTED);
}

static void pic_mix(void)                /* four faders; each lights as its layer plays; the line is a good level */
{
    static const char *const NAME[4] = {"Drums", "Bass", "Chords", "Tune"};
    uint32_t st = (uint32_t)(eng_pos() >> 8) & 63u, age = (uint32_t)eng_pos() & 255u;
    int c = work.chord[st >> 4], i, m = 0, hit[4];
    uint16_t col[4];
    for (i = 0; i < 6 && !m; i++)
        m = work.mel[(st - (uint32_t)i) & 63u];
    hit[0] = (work.drum[0] | work.drum[1] | work.drum[2] | work.drum[3]) >> (st & 15u) & 1;
    hit[1] = work.bass[st & 15u] >= 0;
    hit[2] = (st & 15u) < 4u;
    hit[3] = work.mel[st] != 0;
    col[0] = DRUM_C[0];
    col[1] = col[2] = HUE[triad_note(c < 7 ? c : 0, 0) % 12];
    col[3] = HUE[m % 12];
    for (i = 0; i < 4; i++) {
        int32_t x = 30 + i * 60, top = 28, h = 88, on = r.kv[i] * h / 100, mark = top + h - MARK[i] * h / 100;
        int off = r.sel >> i & 1;
        uint16_t f = off ? mixc(INK, col[i], 4u) : hit[i] && age < 160u ? mixc(col[i], C_WHITE, 6u) : col[i];
        pill(x - 13, top, 26, h, RAISED);
        if (on > 6)
            pill(x - 13, top + h - on, 26, on, f);
        cv_rect(x - 19, mark, 38, 2, r.kv[i] - MARK[i] <= 8 && MARK[i] - r.kv[i] <= 8 ? GOOD_C : MUTED);
        text_mid(x, 122, &FONT_XS, off ? "muted" : NAME[i], off ? MUTED : TEXT);
    }
}

static void pic_pulse(void)              /* a ball that lands on every beat */
{
    float beat = (float)(eng_pos() & 1023) / 1024.0f, up = 4.0f * beat * (1.0f - beat);
    int n = eng_pos() >> 10 & 3, i;
    int crack = ui.sel != 4 && (n & 1);
    for (i = 0; i < 4; i++) {
        disc(36.0f + 56.0f * (float)i, 132.0f, i == n ? 8.0f : 5.0f, i == n ? DRUM_C[crack] : EDGE);
    }
    hum(36.0f + 56.0f * (float)n, 104.0f - 44.0f * up, 19.0f, DRUM_C[crack],
        beat < 0.2f ? 0.8f : 0.0f, 1, ui.now);
}

static void picture(void)
{
    const step_t *s = r.s;
    float sing = fm_clampf(eng_level * 1.8f, 0.0f, 1.0f);
    switch (s->type == S_TAP ? 100 : staff() && s->vis == V_FALL ? 101 : s->type == S_DUO ? 102 : s->type == S_SEQ ? V_FALL : (int)s->vis) {
    case 100: pic_taps(); break;
    case 101: pic_staff(); break;
    case 102: pic_duo(); break;
    case V_HUM: hum(120.0f, 88.0f, 36.0f, note_c(), sing, 1, ui.now); break;
    case V_HILO:
        sine_wave(52, 20.0f, 2.0f, -(float)(ui.now % 2000u) / 2000.0f, HUE[5]);
        sine_wave(108, 20.0f, 9.0f, -(float)(ui.now % 500u) / 500.0f, HUE[11]);
        cv_text(6, 12, &FONT_XS, "low", HUE[5]);
        cv_text(6, 70, &FONT_XS, "high", HUE[11]);
        break;
    case V_LOUD:
        sine_wave(46, 5.0f, 4.0f, -(float)(ui.now % 1000u) / 1000.0f, HUE[0]);
        sine_wave(104, 34.0f, 4.0f, -(float)(ui.now % 1000u) / 1000.0f, HUE[0]);
        cv_text(6, 14, &FONT_XS, "soft", MUTED);
        cv_text(6, 54, &FONT_XS, "loud", MUTED);
        break;
    case V_SHAPES:
        scope(84, 50, note_c());
        text_mid(120, 22, &FONT_B, PATCH_NAME[r.sel], TEXT);
        break;
    case V_PULSE: pic_pulse(); break;
    case V_MIX: pic_mix(); break;
    case V_RING:
        if (s->type == S_EDIT)
            pic_ring(&sv.trk, 0, r.sel, s->a == 1);
        else if (s->type == S_GRID && s->b) {
            uint16_t want = (uint16_t)bass_mask(s->p);
            pic_ring(&work, &want, -1, 1);
        }
        else
            pic_ring(&work, s->type == S_GRID ? s->p : 0, s->type == S_GRID ? r.sel : -1, 0);
        break;
    case V_PAIRS: pic_pairs(s->a); break;
    case V_LADDER:
        pic_ladder(s->a == 1 || s->type == S_EDIT, s->type == S_KEY && r.n < s->a ? ((const uint8_t *)s->p)[r.n] : -1);
        if (s->type == S_EDIT) {
            int32_t i, now = eng_pos() >> 8 & 63;
            for (i = 0; i < 4; i++)
                cv_rect(8 + i * 36, 18, 34, 32, RAISED);
            cv_rect(8 + now * 36 / 16, 18, 1, 32, TEXT);
            for (i = 0; i < (int32_t)LOOP_STEPS; i++)
                if (sv.trk.mel[i])
                    cv_rect(8 + i * 36 / 16, 47 - (sv.trk.mel[i] - KEY0), 4, 3, i == now ? C_WHITE : HUE[sv.trk.mel[i] % 12]);
        }
        break;
    case V_WHEEL:
        if (s->type == S_EDIT) {
            int i, bar = eng_pos() >> 12 & 3;
            for (i = 0; i < 4; i++) {
                int c = sv.trk.chord[i];
                pill(6 + i * 58, 40, 54, 74, i == bar ? HUE[triad_note(c, 0) % 12] : mixc(INK, HUE[triad_note(c, 0) % 12], 6u));
                text_mid(33 + i * 58, 58, &FONT_M, NOTE[triad_note(c, 0) % 12], i == bar ? INK : TEXT);
                text_mid(33 + i * 58, 86, &FONT_XS, c == 1 || c == 2 || c == 5 ? "minor" : "major", i == bar ? INK : MUTED);
            }
        } else {
            pic_wheel(ui.keys, demo_code(), s->type == S_CHORD ? targets() : 0);
            if (s->type == S_CHORD && r.n < s->a && !(r.fb && ui.now - r.fb_t < 1000u))
                text_mid(120, 70, &FONT_B, chord_name(((const uint8_t *)s->p)[r.n]), TEXT);
        }
        break;
    case V_FM: pic_fm(); break;
    case V_ENV: pic_env(); break;
    case V_FALL: pic_fall(); break;
    default: scope(82, 58, note_c()); break;
    }
    if (is_song() && s->vis == V_FALL && ui.now - ui.t0 < 6000u) {
        const char *t = staff() ? "KNOB4 falling notes" : "KNOB4 real notes";
        cv_text(236 - text_w(&FONT_XS, t), 15, &FONT_XS, t, MUTED);
    }
    if (s->type == S_EAR) {              /* the two answers, over the two halves */
        static const char *const A[3][2] = {{"Lower", "Higher"}, {"Softer", "Louder"}, {"Sad", "Bright"}};
        int ask = !demo.t && !r.wait;
        pill(4, 116, 86, 26, ask ? HUE[9] : RAISED);
        pill(150, 116, 86, 26, ask ? HUE[2] : RAISED);
        text_mid(47, 121, &FONT_B, A[s->b][0], ask ? INK : MUTED);
        text_mid(193, 121, &FONT_B, A[s->b][1], ask ? INK : MUTED);
    }
    if (s->type == S_CHORD && s->b) {
        int32_t p = eng_pos();
        cv_rect(0, 140, 240, 4, RAISED);
        if (p >= 0) {
            cv_rect(0, 140, (p & 4095) * 240 / 4096, 4, HUE[5]);
        } else {
            char n[4];
            put_int(n, (-(p >> 8) + 3) / 4);
            text_mid(28, 50, &FONT_L, n, TEXT);
        }
    }
    if (s->type == S_JAM) {
        int rest = s->b && eng_pos() >= 0 && (eng_pos() >> 13 & 1);
        int32_t w = clamp(eng_pos() / 256 * 240 / (s->a * 16), 0, 240);
        cv_rect(0, 140, 240, 4, RAISED);
        cv_rect(0, 140, w, 4, rest ? MUTED : HUE[5]);
        if (eng_pos() < 0 || s->b)
            text_mid(120, 22, &FONT_B, eng_pos() < 0 ? "Get ready" : rest ? "Rest" : "Play", rest ? MUTED : HUE[5]);
    }
}

static void header(void)                 /* the lesson's steps as a line of beads, and PLAY when it is what's next */
{
    int i, n = r.l->n, need = 0;
    const step_t *s = r.s;
    for (i = 0; i < n; i++)
        pill(8 + i * 22, 6, 18, 6, i < r.step || r.done_t ? HUE[5] : i == r.step ? TEXT : RAISED);
    if (s->type == S_FREE || s->type == S_ZONE || s->type == S_EAR || s->type == S_KEY || s->type == S_CHORD || s->type == S_ECHO)
        need = s->a;
    else if (s->type == S_SEQ || s->type == S_DUO)
        need = s->type == S_DUO && s->b == 2u ? left()->n : ((const tune_t *)s->p)->n;
    if (need) {
        char t[12];
        uint32_t j = 0;
        put_int(t, s->type == S_DUO && s->b == 2u ? r.ln : r.n);
        while (t[j])
            j++;
        t[j++] = '/';
        put_int(t + j, need);
        cv_text(234 - text_w(&FONT_XS, t), 2, &FONT_XS, t, MUTED);
    }
}

/* a piano of 61 keys (C2 .. C7) at y, for someone playing on one: where the wanted notes are, and what is held */
static void piano(int32_t y, uint64_t target)     /* target: bit 0 = C2 */
{
    int n, pass, few = bits((uint32_t)target) + bits((uint32_t)(target >> 32)) <= 4;
    uint32_t pulse = (uint32_t)(8.0f + 7.0f * fm_sin_turns((float)(ui.now % 700u) / 700.0f));
    for (pass = 0; pass < 2; pass++)
        for (n = 36; n <= 96; n++) {
            int black = white_of(n) < 0, want = (int)(target >> (n - 36) & 1u);
            int32_t x = big_x(n) - 2;
            uint16_t c = black ? RGB(24, 26, 44) : RGB(186, 190, 214);
            if (black != pass)
                continue;
            if (midi_k[n])
                c = mixc(HUE[n % 12], C_WHITE, 4u);
            else if (want)
                c = mixc(c, HUE[n % 12], few ? 8u + pulse / 2u : 7u);
            cv_rect(x, y, black ? 4 : 5, black ? 18 : 30, c);
            if (want && few) {
                char t[4];
                uint32_t j = 0;
                t[j++] = NOTE[n % 12][0];
                if (NOTE[n % 12][1])
                    t[j++] = NOTE[n % 12][1];
                t[j++] = (char)('0' + n / 12 - 1);
                t[j] = 0;
                text_mid(x + 2, y + 31, &FONT_XS, t, HUE[n % 12]);
            }
        }
    if (!target || !few)
        text_mid(12 + 2 * 42 + 2, y + 31, &FONT_XS, "C4", MUTED);
}

#define ON_PIANO(m) ((uint64_t)(m) << (KEY0 - 36))    /* the FM-1's keys on it */
static void draw_step(void)
{
    const step_t *s = r.s;
    uint64_t duo = in_duo() ? duo_keys() : 0;
    int32_t row = step_row();
    uint32_t tg = targets(), sig, i;
    int waits = s->type == S_SAY || s->type == S_EDIT || s->type == S_MIX || (s->type == S_GRID && !s->p);
    cv_begin(240, 144, INK);
    picture();
    header();
    if (r.fb && ui.now - r.fb_t < 1000u) {
        uint32_t t = ui.now - r.fb_t;
        int32_t w = text_w(&FONT_B, r.fb) + 20, y = (s->vis == V_WHEEL ? 74 : s->type == S_TAP && ((const tap_t *)s->p)->lanes > 1u ? 62 : 30) - (int32_t)(t < 160u ? 0u : (t - 160u) / 90u);
        /* beside what falls, never over it */
        int32_t x = s->type == S_SEQ || s->type == S_DUO || (s->type == S_TAP && ((const tap_t *)s->p)->lanes == 1u) ? 4 + w / 2 : 120;
        pill(x - w / 2, y, w, 22, r.fb_c);
        text_mid(x, y + 3, &FONT_B, r.fb, INK);
    }
    show(0);
    /* the lower strip: the words, then the keys or the knobs; only when something in it changed */
    sig = (uint32_t)duo * 41u + (uint32_t)(duo >> 32) * 43u + (duo ? ui.now / 40u * 47u : 0u) + tg * 31u + ui.keys * 131u + (ui.big ? 977u + midi_sum() + (tg ? ui.now / 40u : 0u) : 0u) + (uint32_t)row * 17u + (uint32_t)(r.done_t != 0) * 7u + (ui.msg_until > ui.now ? 3u : 0u)
          + (tg ? ui.now / 60u * 977u : 0u) + (row >= 0 ? (uint32_t)(eng_pos() >> 8 & 15) * 1009u : 0u) + (uint32_t)r.sel * 53u + (uint32_t)r.step * 7919u
          + (waits ? ui.now / 400u * 13u : 0u) + 1u;
    for (i = 0; s->type == S_KNOB && i < s->a; i++)
        sig = sig * 33u + (uint32_t)r.kv[i];
    if (sig == ui.dirty_b)
        return;
    ui.dirty_b = sig;
    cv_begin(240, 96, INK);
    if (ui.msg_until > ui.now)
        text_mid(120, 14, &FONT_B, ui.msg, HUE[4]);
    else
        para(8, 0, waits ? 224 : 226, 16, &FONT_S, s->txt, TEXT, 1);
    if (in_duo()) {
        const char *t = ui.one ? "KNOB3 one note" : "KNOB3 chords";
        cv_text(232 - text_w(&FONT_XS, t), 33, &FONT_XS, t, ui.one ? HUE[4] : MUTED);
    }
    if (in_song()) {
        char t[24] = "KNOB2 whole song";
        uint32_t j;
        if (pr.part) {
            t[6] = 'p', t[7] = 'a', t[8] = 'r', t[9] = 't', t[10] = ' ';
            put_int(t + 11, pr.part);
            for (j = 11; t[j]; j++)
                ;
            t[j++] = '/';
            put_int(t + j, parts());
        }
        if (parts() > 1)
            cv_text(232 - text_w(&FONT_XS, t), 33, &FONT_XS, t, pr.part ? HUE[4] : MUTED);
    }
    if (in_song() || in_duo()) {
        if (s->b == 1u) {
            char v[20] = "KNOB1 speed ";
            uint32_t j;
            put_int(v + 12, s->a);
            for (j = 12; v[j]; j++)
                ;
            v[j] = '%';
            v[j + 1] = 0;
            cv_text(8, 33, &FONT_XS, v, pr.speed ? HUE[4] : MUTED);
        }
    }
    if (s->type == S_KNOB) {
        const knob_t *k = s->p;
        for (i = 0; i < s->a; i++) {
            int32_t w = (232 - 6 * (s->a - 1)) / s->a, x = 4 + (int32_t)i * (w + 6), tw = w - 8;
            int ok = knob_in(&k[i], r.kv[i]), hw = k[i].param == K_RATIO ? 3 : 6;
            char t[24] = "KNOB1 ";
            uint32_t j;
            t[4] = (char)('1' + i);
            for (j = 0; k[i].name[j] && j < 9u; j++)
                t[6 + j] = k[i].name[j];
            if (k[i].param == K_RATIO) {             /* "Ratio 3.5" */
                int32_t h = ratio_halves(r.kv[i]);
                t[6 + j++] = ' ';
                t[6 + j++] = (char)('0' + h / 2);
                if (h & 1) {
                    t[6 + j++] = '.';
                    t[6 + j++] = '5';
                }
            }
            t[6 + j] = 0;
            text_mid(x + w / 2, 52, &FONT_XS, s->a > 2 ? t + 6 : t, ok ? GOOD_C : TEXT);
            pill(x, 70, w, 20, RAISED);
            cv_rect(x + 4 + (k[i].target - hw < 0 ? 0 : k[i].target - hw) * tw / 100, 72, 2 * hw * tw / 100, 16, ok ? GOOD_C : mixc(RAISED, GOOD_C, 7u));
            cv_rect(x + 3 + r.kv[i] * tw / 100, 68, 3, 24, C_WHITE);
        }
    } else if (s->type == S_MIX) {       /* four keys under each fader mute it */
        int i;
        for (i = 0; i < 4; i++) {
            int off = r.sel >> i & 1;
            pill(i * 60 + 2, 58, 56, 34, off ? EDGE : RAISED);
            text_mid(i * 60 + 30, 67, &FONT_XS, off ? "unmute" : "mute", off ? TEXT : MUTED);
        }
    } else if (s->type == S_DUO) {
        piano(48, duo);
    } else if (ui.big && row < 0) {
        piano(48, ON_PIANO(tg));
    } else {
        int quiz = s->type == S_KEY && s->b && !tg;
        uint16_t tint = DRUM_C[s->type == S_EDIT && s->a == 1 ? 0 : r.sel & 3];
        keyboard(52, tg, ui.keys, row >= 0 ? KB_STEPS : quiz || (s->vis == V_PAIRS && !s->a) ? KB_PLAIN : KB_NOTES, ui.now,
                 row >= 0 ? (uint32_t)row : 0u, tint, eng_running() ? eng_pos() >> 8 & 15 : -1);
    }
    if (waits && ui.now / 400u % 3u) {   /* the way on, over the corner of the words */
        pill(186, 34, 50, 17, HUE[5]);
        text_mid(211, 35, &FONT_XS, "PLAY", INK);
    }
    show(144);
}

static uint16_t world_c(int w)
{
    static const uint8_t H[NWORLD] = {7, 0, 4, 5, 9, 11, 2, 6};
    return HUE[H[w]];
}
#ifdef PLAT_HOST
static int bat_test = -2;                /* the tests' battery (battery N); -2: the simulator's own */
#endif
static void battery(int32_t x, int32_t y)   /* 20 x 10: a bar a third, red when nearly empty, a bolt on USB power */
{
    static const uint8_t BOLT[6] = {0x06, 0x0C, 0x1F, 0x1F, 0x06, 0x0C};
    int b = plat_battery(), i, j;
    uint16_t c;
#ifdef PLAT_HOST
    if (bat_test > -2)
        b = bat_test;
#endif
    if (b < 0)                           /* not read yet */
        return;
    c = b == 0 ? HUE[0] : b == 1 ? HUE[4] : b > 3 ? HUE[5] : MUTED;
    cv_rect(x, y, 18, 10, c);
    cv_rect(x + 18, y + 3, 2, 4, c);
    cv_rect(x + 1, y + 1, 16, 8, INK);
    for (i = 0; i < 3 && i < b && b < 4; i++)
        cv_rect(x + 2 + i * 5, y + 2, 4, 6, c);
    if (!b)
        cv_rect(x + 2, y + 2, 2, 6, c);
    for (i = 0; i < 6 && b > 3; i++)
        for (j = 0; j < 5; j++)
            if (BOLT[i] >> j & 1)
                cv_rect(x + 11 - j, y + 2 + i, 1, 1, c);
}
static void tabs(int at)                 /* where you are; HOME steps through them */
{
    static const char *const T[3] = {"Lessons", "Songs", "Mixes"};
    static const uint8_t H[3] = {5, 4, 9};
    int32_t i, x = 6;
    for (i = 0; i < 3; i++) {
        int32_t w = text_w(&FONT_XS, T[i]) + 14;
        if (i == at)
            pill(x, 4, w, 18, HUE[H[i]]);
        text_mid(x + w / 2, 5, &FONT_XS, T[i], i == at ? INK : MUTED);
        x += w + 2;
    }
    battery(152, 8);
}
static void draw_map(void)
{
    int w = (int)ui.sel / 4, i, next = 0, sum = star_sum();
    float t = fm_clampf((float)(ui.now - ui.t0) / 300.0f, 0.0f, 1.0f);
    uint32_t j;
    char b[24];
    while (next < (int)NLESSON - 1 && sv.stars[next])
        next++;
    cv_begin(240, 144, INK);
    for (j = 0; j < 26u; j++) {          /* a still sky, a few stars breathing */
        uint32_t h = j * 2654435761u + (uint32_t)w * 97u;
        blend((int32_t)(h >> 8) % 240, (int32_t)(h >> 20) % 110, TEXT, 3u + (uint32_t)(4.0f * (1.0f + fm_sin_turns((float)((ui.now + j * 311u) % 3000u) / 3000.0f))));
    }
    oval(120.0f, 196.0f, 170.0f, 72.0f, mixc(INK, world_c(w), 5u), 16u);   /* the world's hill */
    oval(120.0f, 204.0f, 170.0f, 72.0f, mixc(INK, world_c(w), 3u), 16u);
    tabs(0);
    cv_text(236 - text_w(&FONT_XS, "HOME songs"), 5, &FONT_XS, "HOME songs", MUTED);
    cv_text(10, 26, &FONT_M, WORLD[w], world_c(w));
    for (i = 0; i < 8; i++)
        disc(236.0f - 9.0f * (float)(8 - i), 38.0f, i == w ? 4.0f : 2.0f, i == w ? TEXT : world_c(i));
    for (i = 0; i < 4; i++) {
        int l = w * 4 + i, on = l == ui.sel, k;
        float x = 36.0f + 56.0f * (float)i, y = 112.0f - 12.0f * fm_sin_turns((x - 0.0f) / 480.0f);
        if (l == next && !on)
            glow(x, y, 20.0f + 3.0f * fm_sin_turns((float)(ui.now % 1200u) / 1200.0f), world_c(w));
        disc(x, y, on ? 16.0f : 12.0f, sv.stars[l] || on ? world_c(w) : mixc(INK, world_c(w), 8u));
        put_int(b, i + 1);
        text_mid((int32_t)x, (int32_t)y - 8, &FONT_B, b, sv.stars[l] || on ? INK : TEXT);
        for (k = 0; k < 3; k++)
            star(x - 11.0f + 11.0f * (float)k, y + 25.0f, 5.0f, k < sv.stars[l] ? HUE[4] : mixc(INK, C_WHITE, 3u));
        if (on)
            hum(x, y - 34.0f - 8.0f * (1.0f - t), 15.0f, ui.keys || eng_level > 0.05f ? note_c() : world_c(w), fm_clampf(eng_level * 1.8f, 0.0f, 1.0f), 1, ui.now);
    }
    show(0);
    j = (uint32_t)ui.sel * 3u + (uint32_t)(ui.now / 400u % 3u != 0) + ui.keys * 7u + (ui.big ? 977u + midi_sum() : 0u) + (uint32_t)sum * 1001u + (ui.msg_until > ui.now ? 5u : 0u) + 1u;
    if (j == ui.dirty_b)
        return;
    ui.dirty_b = j;
    cv_begin(240, 96, INK);
    cv_text(10, 2, &FONT_M, LESSONS[ui.sel].name, TEXT);
    if (ui.msg_until > ui.now)
        cv_text(10, 28, &FONT_S, ui.msg, HUE[4]);
    else {
        int32_t x = cv_text(10, 28, &FONT_S, RANK[rank_of(sum)], world_c(w));
        put_int(b, sum);
        x = cv_text(x + 8, 28, &FONT_S, b, HUE[4]);
        cv_text(x, 28, &FONT_S, " of 96 stars", MUTED);
    }
    if (ui.now / 400u % 3u) {
        pill(186, 28, 50, 18, HUE[5]);
        text_mid(211, 29, &FONT_XS, "PLAY", INK);
    }
    if (ui.big)
        piano(52, ON_PIANO(0));
    else
        keyboard(52, 0, ui.keys, KB_NOTES, ui.now, 0, 0, -1);
    show(144);
}

static void draw_book(void)              /* five of the songs (or mixes) round the one picked, in two strips */
{
    static const char *const LEVEL[4] = {"", "easy", "medium", "hard"};
    int base = book_first(), n = book_n(), at = book_line((int)ui.sel), top = clamp(at - 2, 0, n > 5 ? n - 5 : 0), i, k, part, got = 0;
    int playing = demo.t || eng_running();
    char b[8];
    for (i = 0; i < n; i++)
        got += *star_of(book_id(i)) > 0;
    for (part = 0; part < 2; part++) {
        cv_begin(240, part ? 96 : 144, INK);
        if (!part) {
            int32_t x;
            tabs(base == MIX0 ? 2 : 1);
            put_int(b, got);
            x = 234 - text_w(&FONT_XS, " played") - text_w(&FONT_XS, b);
            x = cv_text(x, 5, &FONT_XS, b, TEXT);
            cv_text(x, 5, &FONT_XS, " played", MUTED);
        }
        for (i = 0; i < 5 && top + i < n; i++) {
            int id = book_id(top + i), on = id == ui.sel, hue;
            int32_t y = 36 + i * 36 - (part ? 144 : 0);
            const char *by = base == MIX0 ? MIXES[id - MIX0].style : song(id)->by;
            const tune_t *t = base == MIX0 ? &MIXES[id - MIX0].tune : &song(id)->tune;
            if ((i >= 3) != part)
                continue;
            for (k = 0; !t->t[k].note; k++)
                ;
            hue = t->t[k].note % 12;
            if (on)
                pill(4, y, 232, 34, RAISED);
            if (on)
                hum(20.0f, (float)y + 18.0f, 9.0f, playing ? note_c() : HUE[hue], fm_clampf(eng_level * 1.8f, 0.0f, 1.0f), 1, ui.now);
            else
                disc(20.0f, (float)y + 17.0f, 6.0f, HUE[hue]);
            cv_text(38, y + 1, &FONT_B, play_name(id), on ? TEXT : MUTED);
            cv_text(38, y + 18, &FONT_XS, by, on ? MUTED : mixc(INK, MUTED, 11u));
            for (k = 0; k < 3; k++)
                star(203.0f + 12.0f * (float)k, (float)y + 10.0f, 5.0f, k < *star_of(id) ? HUE[4] : mixc(INK, C_WHITE, 3u));
            if (base == SONG0) {
                const char *lv = LEVEL[song(id)->level];
                cv_text(232 - text_w(&FONT_XS, lv), y + 18, &FONT_XS, lv, on ? MUTED : mixc(INK, MUTED, 11u));
            }
        }
        if (part && ui.msg_until > ui.now) {
            text_mid(120, 74, &FONT_B, ui.msg, HUE[4]);
        } else if (part) {
            if (ui.now / 400u % 3u)
                pill(6, 74, 74, 20, HUE[5]);
            text_mid(43, 76, &FONT_XS, "PLAY learn", ui.now / 400u % 3u ? INK : HUE[5]);
            text_mid(122, 76, &FONT_XS, playing ? "REC stop" : "REC hear", TEXT);
            text_mid(196, 76, &FONT_XS, base == MIX0 ? "HOME lessons" : "HOME mixes", MUTED);
        }
        show(part ? 144 : 0);
    }
}

static void draw_help(void)              /* every control, in one look */
{
    static const char *const H[9][2] = {{"PLAY", "go"}, {"HOME", "back, or the next tab"}, {"REC", "hear it again"}, {"SELECT", "move"},
        {"OCT", "jump: a world, 5 songs, a part"}, {"PRESETS", "change the sound"}, {"SEL", "a song's own sound"},
        {"SAVE", "make this sound its own"}, {"KNOB1-4", "what the screen says"}};
    int i, part;
    for (part = 0; part < 2; part++) {
        cv_begin(240, part ? 96 : 144, INK);
        if (!part)
            cv_text(8, 3, &FONT_B, "Controls", HUE[5]), battery(214, 6);
        for (i = 0; i < 9; i++) {
            int32_t y = 24 + i * 17 - (part ? 144 : 0);
            if (y < -20 || y > 143)
                continue;
            cv_text(8, y, &FONT_XS, H[i][0], TEXT);
            cv_text(66, y, &FONT_XS, H[i][1], MUTED);
        }
        if (part) {
            pill(4, 38, 232, 54, RAISED);
            cv_text(12, 41, &FONT_XS, "GLO again: connect", HUE[4]);
            cv_text(12, 57, &FONT_XS, "a MIDI keyboard, a computer,", TEXT);
            cv_text(12, 73, &FONT_XS, "Bluetooth headphones", TEXT);
        }
        show(part ? 144 : 0);
    }
}

static void link_line(int32_t y, int line, const char *name, const char *is, uint16_t c)
{
    char t[18];
    uint32_t i;
    for (i = 0; name[i] && i < sizeof t - 1u; i++)   /* (a device's name can hold anything) */
        t[i] = name[i] >= ' ' && name[i] < 127 ? name[i] : '?';
    t[i] = 0;
    if (line == lk.sel)
        pill(4, y, 232, 20, RAISED);
    cv_text(12, y + 2, &FONT_XS, t, line == lk.sel ? TEXT : MUTED);
    cv_text(228 - text_w(&FONT_XS, is), y + 2, &FONT_XS, is, c);
}
static void draw_link(void)
{
    int part, i, known, usb = plat_usb_host_state(), ble = plat_ble_state(), st = plat_bta_state(), n = lk_lines() - LK_DEV;
    int top = clamp(lk.sel - LK_DEV - 3, 0, n > 4 ? n - 4 : 0), ears = st == PLAT_BTA_STREAMING;
    char name[18];
    for (part = 0; part < 2; part++) {
        cv_begin(240, part ? 96 : 144, INK);
        if (!part) {
            cv_text(8, 3, &FONT_B, "Connect", HUE[5]);
            battery(214, 6);
            link_line(26, LK_USB, "USB keyboard", usb == USBH_CONNECTED ? "connected" : usb == USBH_LOOKING ? "looking" : "off", usb == USBH_CONNECTED ? GOOD_C : MUTED);
            link_line(48, LK_BT, "Bluetooth", ble == BLE_OFF ? "off" : ble == BLE_STARTING ? "starting" : ble == BLE_FAILED ? "failed" : plat_ble_connected() ? "computer connected" : "on", plat_ble_connected() ? GOOD_C : MUTED);
            i = cv_text(12, 74, &FONT_XS, "Headphones", HUE[4]);
            cv_text(i + 8, 74, &FONT_XS, ble == BLE_OFF ? "need Bluetooth on" : st == PLAT_BTA_SCANNING ? "looking..." : n ? "" : "none found", MUTED);
        }
        for (i = top; i < n && i < top + 4; i++) {
            int32_t y = 94 + (i - top) * 22 + (i - top > 1 ? 8 : 0) - (part ? 144 : 0);
            int at = lk_dev(i, name, &known), mine = known && !at;
            if ((i - top > 1) != part || at < 0)
                continue;
            link_line(y, LK_DEV + i, name, mine && ears ? "playing" : mine && ears_busy() ? "connecting" : mine && st == PLAT_BTA_FAILED ? "no answer" : mine && st == PLAT_BTA_REFUSED ? "refused" : known ? "known" : "new", mine && ears ? GOOD_C : MUTED);
        }
        if (part && ui.msg_until > ui.now) {
            text_mid(120, 62, &FONT_B, ui.msg, HUE[4]);
        } else if (part && ears) {
            char t[8];
            int32_t x;
            if ((eng_pos() & 1023) < 384)
                disc(24.0f, 72.0f, 12.0f, HUE[4]);
            else
                disc(24.0f, 72.0f, 6.0f, RAISED);
            put_int(t, (int)lag_set());
            cv_text(46, 55, &FONT_XS, "Turn KNOB1 until the dot", TEXT);
            x = cv_text(46, 71, &FONT_XS, "is on the beat: ", TEXT);
            x = cv_text(x, 71, &FONT_XS, t, HUE[4]);
            cv_text(x, 71, &FONT_XS, " ms late", HUE[4]);
        } else if (part) {
            i = lk.sel >= LK_DEV ? lk_dev(lk.sel - LK_DEV, name, &known) : -1;
            text_mid(120, 55, &FONT_XS, lk.sel == LK_USB ? "PLAY on / off. Needs a powered hub" : lk.sel == LK_BT ? "PLAY on / off. MIDI name: FM-1" : i >= 0 && known ? "PLAY connect    SEL forget" : "PLAY connect", TEXT);
            text_mid(120, 73, &FONT_XS, "REC look again    HOME back", MUTED);
        }
        show(part ? 144 : 0);
    }
}

static void draw_result(void)
{
    uint32_t t = ui.now - ui.t0, i;
    int k;
    static const char *const WORDS[4] = {"", "You did it", "Really good", "Flawless"};
    cv_begin(240, 144, INK);
    for (i = 0; i < 40u && t > 500u; i++) {          /* paper falling, one colour per note */
        uint32_t h = i * 2654435761u + 77u;
        int32_t x = (int32_t)(h >> 8) % 240, y = (int32_t)(((h >> 16) % 160u + (t - 500u) / (9u + i % 5u))) % 170 - 14;
        cv_rect(x + (int32_t)(5.0f * fm_sin_turns((float)((t + i * 97u) % 900u) / 900.0f)), y, 5, 3 + (int32_t)(i % 4u), HUE[i % 12u]);
    }
    for (k = 0; k < 3; k++) {
        float age = (float)(int32_t)(t - 500u - 420u * (uint32_t)k), pop = age < 0.0f ? 0.0f : age < 180.0f ? 1.35f * age / 180.0f : fm_maxf(1.0f, 1.35f - (age - 180.0f) / 400.0f);
        int on = k < ui.stars && age >= 0.0f;
        float x = 60.0f + 60.0f * (float)k, y = k == 1 ? 38.0f : 48.0f;
        if (on)
            glow(x, y, 34.0f, HUE[4]);
        star(x, y, on ? 22.0f * pop : 20.0f, on ? HUE[4] : RAISED);
    }
    hum(120.0f, 112.0f - 6.0f * fm_fabsf(fm_sin_turns((float)(t % 900u) / 900.0f)), 23.0f, note_c(), fm_clampf(eng_level * 2.0f, 0.0f, 1.0f), 1, ui.now);
    show(0);
    i = (uint32_t)(ui.now / 400u % 3u != 0) + (ui.msg_until > ui.now ? 5u : 0u) + 1u;
    if (i == ui.dirty_b)
        return;
    ui.dirty_b = i;
    cv_begin(240, 96, INK);
    text_mid(120, 2, &FONT_M, WORDS[ui.stars], TEXT);
    if (ui.msg_until > ui.now)
        text_mid(120, 30, &FONT_S, ui.msg, HUE[4]);
    else if (ui.sel == (int32_t)NLESSON - 1 || mix)
        text_mid(120, 30, &FONT_S, mix ? "This is your mix playing" : "This is your own track playing", HUE[4]);
    else if (ui.rank_up)
        text_mid(120, 30, &FONT_B, RANK[rank_of(star_sum())], HUE[4]);
    else
        text_mid(120, 30, &FONT_S, ui.stars < 3 ? "Play it again for another star" : r.l->name, MUTED);
    if (ui.now / 400u % 3u)
        pill(8, 60, 72, 26, HUE[5]);
    text_mid(44, 65, &FONT_B, "PLAY next", ui.now / 400u % 3u ? INK : HUE[5]);
    text_mid(124, 65, &FONT_B, "REC again", TEXT);
    text_mid(200, 65, &FONT_B, "HOME back", MUTED);
    show(144);
}

/* ------------------------------------------------------------ the contract --- */
void app_init(void)
{
    eng_init();
    load();
    us_load();
    ui.at[0] = SONG0;
    ui.at[1] = MIX0;
    ui.snd = ui.snd_id = -1;
    ui.sel = sv.last;
    if (sv.stars[ui.sel] && ui.sel + 1 < (int32_t)NLESSON)
        ui.sel++;                        /* switched on again: Hum waits at the next lesson */
    eng_patch[CH_PLAYER] = PATCH[sv.sound];
}
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = pkt >> 8 & 0xF0u, d = pkt >> 16 & 127u;
        if ((pkt >> 8 & 15u) == 9u || (st != 0x90u && st != 0x80u && !(st == 0xB0u && d >= 120u)))
            continue;                    /* notes only, and not the drum channel's */
        if (mq_w - mq_r >= MQN) {
            mq_lost = 1;
            continue;
        }
        mq[mq_w % MQN] = pkt;
        mq_w++;
    }
    eng_render(lr, n, (float)master_q12 / 4096.0f * 8300000.0f);
}
void app_panic(void) { eng_kill(); }
void app_ui_init(void)
{
    touch_on(1);
    ui.now = plat_ms();
    show_reset(INK);
    go_map();
    if (bt_up() && (sv.bt & BT_EARS)) {
        plat_bta_on(1);
        plat_bta_reconnect(0);
    }
}

static volatile int go_to = -1;          /* the web page asks for a lesson */

static void lights(void)
{
    uint32_t b = 0, keys = ui.keys, dim = 0, i, blink = ui.now / 300u & 1u;
    int32_t row = step_row();
    if (ui.scr != SC_STEP || r.s->type == S_SAY || r.s->type == S_EDIT || r.s->type == S_MIX || (r.s->type == S_GRID && !r.s->p))
        b |= blink ? 1u << B_PLAY : 0u;
    if (ui.scr == SC_STEP && row >= 0) {
        int now = eng_running() && eng_pos() >= 0 ? eng_pos() >> 8 & 15 : -1;
        keys = 0;
        for (i = 0; i < 16u; i++)
            if ((row >> i & 1) != ((int)i == now))
                keys |= 1u << WHITE_K[i];
        dim = targets();
    } else if (ui.scr == SC_STEP) {
        uint32_t t = targets();
        if (bits(t) <= 6)
            keys |= t;
        else
            dim = t;                     /* many at once: a hint, not an order */
    }
    plat_lights(b, keys, 1u << B_HOME | 1u << B_REC | 1u << B_PLAY | 1u << B_GLO | (ui.scr == SC_STEP ? 0u : 1u << B_SEQ | 1u << B_ARP) | (ui.sel >= SONG0 ? 1u << B_SEL | 1u << B_SAVE : 0u), dim, 2);
}

static void us_leave(void)               /* what plays may be the song that is about to change */
{
    keep();
    if (ui.scr == SC_LINK)
        link_close();
    pr.on = 0;
    demo_stop();
    eng_stop();
}
static int us_put(uint32_t i, const usong_t *u)      /* a song into place i, or out of it (0); an old one stays if the flash fails */
{
    static usong_t was PLAT_POOL;
    usong_t *at = us_at(i);
    us_leave();
    was = *at;
    if (u)
        *at = *u;
    else
        us_wipe(i);
    if (plat_store_save(i < US_EACH ? OBJ_SONGS0 : OBJ_SONGS1, &us[i / US_EACH], sizeof us[0]) != 0) {
        *at = was;
        us_link(i);
        go_book(ui.at[0]);
        return US_NOSAVE;
    }
    us_link(i);
    sv.more[USB0 + (int)i - SONG0] = sv.fav[USB0 + (int)i - SONG0] = 0;      /* (its stars were another song's) */
    save();
    ui.snd_id = -1;
    go_book(u ? USB0 + (int)i : ui.at[0]);
    say(u ? "A new song" : "Song taken out");
    return US_DONE;
}
static void us_run(void)
{
    static usong_t u PLAT_POOL;
    uint8_t b[24] = {0};
    uint32_t n = us_rxn, i, k, at;
    if (!n)
        return;
    k = n > 1u ? us_rx[1] : US_N;
    switch (us_rx[0]) {
    case 1:
        b[0] = 1;
        b[1] = US_N;
        for (i = 0; i < US_N; i++)
            b[2u + i / 7u] |= (uint8_t)(us_at(i)->used << i % 7u);
        us_answer(1, b, 4);
        break;
    case 2:
        b[0] = us_rx[1];                 /* (which place: a late answer is not taken for the next one's) */
        for (i = 0; n > 1u && k < US_N && i < sizeof us_at(0)->name; i++)
            b[1u + i] = (uint8_t)us_at(k)->name[i];
        us_answer(2, b, 1u + sizeof us_at(0)->name);
        break;
    case 3:
        us_len = n == 3u ? us_rx[1] + us_rx[2] * 128u : 0u;
        us_have = 0;
        b[0] = us_len < US_HEAD || us_len > US_WIRE ? US_BAD : US_DONE;
        if (b[0])
            us_len = 0;
        us_answer(3, b, 1);
        break;
    case 4:                              /* in order; the same piece again (its answer was lost) is fine */
        at = n > 3u ? us_rx[1] + us_rx[2] * 128u : US_WIRE;
        b[0] = US_BAD;
        if (at <= us_have && at + n - 3u <= us_len) {
            for (i = 3; i < n; i++)
                us_in[at + i - 3u] = us_rx[i];
            if (at + n - 3u > us_have)
                us_have = at + n - 3u;
            b[0] = US_DONE;
        }
        us_answer(4, b, 1);
        break;
    case 5:
        for (i = at = 0; i < us_have; i++)
            at = (at * 3u + us_in[i]) & 0x3FFFu;
        b[0] = US_BAD;
        if (n == 4u && k < US_N && at == us_rx[2] + us_rx[3] * 128u && us_unpack(&u))
            b[0] = (uint8_t)us_put(k, &u);
        us_len = us_have = 0;
        us_answer(5, b, 1);
        break;
    case 6:
        b[0] = k < US_N && us_at(k)->used ? (uint8_t)us_put(k, 0) : US_BAD;
        us_answer(6, b, 1);
        break;
    default: break;
    }
    us_rxn = 0;
}

void app_input_only(void) { input(1); }
void app_frame(void)
{
    if (go_to >= 0) {
        lesson_start(go_to);
        go_to = -1;
    }
    input(1);
    us_run();
    link_run();
    if (ui.scr == SC_STEP)
        step_run();                      /* (it may end the lesson: ask again below) */
    if (ui.scr == SC_BOOK)
        demo_run();
    if (ui.scr == SC_RESULT)
        result_run();
    if (edit_t && ui.now - edit_t > 2000u && !ui.keys && !r.pend)
        save();
    if (ui.scr == SC_MAP)
        draw_map();
    else if (ui.scr == SC_BOOK)
        draw_book();
    else if (ui.scr == SC_HELP)
        draw_help();
    else if (ui.scr == SC_LINK)
        draw_link();
    else if (ui.scr == SC_STEP)
        draw_step();
    else
        draw_result();
    lights();
    ann_tick(ui.now);
}

/* --------------------------------------------------------------- the tests --- */
#ifdef PLAT_HOST
static uint32_t bot_keys(void)           /* what a learner would hold down now */
{
    static uint32_t t, held, wrong;
    const step_t *s = r.s;
    uint32_t dt = ui.now - t, want = 0;
    if (ui.scr != SC_STEP || r.done_t || s->type == S_SAY || demo.t || r.wait)
        return held = 0;
    if (s->type == S_TAP) {
        const tap_t *tp = s->p;
        uint32_t i, l;
        for (l = 0; l < tp->lanes; l++)
            for (i = 0; i < tp->bars * 16u; i++)
                if ((tp->hit[l] >> (i & 15u) & 1u) && !r.tap[l][i] && pos_ms() >= (int32_t)i * ms_per_step())
                    want |= bot == 2 && (i & 4u) ? 0u : l ? 1u << 20 : 1u << 2;
        return held = want;
    }
    if (s->type == S_CHORD)
        return dt < 200u ? held : (t = ui.now, held = held ? 0u : targets());
    if (dt < 120u)
        return held;
    t = ui.now;
    if (held)
        return held = 0;
    if (s->type == S_GRID || (s->type == S_EDIT && s->a < 2)) {
        const uint16_t *w = s->type == S_GRID && s->p ? s->p : BEAT_ROCK;
        uint32_t i, miss = (uint32_t)step_row() ^ (s->type == S_EDIT && s->a == 1 ? 0x0909u : s->type == S_GRID && s->b ? bass_mask(s->p) : w[r.sel]);
        for (i = 0; i < 16u; i++)
            if (miss >> i & 1u)
                return held = 1u << WHITE_K[i];
        if (s->type == S_GRID && r.sel < 3)
            turn(EN_K1, 1);
        return 0;
    }
    if (s->type == S_MIX) {
        int i;
        for (i = 0; i < 4; i++)
            if (r.kv[i] < MARK[i])
                turn(EN_K1 + i, 1);
        return 0;
    }
    if (s->type == S_KNOB) {
        const knob_t *k = s->p;
        int i;
        for (i = 0; i < s->a; i++)
            if (r.kv[i] / 2 != k[i].target / 2)
                turn(EN_K1 + i, r.kv[i] < k[i].target ? 1 : -1);
        return 0;
    }
    if (s->type == S_SEQ && s->b && pos_ms() < seq_start(r.n) * ms_per_step())
        return 0;
    if (s->type == S_DUO) {              /* on a MIDI keyboard: down now, up at its next turn */
        static int down[4], n;
        int i, code = duo_left() ? left()->t[r.ln].note : 0;
#define BOT_MIDI(st, note) (mq[mq_w % MQN] = (uint32_t)(st) << 8 | (uint32_t)(note) << 16 | 90u << 24, mq_w++)
        for (; n; n--)
            BOT_MIDI(0x80, down[n - 1]);
        if (duo_right() && (s->b != 1u || pos_ms() >= seq_start(r.n) * ms_per_step()))
            down[n++] = seq_note()->note + up() + (bot == 2 && (wrong ^= 1u));
        for (i = 0; code && i < 3 && (s->b != 1u || pos_ms() >= left_start(r.ln) * ms_per_step()); i++)
            if (!(r.lgot >> i & 1) && (!i || !ui.one))
                down[n++] = left_note(code, i);
        for (i = 0; i < n; i++)
            BOT_MIDI(0x90, down[i]);
        return 0;
    }
    if (s->type == S_KEY)
        want = pc_keys(((const uint8_t *)s->p)[r.n]);
    else if (s->type == S_ECHO)
        want = 1u << (r.phrase[r.listen] - KEY0);
    else if (s->type == S_EAR)
        want = r.answer ? 1u << 20 : 1u << 2;
    else if (s->type == S_FREE)
        want = 1u << 7;
    else if (s->type == S_SEQ)           /* (it reads) */
        want = r.n < ((const tune_t *)s->p)->n ? 1u << (seq_note()->note - KEY0) : 0;
    else if (s->type == S_JAM && s->b && (eng_pos() < 0 || eng_pos() >> 13 & 1))
        want = 0;
    else
        want = targets();
    want &= 0u - want;                   /* one key */
    if (bot == 2 && want && !(wrong ^= 1u))
        want = s->type == S_EAR ? want ^ (1u << 20 | 1u << 2) : want << 1;
    return held = want;
}

int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "left")) { *got = r.ln; return 1; }
    if (!strcmp(what, "steps")) { *got = r.l ? r.l->n : 0; return 1; }
    if (!strcmp(what, "songs")) { int i; for (*got = 0, i = 0; i < (int)US_N; i++) *got += play_ok(USB0 + i); return 1; }
    if (!strcmp(what, "last")) { *got = ui.sel < MIX0 && ui.sel >= SONG0 && book_line((int)ui.sel) == book_n() - 1; return 1; }
    if (!strcmp(what, "staff")) { *got = (sv.bt & SV_STAFF) != 0; return 1; }
    if (!strcmp(what, "light")) { *got = bits(targets()) + bits((uint32_t)(in_duo() ? duo_keys() : 0)) + bits((uint32_t)((in_duo() ? duo_keys() : 0) >> 32)); return 1; }
    if (!strcmp(what, "part")) { *got = pr.part; return 1; }
    if (!strcmp(what, "speed")) { *got = ui.scr == SC_STEP && (r.s->type == S_SEQ || r.s->type == S_DUO) ? r.s->a : -1; return 1; }
    if (!strcmp(what, "notes")) { *got = ui.scr == SC_STEP && r.s->type == S_SEQ ? ((const tune_t *)r.s->p)->n : -1; return 1; }
    if (!strncmp(what, "stars", 5))      /* starsN: lesson N's */
        *got = *star_of(atoi(what + 5) % NPLAY);
    else if (!strcmp(what, "row"))
        *got = (int)step_row();
    else if (!strcmp(what, "sound"))
        *got = tune_sound();
    else if (!strcmp(what, "mysound"))
        *got = sv.sound;
    else if (!strcmp(what, "lag"))       /* ms the picture waits for the headphones */
        *got = (int)ui.lag;
    else if (!strcmp(what, "line"))      /* the Connect screen's */
        *got = lk.sel;
    else if (!strcmp(what, "screen"))
        *got = ui.scr;
    else if (!strcmp(what, "lesson"))
        *got = (int)ui.sel;
    else if (!strcmp(what, "step"))
        *got = r.step;
    else if (!strcmp(what, "done"))
        *got = r.n;
    else if (!strcmp(what, "good"))
        *got = r.good;
    else if (!strcmp(what, "miss"))
        *got = r.miss;
    else if (!strcmp(what, "kick"))
        *got = sv.trk.drum[0];
    else if (!strcmp(what, "mel")) {
        uint32_t i;
        for (*got = 0, i = 0; i < LOOP_STEPS; i++)
            *got += sv.trk.mel[i] != 0;
    } else if (!strcmp(what, "textfit")) {           /* the most lines any lesson's words take: 3 fit */
        uint32_t i, j;
        *got = 0;
        for (i = 0; i < NPLAY; i++)
            for (j = 0; play_ok((int)i) && j < lesson_make((int)i)->n; j++) {
                const step_t *s = &lesson_make((int)i)->s[j];
                int waits = s->type == S_SAY || s->type == S_EDIT || s->type == S_MIX || (s->type == S_GRID && !s->p);
                int n = para(0, 0, waits ? 224 : 226, 16, &FONT_S, s->txt, 0, 0);
                if (waits && n == 3 && para_last > 172)
                    n = 4;               /* under the PLAY sign */
                if (n > *got)
                    *got = n;
                if (n > 3)
                    printf("  too long, lesson %u step %u: %s\n", i, j, s->txt);
            }
    } else
        return 0;
    return 1;
}
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d)
{
    (void)c, (void)d;
    if (!strcmp(cmd, "bot"))             /* bot 0 off, 1 right, 2 clumsy */
        bot = atoi(a);
    else if (!strcmp(cmd, "goto"))
        go_to = atoi(a);
    else if (!strcmp(cmd, "oldsave"))    /* what a version without songs wrote: the save, less the end */
        plat_store_save(OBJ_SAVE, &sv, atoi(a) ? offsetof(save_t, fav) : offsetof(save_t, more));   /* (1: 0.2's, songs but no sounds) */
    else if (!strcmp(cmd, "mid")) {      /* mid B N: button B goes down at the n-th strip drawn from now */
        mid_b = 1u << atoi(a);
        mid_n = atoi(b);
        run_ms(120);
        mid_n = 0;
        held_btn &= ~mid_b;
        run_ms(40);
    } else if (!strcmp(cmd, "battery")) {   /* battery N: 0 empty .. 3 full, 4 on USB, -1 not read, -2 the simulator's */
        bat_test = atoi(a);
    } else if (!strcmp(cmd, "junk")) {   /* junk SEED: a damaged save of any length, sometimes with the right start */
        static uint32_t j[(sizeof(save_t) + 64u) / 4u];
        static const uint16_t LEN[6] = {offsetof(save_t, more), offsetof(save_t, fav), sizeof(save_t), 0, 7, sizeof j};
        uint32_t i, k;
        mk_s = (uint32_t)atoi(a) * 2654435761u | 1u;
        k = mk(4);
        for (i = 0; i < sizeof j / 4u; i++)
            j[i] = mk(0xFFFFFFFFu);
        if (k)
            memcpy(j, &sv, k == 1u ? 4u : sizeof sv);
        for (i = 0; k == 2u && i < 6u; i++)
            ((uint8_t *)j)[4u + mk(sizeof sv - 4u)] = (uint8_t)mk(256);
        plat_store_save(OBJ_SAVE, j, LEN[mk(6)]);
        for (i = 0; i < 2u; i++) {       /* the songs sent: noise, or good ones with a few bytes gone wrong */
            static ustore_t b;
            uint32_t q;
            for (q = 0; q < sizeof b; q++)
                ((uint8_t *)&b)[q] = (uint8_t)mk(k == 3u ? 256 : 1);
            b.magic = US_MAGIC;
            for (q = 0; k != 3u && q < US_EACH; q++) {
                usong_t *u = &b.s[q];
                uint32_t z;
                u->used = 1, u->bpm = (uint8_t)(40u + mk(161)), u->bar = (uint8_t)(2u + mk(15)), u->drums = (uint8_t)mk(3), u->level = 1, u->n = (uint8_t)(4u + mk(247)), u->nleft = (uint8_t)mk(65), u->name[0] = 'A';
                for (z = 0; z < US_NOTES; z++)
                    u->t[z].note = mk(6) ? (uint8_t)(53u + mk(27)) : 0, u->t[z].len = (uint8_t)(1u + mk(mk(9) ? 6 : 64));
                for (z = 0; z < US_LEFT; z++)
                    u->left[z].note = (uint8_t)mk(25), u->left[z].len = (uint8_t)(1u + mk(mk(9) ? 8 : 64));
                for (z = mk(3); z; z--)
                    ((uint8_t *)u)[mk(sizeof *u)] = (uint8_t)mk(256);
            }
            plat_store_save(i ? OBJ_SONGS1 : OBJ_SONGS0, &b, mk(5) ? sizeof b : mk(sizeof b));
        }
        mk_s = 0;
    } else if (!strcmp(cmd, "monkey")) { /* monkey SEED MS: random hands on everything, and lessons begun at random */
        int ms = atoi(b), was = bot;
        mk_s = (uint32_t)atoi(a) * 2654435761u | 1u;
        mk_home = 1u + mk(60);
        mk_calm = mk(3) ? 1u + mk(60) : 1u;   /* a calm one stays in a lesson, mostly plays */
        for (; ms > 0; ms--) {
            if (!mk(mk_calm > 1u ? 30000 : 6000)) {
                int k = (int)mk(8);
                go_to = (int)mk(NPLAY);
                run_ms(20);
                while (k-- && ui.scr == SC_STEP)
                    jump(1);
            }
            if (!mk(3000))
                bot = (int)mk(3);
            if (!mk(500))
                bat_test = (int)mk(7) - 2;
            monkey_poke(120);
            run_ms(1);
            if (ui.sel < 0 || ui.sel >= NPLAY || !play_ok((int)ui.sel) || (ui.scr == SC_STEP && (r.step < 0 || r.step >= r.l->n || (r.s != &r.l->s[r.step] && r.s != &pr.s)))) {
                printf("FAIL monkey: screen %d, play %d, step %d\n", ui.scr, (int)ui.sel, r.step);
                exit(1);
            }
        }
        mk_s = 0;
        bat_test = -2;
        held_btn = held_keys = 0;
        bot = was;
        run_ms(200);
    } else if (!strcmp(cmd, "until")) {      /* until PLAY STEP: the bot plays on until that step is just finished */
        int ms = 0;
        while (ms++ < 400000 && !(ui.scr == SC_STEP && ui.sel == atoi(a) && r.step == atoi(b) && r.done_t))
            run_ms(1);
        if (ms >= 400000) {
            printf("FAIL until: step %s not finished\n", b);
            exit(1);
        }
    } else if (!strcmp(cmd, "finish")) {   /* finish L: the bot plays lesson L through, pressing PLAY where it is asked */
        int l = atoi(a), was = bot, ms = 0;
        if (!bot)
            bot = 1;
        go_to = l;
        run_ms(40);
        while (ui.scr == SC_STEP && ms < 400000) {
            int waits = r.s->type == S_SAY || (r.s->type == S_EDIT && edit_full()) || (r.s->type == S_MIX && r.kv[3] >= MARK[3]) ||
                        (r.s->type == S_GRID && !r.s->p && bits(work.drum[0] | work.drum[1] << 16) + bits(work.drum[2]) >= 8);
            run_ms(300);
            ms += 300;
            if (waits && ui.scr == SC_STEP) {
                held_btn = 1u << B_PLAY;
                run_ms(40);
                held_btn = 0;
                run_ms(40);
            }
        }
        printf("  lesson %2d %-16s %3d s  good %d miss %d  stars %d%s\n", l, play_name(l), ms / 1000, r.good, r.miss, ui.stars, ui.scr == SC_RESULT ? "" : "  STUCK");
        run_ms(2500);
        bot = was;
    } else
        return 0;
    return 1;
}
#endif
