/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
/* SYSTEMFEHLER's engine: a voice laid out like a SYSTEM-8's.
 *
 *   voices     8, 16, 32 or 64; with DUAL two parts (LAYER or SPLIT), half the voices each
 *   OSC 1, 2   Osc.h: four variations of six waves, COLOR and what moves it; CROSS MOD (OSC 2 bends OSC 1), RING
 *              (OSC 2 times OSC 1), SYNC (OSC 2 to OSC 1); OSC 3 / SUB OSC, noise
 *   FILTER     HPF, then Filter.h's eight variations, ADSR, KEY, VELOCITY
 *   AMP        ADSR, TONE (a tilt), LEVEL; PITCH has its own A and D
 *   LFO 1-4    each one for the part, or one a voice with KEY TRIG; into the audio range; TRIG ENV starts the envelopes over
 *   MODEL      ACHTER: the elder with two VCOs (its waves, its filter, the filter's envelope on the pitch);
 *              SECHSER: the elder with one DCO (pulse, saw and sub in the mixer, a chorus to go with it)
 *   CONDITION  how far the voices have drifted apart with age
 *   ERROR      the synth's own: now and then a voice slips - an octave up for a moment, a sag, a skipped beat, a crunch,
 *              the filter tripping - always in the chord's own notes and always round at the edges
 *   after it   each part its arpeggiator and effects (Fx.h), the balance, the output stage
 *
 * The engine renders in chunks of 16 samples (the modulation's rate); notes land on the next chunk. All calls from the
 * audio thread. */
#pragma once
#include "AnalogOut.h"
#include "Dsp.h"
#include "Filter.h"
#include "Fx.h"
#include "Osc.h"
#include "Params.h"

namespace sf
{
constexpr int MAXV = 64, MAXUNI = 16, CH = 16, NKEYS = 64, NPART = 2, NSCOPE = 1024;
enum { SM_G1, SM_G2, SM_G3, SM_GN, SM_CUT, SM_ENV, SM_AMP, SM_PGM, SM_PAN, SM_I1, SM_I2, SM_I3, SM_C1, SM_C2, SM_C3, SM_XM, SM_K, SM_HP, 
       SM_PE, SM_TL, SM_TH, SM_ERC, SM_LP, SM_LF = SM_LP + NLFO, SM_LA = SM_LF + NLFO, NSM = SM_LA + NLFO };

class Engine
{
public:
    Engine();
    void prepare(double sampleRate);
    void setProgram(int part, const Program &p);
    void setParam(int part, int p, int v);
    int param(int part, int p) const { return Q_[part & 1][p]; }
    void setGlobal(int g, int v);
    int global(int g) const { return G[g]; }

    void noteOn(int note, float vel);            /* vel 0..1 */
    void noteOff(int note);
    void setMpe(bool on) { mpe = on; }
    void noteChannel(int ch) { noteCh = ch >= 0 && ch <= 16 ? ch : 0; }
    void mpeBend(int ch, float v) { if (ch >= 0 && ch <= 16) chBend[ch] = v; }   /* -1..1 (48 semitones) */
    void mpePressure(int ch, float v) { if (ch >= 0 && ch <= 16) chPress[ch] = v; }
    void mpeSlide(int ch, float v) { if (ch >= 0 && ch <= 16) chSlide[ch] = v; }
    void sustain(bool on);
    void bend(float v) { bendV = v; }            /* -1..1 */
    void modWheel(float v) { mwV = v; }          /* 0..1 */
    void pressure(float v) { prV = v; }
    void allOff();
    void panic();
    /* the clock: the host's tempo and, while it plays, its place in quarter notes (else the arpeggiator runs free) */
    void clock(double bpm, bool playing, double ppq);

    void render(float *L, float *R, int n);

    /* for the editor and the tests */
    int voicesSounding() const;
    float voiceLevel(int v) const { return v >= 0 && v < MAXV ? V[v].amp : 0.0f; }
    int voicePart(int v) const { return V[v].part; }
    int voiceNote(int v) const { return V[v].key >= 0 ? V[v].note : -1; }
    float meter() const { return meterLvl; }
    float lfoLight(int part, int k = 0) const { return parts[part & 1].lfo[k & 3].light; }   /* the RATE lamp */
    float errLevel() const { return errLvl; }    /* how much is going wrong this moment, 0..1 */
    const float *scope(int &w) const { w = scopeW; return scopeB; }
    bool idle() const { return quiet > (int)(sr / (float)CH); }
    void pool(int part, int &first, int &count) const;

private:
    struct Env {
        float v = 0.0f;
        uint8_t st = 0;
    };
    enum { ES_IDLE, ES_ATT, ES_DEC, ES_REL };
    enum { ER_NONE, ER_GHOST, ER_SAG, ER_SKIP, ER_CRUNCH, ER_TRIP, NERR };
    struct Lfo {                                 /* its place, DUAL's second, its value rounded, how far it has faded in */
        float ph = 0.0f, ph2 = 0.0f, s = 0.0f, fade = 1.0f, light = 0.0f;
        uint32_t cyc = 0;
    };
    struct Voice {
        int part = 0, note = -1, key = -1, slot = 0, ch = 0, idx = 0;
        long starts = 0;
        bool gate = false, sus = false, smOk = false;
        float vel = 0.0f;
        float p = 60.0f, t = 60.0f, gr = 0.0f;   /* pitch now, where it glides to, the glide's speed */
        Gen o1, o2;
        SubOsc o3;
        Ladder f;
        PostFilter pf;
        Env pe, fe, ae;
        float hp[2] = {}, tl = 0, pk[3] = {}, last2 = 0, wasOut = 0, peN = 0;
        HalfBand os1, os2;
        float sm[NSM] = {};
        float vt[6] = {};                        /* the voice's own tuning (two), cutoff, envelope times, width, noise */
        float dr1 = 0, dr2 = 0, dt1 = 0, dt2 = 0;
        Lfo lfo[NLFO];
        int drn = 0;
        uint32_t seed = 1, age = 0, ev = 0;
        float fade = 1.0f, amp = 0.0f, dk = 1.0f, aes = 0.0f;
        int pnote = -1, pkey = -1, pslot = 0;
        float pvel = 0.0f;
        bool pend = false;
        float mbend = 0.0f, mpress = 0.0f, mslide = 0.0f, slide0 = 0.0f;
        /* ERROR */
        int er = 0;
        float ert = 0, erl = 0, erv = 0, ernext = 0.4f, erp = 0, era = 1, erc = 0, ercut = 0, crc = 0, crh = 0, crl = 0;
    };
    struct Part {                                /* the keys a part holds, in order */
        int8_t keys[NKEYS];
        float vel[NKEYS];
        int n = 0, mono = -1;
        uint8_t cnt[128] = {};                   /* how many keys hold a note down (CHORD MEMORY: several may) */
        int8_t chord[128][8];                    /* the notes a key started */
        Lfo lfo[NLFO];                           /* (the ones the voices share) */
        /* the arpeggiator: its keys, its place, what sounds */
        int step = 0, snd = -1;
        long idx = -1;
        double ph = 0.0;
        bool fresh = true;
        DriveFx fx;
        DelayFx dly;
        ReverbFx rev;
    };

    int16_t Q_[NPART][NPARAM] = {};
    int G[NGLOBAL] = {};
    Voice V[MAXV];
    Part parts[NPART];
    float sr = 44100.0f;
    const float *tab = nullptr;
    uint32_t ageN = 0, evN = 0;
    float bendV = 0, mwV = 0, prV = 0;
    bool mpe = false, susOn = false;
    int noteCh = 0;
    float chBend[17] = {}, chPress[17] = {}, chSlide[17] = {};
    float lastPitch[NPART][MAXV] = {};
    bool anyPitch[NPART] = {};
    uint8_t noteParts[128] = {};
    int8_t noteAt[128] = {};                     /* (OCTAVE, TRANSPOSE: what a key sounds as, kept until it goes up) */
    bool down[128] = {}, latched[128] = {};      /* KEY HOLD */
    float ease[NPART][NPARAM] = {}, easeG[NGLOBAL] = {};   /* the knobs eased (20 ms): no zipper, no click */
    bool easeOk = false;
    int quiet = 0;
    float outL[CH] = {}, outR[CH] = {};
    int gpos = CH;
    float dcL = 0, dcR = 0, dcxL = 0, dcxR = 0, dcK = 0.999f, meterLvl = 0.0f, errLvl = 0.0f;
    float bpm = 120.0f;
    bool hostRuns = false;
    double hostPos = 0.0;                        /* whole notes */
    swtdout::AnalogOut aout;
    float scopeB[NSCOPE] = {};
    int scopeW = 0;

    float E(int part, int p) const { return ease[part][p] * (1.0f / 1023.0f); }
    float B(int part, int p) const { return bipolar(ease[part][p]); }
    bool partOn(int part) const { return part == 0 || G[G_DUAL] != 0; }
    void realOn(int note, float vel);
    void realOff(int note);
    void keyPart(int part, int note, float vel, bool isDown);
    void keyNote(int part, int note, float vel, bool isDown);
    void playKey(int part, int note, float vel);
    void stopKey(int part, int note);
    void put(int part, int key, int note, float vel);
    int findVoice(int part, int key);
    void startVoice(Voice &v, int key, int note, float vel, bool retrig, bool legato);
    void releaseVoice(Voice &v);
    void monoUpdate(int part, bool newKey);
    void partOff(int part);
    void arp(int part);
    void errorChunk(Voice &v, float dt);
    float lfoStep(int var, int wave, float &ph, float &ph2, uint32_t &cyc, float inc, uint32_t salt, bool &wrap) const;
    float lfoRate(int part, int k) const;
    void voiceChunk(Voice &v, float *Lo, float *Ro);
    void chunk();
};
} // namespace sf
