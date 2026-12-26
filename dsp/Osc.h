/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
/* An oscillator of the SYSTEM's: four VARIATIONS of six waves, each bent by one knob, COLOR.
 *
 *   1  saw (a second saw slides through it), square (its width), triangle (folded); then the same three seven-fold,
 *      COLOR their detune
 *   2  NOISE SAW (its pitch shaken by noise), LOGIC (two squares through an exclusive or), FM (one sine bends the
 *      other's pitch, in octaves), FM + SYNC, VOWEL (three formants, a - e - i - o - u), CB (squares at a cowbell's ratios)
 *   3  FM of two sines, linear: 1:1, 1:1.5, 1:2, 1:3.5, 1:15, 6:1
 *   4  FM of five operators: 3 bends 2, 5 bends 4, both bend 1 (sine, triangle, sine, triangle, sine), types A..F
 *
 * Every jump and corner is band-limited (BlRing); the sines run at the voice's oversampling. */
#pragma once
#include "Dsp.h"

namespace sf
{
enum GenKind { GK_SAW, GK_SQR, GK_TRI, GK_SAW7, GK_SQR7, GK_TRI7, GK_NSAW, GK_LOGIC, GK_LFM, GK_LFMS, GK_VOWEL, GK_CB, GK_FM2, GK_FM5 = 18, GK_SIN = 24, GK_NOISE };

inline float triTurn(float ph)
{
    float x = ph - ffloor(ph);
    return x < 0.25f ? 4.0f * x : x < 0.75f ? 2.0f - 4.0f * x : 4.0f * x - 4.0f;
}
/* a triangle folded back at +-1, over and over */
inline float foldT(float x)
{
    float t = 0.25f * x + 0.25f;
    t -= ffloor(t);
    return 1.0f - 4.0f * std::fabs(t - 0.5f);
}
/* sums of formants (Hz) and their levels, a e i o u */
static const float VOWF[5][3] = {{730, 1180, 2600}, {470, 1900, 2560}, {290, 2240, 3000}, {460, 860, 2550}, {320, 700, 2400}};
static const float VOWA[5][3] = {{1.0f, 0.62f, 0.22f}, {1.0f, 0.46f, 0.28f}, {1.0f, 0.34f, 0.26f}, {1.0f, 0.5f, 0.10f}, {1.0f, 0.3f, 0.06f}};
static const float SUPD[7] = {0.0f, -0.11002313f, 0.10745242f, -0.06288439f, 0.06216538f, -0.01952356f, 0.01991221f};
static const float CBR[4] = {1.0f, 1.4815f, 2.2389f, 2.9074f};
static const float FM2R[6][2] = {{1, 1}, {1, 1.5f}, {1, 2}, {1, 3.5f}, {1, 15}, {6, 1}};
static const float FM2I[6] = {4.2f, 4.0f, 3.6f, 3.0f, 1.5f, 7.0f};
static const float FM5R[6][5] = {{1, 4, 11, 4, 15}, {1, 1, 9, 4, 9}, {1, 2, 9, 4, 9}, {1, 1, 11, 3.5f, 11}, {1, 3, 11, 3.5f, 11}, {1, 1, 1, 40, 1}};
static const float FM5I[6][2] = {{1.5f, 0.9f}, {2.2f, 1.0f}, {2.0f, 1.0f}, {1.9f, 1.1f}, {1.6f, 1.0f}, {1.9f, 1.4f}};   /* into 1, into 2 and 4 */

struct Gen {
    float ph = 0.0f, sp[6] = {}, op[5] = {}, raw = 0.0f, nz = 0.0f, nzs = 0.0f;
    BlRing r;
    Gen() { r.clear(); }
    void clear()
    {
        r.clear();
        raw = nz = nzs = 0.0f;
    }
    /* free-running: every voice's phases stand somewhere else */
    void scatter(uint32_t &s)
    {
        ph = 0.5f + 0.5f * rndF(s);
        for (float &x : sp)
            x = 0.5f + 0.499f * rndF(s);
        for (float &x : op)
            x = 0.0f;
    }

    static inline void corners(BlRing &r, const float *tab, const Wave &w, float gain, float a, float b, float inc, float ago)
    {
        if (w.wPul != 0.0f && a < w.pw && b >= w.pw)
            r.add(tab, -2.0f * w.wPul * gain, minf((b - w.pw) / inc + ago, 0.999f), 0);
        if (w.wTri > 0.0f && a < 0.5f && b >= 0.5f)
            r.add(tab, 8.0f * w.wTri * inc * gain, minf((b - 0.5f) / inc + ago, 0.999f), 1);
    }
    /* one phase of a corner wave a sample on; reset >= 0: hard sync, that many samples ago */
    static inline float step(BlRing &r, const float *tab, const Wave &w, float gain, float &ph, float inc, float reset, int &wrapped, float &wd)
    {
        const float old = ph;
        float p = old + inc;
        wrapped = 0;
        if (reset >= 0.0f) {
            float pr = old + inc * (1.0f - reset);
            if (pr >= 1.0f)
                pr -= 1.0f;
            else
                corners(r, tab, w, gain, old, pr, inc, reset);
            r.add(tab, (w.at(0.0f) - w.at(pr)) * gain, minf(reset, 0.999f), 0);
            if (w.wTri > 0.0f && pr > 0.5f)
                r.add(tab, -8.0f * w.wTri * inc * gain, minf(reset, 0.999f), 1);
            p = inc * reset;
            wrapped = 1;
            wd = reset;
        } else if (p >= 1.0f) {
            p -= 1.0f;
            wrapped = 1;
            wd = minf(p / inc, 0.999f);
            corners(r, tab, w, gain, old, 1.0f, inc, wd);
            r.add(tab, (w.at(0.0f) - w.at(0.999999f)) * gain, wd, 0);
            if (w.wTri > 0.0f)
                r.add(tab, -8.0f * w.wTri * inc * gain, wd, 1);
            corners(r, tab, w, gain, -1.0f, p, inc, 0.0f);
        } else
            corners(r, tab, w, gain, old, p, inc, 0.0f);
        ph = p;
        return w.at(p) * gain;
    }

    /* kind: GenKind; c: COLOR 0..1; inc: cycles a tick; f0: the pitch in Hz; tame: FM's depth, less high up */
    inline float tick(const float *tab, int kind, float c, float inc, float f0, float tame, float reset, uint32_t &seed, int &wrapped, float &wd)
    {
        float y = 0.0f;
        if (kind <= GK_TRI) {
            Wave w;
            float gain = 1.0f;
            w.wSaw = 0.0f;
            if (kind == GK_SAW) {                /* saw + c times itself, shifted by up to half a turn */
                const float n = 1.0f / (1.0f + 0.30f * c);
                w.wSaw = (1.0f + c) * n;
                w.wPul = c * n;
                w.pw = 1.0f - 0.5f * c;
                w.dc = 2.0f * w.pw - 1.0f;
            } else if (kind == GK_SQR) {
                w.wPul = 0.84f;
                w.pw = 0.5f - 0.475f * c;
                w.dc = 2.0f * w.pw - 1.0f;
            } else
                w.wTri = 1.0f;
            y = step(r, tab, w, gain, ph, inc, reset, wrapped, wd);
            raw = y;
            y = r.out(y);
            if (kind == GK_TRI && c > 0.0f)
                y = foldT(y * (1.0f + 4.0f * c));
            return y;
        }
        if (kind <= GK_TRI7) {
            Wave w;
            w.wSaw = kind == GK_SAW7 ? 1.0f : 0.0f;
            w.wPul = kind == GK_SQR7 ? 0.84f : 0.0f;
            w.wTri = kind == GK_TRI7 ? 1.15f : 0.0f;
            const float d = 0.012f + 0.16f * c + 0.55f * c * c * c, side = 0.30f + 0.28f * c, mid = 1.0f - 0.40f * c;
            const float n = 0.92f / std::sqrt(mid * mid + 6.0f * side * side);
            int wr = 0;
            float d0 = 0.0f;
            if (kind == GK_SAW7 && reset < 0.0f) {   /* (the common case, straight on) */
                float sum = 0.0f;
                for (int i = 0; i < 6; i++) {
                    const float ii = inc * (1.0f + d * SUPD[i + 1]);
                    sp[i] += ii;
                    if (sp[i] >= 1.0f) {
                        sp[i] -= 1.0f;
                        r.add(tab, -2.0f * side * n, minf(sp[i] / ii, 0.999f), 0);
                    }
                    sum += sp[i];
                }
                y = side * n * (2.0f * sum - 6.0f);
            } else
                for (int i = 0; i < 6; i++)
                    y += step(r, tab, w, side * n, sp[i], inc * (1.0f + d * SUPD[i + 1]), reset, wr, d0);
            y += step(r, tab, w, mid * n, ph, inc, reset, wrapped, wd);
            raw = y;
            return r.out(y);
        }
        if (kind == GK_NSAW) {
            Wave w;
            const float k = minf(6.2832f * 900.0f * inc / maxf(f0, 1.0f), 0.5f);
            nz += (rndF(seed) - nz) * k;
            nzs += (nz - nzs) * k;
            const float shake = clampf(nzs / std::sqrt(k * 0.25f) * 1.3f, -1.5f, 1.5f);
            y = step(r, tab, w, 1.0f, ph, inc * (1.0f + 0.5f * c * shake), reset, wrapped, wd);
            raw = y;
            y = r.out(y);
            return c > 0.0f ? y + c * 0.35f * (softT(2.2f * y) - y) : y;
        }
        if (kind == GK_CB) {
            Wave w;
            w.wSaw = 0.0f;
            w.wPul = 0.84f;
            const float g[4] = {0.62f, 0.62f, 0.5f * c, 0.42f * c};
            const float n = 1.0f / (1.0f + 0.25f * c);
            int wr = 0;
            float d0 = 0.0f;
            for (int i = 1; i < 4; i++)
                if (g[i] > 0.0f)
                    y += step(r, tab, w, g[i] * n, sp[i], inc * CBR[i], reset, wr, d0);
            y += step(r, tab, w, g[0] * n, ph, inc, reset, wrapped, wd);
            raw = y;
            return r.out(y);
        }
        /* the rest: a function of phases that run along; the master phase says when a cycle is over */
        const float old = ph;
        float p = old + inc;
        wrapped = 0;
        const bool rs = reset >= 0.0f;
        if (rs) {
            p = inc * reset;
            wrapped = 1;
            wd = reset;
        } else if (p >= 1.0f) {
            p -= 1.0f;
            wrapped = 1;
            wd = minf(p / inc, 0.999f);
        }
        ph = p;
        switch (kind) {
        case GK_LOGIC: {
            const float R = 2.0f + 4.0f * c;
            auto val = [R](float x) {
                const float b = x * R;
                return ((x < 0.5f) != (b - ffloor(b) < 0.5f)) ? 0.84f : -0.84f;
            };
            auto run = [&](float a, float b, float ago) {   /* every flip between two places in the cycle, in order */
                float at = a, v = val(a);
                for (int guard = 0; guard < 8; guard++) {
                    float nx = (ffloor(at * R * 2.0f + 1e-4f) + 1.0f) / (2.0f * R);
                    if (at < 0.5f - 1e-6f && nx >= 0.5f - 1e-6f)
                        nx = 0.5f;
                    if (nx > b)
                        break;
                    const float v2 = val(nx + 1e-5f);
                    if (v2 != v)
                        r.add(tab, v2 - v, minf((b - nx) / inc + ago, 0.999f), 0);
                    v = v2;
                    at = nx + 1e-6f;
                }
                return v;
            };
            if (wrapped) {
                const float v = rs ? raw : run(old, 0.99999f, wd);
                r.add(tab, val(0.0f) - v, minf(wd, 0.999f), 0);
                run(0.0f, p, 0.0f);
            } else
                run(old, p, 0.0f);
            y = val(p);
            break;
        }
        case GK_LFM: {
            const float k = 3.2f * c * tame, x = k * 0.6931472f, x2 = x * x;
            const float i0 = 1.0f + x2 * (0.25f + x2 * (0.015625f + x2 * (4.340278e-4f + x2 * 6.7816840e-6f)));
            if (rs) {
                op[0] = 0.0f;
                r.add(tab, -raw, minf(reset, 0.999f), 0);
            }
            op[0] += inc * fexp2(k * sinTurn(p)) / i0;
            op[0] -= ffloor(op[0]);
            y = sinTurn(op[0]);
            break;
        }
        case GK_LFMS: {
            const float R = 1.0f + 4.0f * c, k = (0.4f + 1.6f * c) * tame;
            if (wrapped) {
                r.add(tab, -raw, minf(wd, 0.999f), 0);
                op[0] = inc * wd * R;
            } else
                op[0] += inc * R * fexp2(k * sinTurn(p));
            y = sinTurn(op[0]);
            break;
        }
        case GK_VOWEL: {
            const float v = clampf(c, 0.0f, 1.0f) * 3.999f;
            const int i = (int)v;
            const float f = v - (float)i;
            const float win = (1.0f - p) * (1.0f - p);
            if (rs)
                r.add(tab, -raw, minf(reset, 0.999f), 0);
            for (int j = 0; j < 3; j++) {
                const float hz = maxf(VOWF[i][j] + f * (VOWF[i + 1][j] - VOWF[i][j]), f0), a = VOWA[i][j] + f * (VOWA[i + 1][j] - VOWA[i][j]);
                y += a * sinTurn(p * hz / maxf(f0, 1.0f)) * (hz < 16000.0f ? 1.0f : 0.0f);
            }
            y *= win * 1.7f;
            break;
        }
        case GK_SIN:
            if (rs)
                r.add(tab, -raw, minf(reset, 0.999f), 0);
            y = sinTurn(p);
            break;
        case GK_NOISE:
            y = rndF(seed) * 0.9f;
            break;
        default: {
            const bool five = kind >= GK_FM5;
            const int t = five ? kind - GK_FM5 : kind - GK_FM2;
            const float *R = five ? FM5R[t] : FM2R[t];
            const int n = five ? 5 : 2;
            if (rs) {
                r.add(tab, -raw, minf(reset, 0.999f), 0);
                for (int i = 0; i < n; i++)
                    op[i] = inc * R[i] * reset;
            } else
                for (int i = 0; i < n; i++) {
                    op[i] += inc * R[i];
                    op[i] -= ffloor(op[i]);
                }
            constexpr float T = 0.1591549f;      /* radians -> turns */
            if (!five)
                y = sinTurn(op[0] + FM2I[t] * T * c * (0.35f + 0.65f * c) * tame * sinTurn(op[1]));
            else {
                const float k = c * tame, a = k * FM5I[t][1] * T, b = k * FM5I[t][0] * T;
                y = sinTurn(op[0] + b * (triTurn(op[1] + a * sinTurn(op[2])) + triTurn(op[3] + a * sinTurn(op[4]))));
            }
        }
        }
        raw = y;
        return r.out(y);
    }
};

/* OSC 3 / SUB OSC: a sine or a triangle; COLOR opens it up, the sine pushed toward a square, the triangle folded */
struct SubOsc {
    float ph = 0.0f;
    BlRing r;
    SubOsc() { r.clear(); }
    void clear() { r.clear(); }
    inline float tick(const float *tab, bool tri, bool sqr, float c, float inc)
    {
        if (!tri && !sqr) {
            ph += inc;
            ph -= ffloor(ph);
            const float y = sinTurn(ph), d = 1.0f + 5.0f * c;
            return c > 0.0f ? softT(y * d + 0.35f * c) * (1.0f / softT(d * 0.72f + 0.28f)) - softT(0.35f * c) * c : y;
        }
        Wave w;
        w.wSaw = 0.0f;
        w.wTri = tri ? 1.0f : 0.0f;
        w.wPul = sqr ? 0.84f : 0.0f;
        int wr = 0;
        float wd = 0.0f;
        const float y = r.out(Gen::step(r, tab, w, 1.0f, ph, inc, -1.0f, wr, wd));
        return tri && c > 0.0f ? foldT(y * (1.0f + 3.0f * c)) : y;
    }
};
} // namespace sf
