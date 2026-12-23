/* HUE-1's sound engine (engine.h). Compiled at -O2; eng_render runs in the audio interrupt. */
#include "engine.h"
#include "plat.h"
#include "fastmath.h"

#define SR 44100.0f
#define NV 12u
#define CHUNK 16u                        /* envelopes move once a chunk, with a ramp between */

const patch_t PATCH[NPATCH] = {
    /*           ratio index  idec  isus   att    dec   sus   rel  gain */
    [P_KEYS]  = {1.0f, 1.5f, 0.50f, 0.15f, 0.003f, 1.1f, 0.18f, 0.22f, 1.0f},
    [P_BELL]  = {3.5f, 2.2f, 1.20f, 0.10f, 0.002f, 1.6f, 0.00f, 0.90f, 0.8f},
    [P_ORGAN] = {2.0f, 1.1f, 1.00f, 1.00f, 0.012f, 0.3f, 0.85f, 0.08f, 0.7f},
    [P_BASS]  = {1.0f, 2.6f, 0.16f, 0.12f, 0.003f, 0.5f, 0.35f, 0.08f, 1.3f},
    [P_PLUCK] = {3.0f, 2.0f, 0.06f, 0.00f, 0.002f, 0.4f, 0.00f, 0.15f, 1.1f},
    [P_FLUTE] = {1.0f, 0.25f, 0.5f, 1.00f, 0.060f, 0.3f, 0.90f, 0.12f, 0.9f},
    [P_PAD]   = {2.0f, 0.5f, 0.80f, 0.60f, 0.080f, 0.8f, 0.60f, 0.45f, 0.42f},
    [P_PIANO]    = {1.0f, 2.1f, 0.28f, 0.16f, 0.002f, 2.4f, 0.00f, 0.20f, 1.1f},
    [P_HARPSI]   = {3.0f, 2.6f, 0.90f, 0.30f, 0.001f, 1.3f, 0.00f, 0.10f, 0.7f},
    [P_MARIMBA]  = {4.0f, 1.3f, 0.04f, 0.00f, 0.002f, 0.45f, 0.00f, 0.25f, 1.3f},
    [P_BOX]      = {5.0f, 1.0f, 0.30f, 0.05f, 0.001f, 1.8f, 0.00f, 1.10f, 0.9f},
    [P_STRINGS]  = {1.0f, 1.5f, 1.00f, 0.85f, 0.110f, 0.6f, 0.85f, 0.40f, 0.6f},
    [P_BRASS]    = {1.0f, 3.2f, 0.35f, 0.65f, 0.035f, 0.4f, 0.80f, 0.14f, 0.65f},
    [P_CLARINET] = {2.0f, 1.6f, 0.40f, 0.85f, 0.030f, 0.4f, 0.88f, 0.12f, 0.7f},
    [P_GUITAR]   = {1.0f, 3.0f, 0.10f, 0.12f, 0.002f, 1.3f, 0.00f, 0.18f, 1.1f},
    [P_LEAD]     = {1.0f, 4.2f, 0.60f, 0.70f, 0.004f, 0.4f, 0.75f, 0.10f, 0.55f},
};
const char *const PATCH_NAME[NPATCH] = {"Keys", "Bell", "Organ", "Bass", "Pluck", "Flute", "Pad",
                                       "Piano", "Harpsichord", "Marimba", "Music box", "Strings", "Brass", "Clarinet", "Guitar", "Lead"};

patch_t eng_patch[NCH];
int16_t eng_scope[SCOPE_N];
volatile uint32_t eng_scope_w;
volatile float eng_level;

static int16_t sine[1025];
static int16_t echo[16384] PLAT_POOL;
static uint32_t echo_w;

enum { ST_OFF, ST_ATT, ST_DEC, ST_REL };
typedef struct {
    uint8_t st, ch, note;
    uint32_t cp, mp, ci, age;            /* phases, the pitch's step */
    float env, vel, menv, ainc, dcoef, rcoef, mcoef;
} voice_t;
static voice_t v[NV];
static uint32_t age;

static struct { float env[NDRUM + 1]; uint32_t ph[NDRUM + 1]; float t; float lp, lp2; uint32_t rnd, clap_n; } dr = {.rnd = 1u};

/* ---------------------------------------------------------------- events --- */
enum { EV_ON, EV_OFF, EV_DRUM, EV_QUIET, EV_START, EV_STOP };
typedef struct { uint8_t type, ch, a, b; float vel; } ev_t;
#define QN 256u
static volatile ev_t q[QN];
static volatile uint32_t q_w, q_r;
static const loop_t *volatile next_loop;
static volatile uint32_t next_layers;

static void push(int type, int ch, int a, int b, float vel)
{
    uint32_t w = q_w;
    if (w - q_r >= (type == EV_ON || type == EV_DRUM ? QN - 64u : QN))
        return;                          /* (the last places are for what ends a note or starts and stops the loop) */
    q[w % QN].type = (uint8_t)type;
    q[w % QN].ch = (uint8_t)ch;
    q[w % QN].a = (uint8_t)a;
    q[w % QN].b = (uint8_t)b;
    q[w % QN].vel = vel;
    q_w = w + 1u;
}
void eng_note(int ch, int note, float vel) { push(vel > 0.0f ? EV_ON : EV_OFF, ch, note, 0, vel); }
void eng_chord(int ch, int root, int third, float vel)
{
    eng_note(ch, root, vel);
    eng_note(ch, root + third, vel);
    eng_note(ch, root + 7, vel);
}
void eng_drum(int d, float vel) { push(EV_DRUM, 0, d, 0, vel); }
void eng_quiet(void) { push(EV_QUIET, 0, 0, 0, 0.0f); }

/* ----------------------------------------------------------------- voices --- */
static float coef(float seconds)         /* per chunk: a third of the way left after this long */
{
    return fm_expf(-(float)CHUNK / (SR * fm_maxf(seconds, 0.002f)));
}

static void v_on(int ch, int note, float vel)
{
    const patch_t *p = &eng_patch[ch];
    voice_t *b = &v[0];
    uint32_t i;
    for (i = 0; i < NV; i++) {           /* a free one, else the quietest let go, else the oldest */
        voice_t *x = &v[i];
        if (x->st != ST_OFF && x->note == note && x->ch == ch && x->st != ST_REL)
            x->st = ST_REL;
        if (x->st == ST_OFF) {
            b = x;
            break;
        }
        if ((x->st == ST_REL) != (b->st == ST_REL) ? x->st == ST_REL : x->age < b->age)
            b = x;
    }
    if (b->st == ST_OFF)
        b->env = 0.0f;                   /* (a stolen one starts from where it is: no click) */
    b->ch = (uint8_t)ch;
    b->note = (uint8_t)note;
    b->st = ST_ATT;
    b->vel = vel;
    b->menv = 1.0f;
    b->cp = b->mp = 0;
    b->ci = (uint32_t)(440.0f * fm_exp2f((float)(note - 69) / 12.0f) * 97391.55f);
    b->ainc = (float)CHUNK / (SR * fm_maxf(p->att, 0.001f));
    b->dcoef = coef(p->dec * 0.5f);
    b->rcoef = coef(p->rel * 0.35f);
    b->mcoef = coef(p->idec);
    b->age = ++age;
}

static void v_off(int ch, int note)
{
    uint32_t i;
    for (i = 0; i < NV; i++)
        if (v[i].st != ST_OFF && v[i].ch == ch && (note < 0 || v[i].note == note))
            v[i].st = ST_REL;
}

static inline int32_t sin15(uint32_t p)
{
    uint32_t i = p >> 22;
    int32_t a = sine[i], b = sine[i + 1u];
    return a + (((b - a) * (int32_t)((p >> 12) & 1023u)) >> 10);
}

static void voice_run(voice_t *x, float *out, uint32_t n)
{
    const patch_t *p = &eng_patch[x->ch];
    uint32_t cp = x->cp, mp = x->mp, ci = x->ci, mi = (uint32_t)fm_minf((float)ci * p->ratio, 2.1e9f);   /* (the top notes: kept in range) */
    float amp = x->vel * p->gain * (0.20f / 32768.0f);
    while (n) {
        uint32_t c = n < CHUNK ? n : CHUNK, i;
        float e0 = x->env, e1, de, idx = p->index * (p->isus + (1.0f - p->isus) * x->menv);
        if (ci > 136000000u)             /* over E6 the shaking eases off, or its overtones fold back (a full keyboard goes there) */
            idx *= 136000000.0f / (float)ci;
        uint32_t k = (uint32_t)(idx * 20861.0f);   /* 2^32 / 2pi / 32767: the product wraps as a phase does */
        if (x->st == ST_ATT) {
            e1 = e0 + x->ainc;
            if (e1 >= 1.0f) {
                e1 = 1.0f;
                x->st = ST_DEC;
            }
        } else if (x->st == ST_DEC) {
            e1 = p->sus + (e0 - p->sus) * x->dcoef;
        } else {
            e1 = e0 * x->rcoef;
        }
        x->menv *= x->mcoef;
        de = (e1 - e0) / (float)c;
        for (i = 0; i < c; i++) {
            uint32_t m = (uint32_t)sin15(mp) * k;
            out[i] += (float)sin15(cp + m) * e0 * amp;
            e0 += de;
            cp += ci;
            mp += mi;
        }
        x->env = e1;
        out += c;
        n -= c;
        if (e1 < 0.0004f && x->st != ST_ATT) {
            x->st = ST_OFF;
            break;
        }
    }
    x->cp = cp;
    x->mp = mp;
}

/* ------------------------------------------------------------------ drums --- */
static void d_hit(uint32_t d, float vel)
{
    if (d > D_CLICK)
        return;
    dr.env[d] = vel;
    dr.ph[d] = 0;
    if (d == D_KICK)
        dr.t = 1.0f;
    if (d == D_CLAP)
        dr.clap_n = 0;
}

static void drums_run(float *out, uint32_t n)
{
    uint32_t i;
    if (dr.env[0] + dr.env[1] + dr.env[2] + dr.env[3] + dr.env[4] < 0.0005f)
        return;
    for (i = 0; i < n; i++) {
        float nz, hp, s = 0.0f;
        dr.rnd = dr.rnd * 1664525u + 1013904223u;
        nz = (float)(int32_t)dr.rnd * (1.0f / 2147483648.0f);
        dr.lp += (nz - dr.lp) * 0.55f;
        hp = nz - dr.lp;                 /* bright noise */
        dr.lp2 += (nz - dr.lp2) * 0.18f;
        dr.ph[0] += (uint32_t)((46.0f + 150.0f * dr.t * dr.t) * 97391.55f);
        dr.t *= 0.99925f;
        s += (float)sin15(dr.ph[0]) * (1.0f / 32768.0f) * dr.env[0] * 0.75f;
        dr.env[0] *= 0.99986f;
        dr.ph[1] += (uint32_t)(188.0f * 97391.55f);
        s += ((float)sin15(dr.ph[1]) * (0.35f / 32768.0f) + (hp * 0.5f + dr.lp2 * 0.6f)) * dr.env[1] * 0.42f;
        dr.env[1] *= 0.99955f;
        s += hp * dr.env[2] * 0.24f;
        dr.env[2] *= 0.9984f;
        dr.clap_n++;
        s += (nz - dr.lp2) * dr.env[3] * 0.32f * (dr.clap_n < 1300u && (dr.clap_n / 220u & 1u) ? 0.2f : 1.0f);
        dr.env[3] *= 0.9994f;
        dr.ph[4] += (uint32_t)(1320.0f * 97391.55f);
        s += (float)sin15(dr.ph[4]) * (1.0f / 32768.0f) * dr.env[4] * 0.22f;
        dr.env[4] *= 0.9975f;
        out[i] += s;
    }
}

/* -------------------------------------------------------------- sequencer --- */
static struct {
    const loop_t *loop;
    int32_t step;                        /* the step sounding; negative: the count-in */
    uint32_t left, len;                  /* samples to the next step, a step's length */
    int bass, mel, mel_age;
} sq = {.bass = -1, .mel = -1};
static volatile uint32_t sq_layers;
volatile float eng_drums = 1.0f;
static volatile int32_t sq_pos;
static volatile uint8_t sq_on;
#define WAS 128u                         /* the last 0.74 s, a block each: what late headphones are playing now */
static volatile int32_t was_pos[WAS];
static float was_level[WAS];
static volatile uint32_t was_w, lag_n;

static uint32_t step_len(uint32_t bpm) { return (uint32_t)(SR * 15.0f) / (bpm < 40u ? 40u : bpm); }

int triad_note(int degree, int voice)
{
    static const uint8_t W[7] = {0, 2, 4, 5, 7, 9, 11};
    int d = degree + 2 * voice;
    return W[d % 7] + 12 * (d / 7);
}

static void sq_release(void)
{
    v_off(CH_CHORD, -1);
    v_off(CH_BASS, -1);
    v_off(CH_MEL, -1);
    sq.bass = sq.mel = -1;
}

static void sq_step(void)                /* the notes of step sq.step */
{
    const loop_t *l = sq.loop;
    uint32_t s = (uint32_t)(sq.step + 1024) & 15u, bar = (uint32_t)(sq.step >> 4) & 3u, d, ly = sq_layers;
    int deg = l->chord[bar], b, m;
    if (((ly & L_CLICK) || sq.step < 0) && (s & 3u) == 0)
        d_hit(D_CLICK, s ? 0.55f : 1.0f);
    if (sq.step < 0)
        return;
    if (ly & L_DRUM)
        for (d = 0; d < NDRUM; d++)
            if (l->drum[d] >> s & 1u)
                d_hit(d, (d == D_HAT && (s & 3u) ? 0.6f : 0.9f) * eng_drums);
    if (s == 0)
        v_off(CH_CHORD, -1);
    if ((ly & L_CHORD) && s == 0 && deg < 7)
        for (d = 0; d < 3u; d++)
            v_on(CH_CHORD, 48 + triad_note(deg, (int)d), 0.7f);
    b = (ly & L_BASS) ? l->bass[s] : -1;
    if (sq.bass >= 0) {                  /* a bass note lasts a step */
        v_off(CH_BASS, sq.bass);
        sq.bass = -1;
    }
    if (b >= 0) {
        sq.bass = 36 + (deg < 7 ? triad_note(deg, 0) : 0) + b;
        v_on(CH_BASS, sq.bass, 0.8f);
    }
    m = (ly & L_MEL) ? l->mel[(uint32_t)sq.step % LOOP_STEPS] : 0;
    if (sq.mel >= 0 && (m || ++sq.mel_age >= 3)) {
        v_off(CH_MEL, sq.mel);
        sq.mel = -1;
    }
    if (m) {
        sq.mel = m;
        sq.mel_age = 0;
        v_on(CH_MEL, m, 0.8f);
    }
}

void eng_start(const loop_t *l, uint32_t layers, int count_in_bars)
{
    next_loop = l;
    next_layers = layers;
    sq_pos = -count_in_bars * 16 * 256;
    sq_on = 1;
    push(EV_START, count_in_bars, 0, 0, 0.0f);
    {   /* the loop before is forgotten: this one is at its start until it is heard */
        uint32_t i;
        for (i = 0; i < WAS; i++)
            was_pos[i] = -count_in_bars * 16 * 256;
    }
}
void eng_stop(void)
{
    sq_on = 0;
    push(EV_STOP, 0, 0, 0, 0.0f);
}
void eng_layers(uint32_t layers) { sq_layers = layers; }
int eng_running(void) { return sq_on; }
int32_t eng_pos(void) { return lag_n ? was_pos[(was_w - 1u - lag_n) % WAS] : sq_pos; }
void eng_lag(uint32_t ms)
{
    uint32_t n = ms * 441u / (APP_BLOCK_MAX * 10u);
    lag_n = n < WAS - 2u ? n : WAS - 2u;
}

/* ----------------------------------------------------------------- render --- */
static void events(void)
{
    while (q_r != q_w) {
        ev_t e;
        e.type = q[q_r % QN].type;
        e.ch = q[q_r % QN].ch;
        e.a = q[q_r % QN].a;
        e.vel = q[q_r % QN].vel;
        q_r++;
        if (e.type == EV_ON)
            v_on(e.ch, e.a, e.vel);
        else if (e.type == EV_OFF)
            v_off(e.ch, e.a);
        else if (e.type == EV_DRUM)
            d_hit(e.a, e.vel);
        else if (e.type == EV_QUIET) {
            uint32_t c;
            for (c = 0; c < NCH; c++)
                v_off((int)c, -1);
        } else if (e.type == EV_START) {
            sq_release();
            sq.loop = next_loop;
            sq_layers = next_layers;
            sq.step = -(int32_t)e.ch * 16;
            sq.left = sq.len = step_len(sq.loop->bpm);
            sq_step();
        } else if (e.type == EV_STOP) {
            sq_release();
            sq.loop = 0;
        }
    }
}

void eng_render(int32_t *lr, uint32_t n, float gain)
{
    static float g_now, level;
    static float mix[APP_BLOCK_MAX];
    uint32_t i, k, done = 0;
    float peak = 0.0f;
    events();
    if (n > APP_BLOCK_MAX)
        n = APP_BLOCK_MAX;
    for (i = 0; i < n; i++)
        mix[i] = 0.0f;
    while (done < n) {                   /* cut at each step, so a step lands on its sample */
        uint32_t seg = n - done;
        if (sq.loop && sq.left < seg)
            seg = sq.left;
        for (k = 0; k < NV; k++)
            if (v[k].st != ST_OFF)
                voice_run(&v[k], mix + done, seg);
        drums_run(mix + done, seg);
        done += seg;
        if (sq.loop && (sq.left -= seg) == 0) {
            sq.step++;
            sq.left = sq.len = step_len(sq.loop->bpm);
            sq_step();
        }
    }
    if (sq.loop)
        sq_pos = sq.step * 256 + (int32_t)((sq.len - sq.left) * 256u / sq.len);
    for (i = 0; i < n; i++) {
        float x = fm_tanhf(mix[i]), ea, eb;
        int32_t w;
        uint32_t e = echo_w++;
        g_now += (gain - g_now) * 0.004f;
        ea = (float)echo[(e - 8820u) & 16383u] * (1.0f / 32768.0f);
        eb = (float)echo[(e - 13230u) & 16383u] * (1.0f / 32768.0f);
        w = (int32_t)((x * 0.30f + eb * 0.32f) * 32767.0f);
        echo[e & 16383u] = (int16_t)(w > 32767 ? 32767 : w < -32767 ? -32767 : w);
        if (!(e & 1u)) {
            eng_scope[(e >> 1) % SCOPE_N] = (int16_t)(x * 32000.0f);
            eng_scope_w = e >> 1;
        }
        peak = fm_maxf(peak, fm_fabsf(x));
        lr[2u * i] = (int32_t)((x + ea * 0.55f) * 0.72f * g_now);
        lr[2u * i + 1u] = (int32_t)((x + eb * 0.55f) * 0.72f * g_now);
    }
    level += (peak - level) * (peak > level ? 0.6f : 0.12f);
    was_pos[was_w % WAS] = sq_pos;
    was_level[was_w % WAS] = level;
    was_w++;
    eng_level = was_level[(was_w - 1u - lag_n) % WAS];
}

void eng_kill(void)
{
    uint32_t i;
    q_r = q_w;
    sq.loop = 0;
    sq_on = 0;
    for (i = 0; i < NV; i++)
        v[i].st = ST_OFF;
    for (i = 0; i <= NDRUM; i++)
        dr.env[i] = 0.0f;
    for (i = 0; i < 16384u; i++)
        echo[i] = 0;
}

void eng_init(void)
{
    uint32_t i;
    for (i = 0; i <= 1024u; i++)
        sine[i] = (int16_t)(32767.0f * fm_sin_turns((float)(i & 1023u) / 1024.0f));
    eng_patch[CH_PLAYER] = eng_patch[CH_GUIDE] = eng_patch[CH_MEL] = PATCH[P_KEYS];
    eng_patch[CH_CHORD] = PATCH[P_PAD];
    eng_patch[CH_BASS] = PATCH[P_BASS];
}
