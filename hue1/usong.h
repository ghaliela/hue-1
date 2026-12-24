/* Songs sent from the web page over USB: eight places, ids USB0.., kept in two store objects of four. The song's bytes on
 * the wire and the messages are in web/songs-usb.js too. Everything that comes in, from the cable or from the flash, goes
 * through us_ok before it is played. */
#pragma once
#define US_N 8u
#define US_EACH 4u                       /* songs a store object */
#define US_NOTES 250u
#define US_LEFT 64u
#define US_HEAD 73u                      /* bytes on the wire before the notes */
#define US_WIRE (US_HEAD + 2u * (US_NOTES + US_LEFT))
#define US_MAGIC 0x31534E47u             /* "GNS1" */
typedef struct {
    uint8_t used, bpm, bar, drums, level, sound, n, nleft;
    char name[22], by[42];
    tnote_t t[US_NOTES], left[US_LEFT];
} usong_t;
typedef struct { uint32_t magic; usong_t s[US_EACH]; } ustore_t;
_Static_assert(sizeof(usong_t) == 700 && sizeof(ustore_t) == 2804 && sizeof(ustore_t) <= PLAT_STORE_MAX, "the songs' place in the flash");
static ustore_t us[US_N / US_EACH] PLAT_POOL;
static song_t us_song[US_N];
static usong_t *us_at(uint32_t i) { return &us[i / US_EACH].s[i % US_EACH]; }

static int us_text(const char *s, uint32_t size)     /* plain letters, ended */
{
    uint32_t i;
    for (i = 0; i < size && s[i]; i++)
        if (s[i] < ' ' || s[i] > '~')
            return 0;
    return i < size;
}
static int us_ok(const usong_t *u)
{
    uint32_t i;
    if (u->used != 1u || u->bpm < 40u || u->bpm > 200u || u->bar < 2u || u->bar > 16u || u->drums > 2u || u->level < 1u || u->level > 3u ||
        u->sound >= NPATCH || u->n < 4u || u->n > US_NOTES || u->nleft > US_LEFT || !u->name[0] || !us_text(u->name, sizeof u->name) || !us_text(u->by, sizeof u->by))
        return 0;
    for (i = 0; i < u->n; i++)
        if ((u->t[i].note && (u->t[i].note < 53u || u->t[i].note > 79u)) || u->t[i].len < 1u || u->t[i].len > 64u)
            return 0;
    for (i = 0; i < u->nleft; i++)
        if (u->left[i].note > 24u || u->left[i].len < 1u || u->left[i].len > 64u)
            return 0;
    for (i = 0; i < u->n && !u->t[i].note; i++)
        ;
    return i < u->n;                     /* (a note somewhere) */
}
static void us_link(uint32_t i)          /* place i as a song like the others */
{
    const usong_t *u = us_at(i);
    us_song[i] = (song_t){u->name, u->by, {u->n, u->bpm, u->t}, u->drums, u->level, u->sound, u->bar, {u->nleft, u->bpm, u->left}};
}
static void us_wipe(uint32_t i)
{
    uint32_t k;
    for (k = 0; k < sizeof(usong_t); k++)
        ((uint8_t *)us_at(i))[k] = 0;
}
static void us_load(void)
{
    static const uint8_t OBJ[US_N / US_EACH] = {OBJ_SONGS0, OBJ_SONGS1};
    uint32_t i, o;
    for (o = 0; o < US_N / US_EACH; o++) {
        int got = plat_store_load(OBJ[o], &us[o], sizeof us[o]), ok = got == (int)sizeof us[o] && us[o].magic == US_MAGIC;
        us[o].magic = US_MAGIC;
        for (i = o * US_EACH; i < (o + 1u) * US_EACH; i++) {
            if (!ok || !us_ok(us_at(i)))
                us_wipe(i);
            us_link(i);
        }
    }
}

/* ---- the messages: F0 7D 48 55, a command, its bytes, F7. Each is answered, F0 7D 48 55 (40 + the command) .. F7
 *   1                      which places are used: version, places, a bit each (two bytes of 7)
 *   2 place                the place, its name
 *   3 length (two of 7)    a song starts
 *   4 at (two of 7) bytes  a piece of it
 *   5 place sum (two of 7) that was all: checked and kept
 *   6 place                taken out
 * An answer's first byte is 0 for done, else why not. */
enum { US_DONE, US_BAD, US_NOSAVE };
static uint8_t us_rx[160], us_in[US_WIRE];
static volatile uint32_t us_rxn;         /* a message waits */
static uint32_t us_len, us_have;
int app_sysex(const uint8_t *p, uint32_t n)          /* only taken here: this can be called while a screen is being drawn */
{
    uint32_t i;
    if (n < 4u || p[0] != 0x7Du || p[1] != 0x48u || p[2] != 0x55u)
        return 0;
    if (!us_rxn && n - 3u <= sizeof us_rx) {         /* (one at a time: the page waits for each answer) */
        for (i = 3; i < n; i++)
            us_rx[i - 3u] = p[i];
        us_rxn = n - 3u;
    }
    return 1;
}
static void us_answer(uint32_t cmd, const uint8_t *b, uint32_t n)
{
    uint8_t f[40] = {0xF0, 0x7D, 0x48, 0x55, (uint8_t)(0x40u + cmd)};
    uint32_t i;
    for (i = 0; i < n && i < sizeof f - 6u; i++)
        f[5u + i] = b[i] & 127u;
    f[5u + i] = 0xF7;
    (void)plat_sysex_send(f, 6u + i);
}
static int us_unpack(usong_t *u)         /* us_in to a song: 1 good */
{
    const uint8_t *p = us_in;
    uint32_t i, n;
    if (us_len < US_HEAD || us_have != us_len)
        return 0;
    n = p[6] + p[7] * 128u;
    if (n > US_NOTES || p[8] > US_LEFT || us_len != US_HEAD + 2u * (n + p[8]))
        return 0;
    for (i = 0; i < sizeof *u; i++)
        ((uint8_t *)u)[i] = 0;
    i = p[0] + p[1] * 128u;
    u->bpm = i > 255u ? 0u : (uint8_t)i;
    u->used = 1;
    u->bar = p[2], u->drums = p[3], u->level = p[4], u->sound = p[5], u->n = (uint8_t)n, u->nleft = p[8];
    for (i = 0; i < sizeof u->name; i++)
        u->name[i] = (char)p[9u + i];
    for (i = 0; i < sizeof u->by; i++)
        u->by[i] = (char)p[31u + i];
    for (i = 0; i < n + u->nleft; i++) {
        tnote_t *t = i < n ? &u->t[i] : &u->left[i - n];
        t->note = p[US_HEAD + 2u * i];
        t->len = p[US_HEAD + 2u * i + 1u];
    }
    return us_ok(u);
}
