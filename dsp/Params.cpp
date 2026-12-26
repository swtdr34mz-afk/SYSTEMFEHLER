/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
#include "Params.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace sf
{
const float DIV[NDIV] = {4, 2, 1, 0.75f, 0.5f, 0.375f, 1 / 3.0f, 0.25f, 0.1875f, 1 / 6.0f, 0.125f, 1 / 12.0f, 1 / 16.0f, 1 / 24.0f, 1 / 32.0f};
const char *const DIV_N[NDIV] = {"4 bars", "2 bars", "1 bar", "1/2 dot", "1/2", "1/4 dot", "1/2 tri", "1/4", "1/8 dot", "1/4 tri", "1/8", "1/8 tri", "1/16", "1/16 tri", "1/32"};
const int NVOICES[4] = {8, 16, 32, 64};
const float ARP_DIV[6] = {0.25f, 0.125f, 0.0625f, 1 / 6.0f, 1 / 12.0f, 1 / 24.0f};
namespace
{
const char *const MODEL_N[] = {"System", "Achter", "Sechser"};
const char *const LVAR_N[] = {"Single", "Dual", "Reso Pulse"};
const char *const LWAVE_N[] = {"Sine", "Triangle", "Saw", "Square", "S&H", "Random"};
const char *const LRES_N[] = {"Reso 1", "Reso 2", "Reso 3", "Reso 4", "Reso 5", "Reso 6"};
const char *const OVAR_N[] = {"1 Analog", "2 Digital", "3 FM 2-Op", "4 FM 5-Op"};
const char *const WAVE_N[] = {"Wave 1", "Wave 2", "Wave 3", "Wave 4", "Wave 5", "Wave 6"};
const char *const W1_N[] = {"Saw", "Square", "Triangle", "Super Saw", "Super Square", "Super Triangle"};
const char *const W2_N[] = {"Noise Saw", "Logic", "FM", "FM + Sync", "Vowel", "Cowbell"};
const char *const W3_N[] = {"FM 1:1", "FM 1:1.5", "FM 1:2", "FM 1:3.5", "FM 1:15", "FM 6:1"};
const char *const W4_N[] = {"FM Type A", "FM Type B", "FM Type C", "FM Type D", "FM Type E", "FM Type F"};
const char *const WA_N[] = {"Saw", "Pulse", "Triangle", "Sine", "Square", "Noise"};
const char *const OCT_N[] = {"64'", "32'", "16'", "8'", "4'", "2'"};
const char *const CMOD_N[] = {"Manual", "Pitch Env", "Filter Env", "Amp Env", "Osc 3", "LFO 1", "LFO 2", "LFO 3", "LFO 4"};
const char *const SUB_N[] = {"Sine -2", "Sine -1", "Sine", "Triangle", "Triangle -1", "Triangle -2"};
const char *const NOISE_N[] = {"Pink", "White"};
const char *const FVAR_N[] = {"LPF / HPF", "Side Band", "Einser", "Achter", "Sechser", "Formant 2", "Formant 3", "Harmonic"};
const char *const FTYPE_N[] = {"Type 1", "Type 2", "Type 3", "Type 4", "Type 5", "Type 6"};
const char *const FT1_N[] = {"LPF -24 dB", "LPF -18 dB", "LPF -12 dB", "HPF -12 dB", "HPF -18 dB", "HPF -24 dB"};
const char *const FT2_N[] = {"Low + Dry", "Mid + Dry", "High + Dry", "High", "Mid", "Low"};
const char *const FT3_N[] = {"LPF -24 dB", "LPF -18 dB", "LPF -12 dB", "LPF -12 dB", "LPF -12 dB", "LPF -12 dB"};
const char *const FT6_N[] = {"u-a", "u-e", "u-i", "o-a", "o-e", "o-i"};
const char *const FT7_N[] = {"u-i-a", "u-e-a", "u-i-e", "o-i-a", "o-e-a", "o-i-e"};
const char *const AMODE_N[] = {"Amp Env", "Filter Env", "Gate"};
const char *const FX_N[] = {"Overdrive", "Distortion", "Metal", "Fuzz", "Crusher", "Phaser"};
const char *const DC_N[] = {"Delay", "Pan Delay", "Chorus 1", "Chorus 2", "Flanger", "Delay + Chorus"};
const char *const RV_N[] = {"Ambience", "Room", "Hall 1", "Hall 2", "Plate", "Modulation"};
const char *const VMODE_N[] = {"Poly", "Mono", "Unison"};
const char *const ARP_N[] = {"1 Oct Up", "1 Oct U+D", "1 Oct Down", "2 Oct Down", "2 Oct U+D", "2 Oct Up"};
const char *const STEP_N[] = {"1/4", "1/8", "1/16", "1/4 T", "1/8 T", "1/16 T"};
const char *const GAIN_N[] = {"x1", "x2", "x3", "x4"};
const char *const VOICES_N[] = {"8", "16", "32", "64"};
const char *const TYPE_N[] = {"Layer", "Split"};
const char *const EDIT_N[] = {"Upper", "Lower"};
const char *const QUAL_N[] = {"Eco", "High"};
} // namespace

/* the ids never change (saved projects); the defaults are Init Patch */
const ParamDef PARAMS[NPARAM] = {
    {"model", "Model", 0, 2, MD_SYSTEM, K_CHOICE, MODEL_N},
    {"lfo_var", "LFO 1 Variation", 0, 2, 0, K_CHOICE, LVAR_N},
    {"lfo_wave", "LFO 1 Wave", 0, 5, LW_SIN, K_CHOICE, LWAVE_N},
    {"lfo_rate", "LFO 1 Rate", 0, 1023, 540, K_KNOB, nullptr},
    {"lfo_fade", "LFO 1 Fade Time", 0, 1023, 0, K_KNOB, nullptr},
    {"lfo_pitch", "LFO 1 Pitch", -512, 511, 0, K_BI, nullptr},
    {"lfo_filt", "LFO 1 Filter", -512, 511, 0, K_BI, nullptr},
    {"lfo_amp", "LFO 1 Amp", -512, 511, 0, K_BI, nullptr},
    {"lfo_ktrig", "LFO 1 Key Trig", 0, 1, 0, K_ONOFF, nullptr},
    {"lfo_tenv", "LFO 1 Trig Env", 0, 1, 0, K_ONOFF, nullptr},
    {"lfo2_var", "LFO 2 Variation", 0, 2, 0, K_CHOICE, LVAR_N},
    {"lfo2_wave", "LFO 2 Wave", 0, 5, LW_SIN, K_CHOICE, LWAVE_N},
    {"lfo2_rate", "LFO 2 Rate", 0, 1023, 400, K_KNOB, nullptr},
    {"lfo2_fade", "LFO 2 Fade Time", 0, 1023, 0, K_KNOB, nullptr},
    {"lfo2_pitch", "LFO 2 Pitch", -512, 511, 0, K_BI, nullptr},
    {"lfo2_filt", "LFO 2 Filter", -512, 511, 0, K_BI, nullptr},
    {"lfo2_amp", "LFO 2 Amp", -512, 511, 0, K_BI, nullptr},
    {"lfo2_ktrig", "LFO 2 Key Trig", 0, 1, 0, K_ONOFF, nullptr},
    {"lfo2_tenv", "LFO 2 Trig Env", 0, 1, 0, K_ONOFF, nullptr},
    {"lfo3_var", "LFO 3 Variation", 0, 2, 0, K_CHOICE, LVAR_N},
    {"lfo3_wave", "LFO 3 Wave", 0, 5, LW_SIN, K_CHOICE, LWAVE_N},
    {"lfo3_rate", "LFO 3 Rate", 0, 1023, 300, K_KNOB, nullptr},
    {"lfo3_fade", "LFO 3 Fade Time", 0, 1023, 0, K_KNOB, nullptr},
    {"lfo3_pitch", "LFO 3 Pitch", -512, 511, 0, K_BI, nullptr},
    {"lfo3_filt", "LFO 3 Filter", -512, 511, 0, K_BI, nullptr},
    {"lfo3_amp", "LFO 3 Amp", -512, 511, 0, K_BI, nullptr},
    {"lfo3_ktrig", "LFO 3 Key Trig", 0, 1, 0, K_ONOFF, nullptr},
    {"lfo3_tenv", "LFO 3 Trig Env", 0, 1, 0, K_ONOFF, nullptr},
    {"lfo4_var", "LFO 4 Variation", 0, 2, 0, K_CHOICE, LVAR_N},
    {"lfo4_wave", "LFO 4 Wave", 0, 5, LW_SIN, K_CHOICE, LWAVE_N},
    {"lfo4_rate", "LFO 4 Rate", 0, 1023, 200, K_KNOB, nullptr},
    {"lfo4_fade", "LFO 4 Fade Time", 0, 1023, 0, K_KNOB, nullptr},
    {"lfo4_pitch", "LFO 4 Pitch", -512, 511, 0, K_BI, nullptr},
    {"lfo4_filt", "LFO 4 Filter", -512, 511, 0, K_BI, nullptr},
    {"lfo4_amp", "LFO 4 Amp", -512, 511, 0, K_BI, nullptr},
    {"lfo4_ktrig", "LFO 4 Key Trig", 0, 1, 0, K_ONOFF, nullptr},
    {"lfo4_tenv", "LFO 4 Trig Env", 0, 1, 0, K_ONOFF, nullptr},
    {"o1_var", "Osc 1 Variation", 0, 3, 0, K_CHOICE, OVAR_N},
    {"o1_wave", "Osc 1 Wave", 0, 5, W_SAW, K_CHOICE, WAVE_N},
    {"o1_oct", "Osc 1 Octave", 0, 5, 3, K_CHOICE, OCT_N},
    {"o1_color", "Osc 1 Color", 0, 1023, 0, K_KNOB, nullptr},
    {"o1_mod", "Osc 1 Color Mod", 0, 8, CM_MAN, K_CHOICE, CMOD_N},
    {"o1_coarse", "Osc 1 Coarse Tune", -11, 11, 0, K_SIGNED, nullptr},
    {"o1_fine", "Osc 1 Fine Tune", -512, 511, 0, K_BI, nullptr},
    {"o1_xmod", "Osc 1 Cross Mod", 0, 1023, 0, K_KNOB, nullptr},
    {"o2_var", "Osc 2 Variation", 0, 3, 0, K_CHOICE, OVAR_N},
    {"o2_wave", "Osc 2 Wave", 0, 5, W_SAW, K_CHOICE, WAVE_N},
    {"o2_oct", "Osc 2 Octave", 0, 5, 3, K_CHOICE, OCT_N},
    {"o2_color", "Osc 2 Color", 0, 1023, 0, K_KNOB, nullptr},
    {"o2_mod", "Osc 2 Color Mod", 0, 8, CM_MAN, K_CHOICE, CMOD_N},
    {"o2_coarse", "Osc 2 Coarse Tune", -11, 11, 0, K_SIGNED, nullptr},
    {"o2_fine", "Osc 2 Fine Tune", -512, 511, 0, K_BI, nullptr},
    {"o2_ring", "Osc 2 Ring", 0, 1, 0, K_ONOFF, nullptr},
    {"o2_sync", "Osc 2 Sync", 0, 1, 0, K_ONOFF, nullptr},
    {"o3_wave", "Osc 3 Wave", 0, 5, S_SIN1, K_CHOICE, SUB_N},
    {"o3_color", "Osc 3 Color", 0, 1023, 0, K_KNOB, nullptr},
    {"o3_tune", "Osc 3 Tune", -1200, 1200, 0, K_CENTS, nullptr},
    {"mix_1", "Osc 1 Level", 0, 1023, 1023, K_KNOB, nullptr},
    {"mix_2", "Osc 2 Level", 0, 1023, 0, K_KNOB, nullptr},
    {"mix_3", "Osc 3 Level", 0, 1023, 0, K_KNOB, nullptr},
    {"mix_n", "Noise Level", 0, 1023, 0, K_KNOB, nullptr},
    {"noise", "Noise Type", 0, 1, 1, K_CHOICE, NOISE_N},
    {"pe_int", "Pitch Env", -512, 511, 0, K_BI, nullptr},
    {"pe_a", "Pitch Attack", 0, 1023, 0, K_KNOB, nullptr},
    {"pe_d", "Pitch Decay", 0, 1023, 400, K_KNOB, nullptr},
    {"f_var", "Filter Variation", 0, 7, FV_LPHP, K_CHOICE, FVAR_N},
    {"f_type", "Filter Type", 0, 5, FT_LP24, K_CHOICE, FTYPE_N},
    {"cutoff", "Cutoff", 0, 1023, 1023, K_KNOB, nullptr},
    {"reso", "Resonance", 0, 1023, 0, K_KNOB, nullptr},
    {"f_env", "Filter Env", -512, 511, 0, K_BI, nullptr},
    {"f_key", "Filter Key", -512, 511, 0, K_BI, nullptr},
    {"f_vel", "Filter Velocity Sens", 0, 1023, 0, K_KNOB, nullptr},
    {"hpf", "HPF Cutoff", 0, 1023, 0, K_KNOB, nullptr},
    {"fa", "Filter Attack", 0, 1023, 0, K_KNOB, nullptr},
    {"fd", "Filter Decay", 0, 1023, 512, K_KNOB, nullptr},
    {"fs", "Filter Sustain", 0, 1023, 0, K_KNOB, nullptr},
    {"fr", "Filter Release", 0, 1023, 200, K_KNOB, nullptr},
    {"a_vel", "Amp Velocity Sens", 0, 1023, 300, K_KNOB, nullptr},
    {"tone", "Tone", -512, 511, 0, K_BI, nullptr},
    {"level", "Level", 0, 1023, 800, K_KNOB, nullptr},
    {"aa", "Amp Attack", 0, 1023, 0, K_KNOB, nullptr},
    {"ad", "Amp Decay", 0, 1023, 512, K_KNOB, nullptr},
    {"as", "Amp Sustain", 0, 1023, 1023, K_KNOB, nullptr},
    {"ar", "Amp Release", 0, 1023, 120, K_KNOB, nullptr},
    {"ampmode", "Amp Mode", 0, 2, AM_ENV, K_CHOICE, AMODE_N},
    {"fx_type", "Effect Type", 0, 5, FX_OD, K_CHOICE, FX_N},
    {"fx_tone", "Effect Tone", 0, 1023, 512, K_KNOB, nullptr},
    {"fx_depth", "Effect Depth", 0, 1023, 0, K_OFFKNOB, nullptr},
    {"dc_type", "Delay / Chorus Type", 0, 5, DC_DLY, K_CHOICE, DC_N},
    {"dc_time", "Delay / Chorus Time", 0, 1023, 512, K_KNOB, nullptr},
    {"dc_level", "Delay / Chorus Level", 0, 1023, 0, K_OFFKNOB, nullptr},
    {"dc_fb", "Delay Feedback", 0, 1023, 400, K_KNOB, nullptr},
    {"rv_type", "Reverb Type", 0, 5, 2, K_CHOICE, RV_N},
    {"rv_time", "Reverb Time", 0, 1023, 512, K_KNOB, nullptr},
    {"rv_level", "Reverb Level", 0, 1023, 0, K_OFFKNOB, nullptr},
    {"rv_pre", "Reverb Pre Delay", 0, 100, 10, K_NUM, nullptr},
    {"tsync", "Tempo Sync", 0, 1, 0, K_ONOFF, nullptr},
    {"vmode", "Key Mode", 0, 2, VM_POLY, K_CHOICE, VMODE_N},
    {"unidet", "Unison Detune", 0, 1023, 360, K_KNOB, nullptr},
    {"porta", "Portamento", 0, 1023, 0, K_OFFKNOB, nullptr},
    {"legato", "Legato", 0, 1, 0, K_ONOFF, nullptr},
    {"arp_on", "Arpeggio", 0, 1, 0, K_ONOFF, nullptr},
    {"arp_type", "Arp Type", 0, 5, AT_UP1, K_CHOICE, ARP_N},
    {"arp_step", "Arp Step", 0, 5, 2, K_CHOICE, STEP_N},
    {"chord", "Chord Memory", 0, 1, 0, K_ONOFF, nullptr},
    {"ch1", "Chord Note 1", CH_NONE, 24, 0, K_CHORDN, nullptr},
    {"ch2", "Chord Note 2", CH_NONE, 24, 3, K_CHORDN, nullptr},
    {"ch3", "Chord Note 3", CH_NONE, 24, 7, K_CHORDN, nullptr},
    {"ch4", "Chord Note 4", CH_NONE, 24, 10, K_CHORDN, nullptr},
    {"ch5", "Chord Note 5", CH_NONE, 24, CH_NONE, K_CHORDN, nullptr},
    {"ch6", "Chord Note 6", CH_NONE, 24, CH_NONE, K_CHORDN, nullptr},
    {"ch7", "Chord Note 7", CH_NONE, 24, CH_NONE, K_CHORDN, nullptr},
    {"ch8", "Chord Note 8", CH_NONE, 24, CH_NONE, K_CHORDN, nullptr},
    {"bs_pitch", "Bend Sens Pitch", 0, 1023, 1023, K_KNOB, nullptr},
    {"bs_filt", "Bend Sens Filter", 0, 1023, 0, K_KNOB, nullptr},
    {"ms_pitch", "Mod Sens Pitch", 0, 1023, 340, K_KNOB, nullptr},
    {"ms_filt", "Mod Sens Filter", 0, 1023, 0, K_KNOB, nullptr},
    {"bend_rng", "Bend Range", 1, 24, 2, K_NUM, nullptr},
    {"bend_gain", "Bend Gain", 0, 3, 0, K_CHOICE, GAIN_N},
    {"at_filt", "Aftertouch Filter", 0, 1023, 0, K_KNOB, nullptr},
    {"cond", "Condition", -512, 511, 0, K_BI, nullptr},
    {"err_on", "Error", 0, 1, 0, K_ONOFF, nullptr},
    {"err_amt", "Error Amount", 0, 1023, 512, K_KNOB, nullptr},
};

const ParamDef GLOBALS[NGLOBAL] = {
    {"voices", "Voices", 0, 3, 1, K_CHOICE, VOICES_N},
    {"dual", "Dual", 0, 1, 0, K_ONOFF, nullptr},
    {"type", "Dual Type", 0, 1, 0, K_CHOICE, TYPE_N},
    {"split", "Split Point", 24, 96, 60, K_NOTE, nullptr},
    {"balance", "Lower / Upper Balance", 0, 127, 64, K_NUM, nullptr},
    {"edit", "Panel Select", 0, 1, 0, K_CHOICE, EDIT_N},
    {"tune", "Master Tune", -50, 50, 0, K_SIGNED, nullptr},
    {"spread", "Voice Spread", 0, 127, 40, K_NUM, nullptr},
    {"tempo", "Tempo", 40, 300, 120, K_NUM, nullptr},
    {"quality", "Quality", 0, 1, 1, K_CHOICE, QUAL_N},
    {"volume", "Volume", 0, 127, 100, K_NUM, nullptr},
    {"hold", "Key Hold", 0, 1, 0, K_ONOFF, nullptr},
    {"veloff", "Velocity Off", 0, 1, 0, K_ONOFF, nullptr},
    {"octave", "Octave", -3, 3, 0, K_SIGNED, nullptr},
    {"transp", "Transpose", -5, 6, 0, K_SIGNED, nullptr},
};

float bipolar(float v)
{
    const float a = std::fmin(std::fmax(std::fabs(v) - 6.0f, 0.0f) / 505.0f, 1.0f);
    return v < 0.0f ? -a : a;
}
float fineCents(float v)
{
    const float b = bipolar(v);
    return 50.0f * b * (0.35f + 0.65f * std::fabs(b));
}
float lfoHz(float r) { return 0.04f * std::exp2(r * 12.6f); }                  /* .. 250 Hz */
float delaySec(float t) { return 0.004f * std::pow(325.0f, t); }               /* .. 1.3 s */

void valueText(const ParamDef &d, int v, char *out, int n)
{
    static const char *const NN[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const size_t N = (size_t)n;
    switch (d.kind) {
    case K_SIGNED: std::snprintf(out, N, v ? "%+d" : "0", v); break;
    case K_CHOICE: std::snprintf(out, N, "%s", d.choice[(v < d.lo ? d.lo : v > d.hi ? d.hi : v) - d.lo]); break;
    case K_ONOFF: std::snprintf(out, N, "%s", v ? "On" : "Off"); break;
    case K_NOTE: std::snprintf(out, N, "%s%d", NN[((v % 12) + 12) % 12], v / 12 - 2); break;   /* (60: C3) */
    case K_CENTS: std::snprintf(out, N, v ? "%+d ct" : "0 ct", v); break;
    case K_CHORDN:
        if (v <= CH_NONE)
            std::snprintf(out, N, "--");
        else
            std::snprintf(out, N, v ? "%+d" : "0", v);
        break;
    case K_BI: {
        const int x = std::abs(v) <= 6 ? 0 : (int)std::lround(bipolar((float)v) * (v < 0 ? 128.0 : 127.0));
        std::snprintf(out, N, x ? "%+d" : "0", x);
        break;
    }
    case K_OFFKNOB:
        if (v <= 0) {
            std::snprintf(out, N, "OFF");
            break;
        }
        std::snprintf(out, N, "%d", 1 + (v - 1) * 254 / 1022);
        break;
    case K_KNOB: std::snprintf(out, N, "%d", (v * 255 + 511) / 1023); break;
    default: std::snprintf(out, N, "%d", v);
    }
}

void patchText(const int16_t *p, int i, char *out, int n)
{
    const size_t N = (size_t)n;
    const int v = p[i];
    const char *t = nullptr;
    switch (i) {
    case P_O1_WAVE:
    case P_O2_WAVE: {
        const int var = p[i == P_O1_WAVE ? P_O1_VAR : P_O2_VAR];
        if (p[P_MODEL] == MD_SECHSER)
            t = i == P_O1_WAVE ? "Pulse" : "Saw";
        else
            t = p[P_MODEL] == MD_ACHTER ? WA_N[v] : var == OV_1 ? W1_N[v] : var == OV_2 ? W2_N[v] : var == OV_FM2 ? W3_N[v] : W4_N[v];
        break;
    }
    case P_LFO_WAVE: case P_L2_WAVE: case P_L3_WAVE: case P_L4_WAVE: t = p[i - P_LFO_WAVE + P_LFO_VAR] == LV_RESO ? LRES_N[v] : LWAVE_N[v]; break;
    case P_F_TYPE: {
        const int f = p[P_MODEL] != MD_SYSTEM ? FV_ACHTER : p[P_F_VAR];
        t = f == FV_LPHP ? FT1_N[v] : f == FV_SBF ? FT2_N[v] : f == FV_FMT2 ? FT6_N[v] : f == FV_FMT3 ? FT7_N[v] : f == FV_HARM ? OCT_N[v] : FT3_N[v];
        break;
    }
    case P_LFO_RATE: case P_L2_RATE: case P_L3_RATE: case P_L4_RATE:
        if (p[P_TSYNC])
            t = DIV_N[divOf(unit(v))];
        break;
    case P_DC_TIME:
        if (p[P_TSYNC] && (p[P_DC_TYPE] <= DC_PAN || p[P_DC_TYPE] == DC_DLYCH))
            t = DIV_N[2 + (divOf(unit(v)) * (NDIV - 2)) / NDIV];
        break;
    default: break;
    }
    if (t != nullptr)
        std::snprintf(out, N, "%s", t);
    else
        valueText(PARAMS[i], v, out, n);
}

void programInit(Program &p)
{
    std::memset(&p, 0, sizeof p);
    std::snprintf(p.name, NAME_LEN, "Init Patch");
    std::snprintf(p.bName, NAME_LEN, "Init Patch");
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = p.b[i] = (int16_t)PARAMS[i].def;
    p.split = 60;
    p.balance = 64;
}
} // namespace sf
