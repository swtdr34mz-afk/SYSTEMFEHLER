/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
#include <memory>
#include <vector>
#include "Look.h"
#include "BinaryData.h"
#include <map>
#include <vector>
#include "../../common/SwtdPicture.h"

namespace sfui
{
/* the fonts and the tag: plain pointers, made when first drawn and freed when the last editor closes. Never function
 * statics: those are freed while the host unloads the DLL, under Windows' loader lock (PROPHET 67's lesson) */
struct Store
{
    juce::Typeface::Ptr t[4];
    juce::Image tag;
    std::map<juce::String, std::vector<juce::Image>> parts;   /* the rendered parts (tools/parts), each with its halves for small sizes */
};
static Store *store = nullptr;
static Store &get()
{
    if (store == nullptr)
    {
        store = new Store();
        store->t[0] = juce::Typeface::createSystemTypefaceFor(BinaryData::SairaSemiCondensedMedium_ttf, BinaryData::SairaSemiCondensedMedium_ttfSize);
        store->t[1] = juce::Typeface::createSystemTypefaceFor(BinaryData::SairaSemiCondensedSemiBold_ttf, BinaryData::SairaSemiCondensedSemiBold_ttfSize);
        store->t[2] = juce::Typeface::createSystemTypefaceFor(BinaryData::MichromaRegular_ttf, BinaryData::MichromaRegular_ttfSize);
        store->t[3] = juce::Typeface::createSystemTypefaceFor(BinaryData::ShareTechMonoRegular_ttf, BinaryData::ShareTechMonoRegular_ttfSize);
        store->tag = swtd::soft(juce::ImageFileFormat::loadFrom(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize));
    }
    return *store;
}
UiResources::~UiResources()
{
    /* (the last editor closed: the fonts and the tag let go here, on the message thread, never when the
     * host unloads the plugin: on Windows that runs under the loader's lock) */
    delete store;
    store = nullptr;
    juce::Typeface::clearTypefaceCache();
    juce::ImageCache::releaseUnusedImages();
}

juce::Font font(Face f, float height) { return juce::Font(juce::FontOptions(get().t[(int)f]).withHeight(height)); }

float textWidth(const juce::Font &f, const juce::String &t)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText(f, t, 0.0f, 0.0f);
    return ga.getBoundingBox(0, -1, true).getWidth();
}

Look::Look()
{
    using namespace juce;
    setColour(ResizableWindow::backgroundColourId, col::panel);
    setColour(PopupMenu::backgroundColourId, Colour(0xff1c1f22));
    setColour(PopupMenu::textColourId, col::legend);
    setColour(PopupMenu::highlightedBackgroundColourId, Colour(0xff0f6478));
    setColour(PopupMenu::highlightedTextColourId, Colours::white);
    setColour(PopupMenu::headerTextColourId, col::light);
    setColour(AlertWindow::backgroundColourId, Colour(0xff1c1f22));
    setColour(AlertWindow::textColourId, col::legend);
    setColour(TextEditor::backgroundColourId, Colour(0xff0b0b0c));
    setColour(TextEditor::textColourId, col::legend);
    setColour(TextButton::buttonColourId, Colour(0xff2d2e31));
}

juce::Typeface::Ptr Look::getTypefaceForFont(const juce::Font &) { return get().t[0]; }

void Look::drawPopupMenuBackground(juce::Graphics &g, int w, int h)
{
    g.fillAll(findColour(juce::PopupMenu::backgroundColourId));
    g.setColour(col::light.withAlpha(0.7f));
    g.drawRect(0, 0, w, h, 1);
}

/* ------------------------------------------------------------------------------- the knob --- */
/* The parts are photographs of a kind: modelled in 3D and rendered under one lamp (tools/parts/render_parts.py), with their
 * own shadow in the picture's alpha. Drawn from the half nearest above the wanted size: scaled down in one step their grain
 * would flicker. */
static const juce::Image &part(const juce::String &name, float pixels)
{
    using namespace juce;
    auto &v = get().parts[name];
    if (v.empty()) {
        int n = 0;
        const char *d = BinaryData::getNamedResource((name + "_png").toRawUTF8(), n);
        Image im = d != nullptr ? swtd::soft(ImageFileFormat::loadFrom(d, (size_t)n)) : Image();
        if (im.isNull())
            im = swtd::picture(Image::ARGB, 2, 2, true);
        im = SoftwareImageType().convert(im.convertedToFormat(Image::ARGB));
        v.push_back(im);
        while (v.back().getWidth() > 24) {
            const Image src = v.back();
            const int w = src.getWidth() / 2, h = src.getHeight() / 2;
            Image half(Image::ARGB, w, h, true, SoftwareImageType());
            {
                const Image::BitmapData a(src, Image::BitmapData::readOnly);
                Image::BitmapData o(half, Image::BitmapData::writeOnly);
                for (int y = 0; y < h; y++)
                    for (int x = 0; x < w; x++) {
                        const PixelARGB *t = (const PixelARGB *)a.getPixelPointer(x * 2, y * 2), *u = (const PixelARGB *)a.getPixelPointer(x * 2, y * 2 + 1);
                        auto m = [&](auto f) { return (uint8)((f(t[0]) + f(t[1]) + f(u[0]) + f(u[1]) + 2) / 4); };   /* (premultiplied: right as it is) */
                        *(PixelARGB *)o.getPixelPointer(x, y) = PixelARGB(m([](const PixelARGB &q) { return (int)q.getAlpha(); }), m([](const PixelARGB &q) { return (int)q.getRed(); }),
                                                                          m([](const PixelARGB &q) { return (int)q.getGreen(); }), m([](const PixelARGB &q) { return (int)q.getBlue(); }));
                    }
            }
            v.push_back(half);
        }
#if !JUCE_WINDOWS
        for (auto &i : v)                        /* (finished: from here on they are only drawn. On Windows the window is drawn in software, see SwtdPicture.h) */
            i = NativeImageType().convert(i);
#endif
    }
    size_t k = 0;
    while (k + 1 < v.size() && (float)v[k + 1].getWidth() >= pixels * 0.92f)
        k++;
    return v[k];
}
static void drawPart(juce::Graphics &g, const juce::String &name, juce::Rectangle<float> r, float alpha = 1.0f)
{
    const auto &im = part(name, r.getWidth() * g.getInternalContext().getPhysicalPixelScaleFactor());
    juce::Graphics::ScopedSaveState ss(g);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.setOpacity(alpha);
    g.drawImage(im, r, juce::RectanglePlacement::stretchToFit);
}

/* light on the metal round something that glows: gone well before the component's edge */
static void halo(juce::Graphics &g, juce::Point<float> c, float r0, float r1, float a)
{
    using namespace juce;
    ColourGradient h(col::glow.withAlpha(a), c.x, c.y, col::glow.withAlpha(0.0f), c.x + r1, c.y, true);
    const double k = (double)(r0 / r1);
    h.addColour(k * 0.96, col::glow.withAlpha(a));
    h.addColour(k + (1.0 - k) * 0.30, col::glow.withAlpha(a * 0.42f));
    h.addColour(k + (1.0 - k) * 0.62, col::glow.withAlpha(a * 0.12f));
    g.setGradientFill(h);
    g.fillEllipse(Rectangle<float>(r1 * 2.0f, r1 * 2.0f).withCentre(c));
}

/* ------------------------------------------------------------------------------- the knobs --- */
static inline float hashU(int a, int b)
{
    uint32_t v = (uint32_t)a * 2654435761u + (uint32_t)b * 40503u + 77u;
    v ^= v >> 13;
    v *= 0x5bd1e995u;
    v ^= v >> 15;
    return (float)(v & 1023u) / 1023.0f;
}
/* what the years left on a cap: a thumb's polish off its middle, a hairline now and then, a grain in the bowl */
static void capWear(juce::Graphics &g, juce::Point<float> c, float r, int seed)
{
    using namespace juce;
    const float px = c.x + (hashU(seed, 1) - 0.5f) * r * 0.7f, py = c.y + (hashU(seed, 2) - 0.35f) * r * 0.6f, pr = r * (0.45f + 0.3f * hashU(seed, 3));
    Graphics::ScopedSaveState ss(g);
    Path cl;
    cl.addEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
    g.reduceClipRegion(cl);
    const float sh = hashU(seed, 4) - 0.5f;
    g.setColour((sh > 0.0f ? Colours::white : Colours::black).withAlpha(std::fabs(sh) * 0.07f));
    g.fillRect(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.045f + 0.05f * hashU(seed, 5)), px, py, Colours::transparentWhite, px + pr, py, true));
    g.fillEllipse(px - pr, py - pr, pr * 2.0f, pr * 2.0f);
    for (int i = 0; i < 2; i++)
        if (hashU(seed, 10 + i) < 0.42f) {
            const float a = hashU(seed, 20 + i) * 6.28f, x = c.x + std::cos(a) * r * 0.5f, y = c.y + std::sin(a) * r * 0.5f, b = hashU(seed, 30 + i) * 3.14f, l = r * (0.15f + 0.4f * hashU(seed, 40 + i));
            g.setColour(Colours::white.withAlpha(0.06f + 0.08f * hashU(seed, 50 + i)));
            g.drawLine(x, y, x + std::cos(b) * l, y + std::sin(b) * l, 0.35f);
        }
    for (int i = 0; i < 4; i++)
        if (hashU(seed, 60 + i) < 0.5f) {
            const float a = hashU(seed, 70 + i) * 6.28f, d = r * std::sqrt(hashU(seed, 80 + i)) * 0.9f, s = 0.4f + 0.5f * hashU(seed, 90 + i);
            g.setColour(Colour(0xffd8d4c8).withAlpha(0.16f + 0.2f * hashU(seed, 95 + i)));
            g.fillEllipse(Rectangle<float>(s, s * 0.8f).withCentre({c.x + std::cos(a) * d, c.y + std::sin(a) * d}));
        }
}

void drawKnob(juce::Graphics &g, juce::Point<float> c, float R, int seed, bool lit, float a)
{
    using namespace juce;
    if (lit)
        halo(g, c, R * 1.25f, R * 2.42f, 0.46f);   /* (it glows: far over the steel, gone before the component ends) */
    drawPart(g, "knob" + String((seed * 7 + seed / 3) % 4) + (lit ? "_1" : "_0"), Rectangle<float>(R * KNOB_PIC, R * KNOB_PIC).withCentre(c.translated(R * 0.30f, R * 0.30f)));
    capWear(g, c, R * 0.64f, seed);
    /* the pointer: a bar of white let into the cap and over its shoulder, the lamp running along it */
    const float w = R * 0.125f;
    Path p;
    p.addRoundedRectangle(-w * 0.5f, -R * 0.70f, w, R * 0.42f, w * 0.18f);
    const auto t = AffineTransform::rotation(a).translated(c.x, c.y);
    p.applyTransform(t);
    g.setColour(Colours::black.withAlpha(0.45f));
    g.fillPath(p, AffineTransform::translation(-0.35f, -0.45f));
    const float glint = std::pow(std::fabs(std::cos(a + 0.72f)), 3.0f);
    const auto lo = Colour(0xffcfd2d3).interpolatedWith(Colour(0xfffafaf9), 0.45f + 0.5f * glint).withMultipliedBrightness(0.94f + 0.06f * hashU(seed, 7));
    g.setGradientFill(ColourGradient(lo.brighter(0.10f), c.x - R * 0.6f, c.y - R * 0.7f, lo.darker(0.13f), c.x + R * 0.6f, c.y + R * 0.7f, false));
    g.fillPath(p);
}


/* ----------------------------------------------------------------------------- the sliders --- */
void drawSlot(juce::Graphics &g, juce::Point<float> c)
{
    using namespace juce;
    g.setColour(Colours::white.withAlpha(0.10f));  /* (the milled edge catching the lamp, lower right) */
    g.drawRoundedRectangle(Rectangle<float>(SLOT_W + 1.0f, SLOT_H + 1.0f).withCentre(c.translated(0.3f, 0.5f)), SLOT_W * 0.5f, 0.8f);
    drawPart(g, "slot", Rectangle<float>(SLOT_W + 24.0f, SLOT_H + 24.0f).withCentre(c));
}
void drawCap(juce::Graphics &g, juce::Point<float> c, int seed, bool lit)
{
    using namespace juce;
    if (lit) {
        ColourGradient h(col::glow.withAlpha(0.22f), 0.0f, 0.0f, col::glow.withAlpha(0.0f), 1.0f, 0.0f, true);
        h.addColour(0.5, col::glow.withAlpha(0.08f));
        Graphics::ScopedSaveState ss(g);
        g.addTransform(AffineTransform::scale(CAP_W * 0.78f, CAP_H * 1.05f).translated(c.x, c.y));
        g.setGradientFill(h);
        g.fillEllipse(-1.0f, -1.0f, 2.0f, 2.0f);
    }
    drawPart(g, "cap" + String(seed & 1) + (lit ? "_1" : "_0"), Rectangle<float>(CAP_W * 2.6f, CAP_H * 4.0f).withCentre(c.translated(CAP_W * 0.12f, CAP_H * 0.45f)));
    const float a = 0.03f + 0.05f * hashU(seed, 3), x = c.x + (hashU(seed, 4) - 0.5f) * CAP_W * 0.5f;
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(a), x, c.y - CAP_H * 0.3f, Colours::transparentWhite, x + CAP_W * 0.35f, c.y - CAP_H * 0.3f, true));
    g.fillRect(Rectangle<float>(CAP_W, CAP_H).withCentre(c).reduced(0.8f));
}

/* ----------------------------------------------------------------------------- the buttons --- */
void drawKey(juce::Graphics &g, juce::Point<float> c, bool big, float level, bool down, bool over, int seed)
{
    using namespace juce;
    const float w = big ? ERR_W : KEY_W, h = big ? ERR_H : KEY_H;
    c.x += (hashU(seed, 1) - 0.5f) * 0.5f;       /* (none sits quite like the next) */
    c.y += (hashU(seed, 2) - 0.5f) * 0.4f;
    const auto k = Rectangle<float>(w, h).withCentre(c);
    const auto pic = Rectangle<float>(w + 40.0f, h + 40.0f).withCentre(c);
    if (level > 0.0f)
        for (int i = 10; i >= 1; i--) {
            const float e = 2.0f + (float)i * 1.65f;
            g.setColour(col::glow.withAlpha((0.013f + 0.0014f * (float)(10 - i)) * level));
            g.fillRoundedRectangle(k.expanded(e), 2.0f + e);
        }
    const String n = big ? "err" : "key";
    if (level < 1.0f)
        drawPart(g, n + "0", pic);
    if (level > 0.0f)
        drawPart(g, n + "1", pic, level);
    Graphics::ScopedSaveState ss(g);
    Path cl;
    cl.addRoundedRectangle(k, 1.4f);
    g.reduceClipRegion(cl);
    const float px = k.getX() + w * (0.3f + 0.4f * hashU(seed, 3)), py = k.getY() + h * (0.35f + 0.3f * hashU(seed, 4)), pr = w * (0.25f + 0.15f * hashU(seed, 5));
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.03f + 0.05f * hashU(seed, 6)), px, py, Colours::transparentWhite, px + pr, py, true));
    g.fillRect(k);
    if (hashU(seed, 7) < 0.5f) {
        const float x = k.getX() + w * (0.12f + 0.7f * hashU(seed, 8)), y = k.getY() + h * (0.2f + 0.6f * hashU(seed, 9));
        g.setColour(Colours::white.withAlpha(0.07f + 0.07f * hashU(seed, 10)));
        g.drawLine(x, y, x + 3.0f + 6.0f * hashU(seed, 11), y + 5.0f * (hashU(seed, 12) - 0.5f), 0.4f);
    }
    if (down || over) {
        g.setColour(down ? Colours::black.withAlpha(0.22f) : Colours::white.withAlpha(0.045f));
        g.fillRect(k);
    }
}

void drawLed(juce::Graphics &g, juce::Point<float> c, float s, float level)
{
    using namespace juce;
    const auto r = Rectangle<float>(24.0f * s / 6.2f, 24.0f * s / 6.2f).withCentre(c);
    if (level > 0.02f)
        halo(g, c, s * 0.5f, s * 2.0f, 0.40f * level);
    if (level < 0.99f)
        drawPart(g, "led0", r);
    if (level > 0.02f)
        drawPart(g, "led1", r, level);
}

/* VARIATION's number: one digit of seven segments behind smoked glass, none of them burning quite like the next */
void drawWindow(juce::Graphics &g, juce::Rectangle<float> r)
{
    using namespace juce;
    g.setColour(Colour(0xff0a0a0b));
    g.fillRoundedRectangle(r.expanded(3.0f), 3.0f);
    g.setColour(Colours::white.withAlpha(0.10f));
    g.drawRoundedRectangle(r.expanded(3.0f), 3.0f, 1.0f);
    g.setGradientFill(ColourGradient(Colour(0xff0c1807), r.getX(), r.getY(), Colour(0xff050b03), r.getX(), r.getBottom(), false));
    g.fillRect(r);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.06f), r.getX(), r.getY(), Colours::transparentWhite, r.getX(),
                                     r.getY() + r.getHeight() * 0.45f, false));
    g.fillRect(r.withHeight(r.getHeight() * 0.45f));
}

void drawGlass(juce::Graphics &g, juce::Rectangle<float> r)
{
    using namespace juce;
        Random rnd((int)(r.getX() * 3.0f) * 131 + (int)(r.getWidth() * 7.0f));
    Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(r.toNearestInt());
    const float w = r.getWidth(), h = r.getHeight();
    /* the window: daylight far out of focus, no edges - a soft cool glow, wider than tall */
    {
        float wx = r.getX() + w * (0.55f + 0.3f * rnd.nextFloat()), wy = r.getY() + h * (0.05f + 0.15f * rnd.nextFloat());
        float rx = jmax(h * 1.2f, w * 0.30f);
        ColourGradient wg(Colour(0xffe8f0ff).withAlpha(0.11f), wx, wy, Colour(0xffe8f0ff).withAlpha(0.0f), wx + rx, wy, true);
        wg.addColour(0.55, Colour(0xffe8f0ff).withAlpha(0.07f));
        g.setGradientFill(wg);
        g.fillEllipse(Rectangle<float>(rx * 2.0f, rx * 1.1f).withCentre({ wx, wy }));
    }
    /* the lamp: a broad, soft streak, slightly slanted, fading out at both sides and towards the foot */
    {
        float bx = r.getX() + w * (0.12f + 0.25f * rnd.nextFloat()), bw = jmax(h * 0.9f, w * 0.16f);
        Path band;
        band.startNewSubPath(bx, r.getBottom());
        band.lineTo(bx + h * 0.45f, r.getY());
        band.lineTo(bx + h * 0.45f + bw, r.getY());
        band.lineTo(bx + bw, r.getBottom());
        band.closeSubPath();
        ColourGradient bg(Colours::white.withAlpha(0.0f), bx, r.getY(), Colours::white.withAlpha(0.0f), bx + bw + h * 0.45f, r.getY(), false);
        bg.addColour(0.30, Colours::white.withAlpha(0.02f));
        bg.addColour(0.40, Colours::white.withAlpha(0.10f));
        bg.addColour(0.50, Colours::white.withAlpha(0.13f));
        bg.addColour(0.62, Colours::white.withAlpha(0.10f));
        bg.addColour(0.72, Colours::white.withAlpha(0.02f));
        g.setGradientFill(bg);
        g.fillPath(band);
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.0f), 0.0f, r.getY() + h * 0.4f, Colours::black.withAlpha(0.10f), 0.0f, r.getBottom(), false));
        g.fillPath(band);   /* (fading to the foot: the band's lower end dims) */
    }
    /* the glass's top half a touch brighter (the room above), its lip lit, its foot in the bezel's shadow */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.07f), 0.0f, r.getY(), Colours::transparentWhite, 0.0f, r.getY() + h * 0.5f, false));
    g.fillRect(r);
    g.setColour(Colours::white.withAlpha(0.16f));
    g.drawHorizontalLine((int)r.getY(), r.getX() + 1.0f, r.getRight() - 1.0f);
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.35f), 0.0f, r.getY(), Colours::transparentBlack, 0.0f, r.getY() + 3.0f, false));
    g.fillRect(r.withHeight(3.0f));
    /* a smear (a thumb, wiped) and the dust on it */
    if (rnd.nextFloat() < 0.7f) {
        auto c = Point<float>(r.getX() + w * (0.15f + 0.7f * rnd.nextFloat()), r.getY() + h * (0.3f + 0.5f * rnd.nextFloat()));
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.035f), c.x, c.y, Colours::transparentWhite, c.x + h * 0.6f, c.y, true));
        g.fillEllipse(Rectangle<float>(h * 1.3f, h * 0.9f).withCentre(c));
    }
    for (int i = 0, n = (int)(w * h / 400.0f); i < n; i++) {   /* (a little dust, mostly near the rim) */
        float x = r.getX() + rnd.nextFloat() * w, y = r.getY() + rnd.nextFloat() * h, sz = 0.5f + 0.9f * rnd.nextFloat() * rnd.nextFloat();
        if (rnd.nextFloat() < 0.7f) { if (rnd.nextBool()) y = rnd.nextBool() ? r.getY() + rnd.nextFloat() * h * 0.15f : r.getBottom() - rnd.nextFloat() * h * 0.15f; else x = rnd.nextBool() ? r.getX() + rnd.nextFloat() * w * 0.06f : r.getRight() - rnd.nextFloat() * w * 0.06f; }
        g.setColour(Colours::white.withAlpha(0.10f + 0.18f * rnd.nextFloat()));
        g.fillEllipse(x, y, sz, sz);
    }
}

void drawLegend(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, float size, juce::Justification j, juce::Colour c, Face f)
{
    g.setColour(c);
    g.setFont(font(f, size).withExtraKerningFactor(0.028f));
    auto box = r.withSizeKeepingCentre(r.getWidth(), juce::jmax(r.getHeight(), size * 1.2f));
    g.drawText(t, box, j, false);
}

void drawWordmark(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &name)
{
    using namespace juce;
    auto f = font(Face::logo, r.getHeight()).withExtraKerningFactor(0.02f);
    GlyphArrangement ga;
    ga.addLineOfText(f, name, 0.0f, 0.0f);
    Path p;
    ga.createPath(p);
    auto b = p.getBounds();
    p.applyTransform(AffineTransform::translation(-b.getX(), -b.getY()).scaled(r.getWidth() / b.getWidth(), r.getHeight() / b.getHeight()).translated(r.getX(), r.getY()));
    b = r;
    const float S = 4.0f, M = 12.0f, big = jmin(1.0f, r.getHeight() / 31.0f);   /* (a small word slips less far) */
    Image im(Image::ARGB, (int)std::ceil((b.getWidth() + 2.0f * M) * S), (int)std::ceil((b.getHeight() + 4.0f) * S), true, SoftwareImageType());
    {
        Graphics ig(im);
        ig.setColour(col::legend);
        /* bands of the word, each slipped its own way; one falls out of line past its neighbours */
        static const float Y[8] = {0.0f, 0.20f, 0.30f, 0.52f, 0.60f, 0.72f, 0.86f, 1.0f};
        static const float DX[7] = {0.0f, 3.4f, 0.0f, -5.2f, 0.0f, 1.8f, 0.0f};
        const auto to = AffineTransform::translation(-b.getX() + M, -b.getY() + 2.0f);
        for (int i = 0; i < 7; i++) {
            Graphics::ScopedSaveState ss(ig);
            const float y0 = (2.0f + Y[i] * b.getHeight()) * S, y1 = (2.0f + Y[i + 1] * b.getHeight()) * S;
            /* (a slip runs through a part of the word only) */
            const float x0 = i == 1 ? 0.0f : i == 3 ? 0.44f : i == 5 ? 0.18f : 0.0f, x1 = i == 1 ? 0.36f : i == 3 ? 1.0f : i == 5 ? 0.62f : 1.0f;
            for (int part = 0; part < 3; part++) {
                const float a = part == 0 ? 0.0f : part == 1 ? x0 : x1, e = part == 0 ? x0 : part == 1 ? x1 : 1.0f, dx = part == 1 ? DX[i] * big * 0.95f : 0.0f;
                if (e <= a)
                    continue;
                Graphics::ScopedSaveState s2(ig);
                const float l = a <= 0.0f ? 0.0f : (M + a * b.getWidth()) * S, q = e >= 1.0f ? (float)im.getWidth() : (M + e * b.getWidth()) * S;
                ig.reduceClipRegion(Rectangle<float>(l, y0, q - l, y1 - y0).toNearestInt());
                ig.fillPath(p, to.translated(dx, 0.0f).scaled(S));
                if (big < 1.0f)                  /* (small, its strokes a little fatter: readable) */
                    ig.strokePath(p, PathStrokeType(0.35f), to.translated(dx, 0.0f).scaled(S));
            }
        }
        Random rnd(77);
        Image::BitmapData bd(im, Image::BitmapData::readWrite);
        for (int i = 0; i < (int)(70.0f * big * big); i++) {           /* flakes gone from the print: small, hard-edged, more of them low down */
            const float x = rnd.nextFloat() * (float)im.getWidth(), y = (0.3f + 0.7f * rnd.nextFloat()) * (float)im.getHeight(), s = 0.8f + 3.0f * rnd.nextFloat() * rnd.nextFloat();
            for (int yy = (int)(y - s); yy <= (int)(y + s); yy++)
                for (int xx = (int)(x - s * 1.6f); xx <= (int)(x + s * 1.6f); xx++)
                    if (xx >= 0 && yy >= 0 && xx < im.getWidth() && yy < im.getHeight() && std::hypot(((float)xx - x) / 1.6f, (float)yy - y) < s * (0.7f + 0.4f * rnd.nextFloat()))
                        bd.setPixelColour(xx, yy, bd.getPixelColour(xx, yy).withMultipliedAlpha(0.12f));
        }
    }
    g.setOpacity(1.0f);
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    g.drawImage(im, Rectangle<float>(b.getX() - M, b.getY() - 2.0f, (float)im.getWidth() / S, (float)im.getHeight() / S), RectanglePlacement::stretchToFit);
}
void drawTag(juce::Graphics &g, juce::Rectangle<float> r, juce::Colour c)
{
    const juce::Image &tag = get().tag;
    if (tag.isNull())
        return;
    auto fit = juce::RectanglePlacement(juce::RectanglePlacement::centred).appliedTo(tag.getBounds().toFloat(), r);
    g.setColour(c);
    g.drawImage(tag, fit, juce::RectanglePlacement::stretchToFit, true);
}

/* ------------------------------------------------------------------------------- the metal --- */
/* dark sheet, brushed lengthwise and lacquered; the lamp at the upper left lies in it: no beam, its reflection, a broad
 * pool with a brighter heart drawn out along the grain, which shows the more the more light it holds; a second, faint one
 * (the room's window, far out of focus) toward the right; away from the lamp the metal falls into the room's dark */
void drawPanelFace(juce::Graphics &g, juce::Rectangle<float> r, float sc, int seed)
{
    using namespace juce;
    const float d = jlimit(0.5f, 3.0f, sc);
    const int w = jmax(2, (int)std::ceil(r.getWidth() * d)), h = jmax(2, (int)std::ceil(r.getHeight() * d));
    Image im(Image::RGB, w, h, false, SoftwareImageType());
    {
        Image::BitmapData bd(im, Image::BitmapData::writeOnly);
        const int gx = jmax(8, (int)(64.0f * d));
        std::vector<float> a((size_t)(w / gx + 3)), fine((size_t)w);
        Random rnd(seed);
        float sl = 0.0f, sl2 = 0.0f;
        const float dw = 1560.0f, dh = 640.0f;  /* (the lamp hangs over the whole instrument, whatever sheet this is) */
        for (int y = 0; y < h; y++) {
            sl = sl * 0.86f + (rnd.nextFloat() - 0.5f) * 0.6f;
            sl2 = sl2 * 0.985f + (rnd.nextFloat() - 0.5f) * 0.14f;
            const float row = rnd.nextFloat() - 0.5f, fy = (r.getY() + (float)y / d) / dh;
            const float deep = rnd.nextFloat() < 0.035f ? -1.0f : 0.0f;   /* (a brush hair that dug in) */
            for (auto &v : a)
                v = 0.62f * row + 0.62f * (rnd.nextFloat() - 0.5f) + 0.30f * sl + 0.5f * sl2 + (deep != 0.0f && rnd.nextFloat() < 0.4f ? deep : 0.0f);
            const int off = rnd.nextInt(gx);
            uint8 *row8 = bd.getLinePointer(y);
            for (int x = 0; x < w; x++) {
                const int q = x + off, i = q / gx;
                const float f = (float)(q % gx) / (float)gx, st = a[(size_t)i] + f * (a[(size_t)i + 1] - a[(size_t)i]);
                const float fx = (r.getX() + (float)x / d) / dw, lean = fx + 0.10f * fy;
                const float d1 = (lean - 0.20f) / 0.40f, d2 = (lean - 0.21f) / 0.13f, d3 = (lean - 0.86f) / 0.07f;
                const float v1 = (fy - 0.10f) / 0.42f, v2 = (fy - 0.10f) / 0.17f, v3 = (fy - 0.62f) / 0.13f;
                const float lam = 0.046f * std::exp(-d1 * d1 - v1 * v1) + 0.038f * std::exp(-d2 * d2 - v2 * v2) + 0.018f * std::exp(-d3 * d3 - v3 * v3);
                const float away = jmax(0.0f, 0.55f * fx + 0.45f * fy - 0.42f), dark = 1.0f - 0.40f * away;
                const float v = (0.128f + lam) * dark + st * (0.0105f + 0.115f * lam) + (rnd.nextFloat() - 0.5f) * 0.007f;
                const auto c8 = [](float t) { return (uint8)jlimit(0, 255, (int)(t * 255.0f + 0.5f)); };
                auto *px = (PixelRGB *)(row8 + x * bd.pixelStride);
                px->setARGB(255, c8(v * 0.955f), c8(v * 1.0f), c8(v * 1.055f));
            }
        }
    }
    g.setOpacity(1.0f);
    g.drawImage(im, r, RectanglePlacement::stretchToFit);
}

/* ------------------------------------------------------------------------ the ground steel --- */
void drawPlate(juce::Graphics &g, juce::Rectangle<float> r, float sc, int seed)
{
    using namespace juce;
    const float d = jlimit(1.0f, 3.0f, sc), dw = 1560.0f, dh = 640.0f;
    const int w = jmax(2, (int)std::ceil(r.getWidth() * d)), h = jmax(2, (int)std::ceil(r.getHeight() * d));
    for (int i = 5; i >= 1; i--) {               /* it stands a little proud: its shadow in the joint */
        g.setColour(Colours::black.withAlpha(0.16f));
        g.fillRoundedRectangle(r.translated(0.5f, 0.9f).expanded((float)i * 0.55f), 3.0f + (float)i * 0.5f);
    }
    Image im(Image::RGB, w, h, false, SoftwareImageType());
    {
        Image::BitmapData bd(im, Image::BitmapData::writeOnly);
        Random rnd(seed);
        /* the belt's marks: long strokes of every length laid over one another, all one way */
        struct Coat { int gx; float a; std::vector<float> v; int off; };
        Coat coat[3] = {{jmax(12, (int)(210.0f * d)), 0.55f, {}, 0}, {jmax(8, (int)(58.0f * d)), 0.50f, {}, 0}, {jmax(4, (int)(15.0f * d)), 0.30f, {}, 0}};
        float slow = 0.0f;
        const float tone = 1.0f + 0.05f * (rnd.nextFloat() - 0.5f), tilt = (rnd.nextFloat() - 0.5f) * 0.05f;   /* (each plate lies a hair differently in the light) */
        for (int y = 0; y < h; y++) {
            slow = slow * 0.90f + (rnd.nextFloat() - 0.5f) * 0.5f;
            const float fy = (r.getY() + (float)y / d) / dh;
            for (auto &c : coat) {
                c.v.resize((size_t)(w / c.gx + 3));
                for (auto &v : c.v)
                    v = (rnd.nextFloat() - 0.5f) * 2.0f * c.a;
                c.off = rnd.nextInt(c.gx);
            }
            const float dug = rnd.nextFloat() < 0.045f ? 0.9f : 0.0f;
            const int dugAt = rnd.nextInt(w), dugTo = dugAt + (int)((30.0f + 260.0f * rnd.nextFloat()) * d);
            uint8 *row8 = bd.getLinePointer(y);
            for (int x = 0; x < w; x++) {
                float st = 0.35f * slow;
                for (auto &c : coat) {
                    const int q = x + c.off, i = q / c.gx;
                    const float f = (float)(q % c.gx) / (float)c.gx;
                    st += c.v[(size_t)i] + f * (c.v[(size_t)i + 1] - c.v[(size_t)i]);
                }
                if (x > dugAt && x < dugTo)
                    st -= dug;
                /* the lamp stands on brushed steel as a tall, soft band; a second, weaker one from the window */
                const float fx = (r.getX() + (float)x / d) / dw + tilt, lean = fx + 0.07f * fy;
                const float b1 = (lean - 0.24f) / 0.17f, b2 = (lean - 0.80f) / 0.10f, b3 = (lean - 0.52f) / 0.045f;
                const float lam = 0.074f * std::exp(-b1 * b1) + 0.044f * std::exp(-b2 * b2) + 0.017f * std::exp(-b3 * b3);
                const float v = ((0.098f + lam) * (1.06f - 0.24f * fy)) * tone + st * (0.0135f + 0.190f * lam) + (rnd.nextFloat() - 0.5f) * 0.008f;
                const auto c8 = [](float t) { return (uint8)jlimit(0, 255, (int)(t * 255.0f + 0.5f)); };
                auto *px = (PixelRGB *)(row8 + x * bd.pixelStride);
                px->setARGB(255, c8(v * 0.965f), c8(v), c8(v * 1.045f));
            }
        }
    }
    Graphics::ScopedSaveState ss(g);
    Path cl;
    cl.addRoundedRectangle(r, 3.0f);
    g.reduceClipRegion(cl);
    g.setOpacity(1.0f);
    g.drawImage(im, r, RectanglePlacement::stretchToFit);
    /* the broken edges: bright towards the lamp, dark away from it */
    g.setColour(Colours::white.withAlpha(0.20f));
    g.fillRect(r.withHeight(1.0f));
    g.setColour(Colours::white.withAlpha(0.11f));
    g.fillRect(r.withWidth(0.9f));
    g.setColour(Colours::black.withAlpha(0.42f));
    g.fillRect(r.withTop(r.getBottom() - 1.1f));
    g.setColour(Colours::black.withAlpha(0.30f));
    g.fillRect(r.withLeft(r.getRight() - 1.0f));
}

static const juce::Point<float> LAMP{0.66f, 0.7513f};      /* the way the light falls: from the upper left */
/* ------------------------------------------------------------------------------ dust and fluff --- */
/* Between the parts only: grains that settle low and gather along every edge, some in little
 * clumps, and curled fibres, each lying on the metal with a hair of its own shadow on the side away from the lamp. */
void drawDust(juce::Graphics &g, juce::Rectangle<float> area, const std::vector<juce::Rectangle<float>> &keepOut, const std::vector<juce::Rectangle<float>> &print, int grains, int fibres, int seed)
{
    using namespace juce;
    Random rnd(seed);
    auto clear = [&](Point<float> p, float m) {
        for (auto &k : keepOut)
            if (k.expanded(m).contains(p))
                return false;
        return area.contains(p);
    };
    auto speck = [&](Point<float> p, float sz, float a) {
        if (sz > 1.1f) {
            g.setColour(Colours::black.withAlpha(a * 0.55f));
            g.fillEllipse(Rectangle<float>(sz, sz).withCentre(p + LAMP * (sz * 0.45f)));
        }
        g.setColour((rnd.nextFloat() < 0.78f ? Colour(0xffe0dbcf) : Colour(0xff97928a)).withAlpha(a));
        g.fillEllipse(Rectangle<float>(sz, sz * (0.65f + 0.5f * rnd.nextFloat())).withCentre(p));
    };
    for (int i = 0, tries = 0; i < grains && tries < grains * 30; tries++) {
        const Point<float> p(area.getX() + rnd.nextFloat() * area.getWidth(), area.getY() + rnd.nextFloat() * area.getHeight());
        const float low = (p.y - area.getY()) / area.getHeight(), side = jmin(p.x - area.getX(), area.getRight() - p.x);
        bool edge = side < 9.0f || p.y - area.getY() < 5.0f;
        for (auto &k : keepOut)
            if (!edge && k.expanded(6.0f).contains(p))
                edge = true;
        if (rnd.nextFloat() > 0.28f + 0.22f * low + (edge ? 0.5f : 0.0f) || !clear(p, 1.0f))
            continue;
        i++;
        if (rnd.nextFloat() < 0.012f) {          /* a little clump, seldom */
            for (int j = 3 + rnd.nextInt(5); j > 0; j--) {
                const auto q = p + Point<float>(rnd.nextFloat() - 0.5f, rnd.nextFloat() - 0.5f) * 5.0f;
                if (clear(q, 0.8f))
                    speck(q, 0.5f + 0.8f * rnd.nextFloat(), 0.22f + 0.28f * rnd.nextFloat());
            }
        } else
            speck(p, 0.35f + (rnd.nextFloat() < 0.06f ? 1.0f : 0.5f) * rnd.nextFloat(), 0.10f + 0.34f * rnd.nextFloat());
    }
    for (int i = 0, tries = 0; i < fibres && tries < fibres * 40; tries++) {
        const Point<float> p0(area.getX() + rnd.nextFloat() * area.getWidth(), area.getY() + rnd.nextFloat() * area.getHeight());
        const float len = 5.0f + 19.0f * rnd.nextFloat() * rnd.nextFloat() + 3.0f * rnd.nextFloat(), a = rnd.nextFloat() * MathConstants<float>::twoPi;
        auto dir = [](float w) { return Point<float>(std::cos(w), std::sin(w)); };
        const auto p3 = p0 + dir(a) * len;
        const auto box = Rectangle<float>(p0, p3).expanded(4.0f);
        bool ok = area.contains(box);
        for (auto &k : keepOut)
            ok = ok && !k.intersects(box);
        for (auto &k : print)                    /* (no fibre across a name: it would read as a misprint) */
            ok = ok && !k.intersects(box);
        if (!ok)
            continue;
        i++;
        Path h;
        h.startNewSubPath(p0);
        h.cubicTo(p0 + dir(a + (rnd.nextFloat() - 0.5f) * 2.6f) * len * 0.55f, p3 + dir(a + MathConstants<float>::pi + (rnd.nextFloat() - 0.5f) * 2.6f) * len * 0.55f, p3);
        const bool dark = rnd.nextFloat() < 0.18f;
        const PathStrokeType st(0.28f + 0.24f * rnd.nextFloat(), PathStrokeType::curved, PathStrokeType::rounded);
        g.setColour(Colours::black.withAlpha(0.30f));
        g.strokePath(h, st, AffineTransform::translation(LAMP.x * 0.9f, LAMP.y * 0.9f));
        g.setColour((dark ? Colour(0xff0e0e0f) : Colour(0xffe6e1d6)).withAlpha(dark ? 0.55f : 0.26f + 0.28f * rnd.nextFloat()));
        g.strokePath(h, st);
    }
}

/* a few years of use over the print (px: a screen pixel in panel units) */
void drawWear(juce::Graphics &g, juce::Rectangle<float> r, float px, int seed)
{
    using namespace juce;
    Random rnd(seed);
    auto P = [&](float mx, float my) { return Point<float>(r.getX() + mx * r.getWidth(), r.getY() + my * r.getHeight()); };
    for (int i = 0; i < 9; i++) {
        auto c = P(rnd.nextFloat(), rnd.nextFloat());
        float w = 30.0f + rnd.nextFloat() * 120.0f, h = w * (0.2f + rnd.nextFloat() * 0.3f), ang = rnd.nextFloat() * 3.14f;
        Graphics::ScopedSaveState s(g);
        g.addTransform(AffineTransform::rotation(ang, c.x, c.y));
        float a = 0.02f + 0.035f * rnd.nextFloat();
        g.setGradientFill(ColourGradient(Colour(0xff8a8780).withAlpha(a), c.x, c.y, Colour(0xff8a8780).withAlpha(0.0f), c.x + w * 0.5f, c.y, true));
        g.fillEllipse(c.x - w * 0.5f, c.y - h * 0.5f, w, h);
        for (int k = 0; k < 10; k++) {
            float yy = c.y + (rnd.nextFloat() - 0.5f) * h * 0.8f, xx = c.x + (rnd.nextFloat() - 0.5f) * w * 0.6f;
            g.setColour(Colour(0xff9a968c).withAlpha(a * 0.9f));
            g.drawLine(xx - w * 0.2f, yy, xx + w * 0.2f, yy, px);
        }
    }
    for (int i = 0; i < 26; i++) {                    /* (fewer scratches: a cared-for panel) */
        auto a = P(rnd.nextFloat(), rnd.nextFloat());
        float len = rnd.nextFloat() < 0.94f ? 3.0f + rnd.nextFloat() * 30.0f : 30.0f + rnd.nextFloat() * 120.0f;
        float ang = rnd.nextFloat() < 0.6f ? -0.3f + rnd.nextFloat() * 0.6f : rnd.nextFloat() * 3.14f;
        auto b = a + Point<float>(std::cos(ang), std::sin(ang)) * len;
        Path p;
        p.startNewSubPath(a);
        p.quadraticTo((a + b) * 0.5f + Point<float>(rnd.nextFloat() - 0.5f, rnd.nextFloat() - 0.5f) * len * 0.15f, b);
        float w = px * (1.0f + rnd.nextFloat() * 0.6f);
        PathStrokeType st(w, PathStrokeType::curved, PathStrokeType::rounded);
        g.setColour(Colours::black.withAlpha(0.16f));
        g.strokePath(p, st, AffineTransform::translation(w * 0.7f, w * 0.7f));
        g.setColour(Colour(0xffc4c1b8).withAlpha(len > 50.0f ? 0.03f + 0.035f * rnd.nextFloat() : 0.045f + 0.09f * rnd.nextFloat()));
        g.strokePath(p, st);
    }
    const int n = (int)(r.getWidth() * r.getHeight() * 0.0005f / jmax(0.25f, px));
    for (int i = 0; i < n; i++) {
        auto c = P(rnd.nextFloat(), rnd.nextFloat());
        float s = px * (0.8f + rnd.nextFloat() * 1.4f);
        g.setColour(Colour(0xffaaa79f).withAlpha(0.06f + 0.16f * rnd.nextFloat()));
        g.fillEllipse(c.x, c.y, s, s * (0.6f + rnd.nextFloat() * 0.8f));
    }
}
void drawScrew(juce::Graphics &g, juce::Point<float> c, float rr)
{
    using namespace juce;
    Random rnd((int64)(c.x * 13.0f + c.y * 7.0f));
    g.setColour(Colours::black.withAlpha(0.6f));
    g.fillEllipse(Rectangle<float>(rr * 2.3f, rr * 2.3f).withCentre(c.translated(0.4f, 0.7f)));
    ColourGradient hg(Colour(0xff6a6b6e), c.x - rr * 0.5f, c.y - rr * 0.6f, Colour(0xff141416), c.x + rr, c.y + rr, true);
    hg.addColour(0.35, Colour(0xff3a3b3e));
    g.setGradientFill(hg);
    g.fillEllipse(Rectangle<float>(rr * 2.0f, rr * 2.0f).withCentre(c));
    float a = 0.4f + rnd.nextFloat();
    Path p;                                            /* a hex socket */
    for (int s = 0; s < 6; s++) {
        auto q = Point<float>(0.0f, 0.0f).getPointOnCircumference(rr * 0.48f, (float)s * MathConstants<float>::pi / 3.0f);
        s ? p.lineTo(q) : p.startNewSubPath(q);
    }
    p.closeSubPath();
    g.setColour(Colour(0xff060606));
    g.fillPath(p, AffineTransform::rotation(a).translated(c));
    g.setColour(Colours::white.withAlpha(0.15f));
    g.strokePath(p, PathStrokeType(rr * 0.06f), AffineTransform::rotation(a).translated(c.translated(rr * 0.05f, rr * 0.08f)));
}

/* a cheek of raw aluminium: milled, brushed upright, its long edges broken; the hand has dulled it halfway down */
void drawCheek(juce::Graphics &g, juce::Rectangle<float> r, float sc, int seed, bool left)
{
    using namespace juce;
    const float d = jlimit(1.0f, 3.0f, sc);
    const int w = jmax(2, (int)std::ceil(r.getWidth() * d)), h = jmax(2, (int)std::ceil(r.getHeight() * d));
    Image im(Image::RGB, w, h, false, SoftwareImageType());
    {
        Image::BitmapData bd(im, Image::BitmapData::writeOnly);
        Random rnd(seed);
        std::vector<float> line((size_t)w), next((size_t)w);
        for (auto &v : line) v = rnd.nextFloat() - 0.5f;
        for (auto &v : next) v = rnd.nextFloat() - 0.5f;
        const int gy = jmax(12, (int)(110.0f * d));
        for (int y = 0; y < h; y++) {
            if (y % gy == 0 && y > 0) {
                line = next;
                for (auto &v : next) v = 0.55f * v + 0.6f * (rnd.nextFloat() - 0.5f);
            }
            const float f = (float)(y % gy) / (float)gy, fy = (float)y / (float)h;
            const float lamp = left ? std::exp(-(fy - 0.12f) * (fy - 0.12f) * 9.0f) : 0.45f * std::exp(-(fy - 0.55f) * (fy - 0.55f) * 14.0f);
            for (int x = 0; x < w; x++) {
                const float u = (float)x / (float)w, e = jmin(u, 1.0f - u) * r.getWidth();
                const float round = left ? 1.06f - 0.30f * u : 0.80f + 0.20f * u;
                float v = (0.40f + 0.20f * lamp - 0.07f * fy) * round + (line[(size_t)x] + f * (next[(size_t)x] - line[(size_t)x])) * (0.050f + 0.05f * lamp) + (rnd.nextFloat() - 0.5f) * 0.012f;
                if (e < 1.6f)                    /* the broken edges: one to the light, one away from it */
                    v *= (u < 0.5f) == left ? 1.32f : 0.62f;
                const auto c8 = [](float t) { return (uint8)jlimit(0, 255, (int)(t * 255.0f + 0.5f)); };
                bd.setPixelColour(x, y, Colour(c8(v * 0.985f), c8(v), c8(v * 1.02f)));
            }
        }
    }
    g.setOpacity(1.0f);
    g.drawImage(im, r, RectanglePlacement::stretchToFit);
    Random rn(seed + 5);
    for (int i = 0; i < 16; i++) {
        const float x = r.getX() + 2.0f + rn.nextFloat() * (r.getWidth() - 4.0f), y = r.getY() + rn.nextFloat() * r.getHeight(), l = 2.0f + 9.0f * rn.nextFloat(), a = rn.nextFloat() * 3.14f;
        g.setColour((rn.nextBool() ? Colours::white : Colours::black).withAlpha(0.10f + 0.12f * rn.nextFloat()));
        g.drawLine(x, y, jlimit(r.getX() + 1.0f, r.getRight() - 1.0f, x + std::cos(a) * l), y + std::sin(a) * l, 0.45f);
    }
}
} // namespace sfui
