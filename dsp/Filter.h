/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
/* The filter's eight VARIATIONS:
 *   LPF / HPF, EINSER, ACHTER, SECHSER   four one-poles in a loop, solved without a delay, tapped after two, three or
 *                                        four poles (the high-passes mixed from the same poles); each its own drive,
 *                                        its own loss of bass under resonance, its own rounding in the stages
 *   SIDE BAND                            evenly spaced bands (a comb whose teeth RESO narrows), CUTOFF their distance
 *   FORMANT 2, 3                         three band-passes gliding between two or three vowels
 *   HARMONIC                             a delay as long as the note's cycle: RESO feeds it back, CUTOFF sweeps a notch
 *                                        through its overtones, HPF darkens or thins the loop
 * The ladder runs at the voice's oversampling, the others at the output's rate. */
#pragma once
#include "Dsp.h"
#include <vector>

namespace sf
{
struct LadderKind { float drive, comp, stage, kmax; };   /* stage: how much the poles themselves round off */
static const LadderKind LADDER[4] = {
    {0.80f, 0.62f, 0.0f, 4.12f},   /* LPF / HPF: clean, the bass stays */
    {1.45f, 0.22f, 0.35f, 4.25f},  /* EINSER: driven, thins out as it sings */
    {1.00f, 0.42f, 0.85f, 4.10f},  /* ACHTER: silky, four transconductors */
    {0.90f, 0.30f, 0.60f, 4.22f},  /* SECHSER: sweet, whistles clean */
};
struct Ladder {
    float s[4] = {}, in1 = 0.0f;
    void clear() { std::memset(this, 0, sizeof *this); }
    /* type: 0..2 LP 24 18 12, 3..5 HP 12 18 24 */
    inline float tick(float x, float g, float k, const LadderKind &m, int type)
    {
        const float G = g / (1.0f + g), h = 1.0f / (1.0f + g);
        const float S = ((s[0] * G + s[1]) * G + s[2]) * G * h + s[3] * h;
        const float G2 = G * G;
        x *= m.drive;
        const float in = x * (1.0f + m.comp * k);
        float u = (in - k * S) / (1.0f + k * G2 * G2);
        u = softTAD(u * 0.72f, in1) * (1.0f / 0.72f);
        const float u0 = u;
        float y[4];
        for (int i = 0; i < 4; i++) {
            float d = u - s[i];
            if (m.stage > 0.0f)
                d += m.stage * (ota(d) - d);
            const float v = d * G;
            u = v + s[i];
            s[i] = clampf(u + v, -9.0f, 9.0f);
            y[i] = u;
        }
        float o;
        switch (type) {
        case 0: o = y[3]; break;
        case 1: o = y[2]; break;
        case 2: o = y[1]; break;
        case 3: o = u0 - 2.0f * y[0] + y[1]; break;
        case 4: o = u0 - 3.0f * y[0] + 3.0f * y[1] - y[2]; break;
        default: o = u0 - 4.0f * y[0] + 6.0f * y[1] - 4.0f * y[2] + y[3];
        }
        return o / m.drive;
    }
    void flush()
    {
        for (float &x : s)
            x = flushDn(x);
    }
};

/* the vowels the formant filter glides between: u o e i a, three bands each */
enum { VO_U, VO_O, VO_E, VO_I, VO_A };
static const float FORM[5][3] = {{320, 760, 2400}, {470, 900, 2500}, {480, 1850, 2600}, {290, 2250, 3050}, {760, 1220, 2650}};
static const float FORMA[5][3] = {{1.0f, 0.5f, 0.12f}, {1.0f, 0.62f, 0.16f}, {0.95f, 0.72f, 0.42f}, {0.9f, 0.62f, 0.5f}, {1.0f, 0.8f, 0.32f}};
static const int8_t FMT2[6][2] = {{VO_U, VO_A}, {VO_U, VO_E}, {VO_U, VO_I}, {VO_O, VO_A}, {VO_O, VO_E}, {VO_O, VO_I}};
static const int8_t FMT3[6][3] = {{VO_U, VO_I, VO_A}, {VO_U, VO_E, VO_A}, {VO_U, VO_I, VO_E}, {VO_O, VO_I, VO_A}, {VO_O, VO_E, VO_A}, {VO_O, VO_I, VO_E}};

struct PostFilter {
    std::vector<float> b;
    uint32_t m = 0, w = 0;
    float ic[3][2] = {}, d = -1.0f, lp = 0.0f, hp = 0.0f, dc = 0.0f, ff[3] = {500, 1500, 2500}, fa[3] = {1, 0.5f, 0.2f};
    void prepare(float sr)
    {
        uint32_t n = 256;
        while ((float)n < sr * 0.16f)
            n <<= 1;
        b.assign(n, 0.0f);
        m = n - 1;
        clear();
    }
    void clear()
    {
        std::fill(b.begin(), b.end(), 0.0f);
        std::memset(ic, 0, sizeof ic);
        d = -1.0f;
        lp = hp = dc = 0.0f;
        w = 0;
    }
    inline float get(float dl) const             /* dl samples ago (>= 2), a cubic between the samples */
    {
        dl = clampf(dl, 2.0f, (float)(m - 4));
        const int i = (int)dl;
        const float f = dl - (float)i;
        const uint32_t r = w - (uint32_t)i;
        const float a = b[(r + 1) & m], q = b[r & m], c = b[(r - 1) & m], e = b[(r - 2) & m];
        const float c1 = 0.5f * (c - a), c2 = a - 2.5f * q + 2.0f * c - 0.5f * e, c3 = 0.5f * (e - a) + 1.5f * (q - c);
        return ((c3 * f + c2) * f + c1) * f + q;
    }
    /* oct: CUTOFF with everything on it, in octaves (0..10.2); reso 0..1 */
    inline float sideBand(float x, int type, float oct, float reso, float sr)
    {
        static const float BASE[3] = {22.0f, 80.0f, 300.0f};
        const int range = type < 3 ? type : 5 - type;
        const float hz = BASE[range] * fexp2(clampf(oct, 0.0f, 10.2f) * 0.5f);
        const float want = clampf(sr / hz, 3.0f, (float)(m - 8));
        d = d < 0.0f ? want : d + (want - d) * 0.02f;
        const float r = 0.55f + 0.44f * (1.0f - (1.0f - reso) * (1.0f - reso));
        lp += (get(d) - lp) * 0.82f;             /* (the loop a touch dark: no metal) */
        const float y = x * (1.0f - r) + lp * r;
        b[w++ & m] = flushDn(y);
        dc += (y - dc) * 0.002f;                 /* (the lowest tooth stands at zero hertz: not that one) */
        const float o = (y - dc) * std::sqrt((1.0f + r) / (1.0f - r)) * 0.8f;
        return type < 3 ? 0.55f * x + 0.7f * o : o;
    }
    inline float formant(float x, bool three, int type, float oct, float reso, float sr, float k)
    {
        const float pos = clampf(oct * (1.0f / 10.2f), 0.0f, 1.0f);
        int a, c;
        float f;
        if (three) {
            const float q = pos * 1.9999f;
            const int i = (int)q;
            a = FMT3[type][i];
            c = FMT3[type][i + 1];
            f = q - (float)i;
        } else {
            a = FMT2[type][0];
            c = FMT2[type][1];
            f = pos;
        }
        f = f * f * (3.0f - 2.0f * f);
        const float R = 1.0f / (3.0f + 22.0f * reso * reso);
        float y = 0.0f;
        for (int i = 0; i < 3; i++) {
            ff[i] += (FORM[a][i] * std::pow(FORM[c][i] / FORM[a][i], f) - ff[i]) * k;
            fa[i] += (FORMA[a][i] + f * (FORMA[c][i] - FORMA[a][i]) - fa[i]) * k;
            const float g = tanW(minf(PI * ff[i] / sr, 1.1f)), t = 1.0f / (1.0f + g * (g + R)), v3 = x - ic[i][1];
            const float bp = t * (ic[i][0] + g * v3), low = ic[i][1] + g * bp;
            ic[i][0] = flushDn(2.0f * bp - ic[i][0]);
            ic[i][1] = flushDn(2.0f * low - ic[i][1]);
            y += (i == 1 ? -1.0f : 1.0f) * bp * fa[i] * std::sqrt(R);
        }
        return y * 1.9f + 0.05f * x;
    }
    /* f0: the note the delay is tuned to; lh: the HPF knob, 0 dark .. 0.5 open .. 1 thin */
    inline float harmonic(float x, float f0, float oct, float reso, float lh, float sr)
    {
        const float want = clampf(sr / maxf(f0, 8.0f) - 1.0f, 3.0f, (float)(m - 8));
        d = d < 0.0f ? want : d + (want - d) * 0.05f;
        const float fb = 0.965f * (1.0f - (1.0f - reso) * (1.0f - reso));
        const float kl = lh < 0.5f ? 0.06f + 0.94f * (2.0f * lh) * (2.0f * lh) : 1.0f, kh = lh > 0.5f ? 0.20f * (2.0f * lh - 1.0f) * (2.0f * lh - 1.0f) : 0.0008f;
        const float a = get(d);
        lp += (a - lp) * kl;
        hp += (lp - hp) * kh;
        const float y = x + fb * softT(lp - hp);
        const float h = 0.02f + 0.48f * clampf(oct * (1.0f / 10.2f), 0.0f, 1.0f);
        b[w++ & m] = flushDn(y);
        return (y - 0.85f * get(maxf(d * h, 2.0f))) * (0.72f - 0.22f * fb);
    }
};
} // namespace sf
