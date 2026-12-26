/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
#include "Presets.h"
#include <cstdio>
#include <initializer_list>
#include <utility>

namespace sf
{
Program FACTORY[NFACTORY];

static void make(Program &p, const char *name, std::initializer_list<std::pair<int, int>> v)
{
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", name);
    for (auto &kv : v)
        p.p[kv.first] = (int16_t)kv.second;
}

void makeFactory()
{
    make(FACTORY[0], "Init Patch", {});
    /* a wide, bright-hearted poly: the seven-fold saw a little apart, a bell of two sines struck by the filter's envelope
       on top, the elder's filter opening with the key, the slow chorus. The lever opens it further */
    make(FACTORY[1], "SIGNATURE Poly", {
        {P_O1_WAVE, W_SAW2}, {P_O1_COLOR, 330}, {P_MIX_1, 940},
        {P_O2_VAR, OV_FM2}, {P_O2_WAVE, 3}, {P_O2_OCT, 4}, {P_O2_COLOR, 380}, {P_O2_MOD, CM_FENV}, {P_O2_FINE, 90}, {P_MIX_2, 400},
        {P_O3_WAVE, S_TRI1}, {P_O3_COLOR, 90}, {P_MIX_3, 430},
        {P_F_VAR, FV_ACHTER}, {P_F_TYPE, FT_LP24}, {P_CUTOFF, 500}, {P_RESO, 190}, {P_F_ENV, 210}, {P_F_KEY, 200}, {P_F_VEL, 520}, {P_HPF, 150},
        {P_FA, 190}, {P_FD, 590}, {P_FS, 430}, {P_FR, 470}, {P_AA, 100}, {P_AD, 620}, {P_AS, 850}, {P_AR, 430}, {P_A_VEL, 420}, {P_LEVEL, 1023},
        {P_LFO_RATE, 560}, {P_LFO_FADE, 520}, {P_MS_PITCH, 220}, {P_MS_FILT, 0}, {P_AT_FILT, 420},
        {P_DC_TYPE, DC_CH1}, {P_DC_TIME, 512}, {P_DC_LEVEL, 560}, {P_RV_TYPE, 4}, {P_RV_TIME, 430}, {P_RV_LEVEL, 200}, {P_COND, 120}});
    /* a pad that melts: a pulse whose width breathes, a voice far behind it wandering from a to u, both through the sweet
       filter into the second chorus and a long, soft hall; ERROR stands ready but off */
    make(FACTORY[2], "SIGNATURE Pad", {
        {P_O1_WAVE, W_SQR}, {P_O1_COLOR, 560}, {P_O1_MOD, CM_LFO}, {P_O1_FINE, -110}, {P_MIX_1, 860},
        {P_O2_VAR, OV_2}, {P_O2_WAVE, W_VOWEL}, {P_O2_COLOR, 820}, {P_O2_MOD, CM_LFO}, {P_O2_FINE, 130}, {P_MIX_2, 560},
        {P_O3_WAVE, S_TRI1}, {P_O3_COLOR, 0}, {P_MIX_3, 520}, {P_LFO_WAVE, LW_TRI}, {P_LFO_RATE, 215}, {P_LFO_FILT, 70},
        {P_F_VAR, FV_SECHSER}, {P_F_TYPE, FT_LP24}, {P_CUTOFF, 520}, {P_RESO, 150}, {P_F_ENV, 130}, {P_F_KEY, 230}, {P_HPF, 190},
        {P_FA, 700}, {P_FD, 760}, {P_FS, 620}, {P_FR, 700}, {P_AA, 610}, {P_AD, 700}, {P_AS, 930}, {P_AR, 660}, {P_A_VEL, 160}, {P_LEVEL, 940},
        {P_MS_PITCH, 0}, {P_MS_FILT, 380}, {P_AT_FILT, 300},
        {P_DC_TYPE, DC_CH2}, {P_DC_TIME, 420}, {P_DC_LEVEL, 640}, {P_RV_TYPE, 3}, {P_RV_TIME, 470}, {P_RV_LEVEL, 330}, {P_RV_PRE, 30}, {P_COND, 200}, {P_ERR_AMT, 420}});
    /* a bass that talks back: the shaken saw against a square an octave down, the sub below both, the driven filter at
       18 dB biting with the key, a light overdrive; legato keys slide */
    make(FACTORY[3], "SIGNATURE Bass", {
        {P_O1_VAR, OV_2}, {P_O1_WAVE, W_NSAW}, {P_O1_OCT, 2}, {P_O1_COLOR, 240}, {P_MIX_1, 1023},
        {P_O2_WAVE, W_SQR}, {P_O2_OCT, 2}, {P_O2_COLOR, 260}, {P_O2_MOD, CM_FENV}, {P_O2_FINE, 60}, {P_MIX_2, 620},
        {P_O3_WAVE, S_SIN1}, {P_O3_COLOR, 200}, {P_MIX_3, 800},
        {P_F_VAR, FV_EINSER}, {P_F_TYPE, FT_LP18}, {P_CUTOFF, 300}, {P_RESO, 430}, {P_F_ENV, 270}, {P_F_KEY, 170}, {P_F_VEL, 560},
        {P_FA, 0}, {P_FD, 430}, {P_FS, 170}, {P_FR, 260}, {P_AA, 0}, {P_AD, 560}, {P_AS, 800}, {P_AR, 180}, {P_A_VEL, 300}, {P_LEVEL, 1023},
        {P_VMODE, VM_MONO}, {P_PORTA, 420}, {P_LEGATO, 1}, {P_MS_PITCH, 160}, {P_MS_FILT, 300}, {P_LFO_RATE, 560},
        {P_FX_TYPE, FX_OD}, {P_FX_TONE, 460}, {P_FX_DEPTH, 420}, {P_COND, 60}});
}
} // namespace sf
