/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
/* A part's three effects in a row, as on the panel: EFFECT (overdrive, distortion, metal, fuzz, crusher, phaser: TONE,
 * DEPTH), DELAY / CHORUS (TIME, LEVEL) and REVERB (TIME, LEVEL). A type or a level changed fades over. */
#pragma once
#include "Dsp.h"
#include "Params.h"
#include "swtd_hall.h"
#include <vector>
#include "../common/swtd_delay.h"

namespace sf
{
struct Line {
    std::vector<float> b;
    uint32_t m = 0, w = 0;
    void prepare(int n)
    {
        uint32_t s = 64;
        while (s < (uint32_t)n + 8u)
            s <<= 1;
        b.assign(s, 0.0f);
        m = s - 1;
        w = 0;
    }
    void clear() { std::fill(b.begin(), b.end(), 0.0f); }
    inline void put(float x) { b[w++ & m] = x; }
    inline float get(float d) const              /* d samples ago (>= 1), a cubic between the samples */
    {
        d = clampf(d, 2.0f, (float)(m - 4));
        int i = (int)d;
        float f = d - (float)i;
        uint32_t r = w - (uint32_t)i;
        float a = b[(r + 1) & m], q = b[r & m], c = b[(r - 1) & m], e = b[(r - 2) & m];
        float c1 = 0.5f * (c - a), c2 = a - 2.5f * q + 2.0f * c - 0.5f * e, c3 = 0.5f * (e - a) + 1.5f * (q - c);
        return ((c3 * f + c2) * f + c1) * f + q;
    }
};

/* EFFECT: four-fold oversampled drives, the lows under 90 Hz kept out of the worst of it, the top rounded after it */
struct DriveFx {
    float sr = 48000, wet = 0, tn = 0.5f, dp = 0, ph = 0, ap[2][6] = {}, fb[2] = {}, hold[2] = {}, cnt = 0, lpo[2][2] = {}, pre[2] = {}, sub[2] = {}, mid[2][2] = {}, dcb[2] = {}, up[2] = {};
    HalfBand a[2], b[2];
    int last = 0, now = 0;
    float swap = 1.0f;
    void prepare(float r)
    {
        sr = r;
        clear();
    }
    void clear()
    {
        std::memset(ap, 0, sizeof ap);
        std::memset(lpo, 0, sizeof lpo);
        std::memset(mid, 0, sizeof mid);
        for (int c = 0; c < 2; c++) {
            fb[c] = hold[c] = pre[c] = sub[c] = dcb[c] = up[c] = 0.0f;
            a[c] = b[c] = HalfBand();
        }
        wet = 0.0f;
        swap = 1.0f;
        primed = false;
    }
    static constexpr float BIAS[4] = {0.14f, 0.0f, 0.0f, 0.55f};
    bool primed = false;                         /* (the stages stand on their own rest point: no thump at the start) */
    static inline float shape(int type, float x, float &u)
    {
        switch (type) {
        case FX_OD: return softTAD(x + BIAS[FX_OD], u) - softT(BIAS[FX_OD]);     /* lopsided and soft */
        case FX_DS: return clampf(1.25f * softTAD(1.6f * x, u), -0.98f, 0.98f);
        case FX_MT: return softTAD(3.0f * x, u);
        default: {                                                               /* FUZZ: one side flat, the other round */
            const float y = softTAD(2.4f * x + BIAS[FX_FZ], u) - softT(BIAS[FX_FZ]);
            return y > 0.0f ? minf(y * 2.0f, 0.86f) : y * 0.72f;
        }
        }
    }
    void run(float *L, float *R, int n, int type, float tone, float depth)
    {
        if (type != now) {                       /* another type: out, over, in again */
            swap -= (float)n / (0.012f * sr);
            if (swap <= 0.0f) {
                swap = 0.0f;
                now = type;
                primed = false;
            }
        } else
            swap = minf(swap + (float)n / (0.012f * sr), 1.0f);
        const bool on = depth > 0.0f;
        if (!on && wet < 1e-4f) {
            wet = 0.0f;
            return;
        }
        const float kw = 1.0f - std::exp(-1.0f / (0.012f * sr)), kp = 1.0f - std::exp(-1.0f / (0.03f * sr));
        const int t = now;
        static const float GMAX[4] = {4.6f, 6.2f, 7.2f, 7.0f};                    /* octaves of gain at full DEPTH */
        /* the way back to the level it came in with, set for a played chord (not ridden: loud stays louder than soft) */
        static const float PRE[4] = {1.0f, 2.0f, 3.0f, 2.9f}, LV[4] = {0.185f, 0.165f, 0.175f, 0.148f};
        if (!primed && t < 4) {
            up[0] = up[1] = BIAS[t];
            primed = true;
        }
        for (int i = 0; i < n; i++) {
            const float w = swap;
            wet += ((on ? w : 0.0f) - wet) * kw;
            tn += (tone - tn) * kp;
            dp += (depth - dp) * kp;
            float *x[2] = {&L[i], &R[i]};
            if (t == FX_PH) {
                ph += (0.05f * fexp2(tn * 7.0f)) / sr;
                ph -= ffloor(ph);
                for (int c = 0; c < 2; c++) {
                    const float lfo = 0.5f + 0.5f * sinTurn(ph + 0.22f * (float)c), in = *x[c];
                    const float g = tanW(minf(PI * 170.0f * fexp2(lfo * 4.4f * (0.3f + 0.7f * dp)) / sr, 1.0f)), k = (g - 1.0f) / (g + 1.0f);
                    float y = in + (0.15f + 0.6f * dp) * fb[c];
                    for (int s = 0; s < 6; s++) {
                        const float z = k * y + ap[c][s];
                        ap[c][s] = flushDn(y - k * z);
                        y = z;
                    }
                    fb[c] = softT(y);
                    *x[c] += wet * (0.72f * (in + (0.4f + 0.6f * dp) * y) - in);
                }
                continue;
            }
            if (t == FX_CR) {                    /* CRUSHER: fewer samples, fewer steps, its edges rounded by TONE */
                const float rate = fexp2(-5.6f * dp * dp), q = fexp2(9.0f - 6.0f * dp);
                cnt += rate;
                const bool take = cnt >= 1.0f;
                if (take)
                    cnt -= 1.0f;
                const float k = minf(1.0f, 0.02f + 1.1f * tn * tn);
                for (int c = 0; c < 2; c++) {
                    const float in = *x[c];
                    if (take)
                        hold[c] = std::floor(in * 1.6f * q + 0.5f) / (q * 1.6f);
                    lpo[c][0] += (hold[c] - lpo[c][0]) * k;
                    lpo[c][1] += (lpo[c][0] - lpo[c][1]) * minf(1.0f, k * 1.6f);
                    *x[c] += wet * (lpo[c][1] - in);
                }
                continue;
            }
            const float G = fexp2(GMAX[t] * (0.12f + 0.88f * dp)) * (t == FX_OD ? 1.0f : 1.4f);
            const float xr = 0.2f * G * PRE[t], make = LV[t] / (xr / std::sqrt(1.0f + 1.4f * xr * xr));
            const float kSub = 2.0f * PI * 90.0f / sr, kPre = minf(2.0f * PI * (t == FX_MT ? 260.0f : 140.0f) / sr, 0.5f);
            const float kLo = minf(2.0f * PI * 1100.0f * fexp2(tn * 3.4f) / sr, 0.9f);
            for (int c = 0; c < 2; c++) {
                const float in = *x[c];
                sub[c] += (in - sub[c]) * kSub;
                pre[c] += (in - pre[c]) * kPre;
                const float hi = (in - (t == FX_FZ ? 0.35f : 0.75f) * pre[c]) * G;
                float s0, s1, q0, q1, q2, q3;
                a[c].up(hi, s0, s1);
                b[c].up(s0, q0, q1);
                b[c].up(s1, q2, q3);
                q0 = shape(t, q0, up[c]);
                q1 = shape(t, q1, up[c]);
                q2 = shape(t, q2, up[c]);
                q3 = shape(t, q3, up[c]);
                const float h0 = b[c].down(q0, q1), h1 = b[c].down(q2, q3);
                float y = a[c].down(h0, h1);
                dcb[c] += (y - dcb[c]) * 0.0012f;
                y -= dcb[c];
                if (t == FX_MT) {                /* the middle scooped out */
                    mid[c][0] += (y - mid[c][0]) * minf(2.0f * PI * 1500.0f / sr, 0.9f);
                    mid[c][1] += (mid[c][0] - mid[c][1]) * minf(2.0f * PI * 380.0f / sr, 0.9f);
                    y -= 0.62f * (mid[c][0] - mid[c][1]);
                }
                lpo[c][0] += (y - lpo[c][0]) * kLo;
                lpo[c][1] += (lpo[c][0] - lpo[c][1]) * minf(kLo * 1.8f, 0.95f);
                *x[c] += wet * (lpo[c][1] * make + 0.45f * sub[c] - in);
            }
        }
        for (int c = 0; c < 2; c++) {
            a[c].flush();
            b[c].flush();
            sub[c] = flushDn(sub[c]);
            pre[c] = flushDn(pre[c]);
            lpo[c][0] = flushDn(lpo[c][0]);
            lpo[c][1] = flushDn(lpo[c][1]);
            dcb[c] = flushDn(dcb[c]);
        }
    }
};

/* DELAY / CHORUS */
struct DelayFx {
    Line d[2], ch[2];
    float sr = 48000, t = 0.3f, dip = 1, lv = 0, tm = 0.5f, f = 0, lp[2] = {}, hp[2] = {}, ph = 0, clp[2] = {}, ffb[2] = {}, wD = 0, wC = 0, wF = 0;
    void prepare(float r)
    {
        sr = r;
        for (int c = 0; c < 2; c++) {
            d[c].prepare((int)(r * 2.9f));
            ch[c].prepare((int)(r * 0.06f));
        }
        clear();
    }
    void clear()
    {
        for (int c = 0; c < 2; c++) {
            d[c].clear();
            ch[c].clear();
            lp[c] = hp[c] = clp[c] = ffb[c] = 0.0f;
        }
        wD = wC = wF = lv = 0.0f;
    }
    /* sync: whole notes, or 0 */
    void run(float *L, float *R, int n, int type, float time, float level, float fbk, float note, float bpm)
    {
        const bool del = type == DC_DLY || type == DC_PAN || type == DC_DLYCH, cho = type == DC_CH1 || type == DC_CH2 || type == DC_DLYCH, fl = type == DC_FL;
        if (level <= 0.0f && lv < 1e-4f) {
            if (lv > 0.0f)
                clear();
            return;
        }
        float sec = delaySec(time);
        if (note > 0.0f) {
            sec = note * 240.0f / maxf(bpm, 20.0f);
            while (sec > 2.7f)
                sec *= 0.5f;
        }
        const float kw = 1.0f - std::exp(-1.0f / (0.03f * sr)), kt = 1.0f - std::exp(-1.0f / (0.12f * sr)), ms = sr * 0.001f;
        const float lpk = 1.0f - std::exp(-2.0f * PI * 7200.0f / sr), hpk = 1.0f - std::exp(-2.0f * PI * 85.0f / sr), clk = 1.0f - std::exp(-2.0f * PI * 9500.0f / sr);
        /* the chorus after a bucket brigade's: a triangle bends two lines against each other, I slow and wide, II quicker */
        const bool two = type == DC_CH2;
        const float cr = two ? 0.86f : 0.51f;
        for (int i = 0; i < n; i++) {
            lv += (level - lv) * kw;
            tm += (time - tm) * kw;
            f += (fbk - f) * kw;
            wD += ((del ? 1.0f : 0.0f) - wD) * kw;
            wC += ((cho ? 1.0f : 0.0f) - wC) * kw;
            wF += ((fl ? 1.0f : 0.0f) - wF) * kw;
            float l = L[i], r = R[i];
            if (wD > 1e-4f || del) {
                const float g = swtd_dl_move(&t, &dip, sec, kt, 1.0f / sr, sr);   /* (a jump dips and is there: no chirp) */
                const float tt = t * sr, a = g * d[0].get(tt), b = g * d[1].get(type == DC_PAN ? tt : tt * 1.006f + 50.0f);
                const float fb = 0.97f * f * minf(1.0f, 0.62f + 9.0f * t);   /* (a few milliseconds: a comb, not a siren) */
                const float xa = type == DC_PAN ? 0.5f * (l + r) + fb * b : l + fb * a, xb = type == DC_PAN ? a : r + fb * b;
                const float in[2] = {xa, xb};
                for (int c = 0; c < 2; c++) {
                    lp[c] += (in[c] - lp[c]) * lpk;
                    hp[c] += (lp[c] - hp[c]) * hpk;
                    d[c].put(flushDn(1.5f * softT((lp[c] - hp[c]) * (1.0f / 1.5f))));
                }
                const float gw = wD * std::sqrt(lv) * 0.85f;
                l += a * gw;
                r += b * gw;
            } else {
                d[0].put(0.0f);
                d[1].put(0.0f);
            }
            if (wC > 1e-4f || wF > 1e-4f || cho || fl) {
                const float hz = (fl || wF > wC ? 0.03f : cr * 0.25f) * fexp2(tm * (fl || wF > wC ? 7.0f : 4.0f));
                ph += (type == DC_DLYCH ? 0.6f : hz) / sr;
                ph -= ffloor(ph);
                const float tri = 1.0f - 4.0f * std::fabs(ph - 0.5f), sm = tri * (1.5f - 0.5f * tri * tri);
                const float x0 = l + 0.7f * wF * softT(ffb[0]), x1 = r + 0.7f * wF * softT(ffb[1]);
                ch[0].put(flushDn(x0));
                ch[1].put(flushDn(x1));
                const float bc = 3.5f, dc = two ? 1.9f : 1.55f, bf = 2.4f, df = 2.1f;
                const float ba = bc + (bf - bc) * wF, da = dc + (df - dc) * wF;
                float o[2] = {ch[0].get((ba + da * sm) * ms), ch[1].get((ba - da * sm * (1.0f - 0.55f * wF)) * ms)};
                for (int c = 0; c < 2; c++) {
                    ffb[c] = o[c];
                    clp[c] += (o[c] - clp[c]) * clk;
                    o[c] = clp[c];
                }
                const float gw = (wC + wF) * (type == DC_DLYCH ? 0.75f : std::sqrt(lv)) * 0.85f, dry = 1.0f - 0.22f * gw;
                l = l * dry + o[0] * gw;
                r = r * dry + o[1] * gw;
            }
            L[i] = l;
            R[i] = r;
        }
        for (int c = 0; c < 2; c++) {
            lp[c] = flushDn(lp[c]);
            hp[c] = flushDn(hp[c]);
            clp[c] = flushDn(clp[c]);
        }
    }
};

/* REVERB: ambience, room, two halls, plate, and MODULATION, whose tail sways in pitch */
struct ReverbFx {
    swtd::Hall hall;
    Line mo[2];
    float sr = 48000, lv = 0, tm = 0.5f, hp = 0, ph = 0, md = 0, pre = 0.01f;
    int now = 2;
    float swap = 1.0f;
    struct Kind { float size, t0, t1, damp, pre, hp, mod, wet; };
    static const Kind &kind(int i)
    {
        static const Kind K[6] = {{0.42f, 0.10f, 0.9f, 8200, 0.001f, 130, 0, 1.45f}, {0.62f, 0.20f, 2.4f, 6400, 0.004f, 120, 0, 1.15f}, {1.30f, 0.6f, 8.0f, 6800, 0.012f, 90, 0, 1.0f},
            {1.75f, 1.2f, 16.0f, 4600, 0.026f, 90, 0, 1.0f}, {1.0f, 0.35f, 6.0f, 9800, 0.002f, 150, 0, 1.0f}, {1.55f, 1.0f, 14.0f, 5400, 0.016f, 110, 1, 1.0f}};
        return K[i % 6];
    }
    void prepare(float r)
    {
        sr = r;
        hall.prepare(r, 1.8f);
        for (auto &l : mo)
            l.prepare((int)(r * 0.05f));
        clear();
    }
    void clear()
    {
        hall.clear();
        for (auto &l : mo)
            l.clear();
        lv = hp = md = 0.0f;
        swap = 1.0f;
    }
    void run(float *L, float *R, int n, int type, float time, float level, float preMs)
    {
        if (level <= 0.0f && lv < 1e-4f) {
            if (lv > 0.0f)
                clear();
            now = type;
            return;
        }
        if (type != now) {
            swap -= (float)n / (0.05f * sr);
            if (swap <= 0.0f) {
                now = type;
                hall.clear();
                swap = 0.0f;
            }
        } else
            swap = minf(swap + (float)n / (0.05f * sr), 1.0f);
        const Kind &K = kind(now);
        const float kw = 1.0f - std::exp(-1.0f / (0.03f * sr)), rhk = 1.0f - std::exp(-2.0f * PI * K.hp / sr);
        const float pd = clampf(K.pre + preMs * 0.0007f, 0.0f, 0.095f);
        for (int i = 0; i < n; i++) {
            lv += (level - lv) * kw;
            tm += (time - tm) * kw;
            float in = 0.5f * (L[i] + R[i]) * minf(1.0f, lv * 50.0f) * swap;
            hp += (in - hp) * rhk;
            in -= hp;
            float yl, yr;
            hall.run(in, K.t0 * std::pow(K.t1 / K.t0, tm), K.damp, yl, yr, K.size, pd);
            md += (K.mod - md) * kw;
            if (md > 1e-3f || K.mod > 0.0f) {
                ph += 0.62f / sr;
                ph -= ffloor(ph);
                mo[0].put(yl);
                mo[1].put(yr);
                const float s = sinTurn(ph) * md, c = sinTurn(ph + 0.31f) * md, ms = sr * 0.001f;
                yl = mo[0].get((6.0f + 4.2f * s) * ms);
                yr = mo[1].get((6.0f + 4.2f * c) * ms);
            }
            const float g = lv * lv * (3.0f - 2.0f * lv) * 0.4f + lv * 0.75f;
            L[i] = L[i] * (1.0f - 0.25f * lv) + yl * g * K.wet * swap;
            R[i] = R[i] * (1.0f - 0.25f * lv) + yr * g * K.wet * swap;
        }
        hall.flush();
        hp = flushDn(hp);
    }
};
} // namespace sf
