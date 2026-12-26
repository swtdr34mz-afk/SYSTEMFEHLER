/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
/* SYSTEMFEHLER's engine, without JUCE: g++ -O2 -std=c++17 -Idsp -Icommon tests/engine_tests.cpp dsp/Engine.cpp dsp/Params.cpp dsp/Presets.cpp */
#include "Engine.h"
#include "Presets.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>
using namespace sf;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); fails++; } } while (0)

struct Run {
    std::unique_ptr<Engine> e{new Engine()};
    std::vector<float> L, R;
    Run() { e->prepare(48000.0); }
    float go(float sec, bool *bad = nullptr)     /* the peak over that long */
    {
        int n = (int)(sec * 48000.0f);
        L.assign((size_t)n, 0.0f);
        R.assign((size_t)n, 0.0f);
        e->render(L.data(), R.data(), n);
        float pk = 0.0f;
        for (int i = 0; i < n; i++) {
            if (!std::isfinite(L[i]) || !std::isfinite(R[i])) { if (bad) *bad = true; }
            pk = std::max(pk, std::max(std::fabs(L[i]), std::fabs(R[i])));
        }
        return pk;
    }
    float rms(float sec)
    {
        go(sec);
        double s = 0;
        for (float x : L) s += (double)x * x;
        return (float)std::sqrt(s / (double)L.size());
    }
    int voicesOf(int part) const
    {
        int n = 0;
        for (int i = 0; i < MAXV; i++)
            if (e->voiceNote(i) >= 0 && e->voicePart(i) == part && e->voiceLevel(i) > 0.0f) n++;
        return n;
    }
};

/* the frequency by zero crossings */
static float freqOf(const std::vector<float> &x)
{
    int c = 0, first = -1, last = -1;
    for (size_t i = 1; i < x.size(); i++)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f) { if (first < 0) first = (int)i; last = (int)i; c++; }
    return c > 1 ? (float)(c - 1) * 48000.0f / (float)(last - first) : 0.0f;
}

static double band(const std::vector<float> &x, double hz)       /* one frequency's level (Goertzel, Hann) */
{
    double w = 2 * 3.14159265358979 * hz / 48000.0, c = 2 * std::cos(w), a = 0, b = 0;
    for (size_t i = 0; i < x.size(); i++) {
        double h = 0.5 - 0.5 * std::cos(2 * 3.14159265358979 * (double)i / (double)x.size()), t = x[i] * h + c * a - b;
        b = a;
        a = t;
    }
    return 4.0 * std::sqrt(std::max(0.0, a * a + b * b - c * a * b)) / (double)x.size();
}


using KV = std::vector<std::pair<int, int>>;
static std::vector<float> sound(const KV &kv, int note = 48, float vel = 1.0f, float skip = 0.2f, float len = 0.4f, int part = 0)
{
    Run r;
    for (auto &k : kv) r.e->setParam(part, k.first, k.second);
    r.e->noteOn(note, vel);
    r.go(skip);
    r.go(len);
    return r.L;
}
static double rmsOf(const std::vector<float> &x)
{
    double s = 0;
    for (float v : x) s += (double)v * v;
    return std::sqrt(s / (double)std::max<size_t>(x.size(), 1));
}
/* how much sound lies over a frequency (a steep look: 60 Goertzels) */
static double above(const std::vector<float> &x, double hz)
{
    double s = 0;
    for (int i = 0; i < 60; i++) { double b = band(x, hz * std::pow(20000.0 / hz, (i + 0.5) / 60.0)); s += b * b; }
    return std::sqrt(s);
}
static double diff(const std::vector<float> &a, const std::vector<float> &b)
{
    double d = 0, n = 0;
    for (int i = 0; i < 130; i++) {              /* the C's harmonics, and what lies between */
        double f = i < 60 ? 65.406 * (i + 1) : 60.0 * std::pow(200.0, (i - 60) / 70.0), x = band(a, f), y = band(b, f);
        d += std::fabs(x - y);
        n += x + y;
    }
    return d / std::max(n, 1e-9);
}

int main()
{
    makeFactory();
    { /* Init Patch at pitch, every octave right */
        for (int o = 0; o < 6; o++) {
            Run r;
            r.e->setParam(0, P_O1_OCT, o);
            r.e->setParam(0, P_COND, -512);
            r.e->noteOn(69, 0.8f);
            r.go(0.3f);
            r.go(0.8f);
            float f = freqOf(r.L), want = 440.0f * std::exp2((float)(o - 3));
            CHECK(std::fabs(f / want - 1.0f) < 0.008f, "octave %d: %.1f for %.1f", o, f, want);
        }
    }
    { /* every variation's every wave at several COLORs, both oscillators, low, middle and high: heard, finite, under -3 dBFS */
        for (int osc = 0; osc < 2; osc++)
            for (int var = 0; var < 4; var++)
                for (int w = 0; w < 6; w++)
                    for (int c : {0, 400, 1023})
                        for (int note : {30, 60, 98}) {
                            Run r;
                            r.e->setParam(0, P_MIX_1, osc ? 0 : 1023);
                            r.e->setParam(0, P_MIX_2, osc ? 1023 : 0);
                            r.e->setParam(0, osc ? P_O2_VAR : P_O1_VAR, var);
                            r.e->setParam(0, osc ? P_O2_WAVE : P_O1_WAVE, w);
                            r.e->setParam(0, osc ? P_O2_COLOR : P_O1_COLOR, c);
                            r.e->noteOn(note, 1.0f);
                            bool bad = false;
                            r.go(0.05f, &bad);
                            float q = r.rms(0.2f), pk = 0;
                            for (float x : r.L) pk = std::max(pk, std::fabs(x));
                            CHECK(!bad && q > 0.012f && pk <= 0.7081f, "osc %d var %d wave %d color %d note %d: rms %.4f peak %.4f", osc + 1, var + 1, w + 1, c, note, q, pk);
                        }
    }
    { /* in tune: the pitched waves keep the key's frequency whatever COLOR says */
        for (auto &t : std::vector<std::array<int, 2>>{{0, W_SAW}, {0, W_SQR}, {0, W_TRI}, {0, W_SAW2}, {1, W_NSAW}, {1, W_LOGIC}, {1, W_FM}, {1, W_FMSYNC}, {1, W_VOWEL}, {2, 0}, {2, 2}, {3, 0}, {3, 1}, {3, 2}})
            for (int c : {0, 500, 900}) {
                auto x = sound({{P_O1_VAR, t[0]}, {P_O1_WAVE, t[1]}, {P_O1_COLOR, c}, {P_COND, -512}}, 57, 1.0f, 0.2f, 1.0f);
                double on = 0, off = 0;
                for (int h = 1; h <= 10; h++) {
                    on += band(x, 220.0 * h) + band(x, 220.0 * h + 1.5) + band(x, 220.0 * h - 1.5);
                    off += band(x, 220.0 * (h + 0.37)) + band(x, 220.0 * (h + 0.63));
                }
                CHECK(on > (t[1] == W_SAW2 && t[0] == 0 ? 1.2 : t[1] == W_NSAW && t[0] == 1 ? 2.0 : 6.0) * off, "var %d wave %d color %d is off its harmonics (%.4f / %.4f)", t[0] + 1, t[1] + 1, c, on, off);
            }
    }
    { /* no fold-over: a high saw has next to nothing between its harmonics */
        auto x = sound({{P_COND, -512}}, 93, 1.0f, 0.2f, 0.6f);
        double on = band(x, 1760.0), worst = 0;
        for (double f = 300; f < 18000; f += 97.0)
            if (std::fabs(f / 1760.0 - std::round(f / 1760.0)) > 0.12) worst = std::max(worst, band(x, f));
        CHECK(20 * std::log10(worst / on) < -62.0, "aliasing at %.1f dB", 20 * std::log10(worst / on));
    }
    { /* COLOR, what moves it, CROSS MOD, RING, SYNC, OSC 3, noise, the pitch envelope: each changes the sound */
        const KV two = {{P_MIX_2, 1023}, {P_O2_COARSE, 7}};
        auto a = sound(two);
        for (auto &kv : KV{{P_O1_XMOD, 600}, {P_O2_RING, 1}, {P_O2_SYNC, 1}, {P_MIX_3, 900}, {P_MIX_N, 900}, {P_O1_COLOR, 700}, {P_O2_COLOR, 700}, {P_O1_VAR, 2}, {P_O2_VAR, 3}}) {
            KV k = two;
            k.push_back(kv);
            CHECK(diff(a, sound(k)) > (kv.first == P_MIX_N ? 0.02 : 0.05), "param %s changes nothing (%.3f)", PARAMS[kv.first].id, diff(a, sound(k)));
        }
        for (int m = 1; m < 6; m++)
            CHECK(diff(sound({{P_O1_WAVE, W_SQR}, {P_O1_COLOR, 900}, {P_FS, 300}, {P_AS, 500}}), sound({{P_O1_WAVE, W_SQR}, {P_O1_COLOR, 900}, {P_O1_MOD, m}, {P_FS, 300}, {P_AS, 500}})) > 0.02, "COLOR MOD %d does nothing", m);
        /* synced, the pitch is OSC 1's, and PITCH ENV leaves OSC 1 alone */
        auto s = sound({{P_MIX_1, 0}, {P_MIX_2, 1023}, {P_O2_COARSE, 7}, {P_O2_SYNC, 1}, {P_PE_INT, 511}, {P_PE_D, 1023}});
        double on = 0, off = 0;
        for (int h = 1; h < 40; h++) { on += band(s, 130.81 * h); off += band(s, 130.81 * (h + 0.4)); }
        CHECK(on > 8 * off, "SYNC lost OSC 1's pitch (%.4f / %.4f)", on, off);
        Run r;
        r.e->setParam(0, P_PE_INT, 400);
        r.e->setParam(0, P_PE_D, 700);
        r.e->noteOn(57, 1.0f);
        r.go(0.02f);
        r.go(0.05f);
        float hi = freqOf(r.L);
        r.go(4.0f);
        r.go(0.3f);
        CHECK(hi > 260.0f && std::fabs(freqOf(r.L) / 220.0f - 1.0f) < 0.02f, "PITCH ENV: starts at %.1f, ends at %.1f", hi, freqOf(r.L));
    }
    { /* the filter: every variation and type, CUTOFF and RESO at their ends: finite, bounded; low cutoffs darker; full RESO sings */
        for (int v = 0; v < 8; v++)
            for (int t = 0; t < 6; t++)
                for (int c : {0, 512, 1023})
                    for (int q : {0, 700, 1023})
                        for (int note : {33, 81}) {
                            Run r;
                            r.e->setParam(0, P_F_VAR, v);
                            r.e->setParam(0, P_F_TYPE, t);
                            r.e->setParam(0, P_CUTOFF, c);
                            r.e->setParam(0, P_RESO, q);
                            r.e->setParam(0, P_MIX_N, 500);
                            r.e->noteOn(note, 1.0f);
                            bool bad = false;
                            float pk = r.go(0.3f, &bad);
                            CHECK(!bad && pk <= 0.7081f, "filter %d type %d cutoff %d reso %d: %.3f", v + 1, t + 1, c, q, pk);
                        }
        for (int v : {FV_LPHP, FV_EINSER, FV_ACHTER, FV_SECHSER}) {
            auto open = sound({{P_F_VAR, v}, {P_CUTOFF, 1023}}), dark = sound({{P_F_VAR, v}, {P_CUTOFF, 400}});
            CHECK(above(dark, 2000) < 0.15 * above(open, 2000), "filter %d does not close (%.4f / %.4f)", v + 1, above(dark, 2000), above(open, 2000));
            /* 24 steeper than 18 steeper than 12 */
            double s24 = above(sound({{P_F_VAR, v}, {P_CUTOFF, 520}, {P_F_TYPE, 0}}), 3000), s18 = above(sound({{P_F_VAR, v}, {P_CUTOFF, 520}, {P_F_TYPE, 1}}), 3000), s12 = above(sound({{P_F_VAR, v}, {P_CUTOFF, 520}, {P_F_TYPE, 2}}), 3000);
            CHECK(s24 < s18 && s18 < s12, "filter %d: slopes %.5f %.5f %.5f", v + 1, s24, s18, s12);
            /* it sings with nothing in it, at the cutoff */
            auto sing = sound({{P_F_VAR, v}, {P_MIX_1, 0}, {P_MIX_N, 60}, {P_RESO, 1023}, {P_CUTOFF, 560}}, 60, 1.0f, 1.0f, 0.5f);
            float want = 18.0f * std::exp2(560.0f / 1023.0f * 10.2f), f = freqOf(sing);
            CHECK(rmsOf(sing) > 0.01 && std::fabs(12 * std::log2(f / want)) < 1.5, "filter %d sings at %.0f for %.0f, %.4f", v + 1, f, want, rmsOf(sing));
        }
        auto hp = sound({{P_F_TYPE, FT_HP24}, {P_CUTOFF, 640}});
        CHECK(band(hp, 130.81) < 0.05 * band(sound({}), 130.81), "HPF -24 lets the root through");
        CHECK(band(sound({{P_HPF, 700}}), 130.81) < 0.25 * band(sound({}), 130.81), "HPF CUTOFF does nothing");
        /* side band: evenly spaced teeth in the noise */
        auto sb = sound({{P_F_VAR, FV_SBF}, {P_F_TYPE, 3}, {P_MIX_1, 0}, {P_MIX_N, 1023}, {P_CUTOFF, 0}, {P_RESO, 900}}, 60, 1.0f, 0.5f, 1.0f);
        double tooth = 0, gap = 0;
        for (int h = 1; h < 8; h++)
            for (int d = -4; d <= 4; d++) { tooth += band(sb, 300.0 * h + d); gap += band(sb, 300.0 * (h + 0.5) + d); }
        CHECK(tooth > 3.0 * gap, "SIDE BAND has no teeth (%.4f / %.4f)", tooth, gap);
        for (int v : {FV_FMT2, FV_FMT3, FV_HARM, FV_SBF})
            CHECK(diff(sound({{P_F_VAR, v}, {P_F_TYPE, 3}, {P_CUTOFF, 100}, {P_RESO, 500}}), sound({{P_F_VAR, v}, {P_F_TYPE, 3}, {P_CUTOFF, 900}, {P_RESO, 500}})) > 0.1, "filter %d: CUTOFF does nothing (%.3f)", v + 1, diff(sound({{P_F_VAR, v}, {P_F_TYPE, 3}, {P_CUTOFF, 100}, {P_RESO, 500}}), sound({{P_F_VAR, v}, {P_F_TYPE, 3}, {P_CUTOFF, 900}, {P_RESO, 500}})));
        CHECK(diff(sound({{P_F_VAR, FV_HARM}, {P_RESO, 900}}), sound({{P_F_VAR, FV_HARM}, {P_RESO, 900}, {P_HPF, 512}})) > 0.05, "HARMONIC: HPF does nothing");
    }
    { /* the envelopes last: attack and release at their ends really take their seconds */
        Run r;
        r.e->setParam(0, P_AR, 1023);
        r.e->noteOn(60, 1.0f);
        float on = r.rms(0.4f);
        r.e->noteOff(60);
        r.go(1.0f);
        float later = r.rms(0.2f);
        CHECK(later > 0.45f * on, "release at full: %.4f a second later, %.4f before", later, on);
        Run q;
        q.e->setParam(0, P_AR, 0);
        q.e->noteOn(60, 1.0f);
        q.go(0.3f);
        q.e->noteOff(60);
        q.go(0.05f);
        CHECK(q.go(0.1f) < 1e-3f, "release at 0 rings on");
        Run a;
        a.e->setParam(0, P_AA, 1023);
        a.e->noteOn(60, 1.0f);
        float early = a.rms(0.5f);
        a.go(4.0f);
        CHECK(early < 0.45f * a.rms(0.5f), "attack at full is no attack");
        /* AMP MODE: the gate alone, the filter's envelope */
        CHECK(rmsOf(sound({{P_AMPMODE, AM_GATE}, {P_AS, 0}, {P_AD, 0}}, 48, 1, 0.5f)) > 0.02, "GATE does not hold");
        CHECK(rmsOf(sound({{P_AMPMODE, AM_FENV}, {P_FS, 0}, {P_FD, 200}}, 48, 1, 0.8f)) < 0.002, "the filter's envelope does not close the amp");
    }
    { /* the LFO: vibrato, wah, tremolo; every variation and wave moves; TRIG ENV strikes again; FADE holds it back */
        for (int v = 0; v < 3; v++)
            for (int w = 0; w < 6; w++) {
                Run r;
                for (auto &k : KV{{P_LFO_VAR, v}, {P_LFO_WAVE, w}, {P_LFO_RATE, 640}, {P_LFO_AMP, 511}}) r.e->setParam(0, k.first, k.second);
                r.e->noteOn(60, 1.0f);
                r.go(0.1f);
                float lo = 9, hi = 0;
                for (int i = 0; i < 60; i++) { float x = r.rms(0.02f); lo = std::min(lo, x); hi = std::max(hi, x); }
                CHECK(hi > 1.25f * lo, "LFO var %d wave %d does not move (%.4f..%.4f)", v + 1, w + 1, lo, hi);
            }
        CHECK(diff(sound({}), sound({{P_LFO_PITCH, 300}, {P_LFO_RATE, 700}})) > 0.1, "no vibrato");
        for (int k = 0; k < NLFO; k++) {         /* each of the four on its own: pitch, filter, amp, COLOR, TRIG ENV; and all beside each other */
            const int rate = lfoP(k, P_LFO_RATE);
            CHECK(diff(sound({}), sound({{lfoP(k, P_LFO_PITCH), 300}, {rate, 700}})) > 0.1, "LFO %d: no vibrato", k + 1);
            CHECK(diff(sound({{P_CUTOFF, 500}}), sound({{P_CUTOFF, 500}, {lfoP(k, P_LFO_FILT), 300}, {rate, 700}})) > 0.03, "LFO %d: no wah", k + 1);
            CHECK(diff(sound({}), sound({{lfoP(k, P_LFO_AMP), 400}, {rate, 700}})) > 0.03, "LFO %d: no tremolo", k + 1);
            CHECK(diff(sound({{P_O1_WAVE, W_SQR}, {P_O1_COLOR, 900}}), sound({{P_O1_WAVE, W_SQR}, {P_O1_COLOR, 900}, {P_O1_MOD, CM_LFO + k}, {rate, 700}})) > 0.03, "LFO %d does not reach COLOR", k + 1);
            CHECK(diff(sound({{P_AS, 0}, {P_AD, 300}}), sound({{P_AS, 0}, {P_AD, 300}, {lfoP(k, P_LFO_TENV), 1}, {rate, 700}})) > 0.03, "LFO %d: no TRIG ENV", k + 1);
        }
        CHECK(diff(sound({{P_LFO_PITCH, 300}, {P_LFO_RATE, 700}}), sound({{P_LFO_PITCH, 300}, {P_LFO_RATE, 700}, {P_L3_AMP, 511}, {P_L3_RATE, 500}})) > 0.03, "LFO 3 is lost beside LFO 1");
        CHECK(diff(sound({{P_CUTOFF, 500}}), sound({{P_CUTOFF, 500}, {P_LFO_FILT, 300}, {P_LFO_RATE, 700}})) > 0.03, "no wah");
        Run t;
        for (auto &k : KV{{P_LFO_TENV, 1}, {P_LFO_RATE, 560}, {P_AS, 0}, {P_AD, 300}}) t.e->setParam(0, k.first, k.second);
        t.e->noteOn(60, 1.0f);
        t.go(1.0f);
        CHECK(t.go(1.0f) > 0.05f, "TRIG ENV does not strike again");
        Run f;
        for (auto &k : KV{{P_LFO_FADE, 900}, {P_LFO_PITCH, 511}, {P_LFO_RATE, 640}, {P_COND, -512}}) f.e->setParam(0, k.first, k.second);
        f.e->noteOn(69, 1.0f);
        f.go(0.05f);
        f.go(0.10f);
        CHECK(std::fabs(freqOf(f.L) / 440.0f - 1.0f) < 0.05f, "FADE TIME does not hold the LFO back (%.1f)", freqOf(f.L));
    }
    { /* the elders: pulse, saw and sub in the mixer; OSC 3 and noise rest in ACHTER, RING is LOW FREQ there */
        for (int m = 1; m < 3; m++)
            for (int w = 0; w < 6; w++) {
                double x = rmsOf(sound({{P_MODEL, m}, {P_O1_WAVE, w}, {P_MIX_2, 800}, {P_O2_WAVE, w}, {P_MIX_3, 500}}));
                CHECK(x > 0.015 && x < 0.5, "model %d wave %d: %.4f", m, w, x);
            }
        auto pul = sound({{P_MODEL, MD_SECHSER}, {P_MIX_1, 1023}}), saw = sound({{P_MODEL, MD_SECHSER}, {P_MIX_1, 0}, {P_MIX_2, 1023}}), sub = sound({{P_MODEL, MD_SECHSER}, {P_MIX_1, 0}, {P_MIX_3, 1023}});
        CHECK(band(pul, 261.63) < 0.1 * band(pul, 130.81) && band(saw, 261.63) > 0.3 * band(saw, 130.81) && band(sub, 65.41) > 0.05, "SECHSER's mixer");
        CHECK(diff(sound({{P_MODEL, MD_ACHTER}}), sound({{P_MODEL, MD_ACHTER}, {P_MIX_3, 1023}, {P_MIX_N, 1023}})) < 0.02, "ACHTER has no OSC 3 and no noise knob");
        CHECK(band(sound({{P_MODEL, MD_SECHSER}, {P_HPF, 0}}), 65.41 * 2) > 1.15 * band(sound({{P_MODEL, MD_SECHSER}, {P_HPF, 160}}), 65.41 * 2), "SECHSER: HPF at 0 lifts the bass");
    }
    { /* the keys: poly to 8 and 16, mono, unison, portamento, legato, chord memory, hold, octave, velocity off */
        Run r;
        r.e->setGlobal(G_VOICES, 0);
        for (int i = 0; i < 10; i++) r.e->noteOn(48 + i * 3, 0.9f);
        r.go(0.2f);
        CHECK(r.e->voicesSounding() == 8, "8 voices: %d", r.e->voicesSounding());
        r.e->setGlobal(G_VOICES, 1);
        for (int i = 0; i < 18; i++) r.e->noteOn(40 + i * 2, 0.9f);
        r.go(0.2f);
        CHECK(r.e->voicesSounding() == 16, "16 voices: %d", r.e->voicesSounding());
        for (int k = 2; k < 4; k++) {            /* 32 and 64, all at once, and quiet again after; loud as they are, the output holds */
            r.e->setGlobal(G_VOICES, k);
            r.go(1.0f);
            for (int i = 0; i < 70; i++) r.e->noteOn(24 + i, 0.9f);
            r.go(0.3f);
            CHECK(r.e->voicesSounding() == (k == 2 ? 32 : 64), "%d voices: %d", k == 2 ? 32 : 64, r.e->voicesSounding());
            float top = 0; for (float x : r.L) top = std::max(top, std::fabs(x));
            CHECK(top > 0.05f && top < 0.75f, "%d voices: peak %.3f", k == 2 ? 32 : 64, top);
            for (int i = 0; i < 70; i++) r.e->noteOff(24 + i);
            r.go(2.0f);
            CHECK(r.e->voicesSounding() == 0, "%d voices hang", k == 2 ? 32 : 64);
        }
        Run m;
        m.e->setParam(0, P_VMODE, VM_MONO);
        m.e->setParam(0, P_COND, -512);
        m.e->noteOn(57, 1);
        m.go(0.1f);
        m.e->noteOn(69, 1);
        m.go(0.1f);
        m.go(0.3f);
        CHECK(m.e->voicesSounding() == 1 && std::fabs(freqOf(m.L) / 440.0f - 1) < 0.02f, "MONO: %d voices at %.1f", m.e->voicesSounding(), freqOf(m.L));
        m.e->noteOff(69);
        m.go(0.1f);
        m.go(0.3f);
        CHECK(std::fabs(freqOf(m.L) / 220.0f - 1) < 0.02f, "MONO: the held key comes back (%.1f)", freqOf(m.L));
        m.e->noteOff(57);
        m.go(1.0f);
        CHECK(m.e->voicesSounding() == 0, "MONO hangs");
        Run u;
        u.e->setParam(0, P_VMODE, VM_UNISON);
        u.e->noteOn(57, 1);
        u.go(0.2f);
        CHECK(u.e->voicesSounding() == 16, "UNISON: %d", u.e->voicesSounding());
        u.e->setGlobal(G_VOICES, 3);
        u.e->noteOn(57, 1);
        u.go(0.2f);
        CHECK(u.e->voicesSounding() == 16, "UNISON of 64: %d", u.e->voicesSounding());
        Run c;
        c.e->setParam(0, P_CHORD, 1);
        c.e->noteOn(48, 1);
        c.go(0.2f);
        CHECK(c.voicesOf(0) == 4, "CHORD MEMORY: %d", c.voicesOf(0));
        c.e->noteOn(55, 1);                      /* (shares notes with the first chord) */
        c.go(0.1f);
        c.e->noteOff(48);
        c.go(0.8f);
        CHECK(c.voicesOf(0) == 4, "CHORD MEMORY: a shared note died with the other key (%d)", c.voicesOf(0));
        c.e->noteOff(55);
        c.go(1.0f);
        CHECK(c.e->voicesSounding() == 0, "CHORD MEMORY hangs");
        Run h;
        h.e->setGlobal(G_HOLD, 1);
        h.e->noteOn(48, 1);
        h.e->noteOff(48);
        h.go(1.0f);
        CHECK(h.voicesOf(0) == 1, "KEY HOLD does not hold");
        h.e->noteOn(60, 1);
        h.go(1.0f);
        CHECK(h.voicesOf(0) == 1 && [&] { for (int i = 0; i < MAXV; i++) if (h.e->voiceNote(i) == 60) return true; return false; }(), "KEY HOLD: a new key replaces the old one");
        h.e->noteOff(60);
        h.e->setGlobal(G_HOLD, 0);
        h.go(1.0f);
        CHECK(h.e->voicesSounding() == 0, "KEY HOLD off does not let go");
        Run o;
        o.e->setGlobal(G_OCTAVE, 1);
        o.e->setGlobal(G_TRANSP, 2);
        o.e->setParam(0, P_COND, -512);
        o.e->noteOn(55, 1);
        o.go(0.1f);
        o.e->setGlobal(G_OCTAVE, 0);             /* (changed under a held key: it still lets go) */
        o.go(0.3f);
        CHECK(std::fabs(freqOf(o.L) / 440.0f - 1) < 0.02f, "OCTAVE, TRANSPOSE: %.1f", freqOf(o.L));
        o.e->noteOff(55);
        o.go(1.0f);
        CHECK(o.e->voicesSounding() == 0, "OCTAVE leaves a note hanging");
        Run v;
        v.e->setParam(0, P_A_VEL, 1023);
        v.e->setGlobal(G_VELOFF, 1);
        v.e->noteOn(60, 0.05f);
        CHECK(v.rms(0.3f) > 0.05f, "VELOCITY OFF");
        Run p;
        for (auto &k : KV{{P_PORTA, 800}, {P_VMODE, VM_MONO}, {P_COND, -512}}) p.e->setParam(0, k.first, k.second);
        p.e->noteOn(45, 1);
        p.go(0.2f);
        p.e->noteOn(69, 1);
        p.go(0.1f);
        float mid = freqOf(p.L);
        CHECK(mid > 112.0f && mid < 400.0f, "PORTAMENTO: %.1f", mid);
    }
    { /* the arpeggiator: free and on the host's grid; it stops with the keys; all six types stay in range */
        for (int t = 0; t < 6; t++) {
            Run r;
            r.e->setParam(0, P_ARP_ON, 1);
            r.e->setParam(0, P_ARP_TYPE, t);
            for (int n : {48, 52, 55}) r.e->noteOn(n, 1);
            bool seen[128] = {};
            for (int i = 0; i < 400; i++) {
                r.go(0.005f);
                for (int v = 0; v < MAXV; v++) if (r.e->voiceNote(v) >= 0) seen[r.e->voiceNote(v)] = true;
            }
            int cnt = 0;
            for (bool b : seen) cnt += b;
            CHECK(cnt == (t >= AT_DN2 ? 6 : 3), "arp type %d: %d notes", t, cnt);
            for (int n : {48, 52, 55}) r.e->noteOff(n);
            r.go(1.0f);
            CHECK(r.e->voicesSounding() == 0, "arp hangs");
        }
    }
    { /* DUAL: layer and split, half the voices each; the balance reaches both ends */
        Run r;
        r.e->setGlobal(G_DUAL, 1);
        r.e->noteOn(60, 1);
        r.go(0.2f);
        CHECK(r.voicesOf(0) == 1 && r.voicesOf(1) == 1, "LAYER: %d + %d", r.voicesOf(0), r.voicesOf(1));
        r.e->setGlobal(G_TYPE, PT_SPLIT);
        r.go(1.0f);
        r.e->noteOn(59, 1);
        r.e->noteOn(60, 1);
        r.go(0.2f);
        CHECK(r.voicesOf(0) == 1 && r.voicesOf(1) == 1, "SPLIT: %d + %d", r.voicesOf(0), r.voicesOf(1));
        CHECK(GLOBALS[G_SPLIT].def == 60, "the split starts at C3");
    }
    { /* the effects: every type at several settings: finite, bounded, heard, none much louder than dry */
        double dry = rmsOf(sound({}));
        for (int t = 0; t < 6; t++)
            for (int d : {80, 512, 1023})
                for (int tn : {0, 512, 1023}) {
                    auto x = sound({{P_FX_TYPE, t}, {P_FX_DEPTH, d}, {P_FX_TONE, tn}});
                    double q = rmsOf(x) / dry;
                    CHECK(q > 0.30 && q < 2.6, "effect %d depth %d tone %d: %.2f times dry", t, d, tn, q);
                    for (float s : x) if (!std::isfinite(s) || std::fabs(s) > 0.7081f) { CHECK(false, "effect %d out of bounds", t); break; }
                }
        for (int t = 0; t < 6; t++) {            /* a chord comes out about as loud as it went in */
            auto ch = [&](int d) { Run r; r.e->setParam(0, P_FX_TYPE, t); r.e->setParam(0, P_FX_DEPTH, d); for (int n : {48, 55, 60, 64}) r.e->noteOn(n, 0.9f); r.go(0.2f); return r.rms(0.6f); };
            const float q = ch(700) / ch(0);
            CHECK(q > 0.55f && q < 1.45f, "effect %d: a chord %.2f times dry", t, q);
        }
        for (int t = 0; t < 6; t++)
            for (int tm : {0, 512, 1023}) {
                double q = rmsOf(sound({{P_DC_TYPE, t}, {P_DC_LEVEL, 1023}, {P_DC_TIME, tm}, {P_DC_FB, 1023}}, 48, 1, 1.0f)) / dry;
                CHECK(q > 0.45 && q < 2.6, "delay / chorus %d time %d: %.2f times dry", t, tm, q);
                double z = rmsOf(sound({{P_RV_TYPE, t}, {P_RV_LEVEL, 1023}, {P_RV_TIME, tm}}, 48, 1, 1.0f)) / dry;
                CHECK(z > 0.5 && z < 2.6, "reverb %d time %d: %.2f times dry", t, tm, z);
            }
        Run r;                                   /* a delay's echo comes after the note */
        r.e->setParam(0, P_DC_LEVEL, 800);
        r.e->setParam(0, P_DC_TIME, 800);
        r.e->setParam(0, P_AR, 0);
        r.e->noteOn(60, 1);
        r.go(0.08f);
        r.e->noteOff(60);
        r.go(0.12f);
        CHECK(r.go(0.5f) > 0.02f, "no echo");
    }
    { /* ERROR: off it is silent about itself; on it slips, in tune, bounded, and never clicks */
        Run r;
        for (auto &k : KV{{P_ERR_ON, 1}, {P_ERR_AMT, 1023}, {P_CUTOFF, 520}, {P_COND, -512}}) r.e->setParam(0, k.first, k.second);
        for (int n : {48, 55, 60, 64}) r.e->noteOn(n, 0.9f);
        float seen = 0, worst = 0;
        bool bad = false;
        for (int i = 0; i < 300; i++) {
            CHECK(r.go(0.02f, &bad) <= 0.7081f, "ERROR too loud");
            seen = std::max(seen, r.e->errLevel());
            for (size_t j = 1; j < r.L.size(); j++) worst = std::max(worst, std::fabs(r.L[j] - r.L[j - 1]));
        }
        CHECK(!bad && seen > 0.5f, "ERROR never happens (%.2f)", seen);
        CHECK(worst < 0.16f, "ERROR clicks (%.3f)", worst);
        Run q;
        q.e->noteOn(48, 0.9f);
        q.go(3.0f);
        CHECK(q.e->errLevel() == 0.0f, "ERROR while off");
    }
    { /* the factory: four, in range, INIT is what a fresh plugin starts on; each heard, none sounds by itself, none jumps out */
        Program init;
        programInit(init);
        CHECK(std::memcmp(init.p, FACTORY[0].p, sizeof init.p) == 0, "INIT differs from the defaults");
        double lo = 9, hi = 0;
        for (int f = 0; f < NFACTORY; f++) {
            for (int i = 0; i < NPARAM; i++)
                CHECK(FACTORY[f].p[i] >= PARAMS[i].lo && FACTORY[f].p[i] <= PARAMS[i].hi, "%s: %s out of range", FACTORY[f].name, PARAMS[i].id);
            Run r;
            r.e->setProgram(0, FACTORY[f]);
            CHECK(r.go(1.0f) == 0.0f, "%s sounds by itself", FACTORY[f].name);
            for (int n : {48, 55, 60, 64}) r.e->noteOn(f == 3 ? n - 12 : n, 0.85f);
            r.go(1.0f);
            double q = r.rms(1.0f);
            std::printf("  %-16s rms %.4f\n", FACTORY[f].name, q);
            lo = std::min(lo, q);
            hi = std::max(hi, q);
            for (int n : {48, 55, 60, 64}) r.e->noteOff(f == 3 ? n - 12 : n);
            r.go(30.0f);
            CHECK(r.e->voicesSounding() == 0 && r.e->idle(), "%s does not come to rest", FACTORY[f].name);
        }
        CHECK(hi / lo < 2.6, "the factory's levels are %.1f apart", hi / lo);
    }
    { /* MPE's slide moves the cutoff from where the finger came down: up opens, down closes, a resting 64 changes nothing */
        auto bright = [](float before, float after) {
            Run r;
            r.e->setProgram(0, FACTORY[0]);
            r.e->setParam(0, P_CUTOFF, 420);
            r.e->setMpe(true);
            r.e->mpeSlide(2, before);
            r.e->noteChannel(2);
            r.e->noteOn(48, 0.8f);
            r.e->noteChannel(0);
            r.go(0.1f);
            r.e->mpeSlide(2, after);
            r.go(0.2f);
            r.go(0.4f);                          /* (what it leaves in L) */
            return above(r.L, 1200.0) / (rmsOf(r.L) + 1e-9);
        };
        const double z = bright(0.0f, 0.0f), rest = bright(0.5f, 0.5f), up = bright(0.5f, 1.0f), down = bright(0.5f, 0.0f);
        CHECK(std::fabs(rest / z - 1.0) < 0.1 && up > rest * 1.3 && down < rest * 0.8, "slide: %.3f, resting at the middle %.3f, up %.3f, down %.3f", z, rest, up, down);
    }
    { /* PRE DELAY's milliseconds are milliseconds */
        auto onset = [](float ms) {
            ReverbFx f;
            f.prepare(48000.0f);
            std::vector<float> L(48000, 0.0f), R(48000, 0.0f);
            for (int i = 0; i < 24000; i += 64) f.run(&L[(size_t)i], &R[(size_t)i], 64, 4, 0.4f, 0.8f, ms);
            for (int i = 24000; i < 24048; i++) L[(size_t)i] = R[(size_t)i] = i & 1 ? 0.8f : 0.5f;
            for (int i = 24000; i + 64 <= 48000; i += 64) f.run(&L[(size_t)i], &R[(size_t)i], 64, 4, 0.4f, 0.8f, ms);
            for (int i = 24100; i < 48000; i++) if (std::fabs(L[(size_t)i]) + std::fabs(R[(size_t)i]) > 2e-3f) return (float)(i - 24000) / 48.0f;
            return -1.0f;
        };
        const float a = onset(20.0f), b = onset(90.0f);
        CHECK(std::fabs(b - a - 70.0f) < 4.0f && a >= 20.0f && a < 45.0f, "pre delay 20: %.1f ms, 90: %.1f ms", a, b);
    }
    { /* the worst a player can do: random patches, notes, wheels at three rates; finite, bounded, silent in the end */
        uint32_t s = 12345;
        for (int run = 0; run < 90; run++) {
            Run r;
            const double rate = run % 3 == 0 ? 44100.0 : run % 3 == 1 ? 96000.0 : 192000.0;
            r.e->prepare(rate);
            r.e->setGlobal(G_DUAL, (int)(rndU(s) & 1u));
            r.e->setGlobal(G_QUALITY, (int)(rndU(s) & 1u));
            for (int step = 0; step < 5; step++) {
                for (int i = 0; i < NPARAM; i++)
                    if (rndU(s) % 3u == 0) for (int p = 0; p < 2; p++) r.e->setParam(p, i, PARAMS[i].lo + (int)(rndU(s) % (uint32_t)(PARAMS[i].hi - PARAMS[i].lo + 1)));
                for (int k = 0; k < 4; k++) (rndU(s) & 1u) ? r.e->noteOn((int)(rndU(s) % 128u), 1.0f) : r.e->noteOff((int)(rndU(s) % 128u));
                r.e->bend(rndF(s));
                r.e->modWheel(0.5f + 0.5f * rndF(s));
                r.e->pressure(0.5f + 0.5f * rndF(s));
                bool bad = false;
                float pk = r.go(0.12f, &bad);
                CHECK(!bad && pk <= 0.7081f, "random patch %d: %.3f %s", run, pk, bad ? "not a number" : "");
            }
            r.e->panic();
            r.go(0.1f);
            CHECK(r.go(0.1f) < 1e-4f, "not silent after panic (%d)", run);
        }
    }
    std::printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
