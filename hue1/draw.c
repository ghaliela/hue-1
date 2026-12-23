/* HUE-1's drawing: the note colours, soft shapes, Hum, the keyboard strip. On fm1-base's canvas (device/gfx.c),
 * part of the unity build. */

#define INK RGB(11, 13, 26)
#define RAISED RGB(27, 31, 58)
#define EDGE RGB(52, 58, 98)
#define TEXT RGB(244, 242, 255)
#define MUTED RGB(154, 160, 198)
static const uint16_t HUE[12] = {
    RGB(255, 77, 77), RGB(255, 122, 69), RGB(255, 159, 46), RGB(255, 194, 51), RGB(255, 225, 74), RGB(111, 224, 90),
    RGB(53, 211, 154), RGB(46, 211, 217), RGB(63, 163, 255), RGB(91, 124, 255), RGB(142, 107, 255), RGB(210, 100, 255)};
static const char *const NOTE[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const uint8_t WHITE_K[16] = PLAT_WHITE_KEYS, BLACK_K[11] = PLAT_BLACK_KEYS;
static const uint8_t BLACK_AT[11] = {0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14};   /* the white key each black one follows */
#define KEY0 53                          /* key 0 is F3 */

/* The canvas to the screen at row y: only what changed, eight rows at a time, the keys read between them. A whole
 * screen takes the FM-1 20 to 77 ms to send; a tap in time cannot wait for that. */
#define STRIP 8u
static uint16_t shown[240 * 240] PLAT_POOL, band_px[2][240 * STRIP] PLAT_POOL;
static void input_in_draw(void);
static void show(uint32_t y0)
{
    static uint32_t turn_b;
    uint32_t y, b, x;
    for (y = 0; y < cv_h; y += STRIP) {
        uint32_t lo = 240u, hi = 0, h = cv_h - y < STRIP ? cv_h - y : STRIP, n = 0;
        uint16_t *t = band_px[turn_b & 1u];
        for (b = 0; b < h; b++) {
            const uint16_t *c = cv_px + (y + b) * 240u;
            const uint16_t *o = shown + (y0 + y + b) * 240u;
            for (x = 0; x < lo; x++)
                if (c[x] != o[x])
                    lo = x;
            for (x = 240u; x > hi; x--)
                if (c[x - 1u] != o[x - 1u])
                    hi = x;
        }
        if (hi <= lo)
            continue;
        for (b = 0; b < h; b++)
            for (x = lo; x < hi; x++)
                shown[(y0 + y + b) * 240u + x] = t[n++] = cv_px[(y + b) * 240u + x];
        lcd_blit(lo, y0 + y, hi - lo, h, t);         /* (it waits for the band before: the other buffer) */
        turn_b++;
        plat_yield();                    /* Bluetooth's notes and packets go on while we draw */
        input_in_draw();
    }
}
static void show_reset(uint16_t c)       /* the screen is all c now */
{
    uint32_t i;
    for (i = 0; i < 240u * 240u; i++)
        shown[i] = swap16(c);
    lcd_fill(0, 0, 240, 240, c);
}

static uint16_t mixc(uint16_t a, uint16_t b, uint32_t t)   /* t 0 (a) .. 16 (b) */
{
    uint32_t r = ((a >> 11) * (16u - t) + (b >> 11) * t) >> 4;
    uint32_t g = (((a >> 5) & 63u) * (16u - t) + ((b >> 5) & 63u) * t) >> 4;
    uint32_t l = ((a & 31u) * (16u - t) + (b & 31u) * t) >> 4;
    return (uint16_t)(r << 11 | g << 5 | l);
}

static void blend(int32_t x, int32_t y, uint16_t c, uint32_t t)
{
    uint16_t *p;
    if ((uint32_t)x >= cv_w || y < 0 || y >= (int32_t)cv_h || !t)
        return;
    p = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
    *p = swap16(t >= 16u ? c : mixc(swap16(*p), c, t));
}

/* a filled ellipse with a soft edge, at strength t / 16; centre and radii in pixels */
static void oval(float cx, float cy, float rx, float ry, uint16_t c, uint32_t t)
{
    int32_t y, y0 = (int32_t)(cy - ry - 1.0f), y1 = (int32_t)(cy + ry + 1.0f);
    if (rx < 0.5f || ry < 0.5f)
        return;
    for (y = y0; y <= y1; y++) {
        float d = ((float)y - cy) / ry, half, l, r;
        int32_t x, a, b;
        if (d <= -1.0f || d >= 1.0f || y < 0 || y >= (int32_t)cv_h)
            continue;
        half = rx * fm_sqrtf(1.0f - d * d);
        l = cx - half;
        r = cx + half;
        a = (int32_t)fm_floorf(l);
        b = (int32_t)fm_floorf(r);
        blend(a, y, c, (uint32_t)((float)t * (1.0f - (l - (float)a))));
        for (x = a + 1; x < b; x++)
            blend(x, y, c, t);
        if (b > a)
            blend(b, y, c, (uint32_t)((float)t * (r - (float)b)));
    }
}
static void disc(float x, float y, float r, uint16_t c) { oval(x, y, r, r, c, 16u); }
static void glow(float x, float y, float r, uint16_t c)
{
    oval(x, y, r, r, c, 2u);
    oval(x, y, r * 0.8f, r * 0.8f, c, 2u);
    oval(x, y, r * 0.62f, r * 0.62f, c, 3u);
}

static void pill(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)   /* a rectangle with round ends */
{
    int32_t r = (w < h ? w : h) / 2, j;
    if (r > 7)
        r = 7;
    for (j = 0; j < h; j++) {
        int32_t e = j < r ? r - j : j >= h - r ? j - (h - r) + 1 : 0;
        int32_t in = e ? r - (int32_t)(fm_sqrtf((float)(r * r - (e - 1) * (e - 1))) + 0.5f) : 0;
        cv_rect(x + in, y + j, w - 2 * in, 1, c);
    }
}

static void thick(float x0, float y0, float x1, float y1, float r, uint16_t c)
{
    float dx = x1 - x0, dy = y1 - y0, len = fm_sqrtf(dx * dx + dy * dy + 0.01f);
    int32_t n = (int32_t)(len / (r * 0.7f)) + 1, i;
    for (i = 0; i <= n; i++)
        disc(x0 + dx * (float)i / (float)n, y0 + dy * (float)i / (float)n, r, c);
}

static void text_mid(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, c);
}

static int32_t para_last;                /* the last line's width */
/* words wrapped to w pixels; returns the lines used. draw 0 only counts */
static int para(int32_t x, int32_t y, int32_t w, int32_t lh, const felucca_font_t *f, const char *s, uint16_t c, int draw)
{
    int lines = 0;
    while (*s) {
        char b[64];
        uint32_t n = 0, fit = 0, take = 0;
        while (s[n] && n < sizeof b - 1u) {          /* the longest run of whole words that fits */
            b[n] = s[n];
            n++;
            b[n] = 0;
            if (s[n] == ' ' || !s[n]) {
                if (text_w(f, b) > w && fit)
                    break;
                fit = n;
            }
        }
        if (!fit)
            fit = n;
        take = fit;
        b[fit] = 0;
        if (draw)
            cv_text(x, y + lines * lh, f, b, c);
        para_last = text_w(f, b);
        lines++;
        s += take;
        while (*s == ' ')
            s++;
    }
    return lines;
}

static void put_int(char *b, int32_t v)
{
    char t[12];
    int n = 0;
    if (v < 0)
        v = 0;
    do
        t[n++] = (char)('0' + v % 10);
    while ((v /= 10) && n < 11);
    while (n)
        *b++ = t[--n];
    *b = 0;
}

/* a wave: y[240], thick, with a halo */
static void wave_line(const int16_t *y, int32_t x0, int32_t n, uint16_t c)
{
    int32_t i, j;
    for (i = 0; i < n; i++) {
        int32_t a = y[i], b = i + 1 < n ? y[i + 1] : y[i], lo = a < b ? a : b, hi = a < b ? b : a;
        for (j = 1; j <= 5; j++) {
            blend(x0 + i, lo - 1 - j, c, (uint32_t)(6 - j));
            blend(x0 + i, hi + 1 + j, c, (uint32_t)(6 - j));
        }
        cv_rect(x0 + i, lo - 1, 1, hi - lo + 3, c);
    }
}

/* the sound as it is now, held still: it starts where the wave crosses up through the middle */
static void scope(int32_t mid, int32_t h, uint16_t c)
{
    int16_t y[240];
    uint32_t w = eng_scope_w, at = w - 960u, i;
    for (i = 0; i < 700u; i++)
        if (eng_scope[(at + i) % SCOPE_N] <= 0 && eng_scope[(at + i + 1u) % SCOPE_N] > 0)
            break;
    at += i < 700u ? i : 0u;
    for (i = 0; i < 240u; i++) {
        int32_t v = (int32_t)eng_scope[(at + i) % SCOPE_N] * h / 14000;
        y[i] = (int16_t)(mid - clamp(v, -h, h));
    }
    wave_line(y, 0, 240, c);
}

static void sine_wave(int32_t mid, float h, float cycles, float ph, uint16_t c)
{
    int16_t y[240];
    int32_t i;
    for (i = 0; i < 240; i++)
        y[i] = (int16_t)((float)mid - h * fm_sin_turns(ph + cycles * (float)i / 240.0f));
    wave_line(y, 0, 240, c);
}

static void star(float cx, float cy, float r, uint16_t c)
{
    int32_t y;
    for (y = (int32_t)-r; y <= (int32_t)r; y++) {     
        int32_t x;
        for (x = (int32_t)-r; x <= (int32_t)r; x++) {
            /* inside a five-point star: past at most one of its five lines */
            static const float NX[5] = {0.0f, 0.951f, 0.588f, -0.588f, -0.951f}, NY[5] = {-1.0f, -0.309f, 0.809f, 0.809f, -0.309f};
            int k, past = 0;
            for (k = 0; k < 5; k++)
                past += (float)x * NX[k] + (float)y * NY[k] > r * 0.309f;
            if (past < 2)
                blend((int32_t)cx + x, (int32_t)cy + y, c, 16u);
        }
    }
}

/* Hum: size r, singing 0..1, mood 1 happy; feet on the ground at cy + r */
static void hum(float cx, float cy, float r, uint16_t c, float sing, int happy, uint32_t ms)
{
    float breathe = fm_sin_turns((float)(ms % 2400u) / 2400.0f), sq = 1.0f + 0.035f * breathe + 0.10f * sing;
    float rx = r / fm_sqrtf(sq) * 1.04f, ry = r * sq, top = cy + r - 2.0f * ry, my = top + ry, ex = rx * 0.36f, er = r * 0.23f;
    int shut = ms % 3700u < 130u;
    uint16_t dark = mixc(c, INK, 12u);
    oval(cx, cy + r + 2.0f, rx * 0.8f, r * 0.13f, RGB(4, 5, 12), 12u);
    glow(cx, my, r * (1.45f + 0.3f * sing), c);
    oval(cx - rx * 0.42f, cy + r - 1.0f, r * 0.24f, r * 0.12f, mixc(c, INK, 6u), 16u);
    oval(cx + rx * 0.42f, cy + r - 1.0f, r * 0.24f, r * 0.12f, mixc(c, INK, 6u), 16u);
    oval(cx, my, rx, ry, mixc(c, INK, 4u), 16u);
    oval(cx - rx * 0.06f, my - ry * 0.07f, rx * 0.92f, ry * 0.91f, c, 16u);
    oval(cx - rx * 0.42f, my - ry * 0.56f, rx * 0.22f, ry * 0.13f, C_WHITE, 7u);
    if (shut) {
        cv_rect((int32_t)(cx - ex - er), (int32_t)(my - ry * 0.12f), (int32_t)(2.0f * er), 2, dark);
        cv_rect((int32_t)(cx + ex - er), (int32_t)(my - ry * 0.12f), (int32_t)(2.0f * er), 2, dark);
    } else {
        float look = fm_sin_turns((float)(ms % 7000u) / 7000.0f) * er * 0.25f;
        oval(cx - ex, my - ry * 0.12f, er, er * 1.15f, C_WHITE, 16u);
        oval(cx + ex, my - ry * 0.12f, er, er * 1.15f, C_WHITE, 16u);
        disc(cx - ex + look, my - ry * 0.08f, er * 0.55f, INK);
        disc(cx + ex + look, my - ry * 0.08f, er * 0.55f, INK);
    }
    if (sing > 0.12f) {
        oval(cx, my + ry * 0.42f, r * (0.13f + 0.10f * sing), r * (0.07f + 0.20f * sing), dark, 16u);
    } else {
        int32_t i, w = (int32_t)(r * 0.26f);
        for (i = -w; i <= w; i++) {                  /* a smile, or a flat line */
            float b = happy ? r * 0.13f * (1.0f - (float)(i * i) / (float)(w * w)) : 0.0f;
            cv_rect((int32_t)cx + i, (int32_t)(my + ry * 0.36f + b), 1, r > 24.0f ? 3 : 2, dark);
        }
    }
}

static int32_t key_x(int32_t k)          /* the middle of key k, over the drawn keyboard */
{
    int32_t i;
    for (i = 0; i < 16; i++)
        if (WHITE_K[i] == k)
            return i * 15 + 7;
    for (i = 0; i < 11; i++)
        if (BLACK_K[i] == k)
            return (BLACK_AT[i] + 1) * 15;
    return 0;
}

enum { KB_NOTES, KB_PLAIN, KB_STEPS };
/* the FM-1's own two rows of keys at y (44 px): target keys pulse, held ones shine. KB_PLAIN hides the colours (a
 * question); KB_STEPS shows the 16 white keys as steps: lit is the drum's row, tint its colour, now the playhead */
static void keyboard(int32_t y, uint32_t target, uint32_t held, int mode, uint32_t ms, uint32_t lit, uint16_t tint, int now)
{
    uint32_t i, pulse = (uint32_t)(8.0f + 7.0f * fm_sin_turns((float)(ms % 700u) / 700.0f));
    for (i = 0; i < 27u; i++) {
        int white = i < 16u;
        uint32_t k = white ? WHITE_K[i] : BLACK_K[i - 16u], pc = (KEY0 + k) % 12u;
        int32_t x = key_x((int32_t)k) - 6, ky = white ? y + 18 : y, h = white ? 25 : 15;
        uint16_t base = mode == KB_NOTES ? mixc(INK, HUE[pc], white ? 6u : 4u) : white ? EDGE : RAISED, c = base, ink = TEXT;
        char num[4];
        if (mode == KB_STEPS) {
            c = white ? (lit >> i & 1u ? tint : i % 4u == 0 ? EDGE : RAISED) : INK;
            if (white && target >> k & 1u)
                c = mixc(c, tint, pulse > 11u ? 11u : pulse);
            if (white && (int)i == now)
                c = mixc(c, C_WHITE, 9u);
            ink = white && lit >> i & 1u ? INK : MUTED;
        } else if (held >> k & 1u) {
            c = mixc(HUE[pc], C_WHITE, 4u);
            ink = INK;
        } else if (target >> k & 1u) {
            c = mixc(base, HUE[pc], pulse > 15u ? 15u : pulse);
            ink = C_WHITE;
        }
        pill(x, ky, 13, h, c);
        if (mode == KB_STEPS && white) {
            put_int(num, (int32_t)i + 1);
            text_mid(x + 7, ky + 7, &FONT_T, num, ink);
        } else if (white && mode == KB_NOTES) {
            text_mid(x + 7, ky + 6, &FONT_T, NOTE[pc], ink);
        }
    }
}
