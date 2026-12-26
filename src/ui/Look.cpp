/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
/* The panel's parts, drawn: PROBLEM 6's kit (powder coat, frames, scales, keys, displays, walnut), its light in cyan. */
#include "Look.h"
#include "Render.h"
#include "BinaryData.h"
#include <map>
#include <thread>
#include "../../common/SwtdPicture.h"

/* ---- the powder coat and the lamp mirrored in it ---- */
namespace sfcoat {
namespace
{
static std::vector<float> coatHeight(float sc, juce::Random &rnd)
{
    using namespace juce;
    const int T = 512;
    std::vector<float> h((size_t)(T * T), 0.0f);
    const float spacing = jmax(1.6f, 1.05f * sc);
    const int n = (int)((float)T / spacing);
    const float cell = (float)T / (float)n;
    for (int gy = 0; gy < n; gy++)
        for (int gx = 0; gx < n; gx++) {
            float cx = ((float)gx + 0.2f + 0.6f * rnd.nextFloat()) * cell, cy = ((float)gy + 0.2f + 0.6f * rnd.nextFloat()) * cell;
            float rad = cell * (0.42f + 0.18f * rnd.nextFloat()), amp = 0.7f + 0.5f * rnd.nextFloat();
            int x0 = (int)std::floor(cx - rad * 1.8f), x1 = (int)std::ceil(cx + rad * 1.8f);
            int y0 = (int)std::floor(cy - rad * 1.8f), y1 = (int)std::ceil(cy + rad * 1.8f);
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++) {
                    float dx = ((float)x - cx) / rad, dy = ((float)y - cy) / rad, e = dx * dx + dy * dy;
                    if (e < 3.2f)
                        h[(size_t)(((y % T + T) % T) * T + ((x % T + T) % T))] += amp * std::exp(-e);
                }
        }
    return h;
}

static juce::Image makeCoat(float sc)
{
    using namespace juce;
    const int T = 512;
    Random rnd(7719);
    auto h = coatHeight(sc, rnd);
    Image im = swtd::picture(Image::ARGB, T, T, true);
    Image::BitmapData bd(im, Image::BitmapData::writeOnly);
    const float LX = -0.55f, LY = -0.68f, LZ = 0.48f, ln = std::sqrt(LX * LX + LY * LY + LZ * LZ);
    const float lx = LX / ln, ly = LY / ln, lz = LZ / ln, k = 0.9f;
    const float soft = jlimit(0.55f, 1.0f, sc * 0.5f);   /* (at one pixel a unit the bumps are pixels: quieter) */
    for (int y = 0; y < T; y++)
        for (int x = 0; x < T; x++) {
            float dx = h[(size_t)(y * T + (x + 1) % T)] - h[(size_t)(y * T + (x + T - 1) % T)];
            float dy = h[(size_t)(((y + 1) % T) * T + x)] - h[(size_t)(((y + T - 1) % T) * T + x)];
            float nx = -dx * k, ny = -dy * k, nl = std::sqrt(nx * nx + ny * ny + 1.0f);
            float v = (nx * lx + ny * ly + lz) / nl - lz + (rnd.nextFloat() - 0.5f) * 0.05f;
            /* (a fine satin coat: the grain felt more than seen - never a crinkle or a stone) */
            Colour c = v > 0.0f ? Colour(0xffe8e6e0).withAlpha(soft * jmin(0.03f, v * 0.08f)) : Colours::black.withAlpha(soft * jmin(0.12f, -v * 0.22f));   /* (PROBLEM 6: finer, a satin felt more than seen) */
            bd.setPixelColour(x, y, c);
        }
    return im;
}

/* the studio lamp mirrored in the powder coat, worked out per pixel of the sheet at the coat tile's own density (so
 * every bump of the coat is the bump that catches it): the lamp a soft box up to the left, a little above the panel;
 * the eye in front of it at a desk's distance. Each point mirrors the way between the two (its half vector); the
 * coat's satin top blurs the box into a broad soft patch (a wide lobe), and inside it the crowns of the coat's bumps
 * turned to that way catch more of it than the hollows - the structure shows in the light, as on a real coat.
 * Dielectric: the reflection is the lamp's own white, not the coat's colour. Premultiplied white, over the coat */
static juce::Image makeGlint(float tileSc, int W, int H)
{
    using namespace juce;
    const int T = 512;
    Random rnd(7719);
    auto h = coatHeight(tileSc, rnd);
    std::vector<float> nxs((size_t)(T * T)), nys((size_t)(T * T));
    const float k = 0.9f;
    for (int y = 0; y < T; y++)
        for (int x = 0; x < T; x++) {
            nxs[(size_t)(y * T + x)] = -(h[(size_t)(y * T + (x + 1) % T)] - h[(size_t)(y * T + (x + T - 1) % T)]) * k;
            nys[(size_t)(y * T + x)] = -(h[(size_t)(((y + 1) % T) * T + x)] - h[(size_t)(((y + T - 1) % T) * T + x)]) * k;
        }
    Image im = swtd::picture(Image::ARGB, W, H, true);
    Image::BitmapData bd(im, Image::BitmapData::writeOnly);
    const float Wf = (float)W, Hf = (float)H;
    /* (the lamp: up left, a little in front, about half the sheet's width above it; the eye: in front, above the
     *  middle, a panel's width and a half away - all in the sheet's own pixels) */
    const float D = 1.5f * Wf, Ex = 0.5f * Wf, Ey = 0.5f * Hf + D * 0.36f, Ez = D;
    /* (the lamp placed where the flat sheet mirrors it at the left side, by the logo: P mirrored about the sheet along
     *  the eye's line, a third of the way to the eye's height) */
    const float Px = 0.16f * Wf, Py = 0.28f * Hf, t = 0.36f;   /* (PROBLEM 6: the lamp upper left) */
    const float Lx = Px - t * (Ex - Px), Ly = Py - t * (Ey - Py), Lz = t * Ez;
    auto nrm3 = [](float &x, float &y, float &z) { float l = std::sqrt(x * x + y * y + z * z); x /= l; y /= l; z /= l; };
    const int nThreads = jlimit(1, 8, (int)std::thread::hardware_concurrency());
    std::vector<std::thread> th;
    for (int t = 0; t < nThreads; t++)
        th.emplace_back([&, t] {
            for (int y = t; y < H; y += nThreads) {
                for (int x = 0; x < W; x++) {
                    float lx = Lx - x, ly = Ly - y, lz = Lz, vx = Ex - x, vy = Ey - y, vz = Ez;
                    nrm3(lx, ly, lz); nrm3(vx, vy, vz);
                    float hx = lx + vx, hy = ly + vy, hz = lz + vz;
                    nrm3(hx, hy, hz);
                    /* the satin top: a broad lobe round the flat sheet's mirror way */
                    float macro = std::pow(jmax(0.0f, hz), 60.0f);
                    if (macro < 0.004f) continue;
                    /* the bumps: their own normals tilt the lobe; crowns towards the half vector brighter */
                    size_t ti = (size_t)((y % T) * T + (x % T));
                    float nx = nxs[ti], ny = nys[ti], nz = 1.0f;
                    nrm3(nx, ny, nz);
                    float nh = jmax(0.0f, nx * hx + ny * hy + nz * hz);
                    float micro = std::pow(nh, 70.0f) / jmax(0.02f, std::pow(hz, 70.0f));   /* (relative to the flat: >1 on a crown) */
                    float fres = 0.04f + 0.96f * std::pow(1.0f - jmax(0.0f, vz), 5.0f);
                    float a = macro * (0.12f + 0.07f * jlimit(0.0f, 2.5f, micro)) * (0.8f + 4.0f * fres);
                    a = jlimit(0.0f, 0.30f, a);
                    if (a < 0.003f) continue;
                    uint8 A = (uint8)(a * 255.0f);
                    auto *p = bd.getPixelPointer(x, y);
                    p[0] = (uint8)(A * 0.98f); p[1] = A; p[2] = A; p[3] = A;   /* (B, G, R, A: the lamp a hair warm) */
                }
            }
        });
    for (auto &t : th) t.join();
    return im;
}

std::map<int, juce::Image> *coatCache = nullptr;
std::map<juce::int64, juce::Image> *glintCache = nullptr;
} // namespace

static void coatSheet(juce::Graphics &g, juce::Rectangle<float> r, float sc, juce::Colour base, bool fill)
{
    using namespace juce;
    if (coatCache == nullptr) coatCache = new std::map<int, Image>();
    if (glintCache == nullptr) glintCache = new std::map<juce::int64, Image>();
    if (fill) {
    g.setColour(base);
    g.fillRect(r);
    }
    Random rnd(1923);   /* the coat thicker and thinner in large soft patches */
    for (int i = 0; i < (int)(r.getWidth() * r.getHeight() / 30000.0f); i++) {
        float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
        float s = 40.0f + rnd.nextFloat() * 180.0f;
        Colour c = rnd.nextFloat() < 0.5f ? base.brighter(0.25f) : base.darker(0.35f);
        ColourGradient cg(c.withAlpha(0.10f), x, y, c.withAlpha(0.0f), x + s, y, true);
        g.setGradientFill(cg);
        g.fillEllipse(x - s, y - s, s * 2.0f, s * 2.0f);
    }
    {
        int key = jlimit(4, 32, (int)std::lround(sc * 4.0f));
        auto it = coatCache->find(key);
        if (it == coatCache->end())
            it = coatCache->emplace(key, makeCoat((float)key / 4.0f)).first;
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(r.toNearestInt());
        float k = 4.0f / (float)key;
        g.setFillType(FillType(it->second, AffineTransform::scale(k).translated(r.getX(), r.getY())));
        g.fillRect(r);
        const int W = (int)std::ceil(r.getWidth() / k), H = (int)std::ceil(r.getHeight() / k);
        const juce::int64 gk = ((juce::int64)key << 40) | ((juce::int64)W << 20) | (juce::int64)H;
        auto gi = glintCache->find(gk);
        if (gi == glintCache->end()) {
            glintCache->clear();
            gi = glintCache->emplace(gk, makeGlint((float)key / 4.0f, W, H)).first;
        }
        g.drawImageTransformed(gi->second, AffineTransform::scale(k).translated(r.getX(), r.getY()));
    }
    /* the light across the sheet: brighter toward the lamp (upper right), falling away to the lower left */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.05f), r.getX(), r.getY(), Colours::black.withAlpha(0.20f), r.getRight(), r.getBottom(), false));
    g.fillRect(r);
}

/* (the last window closed: its tiles go) */
static void release()
{
    delete coatCache;
    delete glintCache;
    coatCache = nullptr;
    glintCache = nullptr;
}
} // namespace sfcoat

namespace sfui
{
/* the fonts and pictures: plain pointers, made when first drawn and freed when the last editor closes (UiResources).
 * Never function statics: those are freed while the host unloads the DLL, where freeing them can hang the host. */
struct Store {
    juce::Typeface::Ptr t[5];
    juce::Image tag;
    std::map<juce::String, std::vector<juce::Image>> parts;
};
static Store *store = nullptr;
static Store &get()
{
    if (store == nullptr) {
        store = new Store();
        store->t[0] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize);
        store->t[1] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize);
        store->t[2] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansExtraBold_ttf, BinaryData::FiraSansExtraBold_ttfSize);
        store->t[3] = juce::Typeface::createSystemTypefaceFor(BinaryData::ShareTechMonoRegular_ttf, BinaryData::ShareTechMonoRegular_ttfSize);
        store->t[4] = juce::Typeface::createSystemTypefaceFor(BinaryData::MichromaRegular_ttf, BinaryData::MichromaRegular_ttfSize);
        store->tag = swtd::soft(juce::ImageFileFormat::loadFrom(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize));
    }
    return *store;
}
UiResources::~UiResources()
{
    delete store;
    store = nullptr;
    sfart::releaseRendered();
    sfcoat::release();
}
static juce::Typeface::Ptr face(Face f) { return get().t[(int)f]; }
juce::Font font(Face f, float height) { return juce::Font(juce::FontOptions(face(f)).withHeight(height)); }

Look::Look()
{
    using namespace juce;
    setColour(ResizableWindow::backgroundColourId, col::panelBottom);
    setColour(PopupMenu::backgroundColourId, Colour(0xff26272a));
    setColour(PopupMenu::textColourId, col::legend);
    setColour(PopupMenu::highlightedBackgroundColourId, Colour(0xff0b7f9e));
    setColour(PopupMenu::highlightedTextColourId, Colours::white);
    setColour(PopupMenu::headerTextColourId, col::dim);
}
juce::Typeface::Ptr Look::getTypefaceForFont(const juce::Font &) { return face(Face::label); }
void Look::drawPopupMenuBackground(juce::Graphics &g, int w, int h)
{
    g.fillAll(findColour(juce::PopupMenu::backgroundColourId));
    g.setColour(col::frame.withAlpha(0.6f));
    g.drawRect(0, 0, w, h, 1);
}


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

void drawKnobScale(juce::Graphics &g, juce::Rectangle<float> r, float a0, float a1, bool bipolar)
{
    using namespace juce;
    const float d = jmin(r.getWidth(), r.getHeight()), R = d * 0.5f;
    const Point<float> c = r.getCentre();
    g.setColour(col::legend);
    for (int i = 0; i <= 10; i++) {
        float a = a0 + (a1 - a0) * (float)i / 10.0f;
        g.drawLine(Line<float>(c.getPointOnCircumference(R * 0.77f, a), c.getPointOnCircumference(R * 0.89f, a)), jmax(1.0f, d * 0.022f));
    }
    if (bipolar) {
        g.setFont(font(Face::title, jmax(8.0f, d * 0.17f)));
        auto pm = c.getPointOnCircumference(R * 0.86f, a0 - 0.36f), pp = c.getPointOnCircumference(R * 0.86f, a1 + 0.36f);
        g.drawText("-", Rectangle<float>(10.0f, 10.0f).withCentre(pm), Justification::centred, false);
        g.drawText("+", Rectangle<float>(10.0f, 10.0f).withCentre(pp), Justification::centred, false);
    }
}

void drawButtonLight(juce::Graphics &g, juce::Rectangle<float> r, bool on, bool down, bool over, juce::Point<float> at)
{
    using namespace juce;
    auto face = r.reduced(1.6f).translated(0.0f, down ? 0.5f : 0.0f);
    /* the Prophet-6's: a black cap with a small frosted lens set in its middle; lit, only the lens glows (from
     * inside: its middle near white, cyan towards its rim), a faint spill on the cap round it */
    Graphics::ScopedSaveState jss(g);
    g.addTransform(sfart::keyJitter(r, at));   /* (the lens sits where its key sits) */
    auto top = face.withHeight(face.getHeight() * 0.88f);   /* (the key's top: buttonBody draws its front wall below) */
    auto lens = top.reduced(top.getWidth() * 0.07f, top.getHeight() * 0.15f);   /* (the lens fills the top, a thin black rim round it) */
    const float rr = jmin(2.0f, lens.getHeight() * 0.3f);
    g.setColour(Colours::black.withAlpha(0.55f));               /* (its seat in the cap) */
    g.fillRoundedRectangle(lens.expanded(1.0f), rr + 1.0f);
    if (on) {
        g.setGradientFill(ColourGradient(Colour(0xff00d8ff).withAlpha(0.22f), lens.getCentreX(), lens.getCentreY(), Colours::transparentBlack,
                                         lens.getRight() + lens.getWidth() * 0.15f, lens.getCentreY(), true));
        g.fillRoundedRectangle(face.reduced(1.0f), 2.0f);
        ColourGradient lit(Colour(0xffe6feff), lens.getCentreX(), lens.getCentreY(), Colour(0xff0a8fb8), lens.getRight(), lens.getBottom(), true);
        lit.addColour(0.35, Colour(0xff5ae8ff));
        lit.addColour(0.7, Colour(0xff14c8f0));
        g.setGradientFill(lit);
        g.fillRoundedRectangle(lens, rr);
    } else {
        ColourGradient dk(Colour(0xff2c3236), lens.getCentreX(), lens.getY(), Colour(0xff0c0e10), lens.getCentreX(), lens.getBottom(), false);   /* (off: smoked glass, a shade lighter than the cap) */
        g.setGradientFill(dk);
        g.fillRoundedRectangle(lens, rr);
    }
    g.setColour(Colours::white.withAlpha(on ? 0.30f : 0.10f));   /* (the lens's glossy top edge) */
    g.drawLine(lens.getX() + rr, lens.getY() + 0.8f, lens.getRight() - rr, lens.getY() + 0.8f, 0.8f);
    if (down) {
        g.setColour(Colours::black.withAlpha(0.18f));
        g.fillRoundedRectangle(face, 1.8f);
    } else if (over) {
        g.setColour(Colours::white.withAlpha(0.04f));
        g.fillRoundedRectangle(face, 1.8f);
    }
}

void drawWoodCheek(juce::Graphics &g, juce::Rectangle<float> r, bool right, int seed)
{
    using namespace juce;
    const float sc = jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int w = jmax(1, (int)std::ceil(r.getWidth() * sc)), h = jmax(1, (int)std::ceil(r.getHeight() * sc));
    Image img = swtd::picture(Image::RGB, w, h, false);
    auto hsh = [seed](int a, int b) { uint32 x = (uint32)a * 374761393u + (uint32)b * 668265263u + (uint32)seed * 2246822519u;
                                       x = (x ^ (x >> 13)) * 1274126177u; return (float)((x ^ (x >> 16)) & 0xffff) / 65535.0f; };
    auto vn = [&](float x, float y) {    /* value noise, smooth */
        int xi = (int)std::floor(x), yi = (int)std::floor(y);
        float fx = x - (float)xi, fy = y - (float)yi;
        fx = fx * fx * (3.0f - 2.0f * fx); fy = fy * fy * (3.0f - 2.0f * fy);
        float a = hsh(xi, yi), b = hsh(xi + 1, yi), c = hsh(xi, yi + 1), d = hsh(xi + 1, yi + 1);
        return (a + (b - a) * fx) * (1.0f - fy) + (c + (d - c) * fx) * fy;
    };
    auto to8 = [](float c) { return (uint8)jlimit(0, 255, (int)(255.0f * std::pow(jlimit(0.0f, 1.0f, c), 1.0f / 2.2f) + 0.5f)); };
    {
        Image::BitmapData bd(img, Image::BitmapData::writeOnly);
        for (int y = 0; y < h; y++) {
            const float v = (float)y / sc;
            for (int x = 0; x < w; x++) {
                const float u = (float)x / sc, e = right ? u / r.getWidth() : 1.0f - u / r.getWidth();
                /* the grain: long lines down the cheek, swept into the walnut's arches and flames by a slow warp */
                float warp = 30.0f * (vn(v * 0.0032f, 3.1f) - 0.5f) + 9.0f * (vn(v * 0.012f, u * 0.03f + 7.0f) - 0.5f)
                             + 1.2f * (vn(v * 0.08f, u * 0.1f) - 0.5f);
                float gq = (u + warp) / (3.2f + 3.0f * vn(u * 0.05f + 2.0f, v * 0.004f)) + 0.35f * std::sin(v * 0.009f + (float)seed);
                float t = gq - std::floor(gq);
                float late = std::exp(-std::pow((t - 0.78f) / 0.12f, 2.0f));             /* (the dark late wood of each ring) */
                float figure = vn(u * 0.06f + 11.0f, v * 0.012f);                          /* (the figure: lighter and darker drifts) */
                float fibre = (vn((u + warp) * 2.5f, v * 0.05f) - 0.5f) * 0.16f;
                float pq = hsh((int)((u + warp) * 3.4f), (int)(v * 0.16f));
                float pore = pq > 0.88f ? 0.55f + 0.25f * (pq - 0.88f) / 0.12f : 1.0f;   /* (open pores: many short dark dashes, as on the photos' walnut) */
                float swirl = vn(u * 0.035f + 4.0f, v * 0.0065f);
                float k = (0.74f + 0.46f * figure) * (1.0f - 0.24f * late) * (1.0f - 0.25f * std::max(0.0f, swirl - 0.55f) * 2.2f) * (1.0f + fibre * 1.4f) * pore;
                float rr = 0.110f * k, gg = 0.058f * k, bb = 0.036f * k;   /* (the photos' walnut: a muted red-brown, not orange) */
                /* oiled satin: a soft sheen down the middle; the inner edge rounded over, catching the lamp, then its shadow */
                float sheen = 0.018f * std::exp(-std::pow((e - 0.55f) / 0.22f, 2.0f)) * (0.6f + 0.4f * vn(v * 0.01f, 5.0f));
                float edge = e < 0.10f ? 0.55f + 4.5f * e : 1.0f;
                float lip = std::exp(-std::pow((e - 0.11f) / 0.025f, 2.0f)) * 0.03f;
                float outer = e > 0.92f ? 1.0f - (e - 0.92f) * 4.0f : 1.0f;
                float fall = 0.9f + 0.1f * (1.0f - v / r.getHeight());
                rr = (rr * edge * outer + sheen + lip) * fall;
                gg = (gg * edge * outer + sheen * 0.8f + lip * 0.85f) * fall;
                bb = (bb * edge * outer + sheen * 0.6f + lip * 0.7f) * fall;
                bd.setPixelColour(x, y, Colour(to8(rr), to8(gg), to8(bb)));
            }
        }
    }
    g.drawImage(img, r, RectanglePlacement::stretchToFit);
}

void drawLed(juce::Graphics &g, juce::Point<float> c, float r, float level)   /* a small square red LED */
{
    using namespace juce;
    level = jlimit(0.0f, 1.0f, level);
    auto body = Rectangle<float>(r * 2.6f, r * 1.9f).withCentre(c);
    if (level > 0.02f) {
        g.setGradientFill(ColourGradient(Colour(0xff10d8ff).withAlpha(0.6f * level), c.x, c.y, Colours::transparentBlack, c.x + r * 3.4f, c.y, true));
        g.fillEllipse(Rectangle<float>(r * 7.0f, r * 6.0f).withCentre(c));
    }
    g.setColour(Colours::black.withAlpha(0.85f));
    g.fillRoundedRectangle(body.expanded(1.0f), 1.5f);
    g.setGradientFill(ColourGradient(Colour(0xff0f3c46).interpolatedWith(Colour(0xffd0fcff), level), c.x, c.y,
                                     Colour(0xff08262d).interpolatedWith(Colour(0xff12c8f0), level), body.getRight(), body.getBottom(), true));
    g.fillRoundedRectangle(body, 1.2f);
    g.setColour(Colours::white.withAlpha(0.10f + 0.2f * level));
    g.fillRect(body.reduced(body.getWidth() * 0.2f, 0.0f).withHeight(body.getHeight() * 0.3f).translated(0.0f, 0.6f));
}

void drawStepKey(juce::Graphics &g, juce::Rectangle<float> r, juce::Colour base, bool led, bool hasLed, bool down, bool over)
{
    using namespace juce;
    r = r.withSizeKeepingCentre(jmin(r.getWidth(), 37.0f), r.getHeight());      /* (the classic's: room between the keys) */
    const float sc = jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    g.setColour(Colour(0xff050505).withAlpha(0.75f));                            /* the slot: a thin dark gap round the key */
    g.fillRoundedRectangle(r.expanded(0.9f, 0.9f).translated(0.0f, 0.4f), 1.6f);
    /* each key a moulded part of its own: sitting a hair aside or askew in its slot, its plastic a shade off */
    Random jr((int)(r.getX() * 13.0f) * 7919 + (int)(r.getY() * 7.0f) + 11);
    const float jx = (jr.nextFloat() - 0.5f) * 1.8f, jy = (jr.nextFloat() - 0.5f) * 1.2f, jang = (jr.nextFloat() - 0.5f) * 0.045f;
    const float grime = jr.nextFloat() * jr.nextFloat(), yel = jr.nextFloat() < 0.3f ? 0.04f * jr.nextFloat() : 0.0f;
    base = base.withMultipliedBrightness(0.96f + 0.08f * jr.nextFloat());
    if (yel > 0.0f) base = base.interpolatedWith(Colour(0xffb8ad8c), yel * 4.0f);   /* (a few a touch yellowed) */
    Graphics::ScopedSaveState jss(g);
    g.addTransform(AffineTransform::rotation(jang, r.getCentreX(), r.getCentreY()).translated(jx, jy));
    auto k = r.translated(0.0f, down ? 0.9f : 0.0f);
    if (down) base = base.darker(0.08f);
    const float w = k.getWidth(), h = k.getHeight(), x0 = k.getX(), y0 = k.getY();
    auto shade = [&](float f) { return base.withMultipliedBrightness(f); };
    const float backB = y0 + h * 0.44f, stepB = backB + h * 0.035f;             /* (the back block, its step's face) */
    const float lx0 = x0 + w * 0.17f, lx1 = x0 + w * 0.83f, ly1 = y0 + h * 0.80f;   /* (the landing) */
    /* the front: its slopes as four trapezoids round the landing */
    auto quad = [&](Point<float> a, Point<float> b, Point<float> c, Point<float> d, Colour col) {
        Path p; p.startNewSubPath(a); p.lineTo(b); p.lineTo(c); p.lineTo(d); p.closeSubPath();
        g.setColour(col); g.fillPath(p);
    };
    juce::ignoreUnused(shade, quad, grime, stepB);
    sfart::stepKeyBody(g, k, base, down, (int)(x0 * 3.0f + y0));   /* (the key itself: rendered, lit per pixel) */
    if (over && !down) {
        g.setColour(Colours::white.withAlpha(0.04f));
        g.fillRoundedRectangle(k, 1.2f);
    }
    if (hasLed) {                        /* the LED: a red dome in its hole in the back block */
        auto c = Point<float>(k.getCentreX(), y0 + (backB - y0) * 0.52f);
        float lr = jmin(w * 0.10f, (backB - y0) * 0.30f, 4.0f);
        if (led) {
            g.setGradientFill(ColourGradient(Colour(0xff10d8ff).withAlpha(0.55f), c.x, c.y, Colours::transparentBlack, c.x + lr * 4.2f, c.y, true));
            g.fillEllipse(Rectangle<float>(lr * 8.4f, lr * 8.4f).withCentre(c));
        }
        g.setColour(Colours::black.withAlpha(0.65f));
        g.fillEllipse(Rectangle<float>(lr * 2.7f, lr * 2.5f).withCentre(c.translated(0.0f, -0.2f)));
        g.setGradientFill(ColourGradient(led ? Colour(0xffd8fdff) : Colour(0xff1c6a78), c.x - lr * 0.4f, c.y - lr * 0.45f,
                                         led ? Colour(0xff10c4ee) : Colour(0xff06242b), c.x + lr * 0.9f, c.y + lr, true));   /* (cyan, like the digits) */
        g.fillEllipse(Rectangle<float>(lr * 2.1f, lr * 2.1f).withCentre(c));
        g.setColour(Colours::white.withAlpha(led ? 0.75f : 0.45f));                    /* (the dome's glints) */
        g.fillEllipse(Rectangle<float>(lr * 0.65f, lr * 0.5f).withCentre(c.translated(-lr * 0.38f, -lr * 0.42f)));
        g.setColour(Colours::white.withAlpha(0.18f));
        g.fillEllipse(Rectangle<float>(lr * 0.5f, lr * 0.35f).withCentre(c.translated(lr * 0.35f, lr * 0.45f)));
    }
}

void drawSegWindow(juce::Graphics &g, juce::Rectangle<float> r)
{
    using namespace juce;
    g.setColour(Colour(0xff0a0a0b));
    g.fillRoundedRectangle(r.expanded(3.0f), 3.0f);
    g.setColour(Colours::white.withAlpha(0.10f));
    g.drawRoundedRectangle(r.expanded(3.0f), 3.0f, 1.0f);
    g.setGradientFill(ColourGradient(Colour(0xff06191d), r.getX(), r.getY(), Colour(0xff030b0d), r.getX(), r.getBottom(), false));
    g.fillRect(r);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.06f), r.getX(), r.getY(), Colours::transparentWhite, r.getX(),
                                     r.getY() + r.getHeight() * 0.45f, false));
    g.fillRect(r.withHeight(r.getHeight() * 0.45f));
}

void drawSegGlass(juce::Graphics &g, juce::Rectangle<float> r)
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

float textWidth(const juce::Font &f, const juce::String &t)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText(f, t, 0.0f, 0.0f);
    return ga.getBoundingBox(0, -1, true).getWidth();
}

void drawSection(juce::Graphics &g, juce::Rectangle<int> sr, const juce::String &title)
{
    using namespace juce;
    auto r = sr.toFloat().reduced(0.5f);
    auto f = font(Face::title, 11.5f * PRINT).withExtraKerningFactor(0.06f);
    float tw = textWidth(f, title), cx = r.getCentreX(), gl = cx - tw * 0.5f - 6.0f, gr = cx + tw * 0.5f + 6.0f, rad = 6.0f;
    Path p;
    p.startNewSubPath(gr, r.getY());
    p.lineTo(r.getRight() - rad, r.getY());
    p.quadraticTo(r.getRight(), r.getY(), r.getRight(), r.getY() + rad);
    p.lineTo(r.getRight(), r.getBottom() - rad);
    p.quadraticTo(r.getRight(), r.getBottom(), r.getRight() - rad, r.getBottom());
    p.lineTo(r.getX() + rad, r.getBottom());
    p.quadraticTo(r.getX(), r.getBottom(), r.getX(), r.getBottom() - rad);
    p.lineTo(r.getX(), r.getY() + rad);
    p.quadraticTo(r.getX(), r.getY(), r.getX() + rad, r.getY());
    p.lineTo(gl, r.getY());
    g.setColour(col::frame);             /* (white frames, the names white) */
    g.strokePath(p, PathStrokeType(1.6f));
    g.setColour(col::legend);
    g.setFont(f);
    g.drawText(title, Rectangle<float>(gl, r.getY() - 10.0f, gr - gl, 20.0f), Justification::centred, false);
}

void drawPanelFace(juce::Graphics &g, juce::Rectangle<float> r, int dots, int seed)
{
    using namespace juce;
    g.setGradientFill(ColourGradient(col::panelTop, 0.0f, r.getY(), col::panelBottom, 0.0f, r.getBottom(), false));
    g.fillRect(r);
    /* the powder coat, the lamp mirrored in it pixel by pixel */
    sfcoat::coatSheet(g, r, jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor()), Colour(0xff2e2f32), false);
    Random rnd(seed);                    /* a matte finish */
    for (int i = 0; i < dots; i++) {
        float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
        g.setColour((rnd.nextBool() ? Colours::white : Colours::black).withAlpha(0.025f + 0.03f * rnd.nextFloat()));
        g.fillRect(x, y, 1.0f, 1.0f);
    }
}

void drawTag(juce::Graphics &g, juce::Rectangle<float> r)
{
    const juce::Image &tag = get().tag;
    if (tag.isNull())
        return;
    auto fit = juce::RectanglePlacement(juce::RectanglePlacement::centred).appliedTo(tag.getBounds().toFloat(), r);
    g.setColour(col::legend);
    g.drawImage(tag, fit, juce::RectanglePlacement::stretchToFit, true);
}

void drawLegend(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, float size, juce::Justification j)
{
    g.setColour(col::legend);
    g.setFont(font(Face::title, size * PRINT).withExtraKerningFactor(0.01f));
    g.drawFittedText(t, r.reduced(1.0f, 0.0f).toNearestInt(), j, 2, 0.75f);
}

/* the light under a knob: cyan, let out between its foot and the panel. Drawn over the finished knob, so what the knob
 * hides (its foot, its cap leaning away from the view) is left out. r: the cap's square (Render.h) */
void drawFootLight(juce::Graphics &g, juce::Rectangle<float> r, bool lit)
{
    using namespace juce;
    if (!lit)
        return;
    const float d = jmin(r.getWidth(), r.getHeight()), R = d * 0.5f * 0.84f;
    const auto c = r.getCentre(), top = c.translated(0.0f, -R * 1.6f * 0.36f);
    Graphics::ScopedSaveState ss(g);
    /* (not over the knob: its foot, the cap above it, the body between) */
    auto without = [&](const std::function<void(Path &)> &shape) {
        Path p;
        p.setUsingNonZeroWinding(false);
        p.addRectangle(Rectangle<float>(R * 6.0f, R * 6.0f).withCentre(c));
        shape(p);
        g.reduceClipRegion(p);
    };
    without([&](Path &p) { p.addEllipse(Rectangle<float>(R * 2.0f, R * 2.0f).withCentre(c)); });
    without([&](Path &p) { p.addEllipse(Rectangle<float>(R * 1.60f, R * 1.60f).withCentre(top)); });
    without([&](Path &p) { p.addRectangle(Rectangle<float>::leftTopRightBottom(c.x - R * 0.80f, top.y, c.x + R * 0.80f, c.y)); });
    ColourGradient gl(col::glow.withAlpha(0.62f), c.x, c.y, col::glow.withAlpha(0.0f), c.x + R * 1.66f, c.y, true);
    gl.addColour(0.60, col::glow.withAlpha(0.62f));
    gl.addColour(0.68, col::glow.withAlpha(0.30f));
    gl.addColour(0.80, col::glow.withAlpha(0.10f));
    g.setGradientFill(gl);
    g.fillEllipse(Rectangle<float>(R * 3.32f, R * 3.32f).withCentre(c));
    g.setColour(Colour(0xffb4f6ff).withAlpha(0.85f));   /* (the slit itself) */
    g.drawEllipse(Rectangle<float>(R * 2.05f, R * 2.05f).withCentre(c), jmax(0.8f, R * 0.055f));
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

void drawErrorKey(juce::Graphics &g, juce::Point<float> c, float size, float level, bool down, bool over)
{
    using namespace juce;
    const float w = ERR_W * size, h = ERR_H * size;
    const auto k = Rectangle<float>(w, h).withCentre(c), pic = Rectangle<float>((ERR_W + 40.0f) * size, (ERR_H + 40.0f) * size).withCentre(c);
    if (level > 0.0f)
        for (int i = 10; i >= 1; i--) {
            const float e = 2.0f + (float)i * 1.2f;
            g.setColour(col::glow.withAlpha((0.013f + 0.0014f * (float)(10 - i)) * level));
            g.fillRoundedRectangle(k.expanded(e), 3.0f + e);
        }
    if (level < 1.0f)
        drawPart(g, "err0", pic);
    if (level > 0.0f)
        drawPart(g, "err1", pic, level);
    if (down || over) {
        g.setColour(down ? Colours::black.withAlpha(0.22f) : Colours::white.withAlpha(0.045f));
        g.fillRoundedRectangle(k, 3.0f);
    }
}
} // namespace sfui
