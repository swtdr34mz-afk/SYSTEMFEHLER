/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
/* SYSTEMFEHLER's parameters: a patch laid out as the front panel of a SYSTEM-8 (its Owner's and Reference Manual).
 * The knobs run 0..1023 inside and read 0..255 (or -128..+127) on the display, as there.
 *
 * Two parts play at once (UPPER and LOWER, layered or split), half the voices each. Each part is a whole patch with
 * its own voice mode, arpeggiator and effects. Global, not in a patch: VOICES, DUAL and its type, BALANCE and split
 * point (a written patch carries those along), which part the panel edits, MASTER TUNE, SPREAD, TEMPO, VOLUME,
 * QUALITY, KEY HOLD, VELOCITY OFF, OCTAVE, TRANSPOSE. */
#pragma once
#include <cstdint>

namespace sf
{
/* MODEL: the synth itself, or one of two elders on the same panel (after the maker's own correspondence tables) */
enum Model { MD_SYSTEM, MD_ACHTER, MD_SECHSER };
enum LfoVar { LV_SINGLE, LV_DUAL, LV_RESO };
enum LfoWave { LW_SIN, LW_TRI, LW_SAW, LW_SQR, LW_SH, LW_RND };
enum OscVar { OV_1, OV_2, OV_FM2, OV_FM5 };
enum Wave1 { W_SAW, W_SQR, W_TRI, W_SAW2, W_SQR2, W_TRI2 };          /* variation 1 */
enum Wave2 { W_NSAW, W_LOGIC, W_FM, W_FMSYNC, W_VOWEL, W_CB };       /* variation 2 */
enum WaveA { WA_SAW, WA_PWM, WA_TRI, WA_SIN, WA_SQR, WA_NOISE };     /* MODEL ACHTER */
enum ColorMod { CM_MAN, CM_PENV, CM_FENV, CM_AENV, CM_OSC3, CM_LFO, CM_LFO2, CM_LFO3, CM_LFO4 };
enum Sub { S_SIN2, S_SIN1, S_SIN, S_TRI, S_TRI1, S_TRI2 };
enum FiltVar { FV_LPHP, FV_SBF, FV_EINSER, FV_ACHTER, FV_SECHSER, FV_FMT2, FV_FMT3, FV_HARM };
enum FiltType { FT_LP24, FT_LP18, FT_LP12, FT_HP12, FT_HP18, FT_HP24 };
enum VoiceMode { VM_POLY, VM_MONO, VM_UNISON };
enum AmpMode { AM_ENV, AM_FENV, AM_GATE };
enum PartType { PT_LAYER, PT_SPLIT };
enum ArpType { AT_UP1, AT_UD1, AT_DN1, AT_DN2, AT_UD2, AT_UP2 };
enum FxType { FX_OD, FX_DS, FX_MT, FX_FZ, FX_CR, FX_PH };
enum DcType { DC_DLY, DC_PAN, DC_CH1, DC_CH2, DC_FL, DC_DLYCH };

/* one patch (a part) */
enum Param {
    P_MODEL,
    /* LFO 1 to 4: four times the same nine */
    P_LFO_VAR, P_LFO_WAVE, P_LFO_RATE, P_LFO_FADE, P_LFO_PITCH, P_LFO_FILT, P_LFO_AMP, P_LFO_KTRIG, P_LFO_TENV,
    P_L2_VAR, P_L2_WAVE, P_L2_RATE, P_L2_FADE, P_L2_PITCH, P_L2_FILT, P_L2_AMP, P_L2_KTRIG, P_L2_TENV,
    P_L3_VAR, P_L3_WAVE, P_L3_RATE, P_L3_FADE, P_L3_PITCH, P_L3_FILT, P_L3_AMP, P_L3_KTRIG, P_L3_TENV,
    P_L4_VAR, P_L4_WAVE, P_L4_RATE, P_L4_FADE, P_L4_PITCH, P_L4_FILT, P_L4_AMP, P_L4_KTRIG, P_L4_TENV,
    /* OSC 1, OSC 2, OSC 3 / SUB OSC */
    P_O1_VAR, P_O1_WAVE, P_O1_OCT, P_O1_COLOR, P_O1_MOD, P_O1_COARSE, P_O1_FINE, P_O1_XMOD,
    P_O2_VAR, P_O2_WAVE, P_O2_OCT, P_O2_COLOR, P_O2_MOD, P_O2_COARSE, P_O2_FINE, P_O2_RING, P_O2_SYNC,
    P_O3_WAVE, P_O3_COLOR, P_O3_TUNE,
    /* MIXER, PITCH */
    P_MIX_1, P_MIX_2, P_MIX_3, P_MIX_N, P_NOISE, P_PE_INT, P_PE_A, P_PE_D,
    /* FILTER */
    P_F_VAR, P_F_TYPE, P_CUTOFF, P_RESO, P_F_ENV, P_F_KEY, P_F_VEL, P_HPF, P_FA, P_FD, P_FS, P_FR,
    /* AMP */
    P_A_VEL, P_TONE, P_LEVEL, P_AA, P_AD, P_AS, P_AR, P_AMPMODE,
    /* EFFECT, DELAY / CHORUS, REVERB */
    P_FX_TYPE, P_FX_TONE, P_FX_DEPTH, P_DC_TYPE, P_DC_TIME, P_DC_LEVEL, P_DC_FB, P_RV_TYPE, P_RV_TIME, P_RV_LEVEL, P_RV_PRE,
    P_TSYNC,
    /* the keys: how they play */
    P_VMODE, P_UNIDET, P_PORTA, P_LEGATO, P_ARP_ON, P_ARP_TYPE, P_ARP_STEP,
    P_CHORD, P_CH1, P_CH2, P_CH3, P_CH4, P_CH5, P_CH6, P_CH7, P_CH8,
    /* the lever */
    P_BS_PITCH, P_BS_FILT, P_MS_PITCH, P_MS_FILT, P_BEND_RNG, P_BEND_GAIN, P_AT_FILT,
    /* CONDITION; ERROR: the synth's own section */
    P_COND, P_ERR_ON, P_ERR_AMT,
    NPARAM
};

constexpr int NLFO = 4;
/* LFO 1's parameter p as LFO k's (0..3) */
constexpr int lfoP(int k, int p) { return p + k * (P_L2_VAR - P_LFO_VAR); }

/* global (not in a patch) */
enum Global { G_VOICES, G_DUAL, G_TYPE, G_SPLIT, G_BALANCE, G_EDIT, G_TUNE, G_SPREAD, G_TEMPO, G_QUALITY, G_VOLUME,
              G_HOLD, G_VELOFF, G_OCTAVE, G_TRANSP, NGLOBAL };

enum Kind : uint8_t {
    K_KNOB,    /* 0..1023, read 0..255 */
    K_BI,      /* -512..511, read -128..+127 */
    K_NUM,
    K_SIGNED,
    K_CHOICE,
    K_ONOFF,
    K_NOTE,
    K_CENTS,
    K_CHORDN,  /* a chord memory note: semitones over the key, -25 none */
    K_OFFKNOB  /* 0 reads OFF */
};

struct ParamDef {
    const char *id;       /* the host's id (stable: saved projects) */
    const char *name;
    int lo, hi, def;
    Kind kind;
    const char *const *choice;
};
extern const ParamDef PARAMS[NPARAM];
extern const ParamDef GLOBALS[NGLOBAL];

void valueText(const ParamDef &d, int v, char *out, int n);
/* a value in words where they depend on another setting (the wave's name by its variation and model, the filter's type
   by its variation, a synced time as a note): p the patch */
void patchText(const int16_t *p, int param, char *out, int n);

/* the knobs' curves, shared by the engine and the display */
inline float unit(int v) { return (float)v * (1.0f / 1023.0f); }
float bipolar(float v);                   /* -512..511 -> -1..1, still over the middle */
float fineCents(float v);                 /* FINE TUNE: -512..511 -> -50..+50 cents */
float lfoHz(float r);                     /* 0..1 -> Hz */
float delaySec(float t);                  /* 0..1 -> seconds */
constexpr int NDIV = 15;
extern const float DIV[NDIV];             /* TEMPO SYNC: whole notes, long to short */
extern const char *const DIV_N[NDIV];
inline int divOf(float r) { int i = (int)(r * (float)NDIV); return i < 0 ? 0 : i >= NDIV ? NDIV - 1 : i; }
extern const float ARP_DIV[6];
extern const int NVOICES[4];              /* VOICES: 8, 16, 32, 64 */

constexpr int CH_NONE = -25;
constexpr int NAME_LEN = 20;
struct Program {
    char name[NAME_LEN];
    int16_t p[NPARAM];
    /* the parts belong to the patch: DUAL, its type, balance, split point and the LOWER part travel with it */
    int8_t sub, type, split;
    int16_t balance;
    char bName[NAME_LEN];
    int16_t b[NPARAM];
};
void programInit(Program &p);             /* Init Patch: OSC 1's sawtooth, the filter open */
} // namespace sf
