/* A song as real notes: a treble staff, and a bass one under it when the left hand plays. The notes keep their colours and
 * move left past a line; the key's light waits until it is needed (app.c tells). Part of app.c. */
#pragma once
static int32_t big_x(int n)              /* the middle of note n on the drawn piano, C2 .. C7 */
{
    static const int8_t AT[12] = {0, 4, 6, 10, 12, 18, 22, 24, 28, 30, 34, 36};    /* left edges in an octave of 42 */
    return 12 + (n / 12 - 3) * 42 + AT[n % 12] + 2;
}
static void lane(int32_t x, int32_t st, int len, int32_t w, uint16_t c, int now)      /* one falling note */
{
    int32_t h = len * 12 - 3, y = 132 - (int32_t)(((float)st - r.fall) * 6.0f);
    if (y < 18 || y - h > 143)
        return;
    if (y - h < 18)
        h = y - 18;
    if (h > 3)
        pill(x - w / 2, y - h, w, h, now ? mixc(c, C_WHITE, 5u) : c);
}

static int degree(int n)                 /* its line or space, counted in white keys; a sharp stands where its white key does */
{
    static const int8_t D[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};
    return n / 12 * 7 + D[n % 12];
}
enum { D_E4 = 37, D_G2 = 25 };           /* degree(64), degree(43): the bottom lines */

static void curve(const int8_t (*p)[2], int n, float x, float y, float sp, float w, uint16_t c)   /* smooth through the points, tenths of a space */
{
    int i, k;
    for (i = 0; i + 1 < n; i++)
        for (k = 0; k < 6; k++) {
            float t = (float)k / 6.0f, xy[2];
            int a;
            for (a = 0; a < 2; a++) {
                float p0 = (float)p[i ? i - 1 : 0][a], p1 = (float)p[i][a], p2 = (float)p[i + 1][a], p3 = (float)p[i + 2 < n ? i + 2 : n - 1][a];
                xy[a] = 0.5f * (2.0f * p1 + (p2 - p0) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t * t + (3.0f * p1 - p0 - 3.0f * p2 + p3) * t * t * t) * 0.1f * sp;
            }
            disc(x + xy[0], y - xy[1], w, c);
        }
}
static void clef_g(float x, float y, float sp, uint16_t c)       /* y: the G line */
{
    static const int8_t P[][2] = {{1, -5}, {-4, -3}, {-5, 3}, {0, 8}, {6, 7}, {10, 1}, {7, -7}, {0, -10}, {-9, -8}, {-13, 1}, {-10, 11}, {-2, 20}, {4, 28}, {6, 37},
                                  {3, 45}, {-1, 41}, {-2, 32}, {1, 12}, {4, -12}, {5, -20}, {1, -26}, {-4, -24}};
    curve(P, (int)(sizeof P / sizeof P[0]), x, y, sp, sp * 0.13f + 0.3f, c);
    disc(x - 0.4f * sp, y + 2.2f * sp, sp * 0.28f, c);
}
static void clef_f(float x, float y, float sp, uint16_t c)       /* y: the F line */
{
    static const int8_t P[][2] = {{-6, 0}, {-5, 6}, {1, 9}, {8, 5}, {9, -4}, {5, -14}, {-6, -24}};
    curve(P, (int)(sizeof P / sizeof P[0]), x, y, sp, sp * 0.13f + 0.3f, c);
    disc(x - 0.4f * sp, y, sp * 0.28f, c);
    disc(x + 1.5f * sp, y - 0.5f * sp, sp * 0.18f + 0.3f, c);
    disc(x + 1.5f * sp, y + 0.5f * sp, sp * 0.18f + 0.3f, c);
}

/* note n at x on the staff whose bottom line is degree d0 at y0; q: its length in sixteenths of a beat's quarter (4 a quarter) */
static void note_on(int32_t x, int n, int q, int d0, int32_t y0, int32_t sp, uint16_t c, int stem)
{
    int d = degree(n) - d0, i, black = NOTE[n % 12][1] != 0;
    int32_t y = y0 - d * sp / 2, sx, up_ = d < 4;
    float rx = (float)sp * 0.62f, ry = (float)sp * 0.44f;
    for (i = -2; i >= d; i -= 2)
        cv_rect(x - sp, y0 - i * sp / 2, 2 * sp + 1, 1, MUTED);
    for (i = 10; i <= d; i += 2)
        cv_rect(x - sp, y0 - i * sp / 2, 2 * sp + 1, 1, MUTED);
    oval((float)x, (float)y, rx, ry, c, 16u);
    if (q >= 8)
        oval((float)x, (float)y, rx * 0.55f, ry * 0.55f, INK, 16u);
    if (q < 16 && stem) {
        sx = up_ ? x + (int32_t)(rx - 0.5f) : x - (int32_t)rx;
        cv_rect(sx, up_ ? y - 3 * sp : y, 1, 3 * sp, c);
        for (i = 0; i < (q < 2 ? 2 : q < 4 ? 1 : 0); i++) {
            float fy = (float)(up_ ? y - 3 * sp + i * sp : y + 3 * sp - i * sp);
            thick((float)sx, fy, (float)sx + (float)sp * 0.7f, fy + (up_ ? 1.0f : -1.0f) * (float)sp * 0.9f, 0.8f, c);
        }
    }
    if (q == 3 || q == 6 || q == 7 || q == 12 || q == 14)
        disc((float)x + rx + 3.0f, (float)y - (d % 2 ? 0.0f : 2.0f), 1.4f, c);
    if (black)
        cv_text(x - (int32_t)rx - 8, y - 8, &FONT_XS, "#", c);
}
static void rest_on(int32_t x, int q, int32_t y0, int32_t sp, uint16_t c)
{
    float m = (float)(y0 - 2 * sp);
    if (q >= 8) {
        cv_rect(x - 4, q >= 16 ? y0 - 3 * sp : y0 - 2 * sp - sp / 2, 9, sp / 2, c);
    } else if (q >= 4) {
        thick((float)x - 2.0f, m - (float)sp, (float)x + 2.0f, m - 0.2f * (float)sp, 0.9f, c);
        thick((float)x + 2.0f, m - 0.2f * (float)sp, (float)x - 2.0f, m + 0.4f * (float)sp, 1.2f, c);
        thick((float)x - 2.0f, m + 0.4f * (float)sp, (float)x + 2.0f, m + 1.1f * (float)sp, 0.9f, c);
    } else {
        disc((float)x - 2.0f, m - 0.3f * (float)sp, 1.6f, c);
        thick((float)x - 2.0f, m - 0.2f * (float)sp, (float)x + 3.0f, m - 0.5f * (float)sp, 0.6f, c);
        thick((float)x + 3.0f, m - 0.5f * (float)sp, (float)x, m + (float)sp, 0.6f, c);
    }
}

#define NOW_X 82
static int32_t staff_x(int32_t st, float at) { return NOW_X + (int32_t)fm_floorf(((float)st - at) * 9.0f + 0.5f); }
static void pic_staff(void)
{
    const step_t *s = r.s;
    const song_t *g = song((int)ui.sel);
    const tune_t *t = s->type == S_SAY ? s->demo : s->p;
    int duo = s->type == S_DUO, i, k, quarter = g->bar == 16u ? 4 : 2, plays = s->type != S_SAY, sh = duo ? up() : 0;
    int32_t sp = duo ? 6 : 10, y0 = duo ? 80 : 104, yb = 128, st = 0, x, end;
    float at = fall_at(t);
    if (!plays && !demo.t)
        at = 0.0f;
    for (i = 0; i < 5; i++) {
        cv_rect(4, y0 - i * sp, 232, 1, EDGE);
        if (duo)
            cv_rect(4, yb - i * sp, 232, 1, EDGE);
    }
    cv_rect(NOW_X - 1, duo ? 34 : 44, 3, duo ? 104 : 92, RAISED);
    /* the bars: counted from the song's start, also when only a part of it is played */
    if (s->type == S_SEQ && pr.on && t->t != g->tune.t)
        for (i = 0; g->tune.t + i < t->t && i < g->tune.n; i++)
            st -= g->tune.t[i].len * 2;
    for (end = seq_len(t); st <= end; st += g->bar * 2) {
        x = staff_x(st, at) - 11;
        if (x > 36 && x < 236 && st > 0)
            cv_rect(x, y0 - 4 * sp, 1, (duo ? yb - y0 : 0) + 4 * sp + 1, EDGE);
    }
    for (i = 0, st = 0; i < t->n; st += t->t[i++].len * 2) {
        int n = t->t[i].note, q = t->t[i].len * 4 / quarter, on = plays && i == r.n && (!duo || duo_right());
        uint16_t c = !n ? MUTED : plays && i < r.n ? mixc(INK, HUE[n % 12], 5u) : on ? mixc(HUE[n % 12], C_WHITE, 4u) : HUE[n % 12];
        x = staff_x(st, at);
        if (x < 48 || x > 246 || (duo && s->b == 2u))
            continue;
        if (!n) {
            rest_on(x, q, y0, sp, c);
            continue;
        }
        note_on(x, n + sh, q, D_E4, y0, sp, c, 1);
        if (on && tells())
            text_mid(x, y0 + (degree(n + sh) - D_E4 < 0 ? -5 * sp - 4 : 8), &FONT_XS, NOTE[n % 12], c);
    }
    for (i = 0, st = 0; duo && i < g->left.n; st += g->left.t[i++].len * 2) {
        int code = g->left.t[i].note, q = g->left.t[i].len * 4 / quarter;
        x = staff_x(st, at);
        if (!code || x < 48 || x > 246)
            continue;
        for (k = 0; k < (ui.one ? 1 : 3); k++) {
            int n = left_note(code, k), done = i < r.ln || (i == r.ln && (r.lgot >> k & 1));
            note_on(x, n, q, D_G2, yb, sp, done ? mixc(INK, HUE[n % 12], 5u) : i == r.ln && duo_left() ? mixc(HUE[n % 12], C_WHITE, 4u) : HUE[n % 12], k == 0);
        }
    }
    cv_rect(0, 18, 46, 126, INK);
    for (i = 0; i < 5; i++) {
        cv_rect(4, y0 - i * sp, 42, 1, EDGE);
        if (duo)
            cv_rect(4, yb - i * sp, 42, 1, EDGE);
    }
    clef_g(26.0f, (float)(y0 - sp), (float)sp, TEXT);
    if (duo)
        clef_f(22.0f, (float)(yb - 3 * sp), (float)sp, TEXT);
    if (plays && s->b == 1u && eng_pos() < 0)
        count_in();
}
