/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
#include "Engine.h"
#include <algorithm>
#include <vector>

namespace sf
{
/* ------------------------------------------------------------------ tables --- */
const float *blepTables()
{
    /* a Kaiser-windowed sinc (cutoff 0.9 of Nyquist, beta 8) over 16 samples, integrated once (the
     * band-limited step) and its residual once more (the ramp's), 1024 points a sample. Made once, shared */
    static const std::vector<float> t = [] {
        const int H = BL_H, OS = BL_OS, N = BL_N;
        const double fc = 0.9, beta = 8.0, pi = 3.14159265358979323846;
        auto i0 = [](double x) {
            double s = 1, term = 1;
            for (int k = 1; k < 60; k++) {
                term *= (x / (2 * k)) * (x / (2 * k));
                s += term;
            }
            return s;
        };
        std::vector<double> h(N), B(N), R(N);
        for (int i = 0; i < N; i++) {
            double x = -H + (double)i / OS, r = x / H;
            double w = std::fabs(r) <= 1 ? i0(beta * std::sqrt(1 - r * r)) / i0(beta) : 0;
            double sc = x == 0 ? 1.0 : std::sin(pi * fc * x) / (pi * fc * x);
            h[i] = fc * sc * w;
        }
        double acc = 0;
        B[0] = 0;
        for (int i = 1; i < N; i++)
            B[i] = (acc += 0.5 * (h[i - 1] + h[i]) / OS);
        double total = B[2 * H * OS];
        for (int i = 0; i < N; i++)
            B[i] /= total;
        acc = 0;
        R[0] = 0;
        for (int i = 1; i < N; i++) {
            double x0 = -H + (double)(i - 1) / OS, x1 = -H + (double)i / OS;
            double e0 = B[i - 1] - (x0 >= 0 ? 1.0 : 0.0), e1 = B[i] - (x1 >= 0 ? 1.0 : 0.0);
            if (x0 < 0 && x1 >= 0)
                e0 = B[i - 1];
            R[i] = (acc += 0.5 * (e0 + e1) / OS);
        }
        double drift = R[2 * H * OS];
        std::vector<float> out(2 * N);
        for (int i = 0; i < N; i++) {
            out[i] = (float)B[i];
            out[N + i] = (float)(R[i] - drift * std::min(1.0, (double)i / (2 * H * OS)));
        }
        out[N - 1] = 1.0f;
        out[2 * N - 1] = 0.0f;
        return out;
    }();
    return t.data();
}

namespace
{
const float U_DET[MAXUNI] = {0.0f, -1.0f, 1.0f, -0.5f, 0.5f, -0.75f, 0.75f, -0.25f, 0.25f, -0.9f, 0.9f, -0.62f, 0.62f, -0.12f, 0.12f, -0.38f};
const float SPREAD[16] = {-1.0f, 1.0f, -0.5f, 0.5f, -0.75f, 0.75f, -0.25f, 0.25f, 0.9f, -0.9f, 0.6f, -0.6f, 0.4f, -0.4f, 0.12f, -0.12f};
constexpr float VOICE_GAIN = 0.20f;              /* (four-note chords well under the limiter) */
/* The envelopes' sliders (0..100 % -> seconds), straight in log time between the points. The ends are as measured in
 * print on the original: attack to about 5 s, decay about 15 s, release about 25 s; the middle is an estimate */
constexpr int ENV_N = 8;
const float ENV_PCT[ENV_N] = {0, 14.29f, 28.57f, 42.86f, 57.14f, 71.43f, 85.71f, 100};
const float ENV_ATT[ENV_N] = {0.0008f, 0.008f, 0.035f, 0.12f, 0.36f, 0.95f, 2.3f, 5.0f};
const float ENV_DEC[ENV_N] = {0.006f, 0.05f, 0.16f, 0.42f, 1.1f, 3.0f, 7.0f, 15.0f};
const float ENV_REL[ENV_N] = {0.006f, 0.05f, 0.17f, 0.48f, 1.4f, 4.2f, 11.0f, 25.0f};
inline float envTab(const float *t, float v)
{
    float x = v * 100.0f;
    int i = 0;
    while (i < ENV_N - 2 && x > ENV_PCT[i + 1])
        i++;
    float f = std::clamp((x - ENV_PCT[i]) / (ENV_PCT[i + 1] - ENV_PCT[i]), 0.0f, 1.0f);
    return std::exp(std::log(t[i]) + f * (std::log(t[i + 1]) - std::log(t[i])));
}
inline float portaSec(float v) { return 0.002f * std::exp2(v * 11.0f); }   /* .. ~4 s */
inline uint32_t mix32(uint32_t h)
{
    h ^= h >> 16;
    h *= 0x85ebca6bu;
    h ^= h >> 13;
    h *= 0xc2b2ae35u;
    return h ^ (h >> 16);
}
inline float hashF(uint32_t a, uint32_t b) { return (float)(int32_t)mix32(a * 0x9E3779B1u + b * 0x85EBCA77u + 1u) * (1.0f / 2147483648.0f); }
} // namespace

/* ------------------------------------------------------------------- setup --- */
Engine::Engine()
{
    tab = blepTables();
    for (int i = 0; i < NPART; i++)
        for (int p = 0; p < NPARAM; p++)
            Q_[i][p] = (int16_t)PARAMS[p].def;
    for (int g = 0; g < NGLOBAL; g++)
        G[g] = GLOBALS[g].def;
    uint32_t s = 0x5157F3A1u;
    for (int i = 0; i < MAXV; i++) {
        Voice &v = V[i];
        v.idx = i;
        v.seed = 0x9E3779B9u * (uint32_t)(i + 1);
        for (float &x : v.vt)
            x = rndF(s);
        v.o1.scatter(s);
        v.o2.scatter(s);
        v.o3.ph = 0.5f + 0.499f * rndF(s);
    }
    for (auto &P : parts)
        std::memset(P.chord, -1, sizeof P.chord);
}

void Engine::prepare(double sampleRate)
{
    sr = (float)sampleRate;
    dcK = 1.0f - 2.0f * PI * 8.0f / sr;
    aout.prepare(sr);
    for (auto &P : parts) {
        P.fx.prepare(sr);
        P.dly.prepare(sr);
        P.rev.prepare(sr);
    }
    for (auto &v : V)
        v.pf.prepare(sr);
    easeOk = false;
    quiet = 1 << 20;
    panic();
}

void Engine::setProgram(int part, const Program &p)
{
    for (int i = 0; i < NPARAM; i++)
        setParam(part, i, p.p[i]);
}

void Engine::setParam(int part, int p, int v)
{
    if (p < 0 || p >= NPARAM)
        return;
    part &= 1;
    v = std::clamp(v, PARAMS[p].lo, PARAMS[p].hi);
    if (Q_[part][p] == v)
        return;
    Q_[part][p] = (int16_t)v;
    if (p == P_VMODE || p == P_ARP_ON || p == P_CHORD)   /* (switched: what plays lets go, the next key plays anew) */
        partOff(part);
}

void Engine::setGlobal(int g, int v)
{
    if (g < 0 || g >= NGLOBAL)
        return;
    v = std::clamp(v, GLOBALS[g].lo, GLOBALS[g].hi);
    const bool layout = (g == G_VOICES || g == G_DUAL || g == G_TYPE) && G[g] != v, unhold = g == G_HOLD && G[g] != v && v == 0;
    G[g] = v;
    if (layout)
        allOff();                                /* (the voices are shared out anew) */
    if (unhold)
        for (int n = 0; n < 128; n++)
            if (latched[n]) {
                latched[n] = false;
                realOff(n);
            }
}

void Engine::pool(int part, int &first, int &count) const
{
    const int n = NVOICES[G[G_VOICES] & 3];
    if (!G[G_DUAL]) {
        first = 0;
        count = part == 0 ? n : 0;
    } else {
        first = part == 0 ? 0 : n / 2;
        count = n / 2;
    }
}

void Engine::clock(double b, bool playing, double ppq)
{
    bpm = (float)std::clamp(b, 20.0, 400.0);
    hostRuns = playing;
    hostPos = ppq * 0.25;
}

/* ------------------------------------------------------------------- notes --- */
void Engine::noteOn(int note, float vel)
{
    if (note < 0 || note > 127)
        return;
    if (G[G_HOLD]) {                             /* KEY HOLD: the first new key lets the old ones go */
        bool any = false;
        for (bool d : down)
            any = any || d;
        if (!any)
            for (int n = 0; n < 128; n++)
                if (latched[n]) {
                    latched[n] = false;
                    realOff(n);
                }
        latched[note] = false;
    }
    down[note] = true;
    realOn(note, G[G_VELOFF] ? 0.8f : vel);
}

void Engine::noteOff(int note)
{
    if (note < 0 || note > 127)
        return;
    const bool was = down[note];
    down[note] = false;
    if (G[G_HOLD] && was) {
        latched[note] = true;
        return;
    }
    latched[note] = false;
    realOff(note);
}

void Engine::realOn(int note, float vel)
{
    if (noteParts[note])                         /* (the same key again without its end) */
        realOff(note);
    const int at = std::clamp(note + 12 * G[G_OCTAVE] + G[G_TRANSP], 0, 127);
    noteAt[note] = (int8_t)at;
    uint8_t m = 1;
    if (partOn(1))
        m = G[G_TYPE] == PT_SPLIT ? (note < G[G_SPLIT] ? 2 : 1) : 3;
    noteParts[note] = m;
    for (int p = 0; p < NPART; p++)
        if (m & (1 << p))
            keyPart(p, at, vel, true);
}

void Engine::realOff(int note)
{
    const uint8_t m = noteParts[note];
    if (!m)
        return;
    noteParts[note] = 0;
    for (int p = 0; p < NPART; p++)
        if (m & (1 << p))
            keyPart(p, noteAt[note], 0.0f, false);
}

/* CHORD MEMORY: a key plays the chord it holds */
void Engine::keyPart(int part, int note, float vel, bool isDown)
{
    Part &P = parts[part];
    const int16_t *Q = Q_[part];
    int8_t *c = P.chord[note];
    if (isDown) {
        std::memset(c, -1, 8);
        int n = 0;
        if (Q[P_CHORD])
            for (int i = 0; i < 8; i++)
                if (Q[P_CH1 + i] > CH_NONE) {
                    const int x = note + Q[P_CH1 + i];
                    bool dup = x < 0 || x > 127;
                    for (int j = 0; j < n; j++)
                        dup = dup || c[j] == x;
                    if (!dup)
                        c[n++] = (int8_t)x;
                }
        if (n == 0)
            c[0] = (int8_t)note;
        for (int i = 0; i < 8; i++)
            if (c[i] >= 0) {
                if (P.cnt[c[i]] < 255)
                    P.cnt[c[i]]++;
                keyNote(part, c[i], vel, true);
            }
    } else {
        for (int i = 0; i < 8; i++)
            if (c[i] >= 0) {
                if (P.cnt[c[i]] > 0)
                    P.cnt[c[i]]--;
                if (P.cnt[c[i]] == 0)
                    keyNote(part, c[i], 0.0f, false);
            }
        std::memset(c, -1, 8);
    }
}

/* a key in a list, the newest last */
static void listDel(int8_t *k, float *v, int &n, int note)
{
    for (int i = 0; i < n; i++)
        if (k[i] == note) {
            for (int j = i; j < n - 1; j++) {
                k[j] = k[j + 1];
                v[j] = v[j + 1];
            }
            n--;
            return;
        }
}

void Engine::keyNote(int part, int note, float vel, bool isDown)
{
    Part &P = parts[part];
    if (isDown && P.n == 0)
        P.fresh = true;
    listDel(P.keys, P.vel, P.n, note);
    if (isDown && P.n < NKEYS) {
        P.keys[P.n] = (int8_t)note;
        P.vel[P.n++] = vel;
    }
    if (Q_[part][P_ARP_ON])
        return;                                  /* (the arpeggiator plays them) */
    if (Q_[part][P_VMODE] != VM_POLY)
        monoUpdate(part, isDown);
    else if (isDown)
        playKey(part, note, vel);
    else
        stopKey(part, note);
}

void Engine::playKey(int part, int note, float vel)
{
    const int16_t *Q = Q_[part];
    evN++;
    if (Q[P_VMODE] == VM_POLY) {
        put(part, note, note, vel);
        return;
    }
    const bool leg = parts[part].mono >= 0 && Q[P_LEGATO];
    parts[part].mono = note;
    int f, c;
    pool(part, f, c);
    const int n = Q[P_VMODE] == VM_MONO ? std::min(1, c) : std::min(c, MAXUNI);   /* (sixteen on one key are plenty) */
    for (int k = 0; k < n; k++) {
        Voice &v = V[f + k];
        v.part = part;
        v.slot = k;
        v.pend = false;
        v.fade = 1.0f;
        startVoice(v, note, note, vel, !leg, true);
    }
    for (int k = n; k < c; k++)
        if (V[f + k].key >= 0 && V[f + k].gate)
            releaseVoice(V[f + k]);
}

void Engine::stopKey(int part, int note)
{
    if (parts[part].mono == note)
        parts[part].mono = -1;
    for (auto &v : V) {
        if (v.part != part)
            continue;
        if (v.pend && v.pkey == note)
            v.pend = false;
        else if (v.key == note && v.gate)
            releaseVoice(v);
    }
}

/* MONO, UNISON: the last key held plays */
void Engine::monoUpdate(int part, bool newKey)
{
    Part &P = parts[part];
    if (P.n == 0) {
        if (P.mono >= 0)
            stopKey(part, P.mono);
        P.mono = -1;
        return;
    }
    const int note = P.keys[P.n - 1];
    if (note == P.mono && !newKey)
        return;
    playKey(part, note, P.vel[P.n - 1]);
}

void Engine::put(int part, int key, int note, float vel)
{
    int i = findVoice(part, key);
    if (i < 0)
        return;
    Voice &v = V[i];
    v.ev = evN;
    if (v.key >= 0 && v.note != note && v.ae.v > 0.002f) {   /* taken while it sounds: out first, then the new note */
        v.fade = 0.9999f;
        v.pend = true;
        v.pnote = note;
        v.pkey = key;
        v.pslot = 0;
        v.pvel = vel;
        v.part = part;
        return;
    }
    v.part = part;
    v.slot = 0;
    startVoice(v, key, note, vel, true, parts[part].n > 1);
}

int Engine::findVoice(int part, int key)
{
    int f, c;
    pool(part, f, c);
    int best = -1;
    for (int i = f; i < f + c; i++)              /* the same key again: its voice */
        if (V[i].key == key && V[i].part == part && !V[i].pend)
            return i;
    uint32_t oldest = 0xffffffffu;
    for (int i = f; i < f + c; i++)              /* a free one, the longest free */
        if (V[i].key < 0 && V[i].age < oldest) {
            oldest = V[i].age;
            best = i;
        }
    if (best >= 0)
        return best;
    float lo = 1e9f;
    for (int i = f; i < f + c; i++)              /* a released one, the quietest */
        if (!V[i].gate && !V[i].pend && V[i].ae.v < lo) {
            lo = V[i].ae.v;
            best = i;
        }
    if (best >= 0)
        return best;
    oldest = 0xffffffffu;
    for (int i = f; i < f + c; i++)              /* else the oldest note */
        if (V[i].age < oldest) {
            oldest = V[i].age;
            best = i;
        }
    if (best >= 0)
        V[best].age = ++ageN;                    /* (taken: the next key takes another one) */
    return best;
}

void Engine::startVoice(Voice &v, int key, int note, float vel, bool retrig, bool legato)
{
    const int16_t *Q = Q_[v.part];
    v.key = key;
    v.note = note;
    v.vel = vel;
    v.ch = noteCh;
    v.slide0 = chSlide[v.ch];                    /* (MPE's slide counts from where the finger came down: CUTOFF stays the knob's) */
    v.t = (float)note;
    const int lp = std::min(v.slot, MAXV - 1);
    if (Q[P_PORTA] > 0 && anyPitch[v.part] && (!Q[P_LEGATO] || (legato && parts[v.part].n > 1))) {
        v.p = lastPitch[v.part][lp];
        v.gr = std::max(std::fabs(v.t - v.p), 0.5f) / portaSec(unit(Q[P_PORTA]));
    } else {
        v.p = v.t;
        v.gr = 0.0f;
    }
    lastPitch[v.part][lp] = v.t;
    anyPitch[v.part] = true;
    v.gate = true;
    v.sus = false;
    v.age = ++ageN;
    v.starts++;
    if (v.ae.v < 0.002f) {
        v.dk = 0.0f;
        v.pf.clear();
        if (Q[P_MODEL] == MD_SECHSER) {          /* (one clock behind pulse, saw and sub) */
            v.o2.ph = v.o1.ph;
            v.o3.ph = 0.5f * v.o1.ph;
        }
    }
    if (retrig || v.ae.st == ES_IDLE || v.ae.st == ES_REL) {
        v.pe.st = v.fe.st = v.ae.st = ES_ATT;    /* (from where they are: an analog envelope restarts from its level) */
        for (int k = 0; k < NLFO; k++) {
            v.lfo[k].fade = Q[lfoP(k, P_LFO_FADE)] > 4 ? 0.0f : 1.0f;
            if (Q[lfoP(k, P_LFO_KTRIG)]) {
                v.lfo[k].ph = v.lfo[k].ph2 = 0.0f;
                v.lfo[k].cyc = 0;
            }
        }
        /* (a lucky note: how the slider falls once a note, by CONDITION) */
        v.peN = rndF(v.seed);
    }
}

void Engine::releaseVoice(Voice &v)
{
    v.gate = false;
    if (susOn) {
        v.sus = true;
        return;
    }
    for (Env *e : {&v.pe, &v.fe, &v.ae})
        if (e->st != ES_IDLE)
            e->st = ES_REL;
}

void Engine::sustain(bool on)
{
    susOn = on;
    if (!on)
        for (auto &v : V)
            if (v.sus) {
                v.sus = false;
                releaseVoice(v);
            }
}

void Engine::partOff(int part)
{
    Part &P = parts[part];
    P.n = 0;
    P.mono = P.snd = -1;
    P.fresh = true;
    std::memset(P.cnt, 0, sizeof P.cnt);
    std::memset(P.chord, -1, sizeof P.chord);
    for (auto &v : V)
        if (v.part == part) {
            v.pend = v.sus = false;
            if (v.key >= 0) {
                v.gate = false;
                for (Env *e : {&v.pe, &v.fe, &v.ae})
                    if (e->st != ES_IDLE)
                        e->st = ES_REL;
            }
        }
}

void Engine::allOff()
{
    std::memset(noteParts, 0, sizeof noteParts);
    std::memset(down, 0, sizeof down);
    std::memset(latched, 0, sizeof latched);
    partOff(0);
    partOff(1);
}

void Engine::panic()
{
    allOff();
    susOn = false;
    for (auto &v : V) {
        v.key = -1;
        v.gate = false;
        v.pe = v.fe = v.ae = Env();
        v.hp[0] = v.hp[1] = v.tl = v.last2 = 0.0f;
        for (auto &l : v.lfo)
            l.s = 0.0f;
        v.os1 = HalfBand();
        v.os2 = HalfBand();
        v.o1.clear();
        v.o2.clear();
        v.o3.clear();
        v.f.clear();
        v.pf.clear();
        v.smOk = false;
        v.fade = 1.0f;
        v.amp = v.aes = 0.0f;
        v.er = ER_NONE;
        v.erp = v.erc = v.ercut = v.erv = 0.0f;
        v.era = 1.0f;
        v.crc = v.crh = v.crl = 0.0f;
    }
    for (auto &P : parts) {
        P.fx.clear();
        P.dly.clear();
        P.rev.clear();
    }
    std::memset(outL, 0, sizeof outL);
    std::memset(outR, 0, sizeof outR);
    gpos = CH;
    dcL = dcR = dcxL = dcxR = 0.0f;
    aout.reset();
}

int Engine::voicesSounding() const
{
    int n = 0;
    for (auto &v : V)
        if (v.ae.st != ES_IDLE)
            n++;
    return n;
}

/* --------------------------------------------------------- the arpeggiator --- */
void Engine::arp(int part)
{
    Part &P = parts[part];
    const int16_t *Q = Q_[part];
    if (!Q[P_ARP_ON])
        return;
    auto hush = [&] {
        if (P.snd >= 0)
            stopKey(part, P.snd);
        P.snd = -1;
    };
    const double div = ARP_DIV[std::clamp((int)Q[P_ARP_STEP], 0, 5)], dt = (double)CH / sr * bpm / 240.0;
    if (P.n == 0) {
        hush();
        P.fresh = true;
        return;
    }
    long idx;
    double frac;
    if (hostRuns) {                              /* on the host's grid */
        const double x = hostPos / div;
        idx = (long)std::floor(x + 1e-6);
        frac = x - (double)idx;
        if (P.fresh)
            P.step = 0;
        if (P.fresh && frac > 0.25)              /* (a key between two steps waits for the next one) */
            P.idx = idx;
        else if (P.fresh)
            P.idx = idx - 1;
        P.fresh = false;
        P.ph = 0.0;
    } else {
        if (P.fresh) {                           /* free: the first key starts it */
            P.fresh = false;
            P.step = 0;
            P.ph = 0.0;
            P.idx = -1;
        } else
            P.ph += dt / div;
        idx = (long)std::floor(P.ph);
        frac = P.ph - (double)idx;
        if (idx > 1000000) {
            P.ph -= (double)idx;
            idx = 0;
            P.idx = -1;
        }
    }
    if (idx == P.idx) {
        if (frac > 0.6)
            hush();
        return;
    }
    P.idx = idx;
    hush();
    const int type = Q[P_ARP_TYPE], range = type >= AT_DN2 ? 2 : 1, n = P.n, tot = n * range;
    int ord[NKEYS];
    for (int i = 0; i < n; i++)
        ord[i] = i;
    std::sort(ord, ord + n, [&](int a, int b) { return P.keys[a] < P.keys[b]; });
    const int s = P.step++;
    if (P.step > 1 << 20)
        P.step = 0;
    int k = s % tot;
    if (type == AT_DN1 || type == AT_DN2)
        k = tot - 1 - k;
    else if ((type == AT_UD1 || type == AT_UD2) && tot > 1) {
        const int per = 2 * tot - 2, q = s % per;
        k = q < tot ? q : per - q;
    }
    const int nt = std::min((int)P.keys[ord[k % n]] + 12 * (k / n), 127);
    P.snd = nt;
    playKey(part, nt, P.vel[ord[k % n]]);
}

/* ----------------------------------------------------------------- the LFO --- */
float Engine::lfoRate(int part, int k) const
{
    const int16_t *Q = Q_[part];
    const float r = E(part, lfoP(k, P_LFO_RATE));
    return Q[P_TSYNC] ? bpm / (240.0f * DIV[divOf(r)]) : lfoHz(r);
}

/* a step on (inc cycles): the value -1..1. salt: whose random numbers */
float Engine::lfoStep(int var, int w, float &ph, float &ph2, uint32_t &cyc, float inc, uint32_t salt, bool &wrap) const
{
    if (var == LV_DUAL) {               /* a second sine, five octaves lower, bends the first one's speed */
        ph2 += inc * (1.0f / 32.0f);
        ph2 -= ffloor(ph2);
        inc *= fexp2(1.7f * sinTurn(ph2));
    }
    ph += inc;
    wrap = ph >= 1.0f;
    if (wrap) {
        ph -= ffloor(ph);
        cyc++;
    }
    if (var == LV_RESO) {               /* a pulse that rings: a sine dying away within the cycle */
        static const float N[6] = {2, 3, 5, 8, 12, 20};
        return sinTurn(ph * N[w]) * (1.0f - ph) * (1.15f - 0.35f * ph);
    }
    switch (w) {
    case LW_SIN: return sinTurn(ph);
    case LW_TRI: return triTurn(ph);
    case LW_SAW: return 2.0f * ph - 1.0f;
    case LW_SQR: return ph < 0.5f ? 1.0f : -1.0f;
    case LW_SH: return hashF(cyc, salt);
    default: {
        const float a = hashF(cyc, salt), b = hashF(cyc + 1u, salt), t = ph * ph * (3.0f - 2.0f * ph);
        return a + (b - a) * t;
    }
    }
}

/* ------------------------------------------------------------------- ERROR --- */
/* a voice slips now and then: which way, how long and how far fall by chance, its rounding never does */
void Engine::errorChunk(Voice &v, float dt)
{
    const int16_t *Q = Q_[v.part];
    v.erp = v.erc = v.ercut = 0.0f;
    v.era = 1.0f;
    if (!Q[P_ERR_ON]) {
        v.er = ER_NONE;
        v.erv = 0.0f;
        return;
    }
    const float a = unit(Q[P_ERR_AMT]);
    if (v.er == ER_NONE) {
        v.erv = 0.0f;
        v.ernext -= dt * (0.10f + 2.4f * a * a);
        if (v.ernext > 0.0f || v.ae.st == ES_IDLE)
            return;
        v.ernext = 0.35f + 0.9f * (0.5f + 0.5f * rndF(v.seed));
        const uint32_t r = rndU(v.seed) % 100u;
        v.er = r < 30u ? ER_GHOST : r < 52u ? ER_SAG : r < 66u ? ER_SKIP : r < 82u ? ER_CRUNCH : ER_TRIP;
        const float u = 0.5f + 0.5f * rndF(v.seed);
        v.ert = 0.0f;
        v.erl = v.er == ER_GHOST ? 0.07f + 0.30f * u * u : v.er == ER_SAG ? 0.35f + 0.9f * u : v.er == ER_SKIP ? 0.05f + 0.10f * u : v.er == ER_CRUNCH ? 0.12f + 0.35f * u : 0.10f + 0.28f * u;
        v.erv = 0.0f;
    }
    v.ert += dt;
    const float x = v.ert / v.erl;
    if (x >= 1.0f) {
        v.er = ER_NONE;
        return;
    }
    const float edge = clampf(std::min(v.ert, v.erl - v.ert) / 0.012f, 0.0f, 1.0f), w = edge * edge * (3.0f - 2.0f * edge), bell = 0.5f - 0.5f * std::cos(2.0f * PI * x);
    v.erv = v.er == ER_SAG ? bell : w;
    switch (v.er) {
    case ER_GHOST: v.erp = 12.0f * ((v.age & 3u) == 3u && a > 0.55f ? 2.0f : 1.0f) * w; break;
    case ER_SAG: v.erp = -(0.15f + 0.85f * a) * bell; break;
    case ER_SKIP: v.era = 1.0f - (0.55f + 0.40f * a) * w; break;
    case ER_CRUNCH: v.erc = w * (0.35f + 0.65f * a); break;
    default: v.ercut = -(0.8f + 2.6f * a) * w * (std::fmod(v.ert * 17.0f, 1.0f) < 0.55f ? 1.0f : 0.25f);
    }
}

/* --------------------------------------------------------------- the voice --- */
void Engine::voiceChunk(Voice &v, float *Lo, float *Ro)
{
    const int part = v.part;
    const int16_t *Q = Q_[part];
    const float dt = (float)CH / sr, isr = 1.0f / sr;
    const int model = Q[P_MODEL];
    /* CONDITION: at 0 a well-kept unit, below it factory-new, above it years in a cellar */
    const float cb = B(part, P_COND), va = cb < 0.0f ? 0.25f * (1.0f + cb) : 0.25f + 1.35f * cb * (0.4f + 0.6f * cb);
    {                                            /* a slow wander, always a little */
        if (--v.drn <= 0) {
            v.dt1 = rndF(v.seed);
            v.dt2 = rndF(v.seed);
            v.drn = (int)((1.2f + 2.5f * (float)(rndU(v.seed) & 1023u) / 1023.0f) / dt);
        }
        const float kd = 1.0f - std::exp(-dt / 1.1f);
        v.dr1 += (v.dt1 - v.dr1) * kd;
        v.dr2 += (v.dt2 - v.dr2) * kd;
    }
    errorChunk(v, dt);
    if (v.gr > 0.0f)
        v.p = v.p < v.t ? std::min(v.p + v.gr * dt, v.t) : std::max(v.p - v.gr * dt, v.t);
    else
        v.p = v.t;
    if (mpe && v.ch >= 2) {
        v.mbend = chBend[v.ch];
        v.mpress = chPress[v.ch];
        v.mslide = chSlide[v.ch] - v.slide0;
    } else
        v.mbend = v.mpress = v.mslide = 0.0f;
    float det = 0.0f, lvl = 1.0f;
    if (Q[P_VMODE] == VM_UNISON) {
        int f, c;
        pool(part, f, c);
        const float u = E(part, P_UNIDET);
        det = U_DET[v.slot % MAXUNI] * 60.0f * u * (0.25f + 0.75f * u);
        lvl = 1.8f / std::sqrt((float)std::clamp(c, 1, MAXUNI));
    }
    const float bs = E(part, P_BS_PITCH), bendS = bendV * bs * (float)Q[P_BEND_RNG] * (float)(Q[P_BEND_GAIN] + 1) + v.mbend * 48.0f;
    const float base = v.p + easeG[G_TUNE] * 0.01f + bendS + v.erp;
    const float c1 = va * (v.vt[0] * 7.0f + v.dr1 * 7.0f + v.peN * 4.0f) + 0.4f * v.dr1 + det;
    const float c2 = model == MD_SECHSER ? c1 : va * (v.vt[1] * 7.0f + v.dr2 * 7.0f + v.peN * 4.0f) + 0.4f * v.dr2 + det;
    const float n1 = base + 12.0f * (float)(Q[P_O1_OCT] - 3) + (float)Q[P_O1_COARSE] + 0.01f * (fineCents(ease[part][P_O1_FINE]) + c1);
    const float n2 = model == MD_SECHSER ? n1 : base + 12.0f * (float)(Q[P_O2_OCT] - 3) + (float)Q[P_O2_COARSE] + 0.01f * (fineCents(ease[part][P_O2_FINE]) + c2);
    static const int8_t SUBO[6] = {-2, -1, 0, 0, -1, -2};
    const int w3 = Q[P_O3_WAVE];
    const float n3 = model == MD_SECHSER ? n1 - 12.0f : base + 12.0f * (float)(SUBO[w3] + Q[P_O1_OCT] - 3) + 0.01f * (ease[part][P_O3_TUNE] + c1);
    int os = G[G_QUALITY] && G[G_VOICES] < 3 ? 4 : 2;   /* (64 voices: twice is what a computer carries) */
    if (sr > 80000.0f)
        os /= 2;
    if (sr > 160000.0f)
        os = 1;
    const float fos = sr * (float)os, iso = 1.0f / (float)os, wk = PI / fos, wmax = std::min(0.32f * fos, 24000.0f);

    /* the envelopes: an RC's curve, the attack aims past the top (1.3) and stops at 1, decay and release fall */
    const float tsc = 1.0f + v.vt[3] * 0.18f * std::min(va, 1.6f);
    float et[3], ek[3];
    int em[3];
    auto env = [&](int i, Env &e, float A, float D, float S, float Rl) {
        em[i] = 0;
        et[i] = e.v;
        ek[i] = 0.0f;
        if (e.st == ES_ATT && e.v >= 1.0f)
            e.st = ES_DEC;
        if (e.st == ES_ATT) {
            et[i] = 1.3f;
            ek[i] = 1.0f - std::exp(-1.0f / (envTab(ENV_ATT, A) * 0.6824f * tsc * sr));
            em[i] = 2;
        } else if (e.st == ES_DEC) {
            et[i] = S;
            ek[i] = 1.0f - std::exp(-1.0f / (envTab(ENV_DEC, D) * 0.14476f * tsc * sr));
            em[i] = 1;
        } else if (e.st == ES_REL) {
            et[i] = 0.0f;
            ek[i] = 1.0f - std::exp(-1.0f / (envTab(ENV_REL, Rl) * 0.14476f * tsc * sr));
            em[i] = 1;
        }
    };
    const float fD = unit(Q[P_FD]), fR = unit(Q[P_FR]);
    env(0, v.pe, unit(Q[P_PE_A]), unit(Q[P_PE_D]), 0.0f, unit(Q[P_PE_D]));
    env(1, v.fe, unit(Q[P_FA]), fD, unit(Q[P_FS]), fR);
    if (Q[P_AMPMODE] == AM_ENV)
        env(2, v.ae, unit(Q[P_AA]), unit(Q[P_AD]), unit(Q[P_AS]), unit(Q[P_AR]));
    else if (Q[P_AMPMODE] == AM_FENV)
        env(2, v.ae, unit(Q[P_FA]), fD, unit(Q[P_FS]), fR);
    else
        env(2, v.ae, 0.05f, 0.3f, 1.0f, 0.08f);

    const float at = std::clamp(prV + v.mpress, 0.0f, 1.0f);
    const float egi = B(part, P_F_ENV), r = E(part, P_RESO);
    const float vEg = 1.0f - E(part, P_F_VEL) * (1.0f - v.vel), vAmp = 1.0f - E(part, P_A_VEL) * (1.0f - v.vel) * 0.96f;
    const int fv = model == MD_ACHTER ? FV_ACHTER : model == MD_SECHSER ? FV_SECHSER : Q[P_F_VAR];
    const bool ladder = fv == FV_LPHP || (fv >= FV_EINSER && fv <= FV_SECHSER);
    const LadderKind &LK = LADDER[fv >= FV_EINSER && fv <= FV_SECHSER ? fv - 1 : 0];
    const int ft = fv == FV_LPHP || !ladder ? Q[P_F_TYPE] : std::min((int)Q[P_F_TYPE], 2);
    float tgt[NSM];
    auto lev = [](float g) { return 0.60f * g * (0.4f + 0.6f * g); };
    tgt[SM_G1] = lev(E(part, P_MIX_1));
    tgt[SM_G2] = lev(E(part, P_MIX_2));
    tgt[SM_G3] = lev(E(part, P_MIX_3)) * (model == MD_ACHTER ? 0.0f : 1.05f);
    tgt[SM_GN] = lev(E(part, P_MIX_N)) * (model == MD_ACHTER ? 0.0f : Q[P_NOISE] ? 0.60f : 0.95f);
    tgt[SM_CUT] = E(part, P_CUTOFF) * 10.2f + B(part, P_F_KEY) * 1.02f * (v.p - 60.0f) * (1.0f / 12.0f) + va * v.vt[2] * 0.20f + v.mslide * 3.0f + at * E(part, P_AT_FILT) * 5.0f +
                  bendV * E(part, P_BS_FILT) * 5.0f + v.ercut;
    tgt[SM_ENV] = egi * (0.35f + 0.65f * std::fabs(egi)) * 9.5f * vEg;
    tgt[SM_AMP] = vAmp * v.era;
    const float L0 = E(part, P_LEVEL);
    tgt[SM_PGM] = VOICE_GAIN * lvl * 1.45f * L0 * (0.35f + 0.65f * L0);
    tgt[SM_PAN] = std::clamp(SPREAD[v.idx & 15] * easeG[G_SPREAD] * (0.85f / 127.0f), -1.0f, 1.0f);
    tgt[SM_I1] = std::min(hzOf(n1) * isr, 0.45f);
    tgt[SM_I2] = std::min(hzOf(n2) * isr, 0.45f);
    tgt[SM_I3] = std::min(hzOf(n3) * isr, 0.45f);
    tgt[SM_C1] = E(part, P_O1_COLOR);
    tgt[SM_C2] = E(part, P_O2_COLOR);
    tgt[SM_C3] = E(part, P_O3_COLOR);
    const float xm = E(part, P_O1_XMOD);
    tgt[SM_XM] = model == MD_SECHSER ? 0.0f : xm * xm * 3.5f;   /* octaves */
    tgt[SM_K] = LK.kmax * (1.0f - std::pow(1.0f - r, 1.35f));
    const float hk = E(part, P_HPF);
    tgt[SM_HP] = hk < 0.004f ? 0.0f : 1.0f - std::exp(-2.0f * PI * 16.0f * std::exp2(hk * 9.4f) / fos);
    for (int k = 0; k < NLFO; k++) {
        const float lp = B(part, lfoP(k, P_LFO_PITCH)), lf = B(part, lfoP(k, P_LFO_FILT));
        tgt[SM_LP + k] = lp * std::fabs(lp) * 3.0f;
        tgt[SM_LF + k] = lf * (0.3f + 0.7f * std::fabs(lf)) * 6.0f;
        tgt[SM_LA + k] = B(part, lfoP(k, P_LFO_AMP));
    }
    const float vib = mwV * E(part, P_MS_PITCH), wah = mwV * E(part, P_MS_FILT);
    const float pb = B(part, P_PE_INT);
    tgt[SM_PE] = pb * std::fabs(pb) * 4.0f;      /* octaves */
    const float tone = B(part, P_TONE);
    tgt[SM_TL] = std::pow(10.0f, -tone * 9.0f / 20.0f);
    tgt[SM_TH] = std::pow(10.0f, tone * 11.0f / 20.0f);
    tgt[SM_ERC] = v.erc;
    if (!v.smOk) {
        for (int i = 0; i < NSM; i++)
            v.sm[i] = tgt[i];
        v.smOk = true;
    }
    float cur[NSM], stp[NSM];
    for (int i = 0; i < NSM; i++) {
        cur[i] = v.sm[i];
        stp[i] = (tgt[i] - v.sm[i]) * (1.0f / (float)CH);
        v.sm[i] = tgt[i];
    }
    const float need1 = cur[SM_G1] + tgt[SM_G1], need2 = cur[SM_G2] + tgt[SM_G2], need3 = cur[SM_G3] + tgt[SM_G3], needN = cur[SM_GN] + tgt[SM_GN];

    /* the waves */
    auto kindOf = [&](int var, int wave) {
        if (model == MD_ACHTER) {
            static const int A[6] = {GK_SAW, GK_SQR, GK_TRI, GK_SIN, GK_SQR, GK_NOISE};
            return A[wave];
        }
        return var * 6 + wave;
    };
    const int k1 = model == MD_SECHSER ? GK_SQR : kindOf(Q[P_O1_VAR], Q[P_O1_WAVE]), k2 = model == MD_SECHSER ? GK_SAW : kindOf(Q[P_O2_VAR], Q[P_O2_WAVE]);
    /* (the elders' COLOR is the pulse width and nothing else) */
    const bool noC1 = model == MD_ACHTER && Q[P_O1_WAVE] != WA_PWM, noC2 = (model == MD_ACHTER && Q[P_O2_WAVE] != WA_PWM) || model == MD_SECHSER;
    const int m1 = Q[P_O1_MOD], m2 = Q[P_O2_MOD];
    const bool tri3 = w3 >= S_TRI, sqr3 = model == MD_SECHSER;
    const bool ring = Q[P_O2_RING] && model == MD_SYSTEM, low2 = Q[P_O2_RING] && model == MD_ACHTER, sync = Q[P_O2_SYNC] && model != MD_SECHSER;
    const float tame1 = clampf(1.0f - (n1 - 78.0f) * (1.0f / 44.0f), 0.12f, 1.0f), tame2 = clampf(1.0f - (n2 - 78.0f) * (1.0f / 44.0f), 0.12f, 1.0f);
    const float f1 = hzOf(n1), f2 = hzOf(n2);
    const float fH = std::min(hzOf(v.p + bendS + 12.0f * (float)(Q[P_F_TYPE] - 3)), 0.3f * sr);

    /* the LFOs: only those that move something run in the voice */
    struct Run { Lfo *l; int k, var, wave; float inc, fadeStep; uint32_t salt; bool strike; } run[NLFO];
    int nrun = 0;
    float lfo[NLFO] = {};
    for (int k = 0; k < NLFO; k++) {
        const bool strike = Q[lfoP(k, P_LFO_TENV)] != 0, color = m1 == CM_LFO + k || m2 == CM_LFO + k;
        if (!strike && !color && !(k == 0 && mwV > 0.0f) && v.lfo[k].fade >= 1.0f
            && cur[SM_LP + k] == 0.0f && tgt[SM_LP + k] == 0.0f && cur[SM_LF + k] == 0.0f && tgt[SM_LF + k] == 0.0f && cur[SM_LA + k] == 0.0f && tgt[SM_LA + k] == 0.0f)
            continue;
        const bool own = Q[lfoP(k, P_LFO_KTRIG)] != 0;
        Lfo &l = v.lfo[k];
        if (!own) {
            l.ph = parts[part].lfo[k].ph;
            l.ph2 = parts[part].lfo[k].ph2;
            l.cyc = parts[part].lfo[k].cyc;
        }
        run[nrun++] = {&l, k, Q[lfoP(k, P_LFO_VAR)], Q[lfoP(k, P_LFO_WAVE)], std::min(lfoRate(part, k) * isr, 0.4f),
                       l.fade < 1.0f ? isr / (0.012f * std::exp2(unit(Q[lfoP(k, P_LFO_FADE)]) * 9.4f)) : 0.0f,   /* .. 8 s */
                       (own ? (uint32_t)(v.idx + 3) * 977u : 11u) + (uint32_t)k * 7919u, strike};
    }
    const float lsK = 1.0f - std::exp(-1.0f / (0.00035f * sr));

    const float steal = 1.0f / (0.0045f * sr), dkStep = 1.0f / (0.003f * sr), vcaK = 1.0f - std::exp(-1.0f / (0.0005f * sr));
    const float tlK = 1.0f - std::exp(-2.0f * PI * 750.0f * isr), pkK = 1.0f - std::exp(-2.0f * PI * 1000.0f / fos), bbK = 1.0f - std::exp(-2.0f * PI * 130.0f * isr);
    const bool peF = model == MD_ACHTER;         /* (there the filter's envelope moves the pitch) */
    const float sixBass = fv == FV_SECHSER && hk < 0.12f ? 0.45f * (1.0f - hk / 0.12f) : 0.0f;
    const float th0 = (cur[SM_PAN] + 1.0f) * (0.25f * PI), th1 = (tgt[SM_PAN] + 1.0f) * (0.25f * PI);
    float panL = std::cos(th0) * 1.41421f, panR = std::sin(th0) * 1.41421f;
    const float panLs = (std::cos(th1) * 1.41421f - panL) / (float)CH, panRs = (std::sin(th1) * 1.41421f - panR) / (float)CH;
    float amax = 0.0f, yos[4];
    for (int s = 0; s < CH; s++) {
        for (int i = 0; i < NSM; i++)
            cur[i] += stp[i];
        bool strike = false;
        float lpv = 0.0f, lfv = 0.0f, trem = 1.0f;   /* what the four do together: pitch, filter, loudness */
        for (int i = 0; i < nrun; i++) {
            Run &r = run[i];
            Lfo &l = *r.l;
            bool wrap = false;
            l.s += (lfoStep(r.var, r.wave, l.ph, l.ph2, l.cyc, r.inc, r.salt, wrap) - l.s) * lsK;
            if (l.fade < 1.0f)
                l.fade = std::min(l.fade + r.fadeStep, 1.0f);
            strike = strike || (wrap && r.strike);
            const float x = l.s * l.fade, la = cur[SM_LA + r.k];
            lfo[r.k] = x;
            lpv += (cur[SM_LP + r.k] + (r.k == 0 ? vib * vib * 0.5f : 0.0f)) * x;
            lfv += (cur[SM_LF + r.k] + (r.k == 0 ? wah * wah * 3.0f : 0.0f)) * x;
            trem *= la >= 0.0f ? 1.0f - la * (0.5f - 0.5f * x) : 1.0f + la * (0.5f + 0.5f * x);
        }
        if (strike && v.gate) {                  /* TRIG ENV: every cycle strikes the envelopes again */
            v.pe.st = v.fe.st = v.ae.st = ES_ATT;
            for (int i = 0; i < 3; i++)
                em[i] = 0;                       /* (they set off with the next chunk) */
        }
        Env *En[3] = {&v.pe, &v.fe, &v.ae};
        for (int i = 0; i < 3; i++) {
            Env &e = *En[i];
            if (em[i] == 2) {
                e.v += (et[i] - e.v) * ek[i];
                if (e.v >= 1.0f) {
                    e.v = 1.0f;
                    e.st = ES_DEC;
                    ek[i] = 0.0f;
                }
            } else if (em[i] == 1)
                e.v += (et[i] - e.v) * ek[i];
        }
        v.aes += (v.ae.v - v.aes) * vcaK;
        float ae = v.aes;
        if (v.fade < 1.0f) {                     /* taken: out on a smooth curve, then the note it was taken for */
            v.fade -= steal;
            if (v.fade <= 0.0f) {
                v.fade = 1.0f;
                v.pe = v.fe = v.ae = Env();
                v.aes = 0.0f;
                if (v.pend) {
                    v.pend = false;
                    v.slot = v.pslot;
                    startVoice(v, v.pkey, v.pnote, v.pvel, true, true);
                } else
                    v.key = -1;
                v.smOk = false;
                break;                           /* (the new note's own chunk is next: at most 16 samples of silence) */
            }
            const float f = v.fade;
            ae *= f * f * (3.0f - 2.0f * f);
        }
        if (v.dk < 1.0f) {                       /* from silence: a soft 3 ms start, whatever the oscillators stand on */
            v.dk = std::min(v.dk + dkStep, 1.0f);
            ae *= v.dk * v.dk * (3.0f - 2.0f * v.dk);
        }
        /* pitch: LFO, lever, PITCH's envelope (with SYNC on it moves OSC 2 alone: that is what tears) */
        const float pev = cur[SM_PE] * (peF ? v.fe.v : v.pe.v);
        const float o1 = lpv + (sync ? 0.0f : pev), o2 = lpv + pev;
        const float b1 = o1 != 0.0f ? fexp2(clampf(o1, -6.0f, 6.0f)) : 1.0f, b2 = o2 == o1 ? b1 : fexp2(clampf(o2, -6.0f, 6.0f));
        const float i1 = std::min(cur[SM_I1] * iso * b1, 0.45f), i2 = std::min(cur[SM_I2] * iso * b2 * (low2 ? 1.0f / 64.0f : 1.0f), 0.45f), i3 = std::min(cur[SM_I3] * iso * b1, 0.45f);
        /* COLOR and what moves it */
        auto mod = [&](int m) { return m >= CM_LFO ? 0.5f + 0.5f * lfo[m - CM_LFO] : m == CM_PENV ? v.pe.v : m == CM_FENV ? v.fe.v : m == CM_AENV ? v.ae.v : 1.0f; };
        const float col1 = noC1 ? 0.0f : clampf(cur[SM_C1] * mod(m1), 0.0f, 1.0f), col2 = noC2 ? 0.0f : clampf(cur[SM_C2] * mod(m2), 0.0f, 1.0f);
        const float oct = cur[SM_CUT] + cur[SM_ENV] * v.fe.v + lfv;
        float g = 0.0f;
        if (ladder) {
            const float hz = std::min(18.0f * fexp2(clampf(oct, -1.5f, 10.8f)), wmax), w = wk * hz;
            g = w < 0.9f ? tanW(w) : std::tan(std::min(w, 1.35f));
        }
        const float k0 = cur[SM_K], hpk = cur[SM_HP], xmo = cur[SM_XM];
        const bool useN = needN > 1e-6f, use3 = need3 > 1e-6f || m1 == CM_OSC3 || m2 == CM_OSC3, use2 = need2 > 1e-6f || xmo > 1e-5f, use1 = need1 > 1e-6f || (use2 && (ring || sync));
        for (int q = 0; q < os; q++) {
            int wr1 = 0, wr2 = 0;
            float wd1 = 0.0f, wd2 = 0.0f, a = 0.0f, b = 0.0f, c = 0.0f;
            if (use3)
                c = v.o3.tick(tab, tri3 && !sqr3, sqr3, sqr3 ? 0.0f : cur[SM_C3], i3);
            const float u3 = 0.5f + 0.5f * c;
            if (use1) {
                const float inc = xmo > 1e-5f ? std::min(i1 * fexp2(xmo * v.last2), 0.45f) : i1;
                a = v.o1.tick(tab, k1, m1 == CM_OSC3 ? col1 * u3 : col1, inc, f1 * b1, tame1, -1.0f, v.seed, wr1, wd1);
            }
            if (use2) {
                b = v.o2.tick(tab, k2, m2 == CM_OSC3 ? col2 * u3 : col2, i2, f2 * b2, tame2, sync && wr1 ? wd1 : -1.0f, v.seed, wr2, wd2);
                v.last2 = b;
                if (ring)
                    b *= a;
            }
            float x = cur[SM_G1] * a + cur[SM_G2] * b + cur[SM_G3] * c + 1.5e-5f * rndF(v.seed);
            if (useN) {
                float nz = rndF(v.seed);
                if (!Q[P_NOISE]) {               /* pink: three poles staggered */
                    v.pk[0] += (nz - v.pk[0]) * pkK * 0.05f;
                    v.pk[1] += (nz - v.pk[1]) * pkK * 0.35f;
                    v.pk[2] += (nz - v.pk[2]) * std::min(pkK * 2.4f, 1.0f);
                    nz = 9.0f * v.pk[0] + 2.6f * v.pk[1] + 0.8f * v.pk[2] + 0.06f * nz;
                }
                x += cur[SM_GN] * nz;
            }
            if (hpk > 0.0f && fv != FV_HARM) {
                v.hp[0] += (x - v.hp[0]) * hpk;
                x -= v.hp[0];
                if (model == MD_SYSTEM && (fv < FV_ACHTER || fv > FV_SECHSER)) {
                    v.hp[1] += (x - v.hp[1]) * hpk;
                    x -= v.hp[1];
                }
            }
            if (ladder)
                x = v.f.tick(x, g, k0, LK, ft);
            yos[q] = softT(x * 0.55f) * (1.0f / 0.55f);   /* (the VCA's own rounding, up here: no fold-over) */
        }
        float y;
        if (os == 4) {                           /* (one after the other: as arguments of one call their order is the
                                                    compiler's choice, and a swapped pair folds the top back down) */
            const float d0 = v.os2.down(yos[0], yos[1]);
            const float d1 = v.os2.down(yos[2], yos[3]);
            y = v.os1.down(d0, d1);
        } else
            y = os == 2 ? v.os1.down(yos[0], yos[1]) : yos[0];
        if (!ladder) {
            if (fv == FV_SBF)
                y = v.pf.sideBand(y, ft, oct, r, sr);
            else if (fv == FV_HARM)
                y = v.pf.harmonic(y, fH * b1, oct, r, hk, sr);
            else
                y = v.pf.formant(y, fv == FV_FMT3, ft, oct, r, sr, 0.01f);
        }
        if (cur[SM_ERC] > 1e-4f) {               /* a crunch: fewer samples for a moment, its steps rounded */
            v.crc += 1.0f / (1.0f + 15.0f * cur[SM_ERC]);
            if (v.crc >= 1.0f) {
                v.crc -= 1.0f;
                v.crh = std::floor(y * 24.0f + 0.5f) * (1.0f / 24.0f);
            }
            v.crl += (v.crh - v.crl) * 0.35f;
            y += (v.crl - y) * std::min(cur[SM_ERC] * 1.6f, 1.0f);
        }
        v.tl += (y - v.tl) * tlK;
        y = v.tl * cur[SM_TL] + (y - v.tl) * cur[SM_TH];
        if (sixBass > 0.0f) {
            v.wasOut += (y - v.wasOut) * bbK;
            y += sixBass * v.wasOut;
        }
        const float amp = clampf(cur[SM_AMP] * ae * trem, 0.0f, 1.2f);
        amax = std::max(amax, amp);
        const float out = y * amp * cur[SM_PGM];
        panL += panLs;
        panR += panRs;
        Lo[s] += out * panL;
        Ro[s] += out * panR;
    }
    v.amp = amax;
    if (v.ae.st == ES_REL && v.ae.v < 3.2e-4f && !v.pend) {   /* finished */
        v.pe = v.fe = v.ae = Env();
        v.amp = v.aes = 0.0f;
        v.fade = 1.0f;
        v.smOk = false;
        if (!v.gate)
            v.key = -1;
    }
    for (float *x : {&v.hp[0], &v.hp[1], &v.tl, &v.wasOut, &v.crl, &v.pk[0], &v.pk[1], &v.pk[2]})
        *x = flushDn(*x);
    v.f.flush();
    v.os1.flush();
    v.os2.flush();
}

/* ------------------------------------------------------------------ render --- */
void Engine::chunk()
{
    std::memset(outL, 0, sizeof outL);
    std::memset(outR, 0, sizeof outR);
    {   /* the knobs eased */
        const float k = easeOk ? 1.0f - std::exp(-(float)CH / (0.020f * sr)) : 1.0f;
        for (int p = 0; p < NPART; p++)
            for (int i = 0; i < NPARAM; i++)
                ease[p][i] += ((float)Q_[p][i] - ease[p][i]) * k;
        for (int g = 0; g < NGLOBAL; g++)
            easeG[g] += ((float)G[g] - easeG[g]) * k;
        easeOk = true;
    }
    for (int p = 0; p < NPART; p++)
        if (partOn(p))
            arp(p);
    bool active = false;                         /* nothing sounding for a second: nothing to compute */
    for (auto &v : V)
        if (v.key >= 0 || v.ae.st != ES_IDLE) {
            active = true;
            break;
        }
    if (active)
        quiet = 0;
    float err = 0.0f;
    const bool still = idle();
    for (int p = 0; p < NPART; p++) {
        float bl[CH] = {}, br[CH] = {};
        const int16_t *Q = Q_[p];
        Part &P = parts[p];
        if (!still)
            for (auto &v : V)
                if (v.part == p && (v.key >= 0 || v.ae.st != ES_IDLE)) {
                    voiceChunk(v, bl, br);
                    err = std::max(err, v.erv * std::min(v.amp * 1.5f, 1.0f));
                }
        for (int k = 0; k < NLFO; k++) {         /* the part's shared LFOs (on the host's grid while it plays in sync) */
            Lfo &l = P.lfo[k];
            const int var = Q[lfoP(k, P_LFO_VAR)], wave = Q[lfoP(k, P_LFO_WAVE)];
            const uint32_t salt = 11u + (uint32_t)k * 7919u;
            bool wr = false;
            float x = 0.0f;
            if (Q[P_TSYNC] && hostRuns && var != LV_DUAL) {
                const double c = hostPos / DIV[divOf(E(p, lfoP(k, P_LFO_RATE)))];
                l.cyc = (uint32_t)(int64_t)std::floor(c);
                l.ph = (float)(c - std::floor(c));
                float a = l.ph, b = l.ph2;
                uint32_t n = l.cyc;
                x = lfoStep(var, wave, a, b, n, 0.0f, salt, wr);
            } else {
                const float inc = std::min(lfoRate(p, k) / sr, 0.4f);
                for (int i = 0; i < CH; i++)
                    x = lfoStep(var, wave, l.ph, l.ph2, l.cyc, inc, salt, wr);
            }
            l.light = 0.5f + 0.5f * x;
        }
        if (still)
            continue;
        P.fx.run(bl, br, CH, Q[P_FX_TYPE], E(p, P_FX_TONE), Q[P_FX_DEPTH] ? E(p, P_FX_DEPTH) : 0.0f);
        P.dly.run(bl, br, CH, Q[P_DC_TYPE], E(p, P_DC_TIME), Q[P_DC_LEVEL] ? E(p, P_DC_LEVEL) : 0.0f, E(p, P_DC_FB),
                  Q[P_TSYNC] ? DIV[2 + (divOf(unit(Q[P_DC_TIME])) * (NDIV - 2)) / NDIV] : 0.0f, bpm);
        P.rev.run(bl, br, CH, Q[P_RV_TYPE], E(p, P_RV_TIME), Q[P_RV_LEVEL] ? E(p, P_RV_LEVEL) : 0.0f, (float)Q[P_RV_PRE]);
        float g = 1.0f;
        if (G[G_DUAL]) {                         /* (two parts: their sum as loud as one) */
            const float bal = easeG[G_BALANCE];
            g = 0.78f * std::min(1.0f, (p == 0 ? bal : 127.0f - bal) * (1.0f / 63.0f));
        }
        for (int i = 0; i < CH; i++) {
            outL[i] += bl[i] * g;
            outR[i] += br[i] * g;
        }
    }
    hostPos += (double)CH / sr * bpm / 240.0;
    errLvl = std::max(err, errLvl * 0.985f);
    if (still) {
        for (int i = 0; i < CH; i++, scopeW = (scopeW + 1) % NSCOPE)
            scopeB[scopeW] = 0.0f;
        meterLvl = 0.0f;
        return;
    }
    float peak = 0.0f;
    for (int i = 0; i < CH; i++)
        peak = std::max(peak, std::max(std::fabs(outL[i]), std::fabs(outR[i])));
    if (!active)
        quiet = peak < 1e-5f ? quiet + 1 : 0;
    float lvlNow = 0.0f;
    const float vol = std::pow(easeG[G_VOLUME] * (1.27f / 127.0f), 1.3f);
    for (int i = 0; i < CH; i++) {
        const float xl = outL[i] * vol, xr = outR[i] * vol;
        dcL = xl - dcxL + dcK * dcL;
        dcR = xr - dcxR + dcK * dcR;
        dcxL = xl;
        dcxR = xr;
        outL[i] = dcL;
        outR[i] = dcR;
        lvlNow = std::max(lvlNow, std::max(std::fabs(dcL), std::fabs(dcR)));
    }
    dcL = flushDn(dcL);
    dcR = flushDn(dcR);
    aout.process(outL, outR, CH);
    if (aout.tookNaN())                          /* a NaN somewhere upstream: clear what holds it */
        panic();
    for (int i = 0; i < CH; i++, scopeW = (scopeW + 1) % NSCOPE)
        scopeB[scopeW] = 0.5f * (outL[i] + outR[i]);
    meterLvl = std::max(lvlNow, meterLvl * 0.97f);
}

void Engine::render(float *L, float *R, int n)
{
    for (int i = 0; i < n; i++) {
        if (gpos >= CH) {
            chunk();
            gpos = 0;
        }
        L[i] = outL[gpos];
        R[i] = outR[gpos];
        gpos++;
    }
}
} // namespace sf
