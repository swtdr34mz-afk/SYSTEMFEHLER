/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
#include "PluginEditor.h"
#include <complex>
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include "WindowSize.h"
#include "ui/Render.h"
#include "../common/SwtdPicture.h"

using namespace sfui;
using namespace sf;
using Panel = SystemfehlerPanel;

namespace
{
/* PROBLEM 6's format and grid: four rows of framed sections, the strip of keys under them, walnut at both ends */
constexpr float X0 = 56.0f, X1 = 1504.0f, CHEEK = 40.0f;
constexpr float ROWY[4] = {22.0f, 148.0f, 274.0f, 400.0f}, ROWH = 120.0f, STRIP = 567.0f;
constexpr float KD = 57.0f, KB = 78.0f;          /* a knob's square with its scale; CUTOFF's */
constexpr float BTN_W = 36.0f, BTN_H = 19.0f, SMALL_W = 34.0f, SMALL_H = 17.0f;
constexpr double SHOW_FOR = 1.6;                 /* a touched control's value on the display: seconds */
constexpr float SWEEP = 0.8f;                    /* a knob turns this far each way, in half turns */
constexpr float HELPX = 87.5f, HELPY = 24.0f, HELPD = 29.0f;   /* "?" and Ko-fi: over MASTER VOL, the pair's middle */

bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu())
        return false;
    if (p)
        swtd::MidiLearn::showMenuFor(c, p);       /* MIDI Learn / Forget MIDI, then the host's menu */
    return true;
}
int intOf(juce::RangedAudioParameter *p) { return p ? (int)std::lround(p->convertFrom0to1(p->getValue())) : 0; }
void setInt(juce::RangedAudioParameter *p, int v)
{
    if (p && intOf(p) != v)
        p->setValueNotifyingHost(p->convertTo0to1((float)v));
}
using Target = std::function<juce::RangedAudioParameter *()>;
using Lit = std::function<bool()>;
constexpr float CURVE0 = 27.5f;                  /* the filter's screen: the open filter's level, dB */
} // namespace

/* --------------------------------------------------------------- what turns and what slides --- */
/* the shared way of moving a value: a drag, the wheel, a double-click; SHIFT is fine */
class Mover : public juce::Component, public Panel::Live
{
public:
    Mover(Panel &p, Target t, juce::String lbl) : panel(p), target(std::move(t)), label(std::move(lbl)) {}
    Lit useful;
    juce::Point<float> at;                       /* (the middle of its place on the panel) */
    int seed = 1;
    void poll() override
    {
        auto *p = target();
        const float pos = p ? p->getValue() : 0.0f;
        const bool l = !useful || useful();
        if (pos != shownPos || l != lit) {
            shownPos = pos;
            lit = l;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        rightClick = hostMenu(*this, e, target());
        if (rightClick)
            return;
        startY = e.position.y;
        if (auto *p = target()) {
            startV = p->getValue();
            swtd::gestureBegin(p);
            held = p;
            panel.touch(label, p);
        }
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (rightClick || e.mods.isPopupMenu())
            return;
        auto *p = dynamic_cast<juce::AudioParameterInt *>(target());
        if (!p || p != held)
            return;
        const float dy = startY - e.position.y;
        const bool fine = e.mods.isShiftDown();
        const int lo = p->getRange().getStart(), hi = p->getRange().getEnd(), range = hi - lo;
        if (range <= 60) {                       /* a few values: a step every so many pixels */
            const float px = juce::jlimit(3.0f, 18.0f, 200.0f / (float)juce::jmax(1, range)) * (fine ? 3.0f : 1.0f);
            const int v0 = (int)std::lround(p->convertFrom0to1(startV));
            const int raw = v0 + (int)std::lround(dy / px);
            if (raw > hi || raw < lo)            /* past an end: the way back starts right there */
                startY = e.position.y + (float)((raw > hi ? hi : lo) - v0) * px;
            setInt(p, juce::jlimit(lo, hi, raw));
        } else {                                 /* many: the travel in `way` pixels (fine: four times that) */
            const float span = fine ? way * 4.0f : way, v = startV + dy / span;
            if (v > 1.0f || v < 0.0f)
                startY = e.position.y + ((v > 1.0f ? 1.0f : 0.0f) - startV) * span;
            setInt(p, (int)std::lround(p->convertFrom0to1(juce::jlimit(0.0f, 1.0f, v))));
        }
        panel.touch(label, p);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (rightClick) {
            rightClick = false;
            return;
        }
        swtd::gestureEnd(held);                  /* (always, and the one that was opened) */
        held = nullptr;
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        auto *p = dynamic_cast<juce::AudioParameterInt *>(target());
        if (!p)
            return;
        int d = swtd::wheelSteps(this, w);
        const int lo = p->getRange().getStart(), hi = p->getRange().getEnd();
        if (hi - lo > 200 && !juce::ModifierKeys::currentModifiers.isShiftDown())
            d *= 8;                              /* (1024 steps: a notch is eight, with SHIFT one) */
        const int v = juce::jlimit(lo, hi, p->get() + d);
        if (d == 0 || v == p->get())
            return;
        swtd::gestureTouch(this, p);
        setInt(p, v);
        panel.touch(label, p);
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        if (auto *p = target()) {
            swtd::gestureBegin(p);
            p->setValueNotifyingHost(p->getDefaultValue());
            swtd::gestureEnd(p);
            panel.touch(label, p);
        }
    }
    swtd::Found tip()
    {
        swtd::Found f;
        f.param = target();
        f.label = label;
        return f;
    }

protected:
    Panel &panel;
    Target target;
    juce::RangedAudioParameter *held = nullptr;
    juce::String label;
    float shownPos = -1.0f, startY = 0.0f, startV = 0.0f, way = 220.0f;
    bool rightClick = false, lit = true;
    juce::Point<float> middle() const { return at - getPosition().toFloat(); }
};

class Knob : public Mover
{
public:
    using Mover::Mover;
    float size = KD;                             /* its square: the scale round it, the cap 68 % of it */
    bool bipolar = false, played = false;
    juce::Rectangle<float> dial() const { return juce::Rectangle<float>(size, size).withCentre(middle()); }
    juce::Rectangle<float> cap() const { return juce::Rectangle<float>(size * 0.68f, size * 0.68f).withCentre(middle()); }
    void paint(juce::Graphics &g) override       /* (its scale and body are in the panel's picture) */
    {
        drawFootLight(g, cap(), lit);
        sfart::knobPointer(g, cap(), juce::jlimit(0.0f, 1.0f, shownPos), SWEEP, sfart::BLACK, seed);
    }
    bool hitTest(int x, int y) override { return middle().translated(0.0f, -size * 0.06f).getDistanceFrom({(float)x, (float)y}) <= size * 0.38f; }
};

/* ------------------------------------------------------------------- a list, a lamp to each --- */
class LedList : public juce::Component, public Panel::Live
{
public:
    LedList(Panel &p, Target t, juce::String lbl, juce::StringArray n) : names(std::move(n)), panel(p), target(std::move(t)), label(std::move(lbl)) {}
    Lit useful;
    juce::StringArray names;
    float rowH = 13.0f;
    juce::Rectangle<float> item(int i) const
    {
        auto r = getLocalBounds().toFloat();
        return {r.getX(), r.getY() + (r.getHeight() - rowH * (float)names.size()) * 0.5f + rowH * (float)i, r.getWidth(), rowH};
    }
    void paint(juce::Graphics &g) override
    {
        for (int i = 0; i < names.size(); i++) {
            const auto r = item(i);
            sfui::drawLed(g, {r.getX() + 4.5f, r.getCentreY()}, 3.0f, lit && i == n ? 1.0f : 0.0f);
            g.setColour(col::legend);
            g.setFont(font(Face::label, juce::jmin(13.6f, rowH * 0.98f)));
            g.drawText(names[i], r.withTrimmedLeft(12.0f), juce::Justification::centredLeft, false);
        }
    }
    void poll() override
    {
        const int k = lowest() < 0 ? 0 : intOf(target()) - lowest();
        const bool l = !useful || useful();
        if (k != n || l != lit) {
            n = k;
            lit = l;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        auto *p = target();
        if (hostMenu(*this, e, p) || !p)
            return;
        for (int i = 0; i < names.size(); i++)
            if (item(i).contains(e.position)) {
                swtd::gestureBegin(p);
                setInt(p, lowest() + i);
                swtd::gestureEnd(p);
                panel.touch(label, p);
                poll();
                return;
            }
    }
    swtd::Found tip()
    {
        swtd::Found f;
        f.param = target();
        f.label = label;
        return f;
    }

private:
    int lowest() const
    {
        auto *p = dynamic_cast<juce::AudioParameterInt *>(target());
        return p ? p->getRange().getStart() : -1;
    }
    Panel &panel;
    Target target;
    juce::String label;
    int n = 0;
    bool lit = true;
};

/* ------------------------------------------------------------------------------ a button --- */
class Btn : public juce::Component, public Panel::Live
{
public:
    enum Kind { PLAIN, SMALL, KEY, DARKKEY, REDKEY, CRACKED };
    Btn(Kind k, std::function<void()> press, std::function<float()> on, juce::String lbl) : kind(k), onPress(std::move(press)), level(std::move(on)), label(std::move(lbl)) { setRepaintsOnMouseActivity(true); }
    const Kind kind;
    Target param;
    juce::Point<float> at;
    int arrow = 0;                               /* -1, 1: an arrow on its lens */
    static juce::Rectangle<float> sizeOf(Kind k) { return k == PLAIN ? juce::Rectangle<float>(BTN_W, BTN_H) : k == SMALL ? juce::Rectangle<float>(SMALL_W, SMALL_H) : k == CRACKED ? juce::Rectangle<float>(ERR_W * 0.74f, ERR_H * 0.74f) : juce::Rectangle<float>(37.0f, 60.0f); }
    juce::Rectangle<float> face() const { return sizeOf(kind).withCentre(at - getPosition().toFloat()); }
    bool rendered() const { return kind == PLAIN || kind == SMALL; }   /* (its body is in the panel's picture) */
    void paint(juce::Graphics &g) override
    {
        const auto r = face();
        const bool over = isMouseOver();
        if (kind == CRACKED) {
            drawErrorKey(g, r.getCentre(), 0.74f, lv, down, over);
            return;
        }
        if (!rendered()) {
            drawStepKey(g, r, juce::Colour(kind == REDKEY ? 0xffc8281a : kind == DARKKEY ? 0xff1f2023 : 0xff7c7e81), lv > 0.5f, true, down, over);
            return;
        }
        drawButtonLight(g, r, lv > 0.5f, down, over, getPosition().toFloat());
        if (arrow != 0) {
            const float cx = r.getCentreX(), cy = r.getCentreY() - 1.0f + (down ? 0.5f : 0.0f), w = 3.4f * (float)arrow, h = 3.8f;
            juce::Path tri;
            tri.addTriangle(cx - w, cy - h, cx - w, cy + h, cx + w, cy);
            g.setColour(col::legend.withAlpha(0.9f));
            g.fillPath(tri);
        }
    }
    bool hitTest(int x, int y) override { return face().contains((float)x, (float)y); }
    void poll() override
    {
        const float l = level ? std::round(juce::jlimit(0.0f, 1.0f, level()) * 16.0f) / 16.0f : 0.0f;
        if (l != lv) {
            lv = l;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, param ? param() : nullptr))
            return;
        down = true;
        repaint();
        if (onPress)
            onPress();
        poll();
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (down) {
            down = false;
            repaint();
        }
    }
    swtd::Found tip()
    {
        swtd::Found f;
        f.param = param ? param() : nullptr;
        f.label = label;
        return f;
    }

private:
    std::function<void()> onPress;
    std::function<float()> level;
    juce::String label;
    float lv = 0.0f;
    bool down = false;
};

class Led : public juce::Component, public Panel::Live
{
public:
    explicit Led(std::function<float()> l, float r = 2.6f) : level(std::move(l)), size(r) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &g) override { sfui::drawLed(g, getLocalBounds().toFloat().getCentre(), size, lv); }
    void poll() override
    {
        const float l = std::round(juce::jlimit(0.0f, 1.0f, level()) * 12.0f) / 12.0f;
        if (l != lv) {
            lv = l;
            repaint();
        }
    }

private:
    std::function<float()> level;
    float size, lv = 0.0f;
};

/* ----------------------------------------------- the display: the patch and its wave, or an edit page --- */
class Oled : public juce::Component, public Panel::Live
{
public:
    explicit Oled(Panel &p) : panel(p) {}
    void paint(juce::Graphics &g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour(col::oledBg);
        g.fillRect(r);
        g.setGradientFill(juce::ColourGradient(col::oled.withAlpha(0.075f), r.getCentreX(), r.getCentreY(), col::oled.withAlpha(0.0f), r.getRight(), r.getCentreY(), true));
        g.fillRect(r);
        if (slip <= 0.0f || panel.page() != Panel::PG_PLAY) {
            content(g, r);
            return;
        }
        /* ERROR at work: the lines lose their hold for a moment */
        juce::Random rn(slipSeed);
        float y = 0.0f;
        while (y < r.getHeight()) {
            const float h = 3.0f + 14.0f * rn.nextFloat(), dx = rn.nextFloat() < 0.55f ? 0.0f : (rn.nextFloat() - 0.5f) * 34.0f * slip;
            juce::Graphics::ScopedSaveState ss(g);
            g.reduceClipRegion(juce::Rectangle<float>(0.0f, y, r.getWidth(), h).toNearestInt());
            g.addTransform(juce::AffineTransform::translation(dx, 0.0f));
            content(g, r);
            if (dx != 0.0f && rn.nextFloat() < 0.4f) {
                g.setColour(col::oled.withAlpha(0.10f + 0.12f * slip));
                g.fillRect(rn.nextFloat() * r.getWidth() * 0.7f, y, 40.0f + 120.0f * rn.nextFloat(), juce::jmin(h, 3.0f));
            }
            y += h;
        }
    }
    void content(juce::Graphics &g, juce::Rectangle<float> r)
    {
        using namespace juce;
        auto in = r.reduced(10.0f, 5.0f);
        const bool play = panel.page() == Panel::PG_PLAY;
        if (!play && line2.isEmpty()) {          /* (an edit page: its cells; a short one leaves room for the wave) */
            if (panel.page() == Panel::PG_PATCH)
                drawWave(g, r.reduced(10.0f, 0.0f).withTop(r.getCentreY() + 3.0f).withTrimmedBottom(5.0f), wave);
            return;
        }
        auto top = in.removeFromTop(23.0f);
        text(g, num, top.removeFromLeft(42.0f), 21.0f, Justification::centredLeft, 1.0f);
        text(g, name, top, 21.0f, Justification::centredLeft, 1.0f);
        text(g, line2, in.removeFromTop(17.0f), play ? 14.0f : 16.0f, Justification::centredLeft, play && !told ? 0.72f : 1.0f);
        /* the wave: one or more turns of the sound, standing still on its rising edge */
        drawWave(g, in.reduced(0.0f, 1.0f), wave);
        /* the cells are children: the glass goes over them in paintOverChildren */
    }
    void paintOverChildren(juce::Graphics &g) override { drawSegGlass(g, getLocalBounds().toFloat()); }
    static void drawWave(juce::Graphics &g, juce::Rectangle<float> w, const std::vector<float> &y, bool ground = false)
    {
        using namespace juce;
        if (!ground) {
            g.setColour(col::oled.withAlpha(0.14f));
            g.drawHorizontalLine((int)w.getCentreY(), w.getX(), w.getRight());
        }
        if (y.size() < 2)
            return;
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(w.expanded(3.0f, 1.0f).toNearestInt());   /* (a curve falls out of its window) */
        Path p;
        for (size_t i = 0; i < y.size(); i++) {
            const Point<float> q(w.getX() + w.getWidth() * (float)i / (float)(y.size() - 1), w.getCentreY() - y[i] * w.getHeight() * 0.48f);
            i ? p.lineTo(q) : p.startNewSubPath(q);
        }
        if (ground) {                            /* (a curve: a little light under it) */
            Path f(p);
            f.lineTo(w.getRight(), w.getBottom());
            f.lineTo(w.getX(), w.getBottom());
            f.closeSubPath();
            g.setGradientFill(ColourGradient(col::oled.withAlpha(0.22f), 0.0f, w.getY(), col::oled.withAlpha(0.02f), 0.0f, w.getBottom(), false));
            g.fillPath(f);
        }
        g.setColour(col::oled.withAlpha(0.18f));
        g.strokePath(p, PathStrokeType(3.6f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour(col::oled);
        g.strokePath(p, PathStrokeType(1.3f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    static void text(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, float h, juce::Justification j, float a)
    {
        g.setFont(font(Face::mono, h));
        g.setColour(col::oled.withAlpha(0.13f * a));
        g.drawText(t, r.translated(0.0f, 0.8f), j, true);
        g.setColour(col::oled.withAlpha(a));
        g.drawText(t, r, j, true);
    }
    void poll() override
    {
        const int part = panel.proc.editPart(), pg = panel.page();
        const juce::String s = panel.shown();
        told = s.isNotEmpty();
        juce::String n = panel.proc.programName(part) + (panel.proc.edited(part) ? " *" : ""), l2 = s;
        if (s.isEmpty() && pg == Panel::PG_PLAY) {
            if (panel.proc.gvalue(G_DUAL)) {
                l2 = part ? "LOWER" : "UPPER";
                if (panel.proc.gvalue(G_TYPE) == PT_SPLIT) {
                    char t[8];
                    valueText(GLOBALS[G_SPLIT], panel.proc.gvalue(G_SPLIT), t, sizeof t);
                    l2 << ", split " << t;
                } else
                    l2 << ", layer";
                l2 << (part ? ", upper: " : ", lower: ") << panel.proc.programName(1 - part);
            } else {
                static const char *const M[3] = {"system", "achter", "sechser"}, *const K[3] = {"poly", "mono", "unison"};
                l2 << M[panel.proc.value(part, P_MODEL)] << ", " << (panel.proc.gvalue(G_VOICES) ? "16 voices" : "8 voices") << ", " << K[panel.proc.value(part, P_VMODE)];
            }
        }
        const juce::String nr = juce::String(panel.proc.getCurrentProgram() + 1).paddedLeft('0', 3);
        bool ch = n != name || l2 != line2 || nr != num || pg != page;
        name = n;
        line2 = l2;
        num = nr;
        page = pg;
        if (pg == Panel::PG_PLAY || pg == Panel::PG_PATCH) {
            const bool on = panel.proc.meter.load() > 0.003f;
            if (on)
                grab();
            else if (!still) {
                wave.assign(200, 0.0f);
                still = true;
                ch = true;
            }
            ch = ch || on;
            const float f = panel.fault() > 0.35f ? panel.fault() : 0.0f;
            if (f != slip) {
                slip = f;
                ch = true;
            }
            if (slip > 0.0f)
                slipSeed = (int)(panel.now() * 14.0);
        }
        if (ch)
            repaint();
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (panel.page() == Panel::PG_PLAY && !e.mods.isPopupMenu())
            panel.programMenu(getScreenBounds());
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (panel.page() == Panel::PG_PLAY)
            if (int d = swtd::wheelSteps(this, w))
                panel.stepProgram(d > 0 ? -1 : 1);
    }

private:
    void grab()
    {
        still = false;
        float b[NSCOPE], pk = 0.02f;
        const int w0 = panel.proc.scopeW.load();
        for (int i = 0; i < NSCOPE; i++) {
            b[i] = panel.proc.scope[(size_t)((w0 + i) % NSCOPE)].load(std::memory_order_relaxed);
            pk = juce::jmax(pk, std::fabs(b[i]));
        }
        int at = 0;                              /* the trigger: up through nought, after the deepest point */
        float lo = 0.0f;
        int lowest = 0;
        for (int i = 0; i < NSCOPE / 2 - 8; i++)
            if (b[i] < lo) {
                lo = b[i];
                lowest = i;
            }
        for (int i = lowest; i < NSCOPE / 2; i++)
            if (b[i] < 0.0f && b[i + 1] >= 0.0f) {
                at = i;
                break;
            }
        wave.resize(200);
        const float g = 0.9f / pk;
        for (int i = 0; i < 200; i++) {
            const float x = (float)i * (float)(NSCOPE / 2 - 2) / 200.0f;
            const int k = at + (int)x;
            wave[(size_t)i] = g * (b[k] + (x - std::floor(x)) * (b[k + 1] - b[k]));
        }
    }
    Panel &panel;
    juce::String name, line2, num;
    int page = 0, slipSeed = 0;
    float slip = 0.0f;
    bool still = false, told = false;
    std::vector<float> wave;
};

/* one value on an edit page: drag, wheel, double-click (default); a choice opens its list */
class Cell : public juce::Component, public Panel::Live
{
public:
    Cell(Panel &p, int i) : panel(p), idx(i) { setRepaintsOnMouseActivity(true); }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        if (!prm)
            return;
        auto r = getLocalBounds().toFloat().reduced(3.0f, 1.0f);
        if (isMouseOverOrDragging()) {
            g.setColour(col::oled.withAlpha(0.10f));
            g.fillRoundedRectangle(r, 3.0f);
        }
        r = r.reduced(3.0f, 1.0f);
        Oled::text(g, label, r.removeFromTop(13.0f), 11.5f, Justification::centredLeft, 0.70f);
        auto bar = r.removeFromBottom(4.0f).withTrimmedBottom(1.0f);
        Oled::text(g, value, r, 15.0f, Justification::centredLeft, 1.0f);
        g.setColour(col::oled.withAlpha(0.18f));
        g.fillRect(bar);
        g.setColour(col::oled.withAlpha(0.85f));
        const float mid = signedRange ? 0.5f : 0.0f, a = jmin(mid, pos), b = jmax(mid, pos);
        g.fillRect(bar.withX(bar.getX() + bar.getWidth() * a).withWidth(jmax(1.5f, bar.getWidth() * (b - a))));
    }
    void poll() override
    {
        juce::String l;
        auto *p = panel.cellParam(idx, l);
        setVisible(p != nullptr && panel.shown().isEmpty());   /* (a knob is turned: the display says its value) */
        if (p != prm)
            swtd::gestureEnd(std::exchange(held, nullptr));
        const float x = p ? p->getValue() : 0.0f;
        auto v = p ? panel.textOf(p) : juce::String();
        if (p != prm || l != label || v != value || x != pos) {
            prm = p;
            label = l;
            value = v;
            pos = x;
            auto *ip = dynamic_cast<juce::AudioParameterInt *>(p);
            signedRange = ip && (ip->getRange().getStart() < 0 && ip->getRange().getStart() != CH_NONE);
            repaint();
        }
    }
    bool isChoice() const { return prm && choices() > 1; }
    void mouseDown(const juce::MouseEvent &e) override
    {
        menu = hostMenu(*this, e, prm);
        if (menu || !prm)
            return;
        start = prm->getValue();             /* (the gesture opens with the first movement: a plain click has one of its own) */
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        auto *p = dynamic_cast<juce::AudioParameterInt *>(prm);
        if (menu || !p || !e.mouseWasDraggedSinceMouseDown())
            return;
        if (held == nullptr) {
            held = p;
            swtd::gestureBegin(p);
        }
        if (held != p)
            return;
        const auto rg = p->getRange();
        const int n = rg.getEnd() - rg.getStart();
        const float px = n <= 20 ? 14.0f * (float)n : 220.0f, v = start + (float)(-e.getDistanceFromDragStartY() + e.getDistanceFromDragStartX()) / (px * (e.mods.isShiftDown() ? 4.0f : 1.0f));
        put(p, (int)std::lround(p->convertFrom0to1(juce::jlimit(0.0f, 1.0f, v))));
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        swtd::gestureEnd(std::exchange(held, nullptr));
        if (menu || !prm || e.mouseWasDraggedSinceMouseDown())
            return;
        const int n = choices();
        if (n == 2) {
            swtd::gestureBegin(prm);
            put(prm, lo() + 1 - (intOf(prm) - lo()));
            swtd::gestureEnd(prm);
        }
        else if (n > 2) {
            juce::PopupMenu m;
            for (int i = 0; i < n; i++)
                m.addItem(i + 1, prm->getText(prm->convertTo0to1((float)(lo() + i)), 40), true, intOf(prm) == lo() + i);
            juce::Component::SafePointer<Cell> sp(this);
            m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [sp, p = prm, l = lo()](int r) {
                if (sp != nullptr && r > 0) {
                    swtd::gestureBegin(p);
                    sp->put(p, l + r - 1);
                    swtd::gestureEnd(p);
                }
            });
        }
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu() || !prm || choices() > 1)
            return;
        swtd::gestureBegin(prm);
        prm->setValueNotifyingHost(prm->getDefaultValue());
        swtd::gestureEnd(prm);
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        auto *p = dynamic_cast<juce::AudioParameterInt *>(prm);
        int d = p ? swtd::wheelSteps(this, w) : 0;
        if (d == 0)
            return;
        if (p->getRange().getLength() > 200)
            d *= 8;
        const int v = juce::jlimit(p->getRange().getStart(), p->getRange().getEnd(), p->get() + d);
        if (v != p->get()) {
            swtd::gestureTouch(this, p);
            put(p, v);
        }
    }
    swtd::Found tip()
    {
        swtd::Found f;
        f.param = prm;
        f.label = label;
        return f;
    }

private:
    int lo() const { return dynamic_cast<juce::AudioParameterInt *>(prm)->getRange().getStart(); }
    int choices() const                          /* how many, if it is a list of words (else 0) */
    {
        auto *p = dynamic_cast<juce::AudioParameterInt *>(prm);
        if (!p)
            return 0;
        const int n = p->getRange().getEnd() - p->getRange().getStart() + 1;
        auto t = prm->getText(prm->convertTo0to1((float)p->getRange().getStart()), 40);
        return n <= 16 && !t.containsOnly("0123456789+-%") ? n : 0;
    }
    static void put(juce::RangedAudioParameter *p, int v)
    {
        if (intOf(p) != v)
            p->setValueNotifyingHost(p->convertTo0to1((float)v));
    }
    Panel &panel;
    int idx;
    juce::RangedAudioParameter *prm = nullptr, *held = nullptr;
    juce::String label, value;
    float pos = 0.0f, start = 0.0f;
    bool menu = false, signedRange = false;
};

/* --------------------------------- the small screens: an oscillator's wave, the filter's curve --- */
/* what they show is played: an engine of their own renders the wave with this patch's values (COLOR bends it before
 * your eyes), or a sawtooth through the filter, whose overtones then draw the curve */
class Screen : public juce::Component, public Panel::Live
{
public:
    enum What { WAVE1, WAVE2, CURVE };
    Screen(Panel &p, What w, Target t, juce::String lbl) : panel(p), what(w), target(std::move(t)), label(std::move(lbl)) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    Lit choice;                                  /* (has its list anything to choose, with this MODEL?) */
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        auto in = r.reduced(6.0f, 4.0f);
        const auto line = in.removeFromTop(15.0f);
        Oled::text(g, name, line, juce::jmin(13.5f, 13.4f * line.getWidth() / textWidth(font(Face::mono, 13.5f), name)), juce::Justification::centredLeft, 1.0f);
        if (what == CURVE) {                     /* (100 Hz, 1 and 10 kHz) */
            g.setColour(col::oled.withAlpha(0.10f));
            for (float f : {100.0f, 1000.0f, 10000.0f})
                g.drawVerticalLine((int)(in.getX() + in.getWidth() * std::log(f / 32.7f) / std::log(16000.0f / 32.7f)), in.getY() + 2.0f, in.getBottom());
        }
        Oled::drawWave(g, in.reduced(0.0f, 1.5f), y, what == CURVE);
        drawSegGlass(g, r);
    }
    void poll() override
    {
        const int part = panel.proc.editPart();
        static const int W1[] = {P_MODEL, P_O1_VAR, P_O1_WAVE, P_O1_COLOR}, W2[] = {P_MODEL, P_O2_VAR, P_O2_WAVE, P_O2_COLOR}, CV[] = {P_MODEL, P_F_VAR, P_F_TYPE, P_CUTOFF, P_RESO, P_HPF};
        const int *ids = what == WAVE1 ? W1 : what == WAVE2 ? W2 : CV, n = what == CURVE ? 6 : 4;
        int64_t s = 1;
        for (int i = 0; i < n; i++)
            s = s * 1031 + panel.proc.value(part, ids[i]);
        if (s == seen)
            return;
        const double t = juce::Time::getMillisecondCounterHiRes();
        if (t - drawnAt < (what == CURVE ? 110.0 : 60.0))   /* (a turned knob: often enough for the eye) */
            return;
        drawnAt = t;
        seen = s;
        name = panel.textOf(target());
        y = panel.probe(what, part);
        repaint();
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        auto *p = dynamic_cast<juce::AudioParameterInt *>(target());
        if (hostMenu(*this, e, p) || !p || (choice && !choice()))
            return;
        juce::PopupMenu m;
        const int now = p->get();
        for (int i = p->getRange().getStart(); i <= p->getRange().getEnd(); i++)
            m.addItem(i + 1, panel.wordFor(p, i), true, now == i);
        juce::Component::SafePointer<Screen> sp(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [sp, p](int r) {
            if (sp == nullptr || r <= 0)
                return;
            swtd::gestureBegin(p);
            setInt(p, r - 1);
            swtd::gestureEnd(p);
            sp->panel.touch(sp->label, p);
        });
    }
    swtd::Found tip()
    {
        swtd::Found f;
        f.param = target();
        f.label = label;
        return f;
    }

private:
    Panel &panel;
    const What what;
    Target target;
    juce::String label, name;
    std::vector<float> y;
    int64_t seen = 0;
    double drawnAt = -1e9;
};

/* ========================================================================= the panel === */
template <class T, class... A> T *Panel::add(A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    addAndMakeVisible(*raw);
    if (auto *l = dynamic_cast<Live *>(raw))
        live.push_back(l);
    comps.push_back(std::move(c));
    return raw;
}

Panel::SystemfehlerPanel(SystemfehlerProcessor &p) : proc(p)
{
    setLookAndFeel(&look);
    build();
    for (auto *l : live)
        l->poll();
    startTimerHz(30);
}
Panel::~SystemfehlerPanel()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

/* a value in words: what depends on another setting is said as it is meant there */
juce::String Panel::textOf(juce::RangedAudioParameter *p) const { return p ? wordFor(p, intOf(p)) : juce::String(); }
juce::String Panel::wordFor(juce::RangedAudioParameter *p, int value) const
{
    for (int part = 0; part < 2; part++)
        for (int i : {P_O1_WAVE, P_O2_WAVE, P_LFO_WAVE, P_F_TYPE, P_LFO_RATE, P_DC_TIME, P_HPF})
            if (p == proc.param(part, i)) {
                if (i == P_LFO_RATE && !proc.value(part, P_TSYNC)) {
                    const float hz = lfoHz(unit(value));
                    return juce::String(hz, hz < 10.0f ? 2 : hz < 100.0f ? 1 : 0) + " Hz";
                }
                int16_t v[NPARAM] = {};
                for (int k : {(int)P_MODEL, (int)P_O1_VAR, (int)P_O2_VAR, (int)P_LFO_VAR, (int)P_F_VAR, (int)P_TSYNC, (int)P_DC_TYPE, i})
                    v[k] = (int16_t)proc.value(part, k);
                v[i] = (int16_t)value;
                char t[40];
                patchText(v, i, t, sizeof t);
                return t;
            }
    if (p == proc.gparam(G_TEMPO) && proc.hostBpm.load() > 0.0f)
        return "host " + juce::String(proc.hostBpm.load(), 1);
    return p->getText(p->convertTo0to1((float)value), 64);
}

/* a screen's picture (Screen): -1..1, left to right */
std::vector<float> Panel::probe(int what, int part)
{
    if (prober == nullptr) {
        prober = std::make_unique<Engine>();
        prober->prepare(48000.0);
    }
    auto &e = *prober;
    Program pr;
    programInit(pr);
    e.setProgram(0, pr);
    auto own = [&](std::initializer_list<int> ids) { for (int i : ids) e.setParam(0, i, proc.value(part, i)); };
    auto set = [&](std::initializer_list<std::pair<int, int>> kv) { for (auto &k : kv) e.setParam(0, k.first, k.second); };
    set({{P_COND, -512}, {P_FX_DEPTH, 0}, {P_DC_LEVEL, 0}, {P_RV_LEVEL, 0}, {P_FA, 0}, {P_FS, 1023}, {P_AA, 0}, {P_AS, 1023}, {P_LFO_PITCH, 0}, {P_LFO_FILT, 0}, {P_LFO_AMP, 0}, {P_F_ENV, 0}, {P_F_KEY, 0}, {P_PE_INT, 0},
         {P_MIX_1, 0}, {P_MIX_2, 0}, {P_MIX_3, 0}, {P_MIX_N, 0}});
    own({P_MODEL});
    e.setGlobal(G_VOICES, 0);
    e.setGlobal(G_QUALITY, 1);
    e.panic();
    constexpr int N = 8192;
    std::vector<float> L((size_t)N * 2, 0.0f), R((size_t)N * 2, 0.0f);
    std::vector<float> out;
    if (what != Screen::CURVE) {
        const bool two = what == Screen::WAVE2;
        if (two)
            own({P_O2_VAR, P_O2_WAVE, P_O2_COLOR});
        else
            own({P_O1_VAR, P_O1_WAVE, P_O1_COLOR});
        set({{two ? P_MIX_2 : P_MIX_1, 800}, {P_O1_MOD, 0}, {P_O2_MOD, 0}, {P_CUTOFF, 1023}, {P_RESO, 0}, {P_HPF, 0}, {P_F_VAR, FV_LPHP}, {P_F_TYPE, 2}});
        e.noteOn(48, 1.0f);
        const int skip = 2400, len = 367 * 5;    /* (C3: 367 samples a turn) */
        e.render(L.data(), R.data(), skip + len);
        const float *x = L.data() + skip;
        float pk = 1e-3f, mean = 0.0f;
        for (int i = 0; i < 367 * 2; i++)
            mean += x[i] / (367.0f * 2.0f);
        int low = 0;
        for (int i = 0; i < 367 * 2; i++) {
            pk = juce::jmax(pk, std::fabs(x[i] - mean));
            if (x[i] < x[low])
                low = i;
        }
        int at = low;                            /* (it starts where the wave comes up through its middle) */
        while (at < low + 367 && !(x[at] < mean && x[at + 1] >= mean))
            at++;
        for (int i = 0; i < 180; i++)
            out.push_back(0.92f * (x[at + (int)((float)i * 367.0f * 2.0f / 180.0f)] - mean) / pk);
        return out;
    }
    own({P_F_VAR, P_F_TYPE, P_CUTOFF, P_RESO, P_HPF});
    set({{proc.value(part, P_MODEL) == MD_SECHSER ? P_MIX_2 : P_MIX_1, 260}, {P_O1_MOD, 0}, {P_O2_MOD, 0}});   /* (SECHSER's sawtooth is OSC 2) */
    e.noteOn(24, 1.0f);                          /* (C1's sawtooth: an overtone every 32.7 Hz) */
    e.render(L.data(), R.data(), N * 2);
    std::vector<std::complex<float>> f((size_t)N);
    for (int i = 0; i < N; i++)
        f[(size_t)i] = L[(size_t)(N + i)] * (0.5f - 0.5f * std::cos(juce::MathConstants<float>::twoPi * (float)i / (float)N));
    for (int i = 1, j = 0; i < N; i++) {         /* (an FFT, in place) */
        int bit = N >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(f[(size_t)i], f[(size_t)j]);
    }
    for (int len = 2; len <= N; len <<= 1) {
        const std::complex<float> w = std::polar(1.0f, -juce::MathConstants<float>::twoPi / (float)len);
        for (int i = 0; i < N; i += len) {
            std::complex<float> z(1.0f);
            for (int k = 0; k < len / 2; k++, z *= w) {
                const auto a = f[(size_t)(i + k)], b = f[(size_t)(i + k + len / 2)] * z;
                f[(size_t)(i + k)] = a + b;
                f[(size_t)(i + k + len / 2)] = a - b;
            }
        }
    }
    const float base = 440.0f * std::pow(2.0f, (24.0f - 69.0f) / 12.0f);
    std::vector<float> db;                       /* each overtone against the sawtooth's own */
    for (int h = 1; (float)h * base < 16500.0f; h++) {
        const int b = (int)std::lround((float)h * base * (float)N / 48000.0f);
        float m = 1e-9f;
        for (int k = b - 2; k <= b + 2; k++)
            m = juce::jmax(m, std::abs(f[(size_t)juce::jlimit(0, N / 2, k)]));
        db.push_back(20.0f * std::log10(m * (float)h));
    }
    const int M = 110;
    for (int i = 0; i < M; i++) {
        const float q = std::pow(16000.0f / base, (float)i / (float)(M - 1)), a = q - 1.0f;
        float v;
        const float span = q * (std::pow(16000.0f / base, 1.0f / (float)(M - 1)) - 1.0f);
        if (span > 1.0f) {                       /* (many overtones a step: the loudest) */
            v = -200.0f;
            for (int k = (int)a; k < (int)(a + span) + 1 && k < (int)db.size(); k++)
                v = juce::jmax(v, db[(size_t)k]);
        } else {
            const int k = juce::jlimit(0, (int)db.size() - 2, (int)a);
            v = db[(size_t)k] + (db[(size_t)k + 1] - db[(size_t)k]) * juce::jlimit(0.0f, 1.0f, a - (float)k);
        }
        out.push_back(juce::jlimit(-1.6f, 1.0f, (v - CURVE0) / 26.0f + 0.40f));
    }
    return out;
}

bool Panel::useful(int i) const
{
    const int part = proc.editPart(), m = proc.value(part, P_MODEL);
    if (m == MD_SYSTEM)
        return true;
    switch (i) {
    case P_O1_VAR: case P_O2_VAR: case P_F_VAR: case P_NOISE: return m == MD_SECHSER && i == P_NOISE;
    case P_O3_WAVE: case P_O3_COLOR: case P_O3_TUNE: return false;
    case P_MIX_3: case P_MIX_N: return m == MD_SECHSER;
    case P_O1_COLOR: case P_O1_MOD: return m == MD_SECHSER || proc.value(part, P_O1_WAVE) == WA_PWM;
    case P_O2_COLOR: case P_O2_MOD: return m == MD_ACHTER && proc.value(part, P_O2_WAVE) == WA_PWM;
    case P_O1_WAVE: case P_O2_WAVE: case P_O2_OCT: case P_O2_COARSE: case P_O2_FINE: case P_O1_XMOD: return m == MD_ACHTER;
    case P_O2_RING: case P_O2_SYNC: return m == MD_ACHTER;
    case P_PE_A: case P_PE_D: return m == MD_SECHSER;
    default: return true;
    }
}

void Panel::touch(const juce::String &label, juce::RangedAudioParameter *p)
{
    shownLabel = label;
    shownValue = textOf(p);
    msg.clear();
    shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
}
void Panel::message(const juce::String &m)
{
    msg = m;
    shownLabel.clear();
    shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
}
juce::String Panel::shown() const
{
    const double t = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (msg.isNotEmpty() && t - shownAt < SHOW_FOR + 0.6)
        return msg;
    if (shownLabel.isNotEmpty() && t - shownAt < SHOW_FOR)
        return shownLabel + "  " + shownValue;
    return {};
}

void Panel::setPage(int p)
{
    pageNow = pageNow == p ? (int)PG_PLAY : p;   /* (the lit button again: back to the patch) */
    for (auto *l : live)
        l->poll();
    for (auto &c : comps)
        c->repaint();
}

/* the edit pages: what stands in cell i */
juce::RangedAudioParameter *Panel::cellParam(int i, juce::String &name) const
{
    struct C { const char *n; int p; bool global; };
    static const C NONE{"", -1, false};
    static const std::vector<C> PAGES[NPAGES] = {
        {},
        {{"PRE DELAY", P_RV_PRE, false}, {"AMP MODE", P_AMPMODE, false}, {"UNI DETUNE", P_UNIDET, false}, {"KEY MODE", P_VMODE, false}},
        {{"BEND RANGE", P_BEND_RNG, false}, {"BEND GAIN", P_BEND_GAIN, false}, {"BEND PITCH", P_BS_PITCH, false}, {"BEND FILTER", P_BS_FILT, false},
         {"WHEEL PITCH", P_MS_PITCH, false}, {"WHEEL FILT", P_MS_FILT, false}, {"TOUCH FILT", P_AT_FILT, false}, {"TRANSPOSE", G_TRANSP, true}},
        {{"NOTE 1", P_CH1, false}, {"NOTE 2", P_CH2, false}, {"NOTE 3", P_CH3, false}, {"NOTE 4", P_CH4, false}, {"NOTE 5", P_CH5, false}, {"NOTE 6", P_CH6, false}, {"NOTE 7", P_CH7, false}, {"NOTE 8", P_CH8, false}},
        {{"MASTER TUNE", G_TUNE, true}, {"TEMPO", G_TEMPO, true}, {"BALANCE", G_BALANCE, true}, {"SPLIT POINT", G_SPLIT, true},
         {"SPREAD", G_SPREAD, true}, {"QUALITY", G_QUALITY, true}, {"VELO OFF", G_VELOFF, true}, {"VOICES", G_VOICES, true}}};
    const auto &pg = PAGES[pageNow];
    const C &c = i < (int)pg.size() ? pg[(size_t)i] : NONE;
    name = c.n;
    if (c.p < 0)
        return nullptr;
    return c.global ? proc.gparam(c.p) : proc.param(proc.editPart(), c.p);
}

void Panel::stepProgram(int d)
{
    int n = proc.programCount();
    if (n <= 0)
        return;
    proc.setCurrentProgram(((proc.getCurrentProgram() + d) % n + n) % n);
}

void Panel::programMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    m.addSectionHeader(proc.editPart() ? "INTO THE LOWER PART" : "PATCHES");
    for (int i = 0; i < NFACTORY; i++)
        m.addItem(i + 1, FACTORY[i].name, true, proc.getCurrentProgram() == i);
    if (!proc.userPrograms.empty()) {
        juce::String cat = "\x01";
        for (size_t i = 0; i < proc.userPrograms.size(); i++) {
            auto c = proc.userCategories[i];
            if (c != cat) {
                m.addSectionHeader(c.isEmpty() ? juce::String("YOUR PATCHES") : c.toUpperCase());
                cat = c;
            }
            int idx = NFACTORY + (int)i;
            m.addItem(idx + 1, proc.userPrograms[i].name, true, proc.getCurrentProgram() == idx);
        }
    }
    m.addSeparator();
    m.addItem(10001, "Write patch...");
    m.addItem(10002, "Open patch folder");
    m.addItem(10003, "Read the folder again");
    juce::Component::SafePointer<Panel> sp(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen), [sp](int r) {
        if (sp == nullptr || r <= 0)
            return;
        if (r == 10001)
            sp->writeDialog();
        else if (r == 10002) {
            auto f = SystemfehlerProcessor::programFolder();
            f.createDirectory();
            f.startAsProcess();
        } else if (r == 10003)
            sp->proc.loadUserPrograms();
        else
            sp->proc.setCurrentProgram(r - 1);
    });
}

void Panel::writeDialog()
{
    if (dialog != nullptr)
        return;
    int part = proc.editPart();
    auto *w = new juce::AlertWindow("WRITE", "Save this patch " + juce::String(part ? "(the LOWER part) " : "") + "as your own:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("name", proc.programName(part), "Name");
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog = w;
    juce::Component::SafePointer<Panel> sp(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([sp, w, part](int r) {
        if (sp == nullptr || r != 1)
            return;
        auto name = w->getTextEditorContents("name").trim();
        if (name.isEmpty())
            return;
        sp->message(sp->proc.writeProgram(part, name) >= 0 ? "WRITTEN: " + name : juce::String("COULD NOT WRITE"));
    }), true);
}

/* --------------------------------------------------------------------------- the layout --- */
void Panel::build()
{
    auto part = [this] { return proc.editPart(); };
    auto P = [this, part](int p) { return Target([this, part, p] { return proc.param(part(), p); }); };
    auto Gp = [this](int g) { return Target([this, g] { return proc.gparam(g); }); };
    auto use = [this](int p) { return Lit([this, p] { return useful(p); }); };
    auto legend = [this](const juce::String &t, float cx, float cy, float w = 64.0f, float size = 10.0f) { legends.push_back({t, {cx - w * 0.5f, cy - 7.0f, w, 14.0f}, size}); };
    int seeds = 1;
    /* a knob, its middle at x, y; its name under it */
    auto knob = [&](Target t, const juce::String &tipName, const juce::String &lbl, float x, float y, Lit lit = {}, bool bi = false, float size = KD, float w = 60.0f) {
        auto *k = add<Knob>(*this, std::move(t), tipName);
        k->at = {x, y};
        k->size = size;
        k->bipolar = bi;
        k->seed = 11 + 7 * seeds++;
        k->useful = std::move(lit);
        k->setBounds(juce::Rectangle<float>(size + 4.0f, size + 4.0f).withCentre(k->at).toNearestInt());
        spots.push_back({tipName, k->at});
        legend(lbl, x, y + (size > KD ? 45.5f : 40.0f), w);
        return k;
    };
    auto button = [&](Btn::Kind kind, const juce::String &tipName, const juce::String &lbl, float x, float y, std::function<void()> press, std::function<float()> on, Target prm = {}, float w = 64.0f) {
        auto *b = add<Btn>(kind, std::move(press), std::move(on), tipName);
        b->param = std::move(prm);
        b->at = {x, y};
        const auto f = Btn::sizeOf(kind);
        b->setBounds(f.withCentre(b->at).expanded(kind == Btn::CRACKED ? 16.0f : kind == Btn::PLAIN || kind == Btn::SMALL ? 3.0f : 4.0f).toNearestInt());
        spots.push_back({tipName, b->at});
        if (lbl.isNotEmpty())
            legend(lbl, x, kind == Btn::PLAIN ? y + 26.0f : kind == Btn::SMALL ? y + 18.0f : kind == Btn::CRACKED ? y + 40.0f : y + 43.0f, w, kind == Btn::SMALL ? 9.5f : 10.0f);
        return b;
    };
    auto toggle = [&](Btn::Kind kind, int p, const juce::String &tipName, const juce::String &lbl, float x, float y, float w = 64.0f) {
        return button(kind, tipName, lbl, x, y, [this, part, p, tipName] { proc.setValue(part(), p, proc.value(part(), p) ? 0 : 1); touch(tipName, proc.param(part(), p)); },
                      [this, part, p] { return proc.value(part(), p) && useful(p) ? 1.0f : 0.0f; }, P(p), w);
    };

    /* ================ the sections: rows of items, spread over the panel's width */
    struct Item {
        float w;
        std::function<void(float x, float y)> place;   /* (x its middle, y the section's top) */
    };
    struct Sec {
        const char *title;
        std::vector<Item> items;
    };
    const float MID = 55.0f;                     /* the knobs' middle under the section's top */
    auto row = [&](float x0, float y, std::vector<Sec> secs) {
        const float gap = 8.0f, pad = 8.0f;
        float total = -gap, all = 0.0f;
        std::vector<float> nat;
        for (auto &sc : secs) {
            float t = 2.0f * pad;
            for (auto &it : sc.items)
                t += it.w;
            nat.push_back(t);
            all += t;
            total += t + gap;
        }
        jassert(total <= X1 - x0 + 0.5f);
        const float extra = X1 - x0 - total;
        float x = x0;
        for (size_t i = 0; i < secs.size(); i++) {
            const float sw = nat[i] + extra * nat[i] / all, step = (sw - nat[i]) / (float)secs[i].items.size();
            const juce::Rectangle<float> r(x, y, sw, ROWH);
            frames.push_back({r.toNearestInt(), secs[i].title});
            const float tw = textWidth(font(Face::title, 11.5f * PRINT).withExtraKerningFactor(0.06f), secs[i].title) + 14.0f;
            sections.push_back({r, juce::Rectangle<float>(tw, 20.0f).withCentre({r.getCentreX(), y})});
            float cx = x + pad + step * 0.5f;
            for (auto &it : secs[i].items) {
                it.place(cx + it.w * 0.5f, y);
                cx += it.w + step;
            }
            x += sw + gap;
        }
    };
    auto K = [&](int p, const char *tip, const char *lbl, bool bi = false, float w = KD) {
        return Item{w, [=, &knob](float x, float y) { knob(P(p), tip, lbl, x, y + MID, use(p), bi, KD, w + 5.0f); }};
    };
    auto L = [&](int p, const char *tip, juce::StringArray names, float w, float rowH = 13.0f) {
        return Item{w, [=, this](float x, float y) {
                        auto *l = add<LedList>(*this, P(p), tip, names);
                        l->rowH = rowH;
                        l->useful = use(p);
                        const float h = rowH * (float)names.size() + 2.0f;
                        l->setBounds(juce::Rectangle<float>(w - 2.0f, h).withCentre({x + 1.0f, y + (h > 90.0f ? 62.0f : MID)}).toNearestInt());
                        for (int i = 0; i < names.size(); i++)
                            spots.push_back({juce::String(tip) + " #" + juce::String(i), l->item(i).getCentre() + l->getPosition().toFloat()});
                    }};
    };
    auto B = [&](int p, const char *tip, const char *lbl, float w = 50.0f) {
        return Item{w, [=, &toggle](float x, float y) { toggle(Btn::PLAIN, p, tip, lbl, x, y + 68.0f, w + 10.0f); }};
    };
    auto B2 = [&](int p, const char *tip, const char *lbl, int q, const char *tip2, const char *lbl2) {   /* two, one above the other */
        return Item{56.0f, [=, &toggle](float x, float y) {
                        toggle(Btn::PLAIN, p, tip, lbl, x, y + 31.0f, 62.0f);
                        toggle(Btn::PLAIN, q, tip2, lbl2, x, y + 79.0f, 62.0f);
                    }};
    };
    auto VAR = [&](int p, const char *tip) {     /* VARIATION: a button stepping on, its lamps beside it */
        return Item{p == P_F_VAR ? 62.0f : 52.0f, [=, this, &button](float x, float y) {
                        button(Btn::PLAIN, tip, "VARIATION", x - (p == P_F_VAR ? 2.0f : 0.0f), y + 68.0f, [this, part, p, tip] {
                            const int lo = PARAMS[p].lo, n = PARAMS[p].hi - lo + 1;
                            proc.setValue(part(), p, lo + (proc.value(part(), p) - lo + 1) % n);
                            touch(tip, proc.param(part(), p));
                        }, [] { return 0.0f; }, P(p), 64.0f);
                    }};
    };
    auto SCR = [&](Screen::What wh, int p, const char *tip, float w) {
        return Item{w, [=, this](float x, float y) {
                        auto *sc = add<Screen>(*this, wh, P(p), tip);
                        sc->choice = use(p);
                        sc->setBounds(juce::Rectangle<float>(w - 12.0f, 66.0f).withCentre({x, y + MID}).toNearestInt());
                        windows.push_back(sc->getBounds().toFloat());
                                            }};
    };

    /* ---- MASTER VOL, outside the frames as "?" and Ko-fi over it; then LFO, PITCH ENV, ARPEGGIATOR, ERROR */
    knob(Gp(G_VOLUME), "VOLUME", "MASTER VOL", 87.0f, ROWY[0] + 55.0f, {}, false, KD, 70.0f);
    row(126.0f, ROWY[0], {
        {"LFO", {VAR(P_LFO_VAR, "LFO VARIATION"), L(P_LFO_VAR, "LFO VARIATION", {"1", "2", "3"}, 26.0f), K(P_LFO_WAVE, "LFO WAVE", "WAVE"), L(P_LFO_WAVE, "LFO WAVE", {"Sine", "Triangle", "Saw", "Square", "S + H", "Random"}, 68.0f),
                 K(P_LFO_FADE, "FADE TIME", "FADE"), K(P_LFO_RATE, "LFO RATE", "RATE"), K(P_LFO_PITCH, "LFO PITCH", "PITCH", true), K(P_LFO_FILT, "LFO FILTER", "FILTER", true), K(P_LFO_AMP, "LFO AMP", "AMP", true),
                 B2(P_LFO_KTRIG, "KEY TRIG", "KEY TRIG", P_LFO_TENV, "TRIG ENV", "TRIG ENV")}},
        {"PITCH ENVELOPE", {K(P_PE_INT, "PITCH ENV", "AMOUNT", true), K(P_PE_A, "PITCH ATTACK", "ATTACK"), K(P_PE_D, "PITCH DECAY", "DECAY")}},
        {"ARPEGGIATOR", {B(P_ARP_ON, "ARPEGGIO", "ON/OFF"), K(P_ARP_TYPE, "ARP TYPE", "MODE"), L(P_ARP_TYPE, "ARP TYPE", {"1 Oct Up", "1 Oct U/D", "1 Oct Dn", "2 Oct Dn", "2 Oct U/D", "2 Oct Up"}, 72.0f), K(P_ARP_STEP, "ARP STEP", "STEP"),
                         L(P_ARP_STEP, "ARP STEP", {"1/4", "1/8", "1/16", "1/4 T", "1/8 T", "1/16 T"}, 50.0f)}},
        {"ERROR", {Item{62.0f, [&, this](float x, float y) {
                       auto *b = button(Btn::CRACKED, "ERROR", "ON/OFF", x, y + MID, [this, part] { proc.setValue(part(), P_ERR_ON, proc.value(part(), P_ERR_ON) ? 0 : 1); touch("ERROR", proc.param(part(), P_ERR_ON)); },
                           [this, part] {
                               const double t = now();
                               auto h = [](int k) { uint32_t v = (uint32_t)k * 2654435761u; v ^= v >> 15; v *= 0x5bd1e995u; v ^= v >> 13; return (float)(v & 1023u) / 1023.0f; };
                               if (proc.value(part(), P_ERR_ON))   /* on: it burns, and drops out with every fault */
                                   return juce::jlimit(0.0f, 1.0f, 1.0f - fault() * (0.35f + 0.6f * h((int)(t * 20.0))));
                               /* off: every few seconds it tries */
                               const int sec = (int)(t / 3.7);
                               const double in = t - (double)sec * 3.7;
                               return in < 0.42 && h(sec) < 0.7f ? 0.10f + 0.5f * h((int)(t * 24.0) + 91) * (h((int)(t * 24.0)) < 0.6f ? 1.0f : 0.0f) : 0.0f;
                           }, P(P_ERR_ON));
                       juce::ignoreUnused(b);
                   }},
                   K(P_ERR_AMT, "ERROR AMOUNT", "AMOUNT"), K(P_COND, "CONDITION", "CONDITION", true, 66.0f)}}});

    /* ---- the two oscillators, one beside the other */
    auto osc = [&](int o) {
        const int b = o ? P_O2_VAR : P_O1_VAR;
        static const char *const T[2][8] = {{"OSC 1 VARIATION", "OSC 1 WAVE", "OSC 1 OCTAVE", "OSC 1 COLOR", "OSC 1 COLOR MOD", "OSC 1 COARSE TUNE", "OSC 1 FINE TUNE", "OSCILLATOR 1"},
                                            {"OSC 2 VARIATION", "OSC 2 WAVE", "OSC 2 OCTAVE", "OSC 2 COLOR", "OSC 2 COLOR MOD", "OSC 2 COARSE TUNE", "OSC 2 FINE TUNE", "OSCILLATOR 2"}};
        auto &t = T[o];
        const float w = 56.0f;
        Sec sc{t[7], {VAR(b, t[0]), L(b, t[0], {"Analog", "Digital", "FM 2 Op", "FM 5 Op"}, 62.0f), K(b + 1, t[1], "WAVE", false, w), SCR(o ? Screen::WAVE2 : Screen::WAVE1, b + 1, t[1], 95.0f), K(b + 2, t[2], "OCTAVE", false, w),
                      L(b + 2, t[2], {"64'", "32'", "16'", "8'", "4'", "2'"}, 31.0f), K(b + 3, t[3], "COLOR", false, w), K(b + 4, t[4], "MOD", false, w), L(b + 4, t[4], {"Manual", "LFO", "Pitch Env", "Filter Env", "Amp Env", "Osc 3"}, 67.0f),
                      K(b + 5, t[5], "COARSE", true, 56.0f), K(b + 6, t[6], "FINE", true, 56.0f)}};
        if (o)
            sc.items.push_back(B2(P_O2_RING, "RING", "RING", P_O2_SYNC, "SYNC", "SYNC"));
        else
            sc.items.push_back(K(P_O1_XMOD, "CROSS MOD", "CROSS MOD", false, 56.0f));
        return sc;
    };
    row(X0, ROWY[1], {osc(0), osc(1)});

    /* ---- OSC 3, MIXER, FILTER, AMP */
    row(X0, ROWY[2], {
        {"OSC 3 / SUB", {K(P_O3_WAVE, "OSC 3 WAVE", "WAVE", false, 55.0f), L(P_O3_WAVE, "OSC 3 WAVE", {"Sine -2", "Sine -1", "Sine", "Triangle", "Tri -1", "Tri -2"}, 64.0f), K(P_O3_COLOR, "OSC 3 COLOR", "COLOR", false, 55.0f), K(P_O3_TUNE, "OSC 3 TUNE", "TUNE", true, 55.0f)}},
        {"MIXER", {K(P_MIX_1, "OSC 1 LEVEL", "OSC 1", false, 55.0f), K(P_MIX_2, "OSC 2 LEVEL", "OSC 2", false, 55.0f), K(P_MIX_3, "OSC 3 LEVEL", "OSC 3", false, 55.0f), K(P_MIX_N, "NOISE LEVEL", "NOISE", false, 55.0f), B(P_NOISE, "NOISE TYPE", "WHITE", 44.0f)}},
        {"FILTER", {VAR(P_F_VAR, "FILTER VARIATION"), L(P_F_VAR, "FILTER VARIATION", {"LPF / HPF", "Side Band", "Einser", "Achter", "Sechser", "Formant 2", "Formant 3", "Harmonic"}, 72.0f, 12.2f), K(P_F_TYPE, "FILTER TYPE", "TYPE", false, 55.0f),
                    SCR(Screen::CURVE, P_F_TYPE, "FILTER TYPE", 112.0f),
                    Item{76.0f, [&](float x, float y) { auto *k = knob(P(P_CUTOFF), "CUTOFF", "CUTOFF", x, y + MID, {}, false, KB, 70.0f); k->played = true; }},
                    K(P_RESO, "RESONANCE", "RESO", false, 55.0f), K(P_HPF, "HPF CUTOFF", "HPF", false, 55.0f), K(P_F_ENV, "FILTER ENV", "ENV AMT", true, 55.0f), K(P_F_KEY, "FILTER KEY", "KEY", true, 55.0f), K(P_F_VEL, "FILTER VELOCITY SENS", "VELOCITY", false, 56.0f)}},
        {"AMP", {K(P_A_VEL, "AMP VELOCITY SENS", "VELOCITY", false, 56.0f), K(P_TONE, "TONE", "TONE", true, 55.0f), K(P_LEVEL, "LEVEL", "LEVEL", false, 55.0f)}}});

    /* ---- the effects, the envelopes */
    row(X0, ROWY[3], {
        {"EFFECT", {K(P_FX_TYPE, "EFFECT TYPE", "TYPE", false, 55.0f), L(P_FX_TYPE, "EFFECT TYPE", {"Overdrive", "Distortion", "Metal", "Fuzz", "Crusher", "Phaser"}, 72.0f), K(P_FX_TONE, "EFFECT TONE", "TONE", false, 55.0f), K(P_FX_DEPTH, "EFFECT DEPTH", "DEPTH", false, 55.0f)}},
        {"DELAY / CHORUS", {K(P_DC_TYPE, "DELAY CHORUS TYPE", "TYPE", false, 55.0f), L(P_DC_TYPE, "DELAY CHORUS TYPE", {"Delay", "Pan Delay", "Chorus 1", "Chorus 2", "Flanger", "Dly + Cho"}, 72.0f), K(P_DC_TIME, "DELAY CHORUS TIME", "TIME", false, 55.0f),
                            K(P_DC_FB, "DELAY CHORUS FEEDBACK", "FEEDBACK", false, 59.0f), K(P_DC_LEVEL, "DELAY CHORUS LEVEL", "LEVEL", false, 55.0f), B(P_TSYNC, "TEMPO SYNC", "SYNC", 46.0f)}},
        {"REVERB", {K(P_RV_TYPE, "REVERB TYPE", "TYPE", false, 55.0f), L(P_RV_TYPE, "REVERB TYPE", {"Ambience", "Room", "Hall 1", "Hall 2", "Plate", "Modulation"}, 76.0f), K(P_RV_TIME, "REVERB TIME", "TIME", false, 55.0f), K(P_RV_LEVEL, "REVERB LEVEL", "LEVEL", false, 55.0f)}},
        {"FILTER ENVELOPE", {K(P_FA, "FILTER ATTACK", "ATTACK"), K(P_FD, "FILTER DECAY", "DECAY"), K(P_FS, "FILTER SUSTAIN", "SUSTAIN"), K(P_FR, "FILTER RELEASE", "RELEASE")}},
        {"AMP ENVELOPE", {K(P_AA, "AMP ATTACK", "ATTACK"), K(P_AD, "AMP DECAY", "DECAY"), K(P_AS, "AMP SUSTAIN", "SUSTAIN"), K(P_AR, "AMP RELEASE", "RELEASE")}}});

    /* ================ the strip: how it plays, MODEL, PARTS, the display, the patches */
    const float SY = STRIP + 5.0f;
    button(Btn::DARKKEY, "KEY HOLD", "HOLD", 84.0f, SY, [this] { proc.setGlobal(G_HOLD, proc.gvalue(G_HOLD) ? 0 : 1); touch("KEY HOLD", proc.gparam(G_HOLD)); }, [this] { return proc.gvalue(G_HOLD) ? 1.0f : 0.0f; }, Gp(G_HOLD), 50.0f);
    button(Btn::DARKKEY, "KEY MODE", "MONO", 131.0f, SY, [this, part] { proc.setValue(part(), P_VMODE, (proc.value(part(), P_VMODE) + 1) % 3); touch("KEY MODE", proc.param(part(), P_VMODE)); },
           [this, part] { const int m = proc.value(part(), P_VMODE); return m == VM_MONO || (m == VM_UNISON && std::fmod(now(), 0.6) < 0.3) ? 1.0f : 0.0f; }, P(P_VMODE), 50.0f);
    knob(P(P_PORTA), "PORTAMENTO", "GLIDE", 188.0f, STRIP + 8.0f, {}, false, KD, 60.0f);
    toggle(Btn::DARKKEY, P_LEGATO, "LEGATO", "LEGATO", 245.0f, SY, 50.0f);
    button(Btn::DARKKEY, "CHORD MEMORY", "CHORD", 292.0f, SY, [this, part] {
        if (const int n = proc.learnChord(part())) {   /* (with keys held: this is the chord) */
            proc.setValue(part(), P_CHORD, 1);
            message("CHORD MEMORY  " + juce::String(n) + " notes");
            return;
        }
        proc.setValue(part(), P_CHORD, proc.value(part(), P_CHORD) ? 0 : 1);
        touch("CHORD MEMORY", proc.param(part(), P_CHORD));
    }, [this, part] { return proc.value(part(), P_CHORD) ? 1.0f : 0.0f; }, P(P_CHORD), 50.0f);
    for (int s : {-1, 1})                        /* lit an octave off, blinking two or three */
        button(Btn::DARKKEY, s < 0 ? "OCTAVE DOWN" : "OCTAVE UP", s < 0 ? "OCT -" : "OCT +", s < 0 ? 339.0f : 386.0f, SY, [this, s] { proc.setGlobal(G_OCTAVE, juce::jlimit(-3, 3, proc.gvalue(G_OCTAVE) + s)); touch("OCTAVE", proc.gparam(G_OCTAVE)); },
               [this, s] { const int o = proc.gvalue(G_OCTAVE) * s; return o == 1 || (o > 1 && std::fmod(now(), 0.6) < 0.3) ? 1.0f : 0.0f; }, Gp(G_OCTAVE), 50.0f);
    auto group = [&](const juce::String &t, float x0, float x1) {   /* a name in the middle of a line, over its keys */
        const float y = STRIP - 34.0f, tw = textWidth(font(Face::title, 10.0f * PRINT), t) * 0.5f + 7.0f, c = (x0 + x1) * 0.5f;
        legend(t, c, y, 90.0f);
        lines.push_back({x0, y, c - tw, y});
        lines.push_back({c + tw, y, x1, y});
    };
    static const char *const MN[3] = {"SYSTEM", "ACHTER", "SECHSER"};
    for (int m = 0; m < 3; m++)
        button(Btn::KEY, juce::String("MODEL ") + MN[m], MN[m], 447.0f + 50.0f * (float)m, SY, [this, part, m] { proc.setValue(part(), P_MODEL, m); touch("MODEL", proc.param(part(), P_MODEL)); },
               [this, part, m] { return proc.value(part(), P_MODEL) == m ? 1.0f : 0.0f; }, P(P_MODEL), 52.0f);
    group("MODEL", 428.0f, 566.0f);
    struct Pm { const char *n; int dual, type; };
    static const Pm PM[3] = {{"PATCH", 0, -1}, {"LAYER", 1, PT_LAYER}, {"SPLIT", 1, PT_SPLIT}};
    for (int m = 0; m < 3; m++)
        button(Btn::KEY, juce::String("PARTS ") + PM[m].n, PM[m].n, 610.0f + 48.0f * (float)m, SY, [this, m] {
            proc.setGlobal(G_DUAL, PM[m].dual);
            if (PM[m].type >= 0)
                proc.setGlobal(G_TYPE, PM[m].type);
            else
                proc.setGlobal(G_EDIT, 0);
        }, [this, m] { return proc.gvalue(G_DUAL) == PM[m].dual && (!PM[m].dual || proc.gvalue(G_TYPE) == PM[m].type) ? 1.0f : 0.0f; }, Gp(m ? G_TYPE : G_DUAL), 50.0f);
    button(Btn::KEY, "PANEL LOWER", "LOWER", 754.0f, SY, [this] {   /* (the panel on the LOWER part; pressed again: on UPPER) */
        const bool lower = proc.gvalue(G_EDIT) == 0;
        if (lower && !proc.gvalue(G_DUAL))
            proc.setGlobal(G_DUAL, 1);
        proc.setGlobal(G_EDIT, lower ? 1 : 0);
    }, [this] { return proc.gvalue(G_EDIT) && proc.gvalue(G_DUAL) ? 1.0f : 0.0f; }, Gp(G_EDIT), 50.0f);
    group("PARTS", 591.0f, 773.0f);

    {   /* the display, the voices' lamps over it */
        const juce::Rectangle<float> r(801.0f, 545.0f, 326.0f, 84.0f);
        legends.push_back({"VOICES", {801.0f, STRIP - 41.0f, 54.0f, 14.0f}, 9.5f});
        for (int v = 0; v < MAXV; v++) {
            auto *l = add<Led>([this, v] {
                if (v >= (proc.gvalue(G_VOICES) ? 16 : 8))
                    return 0.0f;
                const float x = proc.voice[v].load();
                return x > 0.0f ? 0.25f + 0.75f * juce::jmin(1.0f, x * 1.3f) : 0.0f;
            });
            l->setBounds(juce::Rectangle<float>(20.0f, 18.0f).withCentre({874.0f + 16.0f * (float)v, STRIP - 34.0f}).toNearestInt());
        }
        auto *o = add<Oled>(*this);
        o->setBounds(r.toNearestInt());
        windows.push_back(r);
        spots.push_back({"DISPLAY", r.getCentre()});
        const float cw = (r.getWidth() - 12.0f) / 4.0f, ch = (r.getHeight() - 6.0f) / 2.0f;
        for (int i = 0; i < NCELLS; i++) {
            auto c = std::make_unique<Cell>(*this, i);
            c->setBounds(juce::Rectangle<float>(6.0f + cw * (float)(i % 4), 3.0f + ch * (float)(i / 4), cw, ch).toNearestInt());
            o->addAndMakeVisible(*c);
            live.push_back(c.get());
            comps.push_back(std::move(c));
        }
    }
    struct S { const char *tip, *name; int page; };
    static const S SS[8] = {{"PREV", "PREV", 0}, {"NEXT", "NEXT", 0}, {"PAGE PATCH", "PATCH", PG_PATCH}, {"PAGE KEYS", "KEYS", PG_KEYS}, {"PAGE CHORD", "CHORD", PG_CHORD}, {"PAGE GLOBAL", "GLOBAL", PG_GLOBAL}, {"VOICES", "16 VOICE", 0}, {"PANIC", "PANIC", 0}};
    for (int i = 0; i < 8; i++) {
        std::function<void()> f;
        std::function<float()> on = [] { return 0.0f; };
        Target t;
        if (SS[i].page > 0) {
            f = [this, i] { setPage(SS[i].page); };
            on = [this, i] { return pageNow == SS[i].page ? 1.0f : 0.0f; };
        } else if (i < 2)
            f = [this, i] { stepProgram(i ? 1 : -1); };
        else if (i == 6) {
            f = [this] { proc.setGlobal(G_VOICES, proc.gvalue(G_VOICES) ? 0 : 1); touch("VOICES", proc.gparam(G_VOICES)); };
            on = [this] { return proc.gvalue(G_VOICES) ? 1.0f : 0.0f; };
            t = Gp(G_VOICES);
        } else
            f = [this] { proc.command(SystemfehlerProcessor::C_PANIC); message("ALL NOTES OFF"); };
        auto *b = button(Btn::SMALL, SS[i].tip, SS[i].name, 1157.0f + 48.0f * (float)(i % 4), i < 4 ? 549.0f : 597.0f, f, on, t, 50.0f);
        b->arrow = i == 0 ? -1 : i == 1 ? 1 : 0;
    }
    button(Btn::REDKEY, "WRITE", "WRITE", 1356.0f, SY, [this] { writeDialog(); }, [] { return 0.0f; }, {}, 50.0f);
}

std::vector<szoom::Section> Panel::zoomSections() { return sections; }

/* ------------------------------------------------------------------------ the picture --- */
void Panel::paintBackground(juce::Graphics &g, float sc)
{
    using namespace juce;
    const Rectangle<float> all(0.0f, 0.0f, (float)W, (float)H), sheet = all.reduced(CHEEK, 0.0f);
    drawPanelFace(g, sheet, 9000);
    sfart::lampFalloff(g, sheet);
    drawWoodCheek(g, all.withWidth(CHEEK), false, 3);
    drawWoodCheek(g, all.withLeft((float)W - CHEEK), true, 5);
    for (float x : {CHEEK, (float)W - CHEEK}) {
        const bool left = x < 100.0f;
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.55f), x, 0.0f, Colours::transparentBlack, x + (left ? 12.0f : -12.0f), 0.0f, false));
        g.fillRect(left ? Rectangle<float>(x, 0.0f, 12.0f, (float)H) : Rectangle<float>(x - 12.0f, 0.0f, 12.0f, (float)H));
    }
    /* the print */
    for (auto &f : frames)
        drawSection(g, f.r, f.title);
    g.setColour(col::frame);
    for (auto &l : lines)
        g.drawLine(l, 1.4f);
    for (auto &l : legends)
        drawLegend(g, l.text, l.r, l.size);
    drawWordmark(g, {1391.0f, 543.0f, 112.0f, 17.0f}, "SYSTEM");
    drawWordmark(g, {1391.0f, 565.0f, 112.0f, 17.0f}, "FEHLER");
    drawTag(g, {1391.0f, 592.0f, 112.0f, 28.0f});
    for (auto &w : windows)
        drawSegWindow(g, w);
    /* a few years of use: worn round the knob played most, dust everywhere but on the parts */
    std::vector<Rectangle<float>> keepOut;
    std::vector<Point<float>> played;
    for (auto *c : getChildren()) {
        const auto o = c->getPosition().toFloat();
        if (auto *k = dynamic_cast<Knob *>(c)) {
            keepOut.push_back(k->cap().expanded(k->cap().getWidth() * 0.12f) + o);
            if (k->played)
                played.push_back(k->at);
        } else if (auto *b = dynamic_cast<Btn *>(c))
            keepOut.push_back(b->face().expanded(2.0f) + o);
        else if (dynamic_cast<Led *>(c) == nullptr)
            keepOut.push_back(c->getBounds().toFloat());
    }
    sfart::wear(g, sheet, 1.0f / jmax(1.0f, sc), played, keepOut);
    /* the knobs and buttons, each rendered a little different, with its shadow; what moves or glows they draw themselves */
    int seed = 1;
    for (auto *c : getChildren()) {
        const auto o = c->getPosition().toFloat();
        if (auto *k = dynamic_cast<Knob *>(c)) {
            drawKnobScale(g, k->dial() + o, -SWEEP * MathConstants<float>::pi, SWEEP * MathConstants<float>::pi, k->bipolar);
            sfart::knobBody(g, k->cap() + o, k->seed, sfart::BLACK);
        } else if (auto *b = dynamic_cast<Btn *>(c))
            if (b->rendered())
                sfart::buttonBody(g, b->face() + o, 1, false, seed++);
    }
}

void Panel::paint(juce::Graphics &g)
{
    float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    float full = sharp.full(sc);
    if (!keptTried) {
        keptTried = true;
        if (keptFace->img.isValid() && std::abs(keptFace->scale - full) < 0.01f) {
            background = keptFace->img;
            backgroundScale = full;
        }
    }
    if (sharp.remake(background, backgroundScale, full)) {
        backgroundScale = full;
        background = swtd::picture(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg, full);
        keptFace->img = background;
        keptFace->scale = full;
    }
    g.drawImage(background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale, [this](juce::Graphics &zg, float d) { paintBackground(zg, d); });
}

void Panel::timerCallback()
{
    if (onTick)
        onTick();
    clock = juce::Time::getMillisecondCounterHiRes() * 0.001;
    faultNow = proc.error.load();
    for (auto *l : live)
        l->poll();
    /* a knob moved from outside (a learned controller, the host's automation): its name and value on the display */
    if (int i = watch.poll(proc); i >= 0)
        if (auto *rp = dynamic_cast<juce::RangedAudioParameter *>(proc.getParameters()[i]))
            if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown() == false)
                touch(rp->getName(40).toUpperCase(), rp);
}

/* ============================================================================== the editor === */
SystemfehlerEditor::SystemfehlerEditor(SystemfehlerProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, SystemfehlerPanel::W, SystemfehlerPanel::H);
    zoom.setSections(panel.zoomSections());
    const double W = SystemfehlerPanel::W, H = SystemfehlerPanel::H;
    /* the window: never larger than the screen; the first time at most its own size and ~70 % of the screen (FL Studio
     * puts its own frame round it), after that as it was left */
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jlimit(0.4, 1.6, juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H));
    const double first = juce::jmin(1.0, 0.7 * area.getWidth() / W, 0.7 * area.getHeight() / H);
    const double keptScale = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet;
    setResizable(true, true);
    setResizeLimits((int)(W * 0.4), (int)(H * 0.4), (int)(W * juce::jmax(0.5, fit)), (int)(H * juce::jmax(0.5, fit)));
    getConstrainer()->setFixedAspectRatio(W / H);
    double s = keptSet ? keptScale : winsize::last("SYSTEMFEHLER", first);
    s = juce::jlimit(0.4, fit, s);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    help.withManual(kManual, "SYSTEMFEHLER");
    addAndMakeVisible(help);
    placeHelp();
    panel.onTick = [this] {                      /* zoomed, "?" and Ko-fi would lie on somebody else's knob: they step aside */
        if (const bool show = zoom.zoomedSection() < 0; show != help.isVisible()) {
            help.setVisible(show);
            placeHelp();
        }
    };
    swtd::fitToScreen(*this);
    tips.setFinder([](juce::Component &c, juce::Point<int>) -> swtd::Found {
        if (auto *k = dynamic_cast<Mover *>(&c))
            return k->tip();
        if (auto *b = dynamic_cast<Btn *>(&c))
            return b->tip();
        if (auto *l = dynamic_cast<LedList *>(&c))
            return l->tip();
        if (auto *l = dynamic_cast<Screen *>(&c))
            return l->tip();
        if (auto *l = dynamic_cast<Cell *>(&c))
            return l->tip();
        return {};
    });
    if (welcome::pending("SYSTEMFEHLER")) {
        welcome::Card::Info wi;
        wi.plugin = "SYSTEMFEHLER";
        wi.title = "SYSTEMFEHLER";
        wi.glow = sfui::col::cyan;
        for (int i = 1; i < NFACTORY && i <= 3; i++)
            wi.signature.add(juce::String(FACTORY[i].name).fromFirstOccurrenceOf("SIGNATURE ", false, false));
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<SystemfehlerEditor>(this)] {
            if (sp != nullptr)
                sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

/* "?" and Ko-fi: side by side in the head, on one height with the name and the voices' lamps */
void SystemfehlerEditor::placeHelp()
{
    const float w = (float)SystemfehlerPanel::W, h = (float)SystemfehlerPanel::H;
    help.kofiAt((HELPX + HELPD * 0.5f) / w, HELPY / h);
    help.place((HELPX - HELPD * 0.5f) / w, HELPY / h, 27.0f / w);
}

void SystemfehlerEditor::resized()
{
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    placeHelp();
    float s = (float)getWidth() / (float)SystemfehlerPanel::W;
    zoom.resized();
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("SYSTEMFEHLER", (double)s);
}

juce::AudioProcessorEditor *SystemfehlerProcessor::createEditor()
{
    auto *e = new SystemfehlerEditor(*this);
    return e;
}
