/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
/* SYSTEMFEHLER's look: dark metal brushed lengthwise between two raw aluminium cheeks, milled black knobs each standing
 * in a ring of light, sliders with a rod of light in their caps, buttons in thin pale frames that glow from inside. One
 * light for all of it: cyan. What a setting has no use for goes dark. The parts are rendered in 3D (tools/parts).
 * The fonts are embedded (Saira Semi Condensed, Michroma, Share Tech Mono: SIL OFL, fonts/). */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <vector>

namespace sfui
{
namespace col
{
const juce::Colour panel{0xff212326}, legend{0xffe4e6e6}, dim{0xff9da2a6}, line{0xffb9bfc3}, glow{0xff1fc8f0}, cyan{0xff4adcf6}, oledBg{0xff020607}, oled{0xff8feafc};
}
enum class Face { label, title, logo, mono };

/* the fonts, the tag and the parts: they live while an editor is open (a SharedResourcePointer in each) */
struct UiResources
{
    UiResources() = default;
    ~UiResources();
};
juce::Font font(Face f, float height);
float textWidth(const juce::Font &, const juce::String &);

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    juce::Typeface::Ptr getTypefaceForFont(const juce::Font &) override;
    juce::Font getPopupMenuFont() override { return font(Face::label, 16.5f); }
    void drawPopupMenuBackground(juce::Graphics &, int w, int h) override;
};

/* a knob: c the middle of its cap, R the grip's radius; a: the pointer's angle. Its picture is KNOB_PIC R wide */
constexpr float KNOB_PIC = 4.4f, KNOB_RING = 1.30f, ENC_PIC = 4.2f;
void drawKnob(juce::Graphics &, juce::Point<float> c, float R, int seed, bool lit, float a);
void drawEncoder(juce::Graphics &, juce::Point<float> c, float R, int seed, bool lit);
/* a slider's slot (printed with the panel) and its cap */
constexpr float SLOT_W = 9.0f, SLOT_H = 142.0f, CAP_W = 31.0f, CAP_H = 17.0f;
void drawSlot(juce::Graphics &, juce::Point<float> c);
void drawCap(juce::Graphics &, juce::Point<float> c, int seed, bool lit);
/* a button (big: ERROR's); level 0..1: how brightly its lamp burns */
constexpr float KEY_W = 38.0f, KEY_H = 21.0f, ERR_W = 62.0f, ERR_H = 46.0f, KEY_MARGIN = 20.0f;
void drawKey(juce::Graphics &, juce::Point<float> c, bool big, float level, bool down, bool over, int seed);
void drawLed(juce::Graphics &, juce::Point<float> c, float size, float level);
void drawDigit(juce::Graphics &, juce::Rectangle<float> r, int digit, bool lit);
void drawLegend(juce::Graphics &, const juce::String &, juce::Rectangle<float>, float size = 12.0f,
                juce::Justification j = juce::Justification::centred, juce::Colour c = col::legend, Face f = Face::title);
/* the name, cut through and slipped: the print has the fault already */
void drawWordmark(juce::Graphics &, juce::Rectangle<float> r, const juce::String &name);
void drawTag(juce::Graphics &, juce::Rectangle<float> r, juce::Colour c = col::legend);
/* the wave symbols the panel prints: 0 saw, 1 square, 2 triangle, 3..5 the same seven-fold, 6 sine, 7 S&H, 8 random */
void drawWaveIcon(juce::Graphics &, juce::Rectangle<float> r, int shape, float thick = 1.3f);
/* the metal, its few years of use, a screw, a cheek (sc: the pixels a panel unit) */
void drawPanelFace(juce::Graphics &, juce::Rectangle<float> r, float sc, int seed);
void drawDust(juce::Graphics &, juce::Rectangle<float> area, const std::vector<juce::Rectangle<float>> &keepOut, const std::vector<juce::Rectangle<float>> &print, int grains, int fibres, int seed);
void drawWear(juce::Graphics &, juce::Rectangle<float> r, float px, int seed);
void drawScrew(juce::Graphics &, juce::Point<float> c, float r);
void drawCheek(juce::Graphics &, juce::Rectangle<float> r, float sc, int seed, bool left);
} // namespace sfui
