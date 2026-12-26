/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
/* The panel's look, PROBLEM 6's: a graphite powder coat with white legends and white section frames, black fluted knobs
 * with a turned aluminium edge and a white line, stepped keys, displays behind glass, walnut ends. Its one light is cyan:
 * under the knobs, in the buttons and lamps, on the displays. The knobs' and buttons' bodies are rendered (Render.h). */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

namespace sfui
{
namespace col
{
const juce::Colour panelTop{0xff35363a}, panelBottom{0xff28292c}, frame{0xffd8d7d2}, legend{0xfff1f0ea}, dim{0xffa9a9a4}, glow{0xff10d8ff},
    cyan{0xff36e8ff}, oledBg{0xff041013}, oled{0xff7deeff};
}
enum class Face { label, title, heavy, mono, logo };

/* the fonts and pictures: they live while an editor is open (a SharedResourcePointer in each) */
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
    juce::Font getPopupMenuFont() override { return font(Face::label, 16.0f); }
    void drawPopupMenuBackground(juce::Graphics &, int w, int h) override;
};

/* the print's size: legends are set at 10 and printed larger, readable at the window's usual size */
constexpr float PRINT = 1.35f;
void drawLegend(juce::Graphics &, const juce::String &, juce::Rectangle<float>, float size = 10.0f, juce::Justification j = juce::Justification::centred);
/* the scale printed round a knob (r: its square, the cap 68 % of it), its light, a section's frame with its name */
void drawKnobScale(juce::Graphics &, juce::Rectangle<float> r, float a0, float a1, bool bipolar);
void drawFootLight(juce::Graphics &, juce::Rectangle<float> cap, bool lit);
void drawSection(juce::Graphics &, juce::Rectangle<int> r, const juce::String &title);
/* over a rendered button: its lens, lit or smoked (at: where r's component sits on the panel) */
void drawButtonLight(juce::Graphics &, juce::Rectangle<float> r, bool on, bool down, bool over, juce::Point<float> at = {});
void drawStepKey(juce::Graphics &, juce::Rectangle<float> r, juce::Colour base, bool led, bool hasLed, bool down, bool over);
void drawLed(juce::Graphics &, juce::Point<float> c, float r, float level);
/* a display's window and, over what it shows, its glass */
void drawSegWindow(juce::Graphics &, juce::Rectangle<float> r);
void drawSegGlass(juce::Graphics &, juce::Rectangle<float> r);
void drawPanelFace(juce::Graphics &, juce::Rectangle<float> r, int dots, int seed = 67);
void drawWoodCheek(juce::Graphics &, juce::Rectangle<float> r, bool right, int seed);
void drawTag(juce::Graphics &, juce::Rectangle<float> r);
/* the name, cut through and slipped: the print has the fault already */
void drawWordmark(juce::Graphics &, juce::Rectangle<float> r, const juce::String &name);
/* ERROR's button, its cap cracked (res/parts, tools/parts); level 0..1: how brightly its lamp burns */
constexpr float ERR_W = 62.0f, ERR_H = 46.0f;
void drawErrorKey(juce::Graphics &, juce::Point<float> c, float size, float level, bool down, bool over);
} // namespace sfui
