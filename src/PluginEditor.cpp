/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
#include "PluginEditor.h"
#include <complex>
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include "WindowSize.h"
#include "../common/SwtdPicture.h"

using namespace sfui;
using namespace sf;
using Panel = SystemfehlerPanel;

namespace
{
/* the grid: four rows of sections (the envelopes' sliders two rows tall at the right), the strip under them */
constexpr float X0 = 44.0f, X1 = 1516.0f, CHEEK = 24.0f;
constexpr float ROWY[4] = {14.0f, 140.0f, 266.0f, 392.0f}, STRIP = 520.0f, MID = 60.0f, NAME = 99.0f;   /* (MID, NAME: the knobs' middle, their names', under a row's top) */
constexpr float KR = 19.0f, KB = 24.0f;          /* a knob's grip, CUTOFF's and COLOR's */
constexpr float GK = 74.0f;                      /* a knob's room */
constexpr float KEYS = 0.90f, ERRS = 0.80f;      /* the buttons' size against their pictures */
constexpr float FS = 0.86f, TRAVEL = 118.0f * FS;   /* the sliders' size, a cap's way */
constexpr float LS = 16.4f, LL = 15.0f, LT = 18.5f;   /* the print: names, lists, titles */
constexpr double SHOW_FOR = 1.6;                 /* a touched control's value on the display: seconds */
constexpr float A0 = -2.36f, A1 = 2.36f;         /* a knob's first and last angle */
constexpr float HELPX = 1481.0f, HELPY = 601.0f, HELPD = 34.0f;   /* "?" and Ko-fi beside the maker's tag: the pair's middle */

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
    float R = KR;
    void paint(juce::Graphics &g) override { drawKnob(g, middle(), R, seed, lit, A0 + (A1 - A0) * juce::jlimit(0.0f, 1.0f, shownPos)); }
    bool hitTest(int x, int y) override { return middle().getDistanceFrom({(float)x, (float)y}) <= R * KNOB_RING; }
};

class Fader : public Mover
{
public:
    Fader(Panel &p, Target t, juce::String lbl) : Mover(p, std::move(t), std::move(lbl)) { way = TRAVEL; }
    juce::Point<float> cap() const { return middle().translated(0.0f, TRAVEL * (0.5f - juce::jlimit(0.0f, 1.0f, shownPos))); }
    void paint(juce::Graphics &g) override
    {
        const auto c = cap();
        g.addTransform(juce::AffineTransform::scale(FS, FS, c.x, c.y));
        drawCap(g, c, seed, lit);
    }
    bool hitTest(int x, int y) override { return juce::Rectangle<float>(CAP_W * FS + 2.0f, SLOT_H * FS).withCentre(middle()).contains((float)x, (float)y); }
    void mouseDown(const juce::MouseEvent &e) override
    {
        Mover::mouseDown(e);
        if (rightClick || held == nullptr)
            return;
        if (std::fabs(e.position.y - cap().y) > CAP_H * FS * 0.5f + 3.0f) {   /* beside the cap: it comes to the finger */
            const float v = juce::jlimit(0.0f, 1.0f, 0.5f - (e.position.y - middle().y) / TRAVEL);
            setInt(held, (int)std::lround(held->convertFrom0to1(v)));
            startV = held->getValue();
            panel.touch(label, held);
            poll();
        }
    }
};

/* ------------------------------------------------------------------- a list, a lamp to each --- */
class LedList : public juce::Component, public Panel::Live
{
public:
    LedList(Panel &p, Target t, juce::String lbl, juce::StringArray n) : names(std::move(n)), panel(p), target(std::move(t)), label(std::move(lbl)) {}
    Lit useful;
    juce::StringArray names;
    float rowH = 13.0f, split = 0.0f;            /* (split: a second column begins here) */
    int rows = 0;                                /* how many to a column; 0: all in one */
    int perCol() const { return rows > 0 ? rows : names.size(); }
    juce::Rectangle<float> item(int i) const
    {
        auto r = getLocalBounds().toFloat();
        const int c = i / perCol();
        return {r.getX() + (c ? split : 0.0f), r.getY() + (r.getHeight() - rowH * (float)perCol()) * 0.5f + rowH * (float)(i % perCol()),
                c ? r.getWidth() - split : perCol() < names.size() ? split : r.getWidth(), rowH};
    }
    void paint(juce::Graphics &g) override
    {
        for (int i = 0; i < names.size(); i++) {
            const auto r = item(i);
            drawLed(g, {r.getX() + 6.0f, r.getCentreY()}, 4.4f, lit && i == n ? 1.0f : 0.0f);
            g.setColour(col::legend);
            g.setFont(font(Face::title, juce::jmin(LL, rowH * 1.04f)));
            g.drawText(names[i], r.withTrimmedLeft(13.0f), juce::Justification::centredLeft, false);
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
    enum Kind { PLAIN, CRACKED };
    Btn(Kind k, std::function<void()> press, std::function<float()> on, juce::String lbl) : kind(k), onPress(std::move(press)), level(std::move(on)), label(std::move(lbl)) { setRepaintsOnMouseActivity(true); }
    const Kind kind;
    Target param;
    juce::Point<float> at;
    int seed = 1;
    static juce::Rectangle<float> sizeOf(Kind k) { return k == CRACKED ? juce::Rectangle<float>(ERR_W * ERRS, ERR_H * ERRS) : juce::Rectangle<float>(KEY_W * KEYS, KEY_H * KEYS); }
    juce::Rectangle<float> face() const { return sizeOf(kind).withCentre(at - getPosition().toFloat()); }
    void paint(juce::Graphics &g) override
    {
        const auto c = face().getCentre();
        const float k = kind == CRACKED ? ERRS : KEYS;
        g.addTransform(juce::AffineTransform::scale(k, k, c.x, c.y));
        drawKey(g, c, kind == CRACKED, lv, down, isMouseOver(), seed);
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
    explicit Led(std::function<float()> l, float r = 4.6f) : level(std::move(l)), size(r) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &g) override { drawLed(g, getLocalBounds().toFloat().getCentre(), size, lv); }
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
            if (false)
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
    void paintOverChildren(juce::Graphics &g) override { drawGlass(g, getLocalBounds().toFloat()); }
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
                l2 << M[panel.proc.value(part, P_MODEL)] << ", " << juce::String(NVOICES[panel.proc.gvalue(G_VOICES) & 3]) + " voices" << ", " << K[panel.proc.value(part, P_VMODE)];
            }
        }
        const juce::String nr = juce::String(panel.proc.getCurrentProgram() + 1).paddedLeft('0', 3);
        bool ch = n != name || l2 != line2 || nr != num || pg != page;
        name = n;
        line2 = l2;
        num = nr;
        page = pg;
        if (pg == Panel::PG_PLAY) {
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
    enum What { WAVE1, WAVE2, CURVE, ENV_F, ENV_A };
    Screen(Panel &p, What w, Target t, juce::String lbl) : panel(p), what(w), target(std::move(t)), label(std::move(lbl)) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    Lit choice;                                  /* (has its list anything to choose, with this MODEL?) */
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        auto in = r.reduced(6.0f, 4.0f);
        if (what >= ENV_F) {
            Oled::drawWave(g, in, y, true);
            drawGlass(g, r);
            return;
        }
        const auto line = in.removeFromTop(15.0f);
        Oled::text(g, name, line, juce::jmin(13.5f, 13.4f * line.getWidth() / textWidth(font(Face::mono, 13.5f), name)), juce::Justification::centredLeft, 1.0f);
        if (what == CURVE) {                     /* (100 Hz, 1 and 10 kHz) */
            g.setColour(col::oled.withAlpha(0.10f));
            for (float f : {100.0f, 1000.0f, 10000.0f})
                g.drawVerticalLine((int)(in.getX() + in.getWidth() * std::log(f / 32.7f) / std::log(16000.0f / 32.7f)), in.getY() + 2.0f, in.getBottom());
        }
        Oled::drawWave(g, in.reduced(0.0f, 1.5f), y, what == CURVE);
        drawGlass(g, r);
    }
    void poll() override
    {
        const int part = panel.proc.editPart();
        static const int W1[] = {P_MODEL, P_O1_VAR, P_O1_WAVE, P_O1_COLOR}, W2[] = {P_MODEL, P_O2_VAR, P_O2_WAVE, P_O2_COLOR}, CV[] = {P_MODEL, P_F_VAR, P_F_TYPE, P_CUTOFF, P_RESO, P_HPF}, EF[] = {P_FA, P_FD, P_FS, P_FR}, EA[] = {P_AA, P_AD, P_AS, P_AR};
        const int *ids = what == WAVE1 ? W1 : what == WAVE2 ? W2 : what == CURVE ? CV : what == ENV_F ? EF : EA, n = what == CURVE ? 6 : 4;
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
        name = what >= ENV_F ? juce::String() : panel.textOf(target());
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
        for (int i : {(int)P_O1_WAVE, (int)P_O2_WAVE, (int)P_F_TYPE, (int)P_DC_TIME, (int)P_HPF, lfoP(0, P_LFO_WAVE), lfoP(1, P_LFO_WAVE), lfoP(2, P_LFO_WAVE), lfoP(3, P_LFO_WAVE),
                      lfoP(0, P_LFO_RATE), lfoP(1, P_LFO_RATE), lfoP(2, P_LFO_RATE), lfoP(3, P_LFO_RATE)})
            if (p == proc.param(part, i)) {
                if (i >= P_LFO_VAR && i < P_O1_VAR && (i - P_LFO_RATE) % (P_L2_VAR - P_LFO_VAR) == 0 && !proc.value(part, P_TSYNC)) {
                    const float hz = lfoHz(unit(value));
                    return juce::String(hz, hz < 10.0f ? 2 : hz < 100.0f ? 1 : 0) + " Hz";
                }
                int16_t v[NPARAM] = {};
                for (int k : {(int)P_MODEL, (int)P_O1_VAR, (int)P_O2_VAR, (int)P_LFO_VAR, (int)P_L2_VAR, (int)P_L3_VAR, (int)P_L4_VAR, (int)P_F_VAR, (int)P_TSYNC, (int)P_DC_TYPE, i})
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
    if (what >= Screen::ENV_F) {                 /* an envelope as its sliders stand: up, down to SUSTAIN, held, away */
        const int a = what == Screen::ENV_F ? P_FA : P_AA;
        const float A = unit(proc.value(part, a)), D = unit(proc.value(part, a + 1)), S = unit(proc.value(part, a + 2)), Rl = unit(proc.value(part, a + 3));
        std::vector<float> out;
        const float w[4] = {0.03f + 0.24f * A, 0.06f + 0.26f * D, 0.14f, 0.05f + 0.25f * Rl};
        for (int i = 0; i <= 160; i++) {
            float x = (float)i / 160.0f, v;
            if (x < w[0])
                v = (1.0f - std::exp(-2.2f * x / w[0])) / (1.0f - std::exp(-2.2f));
            else if ((x -= w[0]) < w[1])
                v = S + (1.0f - S) * std::exp(-4.0f * x / w[1]);
            else if ((x -= w[1]) < w[2])
                v = S + (1.0f - S) * std::exp(-4.0f);
            else
                v = (S + (1.0f - S) * std::exp(-4.0f)) * std::exp(-4.0f * (x - w[2]) / w[3]);
            out.push_back(-0.97f + 1.90f * v);
        }
        return out;
    }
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
        {{"AMP MODE", P_AMPMODE, false}, {"KEY MODE", P_VMODE, false}, {"UNI DETUNE", P_UNIDET, false}, {"SPREAD", G_SPREAD, true},
         {"AMP VELO", P_A_VEL, false}, {"AGE", P_COND, false}, {"PRE DELAY", P_RV_PRE, false}, {"TEMPO SYNC", P_TSYNC, false}},
        {{"BEND RANGE", P_BEND_RNG, false}, {"BEND GAIN", P_BEND_GAIN, false}, {"BEND PITCH", P_BS_PITCH, false}, {"BEND FILTER", P_BS_FILT, false},
         {"WHEEL PITCH", P_MS_PITCH, false}, {"WHEEL FILT", P_MS_FILT, false}, {"TOUCH FILT", P_AT_FILT, false}, {"TRANSPOSE", G_TRANSP, true}},
        {{"NOTE 1", P_CH1, false}, {"NOTE 2", P_CH2, false}, {"NOTE 3", P_CH3, false}, {"NOTE 4", P_CH4, false}, {"NOTE 5", P_CH5, false}, {"NOTE 6", P_CH6, false}, {"NOTE 7", P_CH7, false}, {"NOTE 8", P_CH8, false}},
        {{"MASTER TUNE", G_TUNE, true}, {"TEMPO", G_TEMPO, true}, {"BALANCE", G_BALANCE, true}, {"SPLIT POINT", G_SPLIT, true},
         {"QUALITY", G_QUALITY, true}, {"VELO OFF", G_VELOFF, true}, {"SPREAD", G_SPREAD, true}, {"VOICES", G_VOICES, true}}};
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
    auto LP = [this, part](int p) { return Target([this, part, p] { return proc.param(part(), lfoP(lfoNow, p)); }); };   /* (the LFO the panel shows) */
    auto legend = [this](const juce::String &t, float cx, float cy, float size = LS) { legends.push_back({t, {cx - 50.0f, cy - 9.0f, 100.0f, 18.0f}, size}); };
    int seeds = 1;
    /* a knob, its middle at x, y; its name under it. Round it its scale: the ends, or (steps) every place; the middle's tick where it goes both ways */
    auto knob = [&](Target t, const juce::String &tipName, const juce::String &lbl, float x, float y, Lit lit = {}, bool both = false, float r = KR) {
        int steps = 0;
        if (auto *p = dynamic_cast<juce::AudioParameterInt *>(t()))
            if (const int n = p->getRange().getEnd() - p->getRange().getStart() + 1; n <= 12)
                steps = n;
        auto *k = add<Knob>(*this, std::move(t), tipName);
        k->at = {x, y};
        k->R = r;
        k->seed = 3 + 5 * seeds++;
        k->useful = std::move(lit);
        k->setBounds(juce::Rectangle<float>(r * 4.9f, r * 4.9f).withCentre(k->at).toNearestInt());
        spots.push_back({tipName, k->at});
        auto dot = [&](float a) { dots.push_back(k->at.getPointOnCircumference(r * KNOB_RING + 4.6f, a)); };
        if (steps > 2)
            for (int i = 0; i < steps; i++)
                dot(A0 + (A1 - A0) * (float)i / (float)(steps - 1));
        else {
            dot(A0);
            dot(A1);
            if (both)
                lines.push_back({k->at.getPointOnCircumference(r * KNOB_RING + 3.2f, 0.0f), k->at.getPointOnCircumference(r * KNOB_RING + 7.4f, 0.0f)});
        }
        legend(lbl, x, y + NAME - MID);
        return k;
    };
    auto button = [&](Btn::Kind kind, const juce::String &tipName, const juce::String &lbl, float x, float y, std::function<void()> press, std::function<float()> on, Target prm = {}, float under = 19.0f) {
        auto *b = add<Btn>(kind, std::move(press), std::move(on), tipName);
        b->param = std::move(prm);
        b->at = {x, y};
        b->seed = seeds++;
        b->setBounds(Btn::sizeOf(kind).withCentre(b->at).expanded(KEY_MARGIN * (kind == Btn::CRACKED ? ERRS : KEYS)).toNearestInt());
        spots.push_back({tipName, b->at});
        if (lbl.isNotEmpty())
            legend(lbl, x, y + under);
        return b;
    };
    auto toggle = [&](Btn::Kind kind, int p, const juce::String &tipName, const juce::String &lbl, float x, float y, float under = 19.0f) {
        return button(kind, tipName, lbl, x, y, [this, part, p, tipName] { proc.setValue(part(), p, proc.value(part(), p) ? 0 : 1); touch(tipName, proc.param(part(), p)); },
                      [this, part, p] { return proc.value(part(), p) && useful(p) ? 1.0f : 0.0f; }, P(p), under);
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
    auto heading = [&](const juce::String &t, float x0, float x1, float y, float h) {   /* its name, a line from it to the section's end; and its place for the zoom */
        const float tw = textWidth(font(Face::title, LT).withExtraKerningFactor(0.05f), t);
        heads.push_back({t, {x0, y, x1 - x0, h}, tw});
        sections.push_back({{x0 - 4.0f, y, x1 - x0 + 8.0f, h}, {x0, y - 2.0f, tw + 14.0f, 20.0f}});
    };
    auto row = [&](float x0, float x1, float y, std::vector<Sec> secs) {
        const float gap = 20.0f;
        float total = -gap, all = 0.0f;
        std::vector<float> nat;
        for (auto &sc : secs) {
            float t = 0.0f;
            for (auto &it : sc.items)
                t += it.w;
            nat.push_back(t);
            all += t;
            total += t + gap;
        }
        jassert(total <= x1 - x0 + 0.5f);
        const float extra = x1 - x0 - total;
        float x = x0;
        for (size_t i = 0; i < secs.size(); i++) {
            const float sw = nat[i] + extra * nat[i] / all, step = (sw - nat[i]) / (float)secs[i].items.size();
            heading(secs[i].title, x, x + sw, y, 116.0f);
            float cx = x + step * 0.5f;
            for (auto &it : secs[i].items) {
                it.place(cx + it.w * 0.5f, y);
                cx += it.w + step;
            }
            x += sw + gap;
        }
    };
    auto K = [&](int p, const char *tip, const char *lbl, bool both = false, float w = 58.0f, float r = KR) {
        return Item{w, [=, &knob](float x, float y) { knob(P(p), tip, lbl, x, y + MID, use(p), both, r); }};
    };
    /* a choice: a lamp to each, a click takes it. under: its name; rows, split: in two columns */
    auto LT_ = [&](Target t, Lit lit, const char *tip, juce::StringArray names, float w, const char *under = nullptr, int rows = 0, float split = 0.0f, float rowH = 14.4f) {
        return Item{w, [=, this](float x, float y) {
                        auto *l = add<LedList>(*this, t, tip, names);
                        l->rowH = rowH;
                        l->rows = rows;
                        l->split = split;
                        l->useful = lit;
                        const int n = l->perCol();
                        l->setBounds(juce::Rectangle<float>(w - 1.0f, rowH * (float)n + 2.0f).withCentre({x + 1.0f, y + (under ? 57.0f : 65.0f)}).toNearestInt());
                        for (int i = 0; i < names.size(); i++)
                            spots.push_back({juce::String(tip) + " #" + juce::String(i), l->item(i).getCentre() + l->getPosition().toFloat()});
                        if (under)
                            legend(under, x, y + NAME);
                    }};
    };
    auto L = [&](int p, const char *tip, juce::StringArray names, float w, const char *under = nullptr, int rows = 0, float split = 0.0f, float rowH = 14.4f) { return LT_(P(p), use(p), tip, names, w, under, rows, split, rowH); };
    auto B = [&](int p, const char *tip, const char *lbl, float w = 48.0f) {
        return Item{w, [=, &toggle](float x, float y) { toggle(Btn::PLAIN, p, tip, lbl, x, y + MID, NAME - MID); }};
    };
    auto B2 = [&](int p, const char *tip, const char *lbl, int q, const char *tip2, const char *lbl2) {   /* two, one above the other */
        return Item{54.0f, [=, &toggle](float x, float y) {
                        toggle(Btn::PLAIN, p, tip, lbl, x, y + 34.0f, 20.0f);
                        toggle(Btn::PLAIN, q, tip2, lbl2, x, y + 79.0f, 20.0f);
                    }};
    };
    auto screen = [&](Screen::What wh, int p, const char *tip, juce::Rectangle<float> r) {
        auto *sc = add<Screen>(*this, wh, P(p), tip);
        sc->choice = wh >= Screen::ENV_F ? Lit([] { return false; }) : use(p);
        sc->setBounds(r.toNearestInt());
        windows.push_back(sc->getBounds().toFloat());
    };
    auto SCR = [&](Screen::What wh, int p, const char *tip, float w) {
        return Item{w, [=, &screen](float x, float y) { screen(wh, p, tip, juce::Rectangle<float>(w - 14.0f, 70.0f).withCentre({x, y + 63.0f})); }};
    };

    /* one order for the whole panel: lamps are choices, knobs are amounts, and they stand on one grid */
    auto KL = [&](int p, const char *tip, const char *lbl, bool both = false, float w = GK, float r = KR) {
        return Item{w, [=, &knob](float x, float y) { knob(LP(p), tip, lbl, x, y + MID, {}, both, r); }};
    };
    auto BL = [&](float x, float y, int p, const char *tip, const char *lbl) {
        button(Btn::PLAIN, tip, lbl, x, y, [this, part, p, tip] { const int q = lfoP(lfoNow, p); proc.setValue(part(), q, proc.value(part(), q) ? 0 : 1); touch(tip, proc.param(part(), q)); },
               [this, part, p] { return proc.value(part(), lfoP(lfoNow, p)) ? 1.0f : 0.0f; }, LP(p), 20.0f);
    };
    row(X0, X1, ROWY[0], {
        {"LFO", {Item{104.0f, [&, this](float x, float y) {   /* which one the section shows: lit; the others glimmer as they swing */
                       static const char *const N[4] = {"1", "2", "3", "4"};
                       for (int k = 0; k < NLFO; k++)
                           button(Btn::PLAIN, "LFO " + juce::String(k + 1), N[k], x + (k & 1 ? 24.0f : -24.0f), y + (k > 1 ? 79.0f : 34.0f), [this, k] { lfoNow = k; for (auto *l : live) l->poll(); message("LFO " + juce::String(k + 1)); },
                                  [this, k] { return lfoNow == k ? 1.0f : busy(k) ? 0.10f + 0.30f * proc.lfo[proc.editPart()][k].load() : 0.0f; }, {}, 20.0f);
                   }},
                   LT_(LP(P_LFO_WAVE), {}, "LFO WAVE", {"Sine", "Triangle", "Saw", "Square", "S + H", "Random"}, 74.0f), LT_(LP(P_LFO_VAR), {}, "LFO VARIATION", {"Plain", "Dual", "Reso"}, 60.0f, "TYPE"),
                   KL(P_LFO_RATE, "LFO RATE", "RATE", false, 82.0f, KB), KL(P_LFO_FADE, "FADE TIME", "FADE"), KL(P_LFO_PITCH, "LFO PITCH", "PITCH", true), KL(P_LFO_FILT, "LFO FILTER", "FILTER", true), KL(P_LFO_AMP, "LFO AMP", "AMP", true),
                   Item{62.0f, [&](float x, float y) { BL(x, y + 34.0f, P_LFO_KTRIG, "KEY TRIG", "KEY TRIG"); BL(x, y + 79.0f, P_LFO_TENV, "TRIG ENV", "TRIG ENV"); }}}},
        {"OSC 3 / SUB", {L(P_O3_WAVE, "OSC 3 WAVE", {"Sine -2", "Sine -1", "Sine", "Triangle", "Tri -1", "Tri -2"}, 74.0f), K(P_O3_COLOR, "OSC 3 COLOR", "COLOR", false, 82.0f, KB), K(P_O3_TUNE, "OSC 3 TUNE", "TUNE", true, GK)}},
        {"MIXER", {K(P_MIX_1, "OSC 1 LEVEL", "OSC 1", false, GK), K(P_MIX_2, "OSC 2 LEVEL", "OSC 2", false, GK), K(P_MIX_3, "OSC 3 LEVEL", "OSC 3", false, GK), K(P_MIX_N, "NOISE LEVEL", "NOISE", false, GK), B(P_NOISE, "NOISE TYPE", "WHITE", 56.0f)}}});

    /* ---- the two oscillators, one beside the other */
    auto osc = [&](int o) {
        const int b = o ? P_O2_VAR : P_O1_VAR;
        static const char *const T[2][8] = {{"OSC 1 VARIATION", "OSC 1 WAVE", "OSC 1 OCTAVE", "OSC 1 COLOR", "OSC 1 COLOR MOD", "OSC 1 COARSE TUNE", "OSC 1 FINE TUNE", "OSCILLATOR 1"},
                                            {"OSC 2 VARIATION", "OSC 2 WAVE", "OSC 2 OCTAVE", "OSC 2 COLOR", "OSC 2 COLOR MOD", "OSC 2 COARSE TUNE", "OSC 2 FINE TUNE", "OSCILLATOR 2"}};
        auto &t = T[o];
        Sec sc{t[7], {L(b, t[0], {"Analog", "Digital", "FM 2 Op", "FM 5 Op"}, 72.0f, "TYPE"), K(b + 1, t[1], "WAVE", false, 68.0f), SCR(o ? Screen::WAVE2 : Screen::WAVE1, b + 1, t[1], 110.0f),
                      L(b + 2, t[2], {"64'", "32'", "16'", "8'", "4'", "2'"}, 70.0f, "OCTAVE", 3, 36.0f, 17.0f), K(b + 3, t[3], "COLOR", false, 78.0f, KB),
                      L(b + 4, t[4], {"Manual", "Pitch Env", "Filter Env", "Amp Env", "Osc 3", "LFO 1", "LFO 2", "LFO 3", "LFO 4"}, 128.0f, "COLOR MOD", 5, 74.0f, 14.0f),
                      K(b + 5, t[5], "COARSE", true, 66.0f), K(b + 6, t[6], "FINE", true, 66.0f)}};
        if (o)
            sc.items.push_back(B2(P_O2_RING, "RING", "RING", P_O2_SYNC, "SYNC", "SYNC"));
        else
            sc.items.push_back(K(P_O1_XMOD, "CROSS MOD", "X-MOD", false, 64.0f));
        return sc;
    };
    row(X0, X1, ROWY[1], {osc(0), osc(1)});

    /* ---- the envelopes at the right, two rows tall: their pictures, their long sliders */
    const float EX = X1 - 434.0f, ey = ROWY[2], FY = ey + 164.0f, FW = 37.0f;
    auto fader = [&](int p, const char *tip, const char *lbl, float x) {
        auto *f = add<Fader>(*this, P(p), tip);
        f->at = {x, FY};
        f->seed = seeds++;
        f->useful = use(p);
        f->setBounds(juce::Rectangle<float>(CAP_W * FS * 2.5f, (SLOT_H + 60.0f) * FS).withCentre(f->at).toNearestInt());
        spots.push_back({tip, f->at});
        slots.push_back(f->at);
        for (int i = 0; i <= 10; i++) {          /* its scale: both sides, the ends and the middle longer */
            const float y = FY - TRAVEL * 0.5f + TRAVEL * (float)i / 10.0f, l = i % 5 == 0 ? 5.6f : 3.4f;
            for (float d : {-1.0f, 1.0f})
                ticks.push_back({x + d * 7.4f, y, x + d * (7.4f + l), y});
        }
        legend(lbl, x, ey + 238.0f, LT);
    };
    {
        const float w4 = 4.0f * FW + 10.0f, xp = EX, xa = X1 - w4, xf = xa - 20.0f - w4;
        heading("PITCH", xp, xp + 78.0f, ey, 246.0f);
        heading("FILTER ENV", xf, xf + w4, ey, 246.0f);
        heading("AMP ENV", xa, xa + w4, ey, 246.0f);
        knob(P(P_PE_INT), "PITCH ENV", "AMOUNT", xp + 39.0f, ey + 45.0f, use(P_PE_INT), true, 17.0f);
        fader(P_PE_A, "PITCH ATTACK", "A", xp + 39.0f - FW * 0.55f);
        fader(P_PE_D, "PITCH DECAY", "D", xp + 39.0f + FW * 0.55f);
        screen(Screen::ENV_F, P_FA, "FILTER ENV", {xf + 5.0f, ey + 28.0f, w4 - 10.0f, 50.0f});
        screen(Screen::ENV_A, P_AA, "AMP ENV", {xa + 5.0f, ey + 28.0f, w4 - 10.0f, 50.0f});
        static const char *const N[2][4] = {{"FILTER ATTACK", "FILTER DECAY", "FILTER SUSTAIN", "FILTER RELEASE"}, {"AMP ATTACK", "AMP DECAY", "AMP SUSTAIN", "AMP RELEASE"}}, *const LT4[4] = {"A", "D", "S", "R"};
        for (int i = 0; i < 4; i++) {
            fader(P_FA + i, N[0][i], LT4[i], xf + w4 * 0.5f + FW * 1.08f * ((float)i - 1.5f));
            fader(P_AA + i, N[1][i], LT4[i], xa + w4 * 0.5f + FW * 1.08f * ((float)i - 1.5f));
        }
    }
    const float XE = EX - 22.0f;

    row(X0, XE, ROWY[2], {
        {"FILTER", {L(P_F_VAR, "FILTER VARIATION", {"LPF / HPF", "Side Band", "Einser", "Achter", "Sechser", "Formant 2", "Formant 3", "Harmonic"}, 80.0f, nullptr, 0, 0.0f, 11.6f), K(P_F_TYPE, "FILTER TYPE", "TYPE", false, 68.0f),
                    SCR(Screen::CURVE, P_F_TYPE, "FILTER TYPE", 122.0f), K(P_CUTOFF, "CUTOFF", "CUTOFF", false, 80.0f, KB), K(P_RESO, "RESONANCE", "RESO", false, 67.0f), K(P_HPF, "HPF CUTOFF", "HPF", false, 67.0f), K(P_F_ENV, "FILTER ENV", "ENV", true, 67.0f),
                    K(P_F_KEY, "FILTER KEY", "KEY", true, 67.0f), K(P_F_VEL, "FILTER VELOCITY SENS", "VELO", false, 67.0f)}},
        {"AMP", {K(P_TONE, "TONE", "TONE", true, 67.0f), K(P_LEVEL, "LEVEL", "LEVEL", false, 67.0f)}},
        {"ERROR", {Item{62.0f, [&, this](float x, float y) {
                       button(Btn::CRACKED, "ERROR", "ON", x, y + MID, [this, part] { proc.setValue(part(), P_ERR_ON, proc.value(part(), P_ERR_ON) ? 0 : 1); touch("ERROR", proc.param(part(), P_ERR_ON)); },
                           [this, part] {
                               const double t = now();
                               auto h = [](int k) { uint32_t v = (uint32_t)k * 2654435761u; v ^= v >> 15; v *= 0x5bd1e995u; v ^= v >> 13; return (float)(v & 1023u) / 1023.0f; };
                               if (proc.value(part(), P_ERR_ON))   /* on: it burns, and drops out with every fault */
                                   return juce::jlimit(0.0f, 1.0f, 1.0f - fault() * (0.35f + 0.6f * h((int)(t * 20.0))));
                               /* off: every few seconds it tries */
                               const int sec = (int)(t / 3.7);
                               const double in = t - (double)sec * 3.7;
                               return in < 0.42 && h(sec) < 0.7f ? 0.10f + 0.5f * h((int)(t * 24.0) + 91) * (h((int)(t * 24.0)) < 0.6f ? 1.0f : 0.0f) : 0.0f;
                           }, P(P_ERR_ON), NAME - MID);
                   }},
                   K(P_ERR_AMT, "ERROR AMOUNT", "AMOUNT", false, 67.0f)}}});

    row(X0, XE, ROWY[3], {
        {"EFFECT", {L(P_FX_TYPE, "EFFECT TYPE", {"Overdrive", "Distortion", "Metal", "Fuzz", "Crusher", "Phaser"}, 76.0f), K(P_FX_TONE, "EFFECT TONE", "TONE", false, 67.0f), K(P_FX_DEPTH, "EFFECT DEPTH", "DEPTH", false, 67.0f)}},
        {"DELAY / CHORUS", {L(P_DC_TYPE, "DELAY CHORUS TYPE", {"Delay", "Pan Delay", "Chorus 1", "Chorus 2", "Flanger", "Dly + Cho"}, 76.0f), K(P_DC_TIME, "DELAY CHORUS TIME", "TIME", false, 67.0f),
                            K(P_DC_FB, "DELAY CHORUS FEEDBACK", "FEEDBK", false, 67.0f), K(P_DC_LEVEL, "DELAY CHORUS LEVEL", "LEVEL", false, 67.0f), B(P_TSYNC, "TEMPO SYNC", "SYNC", 50.0f)}},
        {"REVERB", {L(P_RV_TYPE, "REVERB TYPE", {"Ambience", "Room", "Hall 1", "Hall 2", "Plate", "Modulation"}, 82.0f), K(P_RV_TIME, "REVERB TIME", "TIME", false, 67.0f), K(P_RV_LEVEL, "REVERB LEVEL", "LEVEL", false, 67.0f)}},
        {"ARP", {B(P_ARP_ON, "ARPEGGIO", "ON", 48.0f), L(P_ARP_TYPE, "ARP TYPE", {"1 Oct Up", "1 Oct U/D", "1 Oct Dn", "2 Oct Dn", "2 Oct U/D", "2 Oct Up"}, 76.0f), L(P_ARP_STEP, "ARP STEP", {"1/4", "1/8", "1/16", "1/4 T", "1/8 T", "1/16 T"}, 54.0f)}}});

    /* ================ the strip: VOLUME and GLIDE, how it plays, MODEL and PARTS, the display, the patches */
    const float s0 = STRIP + 14.0f, B1 = STRIP + 31.0f, B3 = STRIP + 79.0f;
    knob(Gp(G_VOLUME), "VOLUME", "VOLUME", X0 + 28.0f, STRIP + 61.0f, {}, false, KB);
    knob(P(P_PORTA), "PORTAMENTO", "GLIDE", X0 + 100.0f, STRIP + 61.0f);
    const float g1 = X0 + 162.0f, gp = 52.0f;
    button(Btn::PLAIN, "KEY HOLD", "HOLD", g1, B1, [this] { proc.setGlobal(G_HOLD, proc.gvalue(G_HOLD) ? 0 : 1); touch("KEY HOLD", proc.gparam(G_HOLD)); }, [this] { return proc.gvalue(G_HOLD) ? 1.0f : 0.0f; }, Gp(G_HOLD));
    button(Btn::PLAIN, "KEY MODE", "MONO", g1 + gp, B1, [this, part] { proc.setValue(part(), P_VMODE, (proc.value(part(), P_VMODE) + 1) % 3); touch("KEY MODE", proc.param(part(), P_VMODE)); },
           [this, part] { const int m = proc.value(part(), P_VMODE); return m == VM_MONO || (m == VM_UNISON && std::fmod(now(), 0.6) < 0.3) ? 1.0f : 0.0f; }, P(P_VMODE));
    toggle(Btn::PLAIN, P_LEGATO, "LEGATO", "LEGATO", g1 + 2.0f * gp, B1);
    button(Btn::PLAIN, "CHORD MEMORY", "CHORD", g1, B3, [this, part] {
        if (const int n = proc.learnChord(part())) {   /* (with keys held: this is the chord) */
            proc.setValue(part(), P_CHORD, 1);
            message("CHORD MEMORY  " + juce::String(n) + " notes");
            return;
        }
        proc.setValue(part(), P_CHORD, proc.value(part(), P_CHORD) ? 0 : 1);
        touch("CHORD MEMORY", proc.param(part(), P_CHORD));
    }, [this, part] { return proc.value(part(), P_CHORD) ? 1.0f : 0.0f; }, P(P_CHORD));
    for (int s : {-1, 1})                        /* lit an octave off, blinking two or three */
        button(Btn::PLAIN, s < 0 ? "OCTAVE DOWN" : "OCTAVE UP", s < 0 ? "OCT -" : "OCT +", g1 + (s < 0 ? gp : 2.0f * gp), B3, [this, s] { proc.setGlobal(G_OCTAVE, juce::jlimit(-3, 3, proc.gvalue(G_OCTAVE) + s)); touch("OCTAVE", proc.gparam(G_OCTAVE)); },
               [this, s] { const int o = proc.gvalue(G_OCTAVE) * s; return o == 1 || (o > 1 && std::fmod(now(), 0.6) < 0.3) ? 1.0f : 0.0f; }, Gp(G_OCTAVE));
    const float g2 = g1 + 2.0f * gp + 72.0f, gm = 55.0f;
    static const char *const MN[3] = {"SYSTEM", "ACHTER", "SECHSER"};
    for (int m = 0; m < 3; m++)
        button(Btn::PLAIN, juce::String("MODEL ") + MN[m], MN[m], g2 + gm * (float)m, B1, [this, part, m] { proc.setValue(part(), P_MODEL, m); touch("MODEL", proc.param(part(), P_MODEL)); },
               [this, part, m] { return proc.value(part(), P_MODEL) == m ? 1.0f : 0.0f; }, P(P_MODEL));
    struct Pm { const char *n; int dual, type; };
    static const Pm PM[3] = {{"SINGLE", 0, -1}, {"LAYER", 1, PT_LAYER}, {"SPLIT", 1, PT_SPLIT}};
    for (int m = 0; m < 3; m++)
        button(Btn::PLAIN, juce::String("PARTS ") + PM[m].n, PM[m].n, g2 + gm * (float)m, B3, [this, m] {
            proc.setGlobal(G_DUAL, PM[m].dual);
            if (PM[m].type >= 0)
                proc.setGlobal(G_TYPE, PM[m].type);
            else
                proc.setGlobal(G_EDIT, 0);
        }, [this, m] { return proc.gvalue(G_DUAL) == PM[m].dual && (!PM[m].dual || proc.gvalue(G_TYPE) == PM[m].type) ? 1.0f : 0.0f; }, Gp(m ? G_TYPE : G_DUAL));
    button(Btn::PLAIN, "PANEL LOWER", "LOWER", g2 + 3.0f * gm + 9.0f, B3, [this] {   /* (the panel on the LOWER part; pressed again: on UPPER) */
        const bool lower = proc.gvalue(G_EDIT) == 0;
        if (lower && !proc.gvalue(G_DUAL))
            proc.setGlobal(G_DUAL, 1);
        proc.setGlobal(G_EDIT, lower ? 1 : 0);
    }, [this] { return proc.gvalue(G_EDIT) && proc.gvalue(G_DUAL) ? 1.0f : 0.0f; }, Gp(G_EDIT));
    button(Btn::PLAIN, "VOICES", "VOICES", g2 + 3.0f * gm + 9.0f, B1, [this] { proc.setGlobal(G_VOICES, (proc.gvalue(G_VOICES) + 1) & 3); touch("VOICES", proc.gparam(G_VOICES)); }, [this] { return (float)proc.gvalue(G_VOICES) / 3.0f; }, Gp(G_VOICES));

    const float dx = g2 + 3.0f * gm + 52.0f, dw = 408.0f;
    {   /* the display, the voices' lamps under it */
        const juce::Rectangle<float> r(dx, s0 - 4.0f, dw, 82.0f);
        for (int v = 0; v < MAXV; v++) {
            auto *l = add<Led>([this, v] {
                if (v >= NVOICES[proc.gvalue(G_VOICES) & 3])
                    return 0.0f;
                const float x = proc.voice[v].load();
                return x > 0.0f ? 0.25f + 0.75f * juce::jmin(1.0f, x * 1.3f) : 0.0f;
            }, 3.4f);                              /* (two rows of 32) */
            l->setBounds(juce::Rectangle<float>(12.0f, 10.0f).withCentre({dx + dw * ((float)(v % 32) + 0.5f) / 32.0f, STRIP + (v < 32 ? 98.0f : 108.0f)}).toNearestInt());
        }
        auto *o = add<Oled>(*this);
        o->setBounds(r.toNearestInt());
        windows.push_back(o->getBounds().toFloat());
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
    static const S SS[10] = {{"PREV", "PREV", 0}, {"NEXT", "NEXT", 0}, {"WRITE", "WRITE", 0}, {"INIT", "INIT", 0}, {"PANIC", "PANIC", 0},
                             {"PAGE VOICE", "VOICE", PG_PATCH}, {"PAGE KEYS", "KEYS", PG_KEYS}, {"PAGE CHORD", "NOTES", PG_CHORD}, {"PAGE GLOBAL", "GLOBAL", PG_GLOBAL}, {nullptr, nullptr, 0}};
    const float g3 = dx + dw + 38.0f;
    for (int i = 0; i < 9; i++) {
        std::function<void()> f;
        std::function<float()> on = [] { return 0.0f; };
        if (SS[i].page > 0) {
            f = [this, i] { setPage(SS[i].page); };
            on = [this, i] { return pageNow == SS[i].page ? 1.0f : 0.0f; };
        } else if (i < 2)
            f = [this, i] { stepProgram(i ? 1 : -1); };
        else if (i == 2)
            f = [this] { writeDialog(); };
        else if (i == 3)
            f = [this] { proc.setCurrentProgram(0); };
        else
            f = [this] { proc.command(SystemfehlerProcessor::C_PANIC); message("ALL NOTES OFF"); };
        button(Btn::PLAIN, SS[i].tip, SS[i].name, g3 + 50.0f * (float)(i % 5) + (i > 4 ? 25.0f : 0.0f), i < 5 ? B1 : B3, f, on);
    }
    nameAt = {g3 + 4.0f * 50.0f + 34.0f, STRIP + 24.0f, 0.0f, 0.0f};
    nameAt.setRight(X1);
    nameAt.setHeight(26.0f);
}

/* does LFO k move anything? */
bool Panel::busy(int k) const
{
    const int part = proc.editPart(), cm = CM_LFO + k;
    for (int p : {P_LFO_PITCH, P_LFO_FILT, P_LFO_AMP})
        if (std::abs(proc.value(part, lfoP(k, p))) > 6)
            return true;
    return proc.value(part, lfoP(k, P_LFO_TENV)) || proc.value(part, P_O1_MOD) == cm || proc.value(part, P_O2_MOD) == cm;
}

std::vector<szoom::Section> Panel::zoomSections() { return sections; }

/* ------------------------------------------------------------------------ the picture --- */
void Panel::paintBackground(juce::Graphics &g, float sc)
{
    using namespace juce;
    const Rectangle<float> sheet(CHEEK, 0.0f, (float)W - 2.0f * CHEEK, (float)H);
    g.fillAll(Colours::black);
    drawPanelFace(g, sheet, sc, 4711);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.20f), 0.0f, 0.0f, Colours::transparentWhite, 0.0f, 1.8f, false));
    g.fillRect(sheet.withHeight(1.8f));
    drawCheek(g, {0.0f, 0.0f, CHEEK, (float)H}, sc, 13, true);
    drawCheek(g, {(float)W - CHEEK, 0.0f, CHEEK, (float)H}, sc, 14, false);
    for (float x : {CHEEK, (float)W - CHEEK}) {  /* the cheeks stand higher: the left one shades the panel, the right one catches the lamp */
        const bool left = x < 100.0f;
        g.setColour(Colours::black.withAlpha(0.9f));
        g.fillRect(x - 0.9f, 0.0f, 1.8f, (float)H);
        g.setGradientFill(ColourGradient(left ? Colours::black.withAlpha(0.45f) : Colours::white.withAlpha(0.05f), x, 0.0f, left ? Colours::transparentBlack : Colours::transparentWhite, x + (left ? 14.0f : -16.0f), 0.0f, false));
        g.fillRect(left ? Rectangle<float>(x, 0.0f, 14.0f, (float)H) : Rectangle<float>(x - 16.0f, 0.0f, 16.0f, (float)H));
    }
    for (float x : {CHEEK * 0.5f, (float)W - CHEEK * 0.5f})
        for (float y : {34.0f, (float)H * 0.5f, (float)H - 34.0f})
            drawScrew(g, {x, y}, 5.6f);
    /* every section a plate of its own, the strip below them one long one */
    int n = 0;
    for (auto &h : heads)
        drawPlate(g, h.r.expanded(7.5f, 0.0f).withTop(h.r.getY() - 6.5f).withBottom(h.r.getBottom() > 490.0f ? STRIP - 9.0f : h.r.getBottom() - 0.5f), sc, 900 + 37 * n++);
    drawPlate(g, Rectangle<float>::leftTopRightBottom(X0 - 7.5f, STRIP + 1.0f, X1 + 7.5f, (float)H - 4.5f), sc, 77);
    drawWear(g, sheet.reduced(14.0f, 9.0f), 1.0f / jmax(1.0f, sc), 4242);

    /* the print */
    for (auto &h : heads) {
        g.setColour(col::legend);
        g.setFont(font(Face::title, LT).withExtraKerningFactor(0.05f));
        g.drawText(h.title, h.r.withHeight(18.0f).withWidth(h.tw + 20.0f).translated(0.0f, -1.0f), Justification::centredLeft, false);
        g.setColour(col::line.withAlpha(0.42f));
        g.fillRect(Rectangle<float>::leftTopRightBottom(h.r.getX() + h.tw + 9.0f, h.r.getY() + 7.6f, h.r.getRight(), h.r.getY() + 8.7f));
    }
    g.setColour(col::legend.withAlpha(0.62f));
    for (auto &t : ticks)
        g.drawLine(t, 0.9f);
    g.setColour(col::legend.withAlpha(0.85f));
    for (auto &l : lines)
        g.drawLine(l, 1.3f);
    for (auto &d : dots)
        g.fillEllipse(Rectangle<float>(2.3f, 2.3f).withCentre(d));
    for (auto &l : legends)
        drawLegend(g, l.text, l.r, l.size);
    for (auto &q : slots) {
        Graphics::ScopedSaveState ss(g);
        g.addTransform(AffineTransform::scale(FS, FS, q.x, q.y));
        drawSlot(g, q);
    }
    drawWordmark(g, nameAt, "SYSTEMFEHLER");
    const Rectangle<float> tag(nameAt.getX(), HELPY - 14.0f, 124.0f, 28.0f);
    drawTag(g, tag);
    for (auto &w : windows)
        drawWindow(g, w);
    /* dust and fluff, between the parts */
    std::vector<Rectangle<float>> parts, print{nameAt.expanded(6.0f), tag.expanded(4.0f), {HELPX - 40.0f, HELPY - 18.0f, 80.0f, 36.0f}};
    for (auto *c : getChildren()) {
        const auto o = c->getPosition().toFloat();
        if (auto *b = dynamic_cast<Btn *>(c))
            parts.push_back((b->face() + o).expanded(3.0f));
        else if (auto *k = dynamic_cast<Knob *>(c))
            parts.push_back(Rectangle<float>(k->R * 2.7f, k->R * 2.7f).withCentre(k->at));
        else if (auto *f = dynamic_cast<Fader *>(c))
            parts.push_back(Rectangle<float>(CAP_W * FS + 4.0f, (SLOT_H + 6.0f) * FS).withCentre(f->at));
        else if (dynamic_cast<Led *>(c) != nullptr)
            print.push_back(Rectangle<float>(10.0f, 10.0f).withCentre(c->getBounds().toFloat().getCentre()));
        else
            parts.push_back(c->getBounds().toFloat().expanded(1.0f));
    }
    for (auto &l : legends)
        print.push_back(l.r.withSizeKeepingCentre(textWidth(font(Face::title, l.size), l.text) * 1.05f, l.r.getHeight()));
    for (auto &h : heads)
        print.push_back(h.r.withHeight(18.0f).withWidth(h.tw + 10.0f));
    drawDust(g, sheet.reduced(2.0f, 3.0f), parts, print, 700, 4, 4711);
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
        wi.glow = sfui::col::light;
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
