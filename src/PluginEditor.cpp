/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include "WindowSize.h"
#include "../common/SwtdPicture.h"

using namespace sfui;
using namespace sf;
using Panel = SystemfehlerPanel;

namespace
{
constexpr float KR = 23.5f, KS = 20.5f, KB = 26.5f, KE = 27.0f;   /* a knob's radius, a switch's, the big ones', VARIATION's */
constexpr float LS = 17.2f, LP = 14.6f, LT = 21.5f;   /* the legends' size; a switch's positions; the titles */
constexpr double SHOW_FOR = 1.6;                 /* a touched control's value on the display: seconds */
/* one grid: fourteen columns, three rows above, two in the strip, three below */
constexpr float COL = 108.0f, X0 = 44.0f, CHEEK = 26.0f;
constexpr float TU = 91.0f, R1 = 164.0f, R2 = 288.0f, R3 = 412.0f, D1 = 474.0f, S1 = 546.0f, S2 = 656.0f, D2 = 708.0f, TL = 733.0f, R4 = 806.0f, R5 = 930.0f, R6 = 1054.0f;
constexpr float SLY = 123.0f, TRAVEL = 118.0f;   /* a slider's middle under its section's second row's knobs; its cap's way */
constexpr float SEL0 = -1.66f, SEL1 = 1.66f;     /* a six-way switch's first and last place */
constexpr float KNOB0 = -2.36f, KNOB1 = 2.36f;
constexpr float HELPX = 1421.0f, HELPY = 39.0f, HELPD = 38.0f;   /* "?" and Ko-fi: the pair's middle, in the head's right */
inline float cx(float i) { return X0 + COL * (i + 0.5f); }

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
    bool sel = false;                            /* a switch of a few places */
    float R = KR;
    void paint(juce::Graphics &g) override
    {
        const float x = juce::jlimit(0.0f, 1.0f, shownPos);
        drawKnob(g, middle(), R, seed, lit, sel ? SEL0 + (SEL1 - SEL0) * x : KNOB0 + (KNOB1 - KNOB0) * x);
    }
    bool hitTest(int x, int y) override { return middle().getDistanceFrom({(float)x, (float)y}) <= R * KNOB_RING; }
};

/* VARIATION: an endless knob; a click steps on, a drag or the wheel turns it */
class Encoder : public Mover
{
public:
    using Mover::Mover;
    void paint(juce::Graphics &g) override { drawEncoder(g, middle(), KE, seed, lit); }
    bool hitTest(int x, int y) override { return middle().getDistanceFrom({(float)x, (float)y}) <= KE * 1.22f; }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (!rightClick && !e.mouseWasDraggedSinceMouseDown())
            if (auto *p = dynamic_cast<juce::AudioParameterInt *>(target())) {
                const int lo = p->getRange().getStart(), n = p->getRange().getEnd() - lo + 1;
                setInt(p, lo + (p->get() - lo + 1) % n);
                panel.touch(label, p);
            }
        Mover::mouseUp(e);
    }
    void mouseDoubleClick(const juce::MouseEvent &) override {}   /* (two clicks are two steps) */
};

class Fader : public Mover
{
public:
    Fader(Panel &p, Target t, juce::String lbl) : Mover(p, std::move(t), std::move(lbl)) { way = TRAVEL; }
    juce::Point<float> cap() const { return middle().translated(0.0f, TRAVEL * (0.5f - juce::jlimit(0.0f, 1.0f, shownPos))); }
    void paint(juce::Graphics &g) override { drawCap(g, cap(), seed, lit); }
    bool hitTest(int x, int y) override
    {
        return juce::Rectangle<float>(CAP_W + 4.0f, SLOT_H).withCentre(middle()).contains((float)x, (float)y);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        Mover::mouseDown(e);
        if (rightClick || held == nullptr)
            return;
        if (std::fabs(e.position.y - cap().y) > CAP_H * 0.5f + 3.0f) {   /* beside the cap: it comes to the finger */
            const float v = juce::jlimit(0.0f, 1.0f, 0.5f - (e.position.y - middle().y) / TRAVEL);
            setInt(held, (int)std::lround(held->convertFrom0to1(v)));
            startV = held->getValue();
            panel.touch(label, held);
            poll();
        }
    }
};

/* ------------------------------------------------------------------------------ a button --- */
class Btn : public juce::Component, public Panel::Live
{
public:
    Btn(std::function<void()> press, std::function<float()> on, juce::String lbl) : onPress(std::move(press)), level(std::move(on)), label(std::move(lbl)) { setRepaintsOnMouseActivity(true); }
    Target param;
    juce::Point<float> at;
    bool big = false;
    int seed = 1;
    juce::Rectangle<float> face() const { return juce::Rectangle<float>(big ? ERR_W : KEY_W, big ? ERR_H : KEY_H).withCentre(at - getPosition().toFloat()); }
    void paint(juce::Graphics &g) override { drawKey(g, face().getCentre(), big, lv, down, isMouseOver(), seed); }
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
    explicit Led(std::function<float()> l, float sz = 6.0f) : level(std::move(l)), size(sz) { setInterceptsMouseClicks(false, false); }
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

/* VARIATION's number; a click lists them by name */
class Digit : public juce::Component, public Panel::Live
{
public:
    Digit(Panel &p, Target t, juce::String lbl) : panel(p), target(std::move(t)), label(std::move(lbl)) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    Lit useful;
    void paint(juce::Graphics &g) override { drawDigit(g, getLocalBounds().toFloat().reduced(3.0f), n, lit); }
    void poll() override
    {
        const int k = intOf(target()) + 1;
        const bool l = !useful || useful();
        if (k != n || l != lit) {
            n = k;
            lit = l;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        auto *p = dynamic_cast<juce::AudioParameterInt *>(target());
        if (hostMenu(*this, e, p) || !p)
            return;
        juce::PopupMenu m;
        for (int i = p->getRange().getStart(); i <= p->getRange().getEnd(); i++)
            m.addItem(i + 1, static_cast<juce::RangedAudioParameter *>(p)->getText(p->convertTo0to1((float)i), 40), true, p->get() == i);
        juce::Component::SafePointer<Digit> sp(this);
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
    Target target;
    juce::String label;
    int n = 0;
    bool lit = true;
};

static void glassOver(juce::Graphics &g, juce::Rectangle<float> r)
{
    using namespace juce;
    /* smoked glass flush in the panel: the window lies in it softly, no edges; a hair of light round it */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.055f), r.getX(), r.getY(), Colours::transparentWhite, r.getX() + r.getWidth() * 0.45f, r.getBottom(), false));
    g.fillRect(r);
    g.setGradientFill(ColourGradient(Colours::transparentBlack, r.getX(), r.getBottom() - 8.0f, Colours::black.withAlpha(0.45f), r.getX(), r.getBottom(), false));
    g.fillRect(r);
    /* the pane's cut edges: dark where it meets the panel, the left and right ones catching the light, thin and uneven */
    g.setColour(Colours::black);
    g.drawRect(r, 1.0f);
    auto e = r.reduced(1.3f);
    ColourGradient v(Colours::white.withAlpha(0.55f), 0.0f, e.getY(), Colours::white.withAlpha(0.12f), 0.0f, e.getBottom(), false);
    v.addColour(0.35, Colours::white.withAlpha(0.22f));
    g.setGradientFill(v);
    g.fillRect(e.getX(), e.getY(), 0.6f, e.getHeight());
    v = ColourGradient(Colours::white.withAlpha(0.10f), 0.0f, e.getY(), Colours::white.withAlpha(0.42f), 0.0f, e.getBottom(), false);
    g.setGradientFill(v);
    g.fillRect(e.getRight() - 0.6f, e.getY(), 0.6f, e.getHeight());
    g.setColour(Colours::white.withAlpha(0.10f));
    g.fillRect(e.getX(), e.getY(), e.getWidth(), 0.5f);
}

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
            const float h = 5.0f + 22.0f * rn.nextFloat(), dx = rn.nextFloat() < 0.55f ? 0.0f : (rn.nextFloat() - 0.5f) * 46.0f * slip;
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
        auto in = r.reduced(16.0f, 10.0f);
        const int pg = panel.page();
        if (pg == Panel::PG_PLAY) {
            auto top = in.removeFromTop(31.0f);
            text(g, num, top.removeFromLeft(54.0f), 27.0f, Justification::centredLeft, 1.0f);
            text(g, name, top, 27.0f, Justification::centredLeft, 1.0f);
            text(g, line2, in.removeFromTop(22.0f), 17.5f, Justification::centredLeft, 0.74f);
            /* the wave: one or more turns of the sound, standing still on its rising edge */
            auto w = in.reduced(0.0f, 2.0f);
            g.setColour(col::oled.withAlpha(0.13f));
            g.drawHorizontalLine((int)w.getCentreY(), w.getX(), w.getRight());
            if (!wave.empty()) {
                Path p;
                for (size_t i = 0; i < wave.size(); i++) {
                    const float x = w.getX() + w.getWidth() * (float)i / (float)(wave.size() - 1), y = w.getCentreY() - wave[i] * w.getHeight() * 0.48f;
                    i ? p.lineTo(x, y) : p.startNewSubPath(x, y);
                }
                g.setColour(col::oled.withAlpha(0.20f));
                g.strokePath(p, PathStrokeType(4.2f, PathStrokeType::curved, PathStrokeType::rounded));
                g.setColour(col::oled);
                g.strokePath(p, PathStrokeType(1.5f, PathStrokeType::curved, PathStrokeType::rounded));
            }
        } else {
            static const char *const T[Panel::NPAGES] = {"", "PATCH", "KEYS", "CHORD MEMORY", "GLOBAL"};
            auto top = in.removeFromTop(19.0f);
            text(g, T[pg], top.removeFromLeft(140.0f), 16.0f, Justification::centredLeft, 0.72f);
            text(g, line2, top, 16.0f, Justification::centredRight, 1.0f);
            g.setColour(col::oled.withAlpha(0.25f));
            g.drawHorizontalLine((int)top.getBottom() + 2, r.getX() + 16.0f, r.getRight() - 16.0f);
        }
        /* the cells are children: the glass goes over them in paintOverChildren */
    }
    void paintOverChildren(juce::Graphics &g) override { glassOver(g, getLocalBounds().toFloat()); }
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
        juce::String s = panel.shown(), n = panel.proc.programName(part) + (panel.proc.edited(part) ? " *" : ""), l2 = s;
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
    bool still = false;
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
        r = r.reduced(5.0f, 1.0f);
        Oled::text(g, label, r.removeFromTop(14.0f), 12.5f, Justification::centredLeft, 0.66f);
        auto bar = r.removeFromBottom(4.0f).withTrimmedBottom(1.0f);
        Oled::text(g, value, r, 16.0f, Justification::centredLeft, 1.0f);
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
        setVisible(p != nullptr);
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
juce::String Panel::textOf(juce::RangedAudioParameter *p) const
{
    if (!p)
        return {};
    for (int part = 0; part < 2; part++)
        for (int i : {P_O1_WAVE, P_O2_WAVE, P_LFO_WAVE, P_F_TYPE, P_LFO_RATE, P_DC_TIME, P_HPF})
            if (p == proc.param(part, i)) {
                if (i == P_LFO_RATE && !proc.value(part, P_TSYNC)) {
                    const float hz = lfoHz(unit(proc.value(part, i)));
                    return juce::String(hz, hz < 10.0f ? 2 : hz < 100.0f ? 1 : 0) + " Hz";
                }
                int16_t v[NPARAM] = {};
                for (int k : {(int)P_MODEL, (int)P_O1_VAR, (int)P_O2_VAR, (int)P_LFO_VAR, (int)P_F_VAR, (int)P_TSYNC, (int)P_DC_TYPE, i})
                    v[k] = (int16_t)proc.value(part, k);
                char t[40];
                patchText(v, i, t, sizeof t);
                return t;
            }
    if (p == proc.gparam(G_TEMPO) && proc.hostBpm.load() > 0.0f)
        return "host " + juce::String(proc.hostBpm.load(), 1);
    return p->getCurrentValueAsText();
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
        {{"FEEDBACK", P_DC_FB, false}, {"PRE DELAY MS", P_RV_PRE, false}, {"AMP MODE", P_AMPMODE, false}, {"UNISON DETUNE", P_UNIDET, false}, {"VOICES", G_VOICES, true},
         {"VOICE SPREAD", G_SPREAD, true}, {"QUALITY", G_QUALITY, true}, {"SPLIT POINT", G_SPLIT, true}},
        {{"BEND RANGE", P_BEND_RNG, false}, {"BEND GAIN", P_BEND_GAIN, false}, {"TOUCH FILTER", P_AT_FILT, false}, {"TRANSPOSE", G_TRANSP, true}, {"KEY MODE", P_VMODE, false}, {"LEGATO", P_LEGATO, false}},
        {{"NOTE 1", P_CH1, false}, {"NOTE 2", P_CH2, false}, {"NOTE 3", P_CH3, false}, {"NOTE 4", P_CH4, false}, {"NOTE 5", P_CH5, false}, {"NOTE 6", P_CH6, false}, {"NOTE 7", P_CH7, false}, {"NOTE 8", P_CH8, false}},
        {{"MASTER TUNE", G_TUNE, true}, {"TEMPO", G_TEMPO, true}, {"VOICES", G_VOICES, true}, {"QUALITY", G_QUALITY, true}, {"VOICE SPREAD", G_SPREAD, true}, {"SPLIT POINT", G_SPLIT, true}}};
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
    using RP = juce::RangedAudioParameter;
    using J = juce::Justification;
    auto part = [this] { return proc.editPart(); };
    auto P = [this, part](int p) { return Target([this, part, p] { return proc.param(part(), p); }); };
    auto Gp = [this](int g) { return Target([this, g] { return proc.gparam(g); }); };
    auto legend = [this](const juce::String &t, float cx, float cy, float w = 106.0f, float size = LS, int box = 0) {
        legends.push_back({t, {cx - w * 0.5f, cy - 9.0f, w, 18.0f}, size, -1, J::centred, box});
    };
    auto title = [&](const juce::String &t, float cx, float cy, float w = 200.0f) { legend(t, cx, cy, w, LT); };
    int seeds = 1;
    auto place = [&](Mover *k, float cx, float cy, float w, float h) {
        k->at = {cx, cy};
        k->seed = seeds++;
        k->setBounds(juce::Rectangle<float>(w, h).withCentre({cx, cy}).toNearestInt());
    };
    enum Scale { NONE, ENDS, SIGNS, OFFS };
    /* a knob: its name above it, its scale's ends below */
    auto knob = [&](Target t, const juce::String &tipName, const juce::String &lbl, float cx, float cy, int pr = -1, Scale sc = ENDS, int box = 0, float r = KR) {
        auto *k = add<Knob>(*this, t, tipName);
        k->R = r;
        place(k, cx, cy, r * 4.9f, r * 4.9f);
        if (pr >= 0)
            k->useful = [this, pr] { return useful(pr); };
        if (lbl.isNotEmpty())
            legend(lbl, cx, cy - (box ? r : KR) * KNOB_RING - 15.5f, 106.0f, LS, box);   /* (one line along a row, whatever the knob's size) */
        for (int s : {-1, 1}) {                  /* (OFFS: "OFF" in its first end's place) */
            const juce::Point<float> e{cx + (float)s * r * 0.96f, cy + r * 1.50f};
            if (sc == OFFS && s < 0)
                legend("OFF", e.x - 3.0f, e.y + 2.0f, 30.0f, LP);
            else if (sc == ENDS || sc == OFFS)
                dots.push_back(e);
            else if (sc == SIGNS)
                legend(s < 0 ? juce::String::fromUTF8(u8"\u2212") : juce::String("+"), e.x + (float)s * 2.0f, e.y + 1.0f, 14.0f, LS);
        }
        return k;
    };
    /* a six-way switch: its places' names (or wave symbols) round it */
    auto sel = [&](Target t, const juce::String &tipName, const juce::String &lbl, float cx, float cy, const std::vector<juce::String> &names, int pr = -1, const std::vector<int> &icons = {}, bool narrow = false) {
        auto *k = knob(t, tipName, "", cx, cy, pr, NONE, 0, KS);
        k->sel = true;
        if (lbl.isNotEmpty())
            legend(lbl, cx, cy - 60.0f);
        const int n = (int)juce::jmax(names.size(), icons.size());
        for (int i = 0; i < n; i++) {
            const float a = SEL0 + (SEL1 - SEL0) * (float)i / (float)(n - 1), s = std::sin(a), c = -std::cos(a);
            dots.push_back({cx + s * 30.5f, cy + c * 30.5f});
            const float x = cx + s * 36.5f, y = cy + c * (39.5f + (std::fabs(s) < 0.5f ? 1.0f : 0.0f));
            if (!icons.empty())
                legends.push_back({{}, juce::Rectangle<float>(14.0f, 8.5f).withCentre({cx + s * 44.0f, cy + c * 42.0f}), 0.0f, icons[(size_t)i]});
            else if (narrow) {                   /* (a column of its own, walls on both sides: the outer names stand over and under their dots) */
                static const juce::Point<float> AT[3] = {{39.5f, 17.0f}, {39.0f, -28.5f}, {15.5f, -43.0f}};
                const auto q = AT[i < 3 ? i : 5 - i];
                legends.push_back({names[(size_t)i], juce::Rectangle<float>(34.0f, 16.0f).withCentre({cx + (i < 3 ? -q.x : q.x), cy + q.y}), LP, -1, J::centred});
            } else if (std::fabs(s) < 0.5f)
                legends.push_back({names[(size_t)i], {x + s * 9.0f - 20.0f, y - 8.0f, 40.0f, 16.0f}, LP, -1, J::centred});
            else
                legends.push_back({names[(size_t)i], {s < 0.0f ? x - 41.0f : x, y - 8.0f, 41.0f, 16.0f}, LP, -1, s < 0.0f ? J::centredRight : J::centredLeft});
        }
        return k;
    };
    auto button = [&](const juce::String &tipName, const juce::String &lbl, float cx, float cy, std::function<void()> press, std::function<float()> on, Target prm = {}, float w = 106.0f, float size = LS) {
        auto *b = add<Btn>(std::move(press), std::move(on), tipName);
        b->param = std::move(prm);
        b->at = {cx, cy};
        b->seed = seeds++;
        b->setBounds(juce::Rectangle<float>(KEY_W + 2.0f * KEY_MARGIN, KEY_H + 2.0f * KEY_MARGIN).withCentre({cx, cy}).toNearestInt());
        if (lbl.isNotEmpty())
            legend(lbl, cx, cy - 25.0f, w, size);
        return b;
    };
    auto toggle = [&](int p, const juce::String &tipName, const juce::String &lbl, float cx, float cy) {
        return button(tipName, lbl, cx, cy, [this, part, p, tipName] { proc.setValue(part(), p, proc.value(part(), p) ? 0 : 1); touch(tipName, proc.param(part(), p)); },
                      [this, part, p] { return proc.value(part(), p) && useful(p) ? 1.0f : 0.0f; }, P(p));
    };
    auto gtoggle = [&](int g, const juce::String &tipName, const juce::String &lbl, float cx, float cy) {
        return button(tipName, lbl, cx, cy, [this, g, tipName] { proc.setGlobal(g, proc.gvalue(g) ? 0 : 1); touch(tipName, proc.gparam(g)); }, [this, g] { return proc.gvalue(g) ? 1.0f : 0.0f; }, Gp(g));
    };
    auto fader = [&](int p, const juce::String &tipName, const juce::String &lbl, float cx, float cy) {
        auto *f = add<Fader>(*this, P(p), tipName);
        place(f, cx, cy, CAP_W * 2.7f, SLOT_H + 74.0f);
        f->useful = [this, p] { return useful(p); };
        slots.push_back({cx, cy});
        for (int i = 0; i <= 10; i++) {          /* the ticks, both sides */
            const float y = cy - TRAVEL * 0.5f + TRAVEL * (float)i / 10.0f, l = i % 5 == 0 ? 8.0f : 5.0f;
            for (float s : {-1.0f, 1.0f})
                lines.push_back({cx + s * 9.5f, y, cx + s * (9.5f + l), y});
        }
        legend(lbl, cx, cy + SLOT_H * 0.5f + 15.0f, 40.0f, LS);
        return f;
    };
    /* VARIATION: the number, the endless knob under it, a line between them */
    auto variation = [&](int p, const juce::String &tipName, float cx, float ya, float yb) {
        auto *d = add<Digit>(*this, P(p), tipName);
        d->setBounds(juce::Rectangle<float>(38.0f, 58.0f).withCentre({cx, ya - 5.0f}).toNearestInt());
        d->useful = [this, p] { return useful(p); };
        auto *e = add<Encoder>(*this, P(p), tipName);
        place(e, cx, yb, KE * 4.4f, KE * 4.4f);
        e->useful = [this, p] { return useful(p); };
        lines.push_back({cx, ya + 24.0f, cx, yb - 60.0f});
        legend("VARIATION", cx, yb - 50.0f, 80.0f, LP, 1);
    };
    auto rule = [this](float x, float y0, float y1) { lines.push_back({x, y0, x, y1}); };
    auto edge = [](float c) { return X0 + COL * c; };
    auto section = [this, edge](float c0, float c1, float y0, float y1, float ty, float tw) {   /* for the zoom: its area, its name's place */
        const float x0 = edge(c0), x1 = edge(c1), tx = (x0 + x1) * 0.5f;
        sections.push_back({{x0, y0, x1 - x0, y1 - y0}, {tx - tw * 0.5f, ty - 12.0f, tw, 24.0f}});
    };
    const float topA = 74.0f, topB = TL - 21.0f, lowB = (float)H - 8.0f;

    /* ---- the head: the name, the voices' lamps, "?" and Ko-fi */
    for (int v = 0; v < MAXV; v++) {
        auto *l = add<Led>([this, v] {
            if (v >= (proc.gvalue(G_VOICES) ? 16 : 8))
                return 0.0f;
            const float x = proc.voice[v].load();
            return x > 0.0f ? 0.25f + 0.75f * juce::jmin(1.0f, x * 1.3f) : 0.0f;
        }, 6.0f);
        l->setBounds(juce::Rectangle<float>(28.0f, 28.0f).withCentre({950.0f + 21.0f * (float)v + (v > 7 ? 10.0f : 0.0f), 39.0f}).toNearestInt());
    }
    legends.push_back({"VOICES", {860.0f, 30.0f, 74.0f, 18.0f}, LS, -1, J::centredRight});

    /* ---- LFO */
    title("LFO", edge(1.5f), TU);
    variation(P_LFO_VAR, "LFO VARIATION", cx(0), R1, R2);
    toggle(P_LFO_KTRIG, "KEY TRIG", "KEY TRIG", cx(0), R3 - 18.0f);
    toggle(P_LFO_TENV, "TRIG ENV", "TRIG ENV", cx(0), R3 + 34.0f);
    sel(P(P_LFO_WAVE), "LFO WAVE", "", cx(1), R1, {}, -1, {6, 2, 0, 1, 7, 8});
    knob(P(P_LFO_FADE), "FADE TIME", "FADE TIME", cx(1), R2);
    knob(P(P_LFO_RATE), "LFO RATE", "RATE", cx(1), R3);
    {
        auto *l = add<Led>([this, part] { return proc.lfo[part()].load(); }, 6.0f);
        l->setBounds(juce::Rectangle<float>(28.0f, 28.0f).withCentre({cx(1) - 36.0f, R3 - 43.0f}).toNearestInt());
    }
    knob(P(P_LFO_PITCH), "LFO PITCH", "PITCH", cx(2), R1, -1, SIGNS);
    knob(P(P_LFO_FILT), "LFO FILTER", "FILTER", cx(2), R2, -1, SIGNS);
    knob(P(P_LFO_AMP), "LFO AMP", "AMP", cx(2), R3, -1, SIGNS);
    section(0, 3, topA, D1, TU, 60.0f);

    /* ---- OSC 1, OSC 2 */
    for (int o = 0; o < 2; o++) {
        const float c = o ? 6.0f : 3.0f;
        const int b = o ? P_O2_VAR : P_O1_VAR;
        const juce::String n = o ? "OSC 2 " : "OSC 1 ";
        title(n.trim(), edge(c + 1.5f), TU);
        variation(b, n + "VARIATION", cx(c), R1, R2);
        sel(P(b + 1), n + "WAVE", "", cx(c + 1), R1, {}, b + 1, {0, 1, 2, 3, 4, 5});
        sel(P(b + 2), n + "OCTAVE", "", cx(c + 2), R1, {"64", "32", "16", "8", "4", "2"}, b + 2);
        knob(P(b + 3), n + "COLOR", "COLOR", cx(c + 1), R2, b + 3, ENDS, 2, KB);
        knob(P(b + 5), n + "COARSE TUNE", "COARSE TUNE", cx(c + 2), R2, b + 5, SIGNS);
        sel(P(b + 4), n + "COLOR MOD", "MOD", cx(c + 1), R3 + 4.0f, {"MAN", "LFO", "PITCH", "FILT", "AMP", "OSC 3"}, b + 4);
        knob(P(b + 6), n + "FINE TUNE", "FINE TUNE", cx(c + 2), R3, b + 6, SIGNS);
        lines.push_back({cx(c + 1), R1 + 30.0f, cx(c + 1), R2 - 60.0f});
        lines.push_back({cx(c + 1), R2 + 37.0f, cx(c + 1), R3 - 66.0f});
        section(c, c + 3, topA, D1, TU, 80.0f);
    }
    knob(P(P_O1_XMOD), "CROSS MOD", "CROSS MOD", cx(3), R3, P_O1_XMOD);
    toggle(P_O2_RING, "RING", "RING", cx(6), R3 - 18.0f);
    toggle(P_O2_SYNC, "SYNC", "SYNC", cx(6), R3 + 34.0f);

    /* ---- OSC 3, MIXER, PITCH */
    title("OSC 3 / SUB", cx(9), TU, 108.0f);
    sel(P(P_O3_WAVE), "OSC 3 WAVE", "", cx(9), R1, {"-2", "-1", "", "", "-1", "-2"}, P_O3_WAVE);
    legends.push_back({{}, juce::Rectangle<float>(14.0f, 8.5f).withCentre({cx(9) - 14.0f, R1 - 43.0f}), 0.0f, 6});
    legends.push_back({{}, juce::Rectangle<float>(14.0f, 8.5f).withCentre({cx(9) + 14.0f, R1 - 43.0f}), 0.0f, 2});
    knob(P(P_O3_COLOR), "OSC 3 COLOR", "COLOR", cx(9), R2, P_O3_COLOR, ENDS, 2, KB);
    lines.push_back({cx(9), R1 + 30.0f, cx(9), R2 - 60.0f});
    knob(P(P_O3_TUNE), "OSC 3 TUNE", "TUNE", cx(9), R3, P_O3_TUNE, SIGNS);
    section(9, 10, topA, D1, TU, 104.0f);
    title("MIXER", edge(11), TU);
    knob(P(P_MIX_1), "OSC 1 LEVEL", "OSC 1", cx(10), R1);
    knob(P(P_MIX_2), "OSC 2 LEVEL", "OSC 2", cx(11), R1);
    knob(P(P_MIX_3), "OSC 3 LEVEL", "OSC 3 / SUB", cx(10), R2, P_MIX_3);
    knob(P(P_MIX_N), "NOISE LEVEL", "NOISE", cx(11), R2, P_MIX_N);
    toggle(P_NOISE, "NOISE TYPE", "NOISE TYPE", cx(11), R3 - 2.0f);
    legend("LIT: WHITE", cx(11), R3 + 22.0f, 100.0f, LP);
    legend("UNLIT: PINK", cx(11), R3 + 38.0f, 100.0f, LP);
    knob(P(P_COND), "CONDITION", "CONDITION", cx(10), R3, -1, SIGNS);
    section(10, 12, topA, D1, TU, 80.0f);
    title("PITCH", edge(13), TU);
    knob(P(P_PE_INT), "PITCH ENV", "ENV", edge(13), R1, -1, SIGNS);
    fader(P_PE_A, "PITCH ATTACK", "A", cx(12) + 14.0f, R1 + SLY + 53.0f);
    fader(P_PE_D, "PITCH DECAY", "D", cx(13) - 14.0f, R1 + SLY + 53.0f);
    section(12, 14, topA, D1, TU, 80.0f);
    for (float c : {3.0f, 6.0f, 9.0f, 10.0f, 12.0f})
        rule(edge(c), topA + 6.0f, D1 - 8.0f);

    /* the envelopes' pictures over their sliders: what A, D, S and R do between KEY ON and KEY OFF */
    auto picture = [&](std::vector<float> x, float y, bool adsr) {
        juce::Path p;
        const float x0 = x[0] - 26.0f, hi = y - 9.0f, lo = y + 8.0f;
        p.startNewSubPath(x0, lo);
        if (adsr) {
            const float pk = (x[0] + x[1]) * 0.5f, sus = (x[1] + x[2]) * 0.5f, off = (x[2] + x[3]) * 0.5f, end = x[3] + 26.0f;
            p.quadraticTo(x[0] - 4.0f, hi + 1.0f, pk, hi);
            p.quadraticTo(x[1] - 10.0f, y, sus, y + 0.5f);
            p.lineTo(off, y + 0.5f);
            p.quadraticTo(off + 12.0f, lo - 1.0f, end, lo);
            for (float t : {pk, sus, off})
                lines.push_back({t, t == pk ? hi : y + 0.5f, t, lo + 4.0f});
        } else {
            const float pk = (x[0] + x[1]) * 0.5f;
            p.quadraticTo(x[0], hi + 1.0f, pk, hi);
            p.quadraticTo(x[1] - 8.0f, lo - 2.0f, x[1] + 26.0f, lo);
            lines.push_back({pk, hi, pk, lo + 4.0f});
        }
        drawn.push_back(p);
    };
    picture({cx(12) + 14.0f, cx(13) - 14.0f}, R1 + 58.0f, false);

    /* ================ the strip */
    button("ARPEGGIO", "ARPEGGIO", cx(0), S1 - 6.0f, [this, part] { proc.setValue(part(), P_ARP_ON, proc.value(part(), P_ARP_ON) ? 0 : 1); }, [this, part] { return proc.value(part(), P_ARP_ON) ? 1.0f : 0.0f; }, P(P_ARP_ON));
    sel(P(P_ARP_TYPE), "ARP TYPE", "TYPE", cx(1), S1, {"UP", "U+D", "DN", "DN", "U+D", "UP"});
    legend("1 OCT", cx(1) - 32.0f, S1 + 28.0f, 44.0f, LP);
    legend("2 OCT", cx(1) + 32.0f, S1 + 28.0f, 44.0f, LP);
    sel(P(P_ARP_STEP), "ARP STEP", "STEP", cx(2), S1, {"4", "8", "16", "4T", "8T", "16T"});
    knob(P(P_PORTA), "PORTAMENTO", "PORTAMENTO", cx(3), S1);
    toggle(P_LEGATO, "LEGATO", "LEGATO", cx(4), S1 - 6.0f);
    gtoggle(G_HOLD, "KEY HOLD", "KEY HOLD", cx(0), S2 + 6.0f);
    button("CHORD MEMORY", "CHORD MEMORY", cx(1), S2 + 6.0f, [this, part] {
        if (const int n = proc.learnChord(part())) {   /* (with keys held: this is the chord) */
            proc.setValue(part(), P_CHORD, 1);
            message("CHORD MEMORY  " + juce::String(n) + " notes");
            return;
        }
        proc.setValue(part(), P_CHORD, proc.value(part(), P_CHORD) ? 0 : 1);
        touch("CHORD MEMORY", proc.param(part(), P_CHORD));
    }, [this, part] { return proc.value(part(), P_CHORD) ? 1.0f : 0.0f; }, P(P_CHORD), 112.0f);
    gtoggle(G_VELOFF, "VELOCITY OFF", "VELOCITY OFF", cx(2), S2 + 6.0f);
    for (int s : {-1, 1})                        /* lit an octave off, blinking two or three */
        button("OCTAVE", s < 0 ? "DOWN" : "UP", cx(3) + (float)s * 26.0f, S2 + 6.0f, [this, s] { proc.setGlobal(G_OCTAVE, juce::jlimit(-3, 3, proc.gvalue(G_OCTAVE) + s)); touch("OCTAVE", proc.gparam(G_OCTAVE)); },
               [this, s] { const int o = proc.gvalue(G_OCTAVE) * s; return o == 1 || (o > 1 && std::fmod(now(), 0.6) < 0.3) ? 1.0f : 0.0f; }, Gp(G_OCTAVE), 50.0f);
    legend("OCTAVE", cx(3), S2 - 36.0f, 60.0f, LP);
    lines.push_back({cx(3) - 45.0f, S2 - 36.0f, cx(3) - 24.0f, S2 - 36.0f});
    lines.push_back({cx(3) + 24.0f, S2 - 36.0f, cx(3) + 45.0f, S2 - 36.0f});
    button("KEY MODE", "MONO", cx(4), S2 + 6.0f, [this, part] { proc.setValue(part(), P_VMODE, (proc.value(part(), P_VMODE) + 1) % 3); touch("KEY MODE", proc.param(part(), P_VMODE)); },
           [this, part] { const int m = proc.value(part(), P_VMODE); return m == VM_MONO || (m == VM_UNISON && std::fmod(now(), 0.6) < 0.3) ? 1.0f : 0.0f; }, P(P_VMODE));
    legend("BLINKS: UNISON", cx(4), S2 + 29.0f, 104.0f, LP);
    section(0, 5, D1, D2, D1 + 14.0f, 120.0f);

    {   /* the display and the row of buttons under it */
        const float x0 = edge(5) + 12.0f, x1 = edge(9) - 12.0f, y0 = D1 + 18.0f, h = 138.0f;
        auto *o = add<Oled>(*this);
        o->setBounds(juce::Rectangle<float>(x0, y0, x1 - x0, h).toNearestInt());
        const float cw = (x1 - x0 - 20.0f) / 4.0f, ch = 51.0f;
        for (int i = 0; i < NCELLS; i++) {
            auto c = std::make_unique<Cell>(*this, i);
            c->setBounds(juce::Rectangle<float>(10.0f + cw * (float)(i % 4), 32.0f + ch * (float)(i / 4), cw, ch).toNearestInt());
            o->addAndMakeVisible(*c);
            live.push_back(c.get());
            comps.push_back(std::move(c));
        }
        struct B { const char *tip, *name; int page; };
        static const B BS[8] = {{"PREV", "PREV", -1}, {"NEXT", "NEXT", -1}, {"WRITE", "WRITE", -1}, {"PAGE PATCH", "PATCH", PG_PATCH}, {"PAGE KEYS", "KEYS", PG_KEYS}, {"PAGE CHORD", "CHORD", PG_CHORD}, {"PAGE GLOBAL", "GLOBAL", PG_GLOBAL}, {"PANIC", "PANIC", -1}};
        for (int i = 0; i < 8; i++) {
            const float x = x0 + (x1 - x0) * ((float)i + 0.5f) / 8.0f;
            std::function<void()> f;
            if (BS[i].page > 0)
                f = [this, i] { setPage(BS[i].page); };
            else if (i < 2)
                f = [this, i] { stepProgram(i ? 1 : -1); };
            else if (i == 2)
                f = [this] { writeDialog(); };
            else
                f = [this] { proc.command(SystemfehlerProcessor::C_PANIC); message("ALL NOTES OFF"); };
            button(BS[i].tip, BS[i].name, x, S2 + 24.0f, f, [this, i] { return BS[i].page > 0 && pageNow == BS[i].page ? 1.0f : 0.0f; }, {}, 52.0f, LP);
        }
    }

    static const char *const MN[3] = {"SYSTEM", "ACHTER", "SECHSER"};
    for (int m = 0; m < 3; m++)
        button(juce::String("MODEL ") + MN[m], MN[m], cx(9.0f + (float)m), S1 + 6.0f, [this, part, m] { proc.setValue(part(), P_MODEL, m); touch("MODEL", proc.param(part(), P_MODEL)); },
               [this, part, m] { return proc.value(part(), P_MODEL) == m ? 1.0f : 0.0f; }, P(P_MODEL));
    auto header = [&](const juce::String &t, float x0, float x1, float y) {   /* a name in the middle of its line */
        const float tw = textWidth(font(Face::title, LS).withExtraKerningFactor(0.028f), t) * 0.5f + 9.0f, cx = (x0 + x1) * 0.5f;
        legend(t, cx, y, x1 - x0);
        lines.push_back({x0, y, cx - tw, y});
        lines.push_back({cx + tw, y, x1, y});
    };
    header("MODEL", edge(9) + 16.0f, edge(12) - 8.0f, S1 - 46.0f);
    struct Pm { const char *n; int dual, type; };
    static const Pm PM[3] = {{"PATCH", 0, -1}, {"LAYER", 1, PT_LAYER}, {"SPLIT", 1, PT_SPLIT}};
    for (int m = 0; m < 3; m++)
        button(juce::String("PARTS ") + PM[m].n, PM[m].n, cx(9.0f + (float)m), S2 + 6.0f, [this, m] {
            proc.setGlobal(G_DUAL, PM[m].dual);
            if (PM[m].type >= 0)
                proc.setGlobal(G_TYPE, PM[m].type);
            else
                proc.setGlobal(G_EDIT, 0);
        }, [this, m] { return proc.gvalue(G_DUAL) == PM[m].dual && (!PM[m].dual || proc.gvalue(G_TYPE) == PM[m].type) ? 1.0f : 0.0f; }, Gp(m ? G_TYPE : G_DUAL));
    header("PARTS", edge(9) + 16.0f, edge(12) - 8.0f, S2 - 42.0f);
    knob(Gp(G_VOLUME), "VOLUME", "VOLUME", cx(12), S1);
    knob(Gp(G_TEMPO), "TEMPO", "TEMPO", cx(13), S1);
    for (int m = 0; m < 2; m++)
        button(m ? "PANEL UPPER" : "PANEL LOWER", m ? "UPPER" : "LOWER", cx(12) + (m ? 26.0f : -26.0f), S2 + 6.0f, [this, m] { if (!m) { if (!proc.gvalue(G_DUAL)) proc.setGlobal(G_DUAL, 1); } proc.setGlobal(G_EDIT, m ? 0 : 1); },
               [this, m] { return proc.gvalue(G_EDIT) == (m ? 0 : 1) && (proc.gvalue(G_DUAL) || m) ? 1.0f : 0.0f; }, Gp(G_EDIT), 50.0f);
    legend("PANEL", cx(12), S2 - 36.0f, 60.0f, LP);
    lines.push_back({cx(12) - 45.0f, S2 - 36.0f, cx(12) - 21.0f, S2 - 36.0f});
    lines.push_back({cx(12) + 21.0f, S2 - 36.0f, cx(12) + 45.0f, S2 - 36.0f});
    knob(Gp(G_BALANCE), "BALANCE", "BALANCE", cx(13), S2 + 2.0f);
    section(9, 14, D1, D2, D1 + 14.0f, 120.0f);
    rule(edge(5), D1 + 14.0f, D2 - 10.0f);
    rule(edge(9), D1 + 14.0f, D2 - 10.0f);

    /* ================ below: FILTER */
    title("FILTER", edge(2.5f), TL);
    variation(P_F_VAR, "FILTER VARIATION", cx(0), R4, R5);
    knob(P(P_F_VEL), "FILTER VELOCITY SENS", "VELO SENS", cx(0), R6);
    knob(P(P_CUTOFF), "CUTOFF", "CUTOFF", cx(1), R4, -1, ENDS, 0, KB);
    lines.push_back({cx(1), R4 + 37.0f, cx(1), R5 - 68.0f});
    sel(P(P_F_TYPE), "FILTER TYPE", "", cx(1), R5 + 2.0f, {"24", "18", "12", "12", "18", "24"});
    legend("LPF", cx(1) - 21.0f, R5 - 56.0f, 40.0f, LP);
    legend("HPF", cx(1) + 21.0f, R5 - 56.0f, 40.0f, LP);
    knob(P(P_HPF), "HPF CUTOFF", "HPF CUTOFF", cx(1), R6);
    knob(P(P_RESO), "RESONANCE", "RESO", cx(2), R4);
    knob(P(P_F_ENV), "FILTER ENV", "ENV", cx(3), R4, -1, SIGNS);
    knob(P(P_F_KEY), "FILTER KEY", "KEY", cx(4), R4, -1, SIGNS);
    const char *EN[4] = {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"}, *EL[4] = {"A", "D", "S", "R"};
    auto adsr = [&](int p0, const juce::String &n, float xm, float w) {
        std::vector<float> x;
        for (int i = 0; i < 4; i++)
            x.push_back(xm + w * ((float)i - 1.5f));
        for (int i = 0; i < 4; i++)
            fader(p0 + i, n + EN[i], EL[i], x[(size_t)i], R4 + SLY + 53.0f);
        picture(x, R4 + 58.0f, true);
    };
    adsr(P_FA, "FILTER ", edge(3.5f), 76.0f);
    section(0, 5, topB, lowB, TL, 90.0f);

    /* ---- AMP */
    title("AMP", edge(6.5f), TL);
    knob(P(P_A_VEL), "AMP VELOCITY SENS", "VELO SENS", cx(5), R4);
    knob(P(P_TONE), "TONE", "TONE", cx(6), R4, -1, SIGNS);
    knob(P(P_LEVEL), "LEVEL", "LEVEL", cx(7), R4);
    adsr(P_AA, "AMP ", edge(6.5f), 76.0f);
    section(5, 8, topB, lowB, TL, 70.0f);

    /* ---- EFFECT, DELAY / CHORUS, REVERB */
    title("EFFECT", cx(8), TL, 106.0f);
    sel(P(P_FX_TYPE), "EFFECT TYPE", "", cx(8), R4, {"OD", "DS", "MT", "FZ", "CR", "PH"}, -1, {}, true);
    knob(P(P_FX_TONE), "EFFECT TONE", "TONE", cx(8), R5);
    knob(P(P_FX_DEPTH), "EFFECT DEPTH", "DEPTH", cx(8), R6, -1, OFFS);
    title("DELAY / CHO", cx(9), TL, 108.0f);
    sel(P(P_DC_TYPE), "DELAY CHORUS TYPE", "", cx(9), R4, {"DLY", "PAN", "C1", "C2", "FLG", "D+C"}, -1, {}, true);
    knob(P(P_DC_TIME), "DELAY CHORUS TIME", "TIME", cx(9), R5);
    knob(P(P_DC_LEVEL), "DELAY CHORUS LEVEL", "LEVEL", cx(9), R6, -1, OFFS);
    title("REVERB", cx(10), TL, 106.0f);
    sel(P(P_RV_TYPE), "REVERB TYPE", "", cx(10), R4, {"AMB", "RM", "H1", "H2", "PLT", "MOD"}, -1, {}, true);
    knob(P(P_RV_TIME), "REVERB TIME", "TIME", cx(10), R5);
    knob(P(P_RV_LEVEL), "REVERB LEVEL", "LEVEL", cx(10), R6, -1, OFFS);
    for (int i = 8; i < 11; i++)
        section((float)i, (float)i + 1, topB, lowB, TL, 100.0f);

    /* ---- BEND, MOD: how far the lever reaches; TEMPO SYNC */
    title("LEVER", edge(12), TL);
    toggle(P_TSYNC, "TEMPO SYNC", "TEMPO SYNC", cx(11), R4 - 2.0f);
    knob(P(P_BEND_RNG), "BEND RANGE", "BEND RANGE", cx(12), R4);
    fader(P_BS_PITCH, "BEND SENS PITCH", "", cx(11) - 23.0f, R4 + SLY + 53.0f);
    fader(P_BS_FILT, "BEND SENS FILTER", "", cx(11) + 27.0f, R4 + SLY + 53.0f);
    fader(P_MS_PITCH, "MOD SENS PITCH", "", cx(12) - 27.0f, R4 + SLY + 53.0f);
    fader(P_MS_FILT, "MOD SENS FILTER", "", cx(12) + 23.0f, R4 + SLY + 53.0f);
    header("BEND", cx(11) - 40.0f, cx(11) + 44.0f, R4 + 84.0f);
    header("MOD", cx(12) - 44.0f, cx(12) + 40.0f, R4 + 84.0f);
    legend("PITCH", cx(11) - 23.0f, R4 + SLY + 53.0f + SLOT_H * 0.5f + 15.0f, 50.0f, LP);
    legend("FILTER", cx(11) + 27.0f, R4 + SLY + 53.0f + SLOT_H * 0.5f + 15.0f, 50.0f, LP);
    legend("PITCH", cx(12) - 27.0f, R4 + SLY + 53.0f + SLOT_H * 0.5f + 15.0f, 50.0f, LP);
    legend("FILTER", cx(12) + 23.0f, R4 + SLY + 53.0f + SLOT_H * 0.5f + 15.0f, 50.0f, LP);
    section(11, 13, topB, lowB, TL, 80.0f);

    /* ---- ERROR: a loose contact somewhere behind it */
    /* (its title is drawn like the name on the head: paintBackground) */
    {
        auto *b = add<Btn>([this, part] { proc.setValue(part(), P_ERR_ON, proc.value(part(), P_ERR_ON) ? 0 : 1); touch("ERROR", proc.param(part(), P_ERR_ON)); },
                           [this, part] {
                               const double t = now();
                               auto h = [](int k) { uint32_t v = (uint32_t)k * 2654435761u; v ^= v >> 15; v *= 0x5bd1e995u; v ^= v >> 13; return (float)(v & 1023u) / 1023.0f; };
                               if (proc.value(part(), P_ERR_ON))   /* on: it burns, and drops out with every fault */
                                   return juce::jlimit(0.0f, 1.0f, 1.0f - fault() * (0.35f + 0.6f * h((int)(t * 20.0))));
                               /* off: every few seconds it tries */
                               const int sec = (int)(t / 3.7);
                               const double in = t - (double)sec * 3.7;
                               return in < 0.42 && h(sec) < 0.7f ? 0.10f + 0.5f * h((int)(t * 24.0) + 91) * (h((int)(t * 24.0)) < 0.6f ? 1.0f : 0.0f) : 0.0f;
                           }, "ERROR");
        b->param = P(P_ERR_ON);
        b->big = true;
        b->at = {cx(13), R4 - 4.0f};
        b->seed = seeds++;
        b->setBounds(juce::Rectangle<float>(ERR_W + 2.0f * KEY_MARGIN, ERR_H + 2.0f * KEY_MARGIN).withCentre(b->at).toNearestInt());
    }
    knob(P(P_ERR_AMT), "ERROR AMOUNT", "AMOUNT", cx(13), R5, -1, ENDS, 0, KB);
    section(13, 14, topB, lowB, TL, 90.0f);
    for (float c : {5.0f, 8.0f, 9.0f, 10.0f, 11.0f, 13.0f})
        rule(edge(c), topB + 6.0f, lowB - 6.0f);
}

std::vector<szoom::Section> Panel::zoomSections() { return sections; }

/* ------------------------------------------------------------------------ the picture --- */
void Panel::paintBackground(juce::Graphics &g, float sc)
{
    using namespace juce;
    const float w = (float)W - 2.0f * CHEEK;
    /* two sheets of the same metal, a hair of gap between them */
    const Rectangle<float> up(CHEEK, 0.0f, w, D2 - 1.0f), lo(CHEEK, D2 + 1.0f, w, (float)H - D2 - 1.0f);
    g.fillAll(Colours::black);
    drawPanelFace(g, up, sc, 4711);
    drawPanelFace(g, lo, sc, 815);
    for (auto &s : {up, lo}) {                   /* their broken edges */
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.20f), 0.0f, s.getY(), Colours::transparentWhite, 0.0f, s.getY() + 1.8f, false));
        g.fillRect(s.withHeight(1.8f));
        g.setGradientFill(ColourGradient(Colours::transparentBlack, 0.0f, s.getBottom() - 2.4f, Colours::black.withAlpha(0.5f), 0.0f, s.getBottom(), false));
        g.fillRect(s.withTop(s.getBottom() - 2.4f));
    }
    drawCheek(g, {0.0f, 0.0f, CHEEK, (float)H}, sc, 13, true);
    drawCheek(g, {(float)W - CHEEK, 0.0f, CHEEK, (float)H}, sc, 14, false);
    for (float x : {CHEEK, (float)W - CHEEK}) {  /* the cheeks stand higher: the left one shades the panel, the right one catches the lamp */
        const bool left = x < 100.0f;
        g.setColour(Colours::black.withAlpha(0.9f));
        g.fillRect(x - 0.9f, 0.0f, 1.8f, (float)H);
        g.setGradientFill(ColourGradient(left ? Colours::black.withAlpha(0.45f) : Colours::white.withAlpha(0.05f), x, 0.0f, left ? Colours::transparentBlack : Colours::transparentWhite, x + (left ? 14.0f : -16.0f), 0.0f, false));
        g.fillRect(left ? Rectangle<float>(x, 0.0f, 14.0f, (float)H) : Rectangle<float>(x - 16.0f, 0.0f, 16.0f, (float)H));
    }
    std::vector<Point<float>> screws;
    for (float x : {CHEEK * 0.5f, (float)W - CHEEK * 0.5f})
        for (float y : {38.0f, D2, (float)H - 38.0f})
            screws.push_back({x, y});
    for (auto &p : screws)
        drawScrew(g, p, 6.2f);
    drawWear(g, up.reduced(4.0f, 10.0f), 1.0f / jmax(1.0f, sc), 4242);
    drawWear(g, lo.reduced(4.0f, 10.0f), 1.0f / jmax(1.0f, sc), 99);

    /* the print */
    g.setColour(col::line.withAlpha(0.62f));
    for (float y : {74.0f, D1})
        g.drawLine(X0 - 6.0f, y, (float)W - X0 + 6.0f, y, 1.1f);
    g.setColour(col::line.withAlpha(0.80f));
    for (auto &l : lines)
        g.drawLine(l, 1.15f);
    for (auto &p : drawn)
        g.strokePath(p, PathStrokeType(1.5f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour(col::legend.withAlpha(0.92f));
    for (auto &d : dots)
        g.fillEllipse(Rectangle<float>(3.0f, 3.0f).withCentre(d));
    for (auto &l : legends) {
        if (l.icon >= 0) {
            g.setColour(col::legend);
            drawWaveIcon(g, l.r, l.icon, 1.35f);
            continue;
        }
        if (l.box) {
            const float tw = textWidth(font(Face::title, l.size).withExtraKerningFactor(0.028f), l.text);
            const auto b = l.r.withSizeKeepingCentre(tw + 14.0f, l.size + 2.5f);
            g.setColour(col::legend.withAlpha(l.box == 1 ? 0.85f : 0.94f));
            if (l.box == 1)
                g.drawRoundedRectangle(b, 2.2f, 1.1f);
            else
                g.fillRoundedRectangle(b, 1.6f);
        }
        drawLegend(g, l.text, l.r, l.size, l.just, l.box == 2 ? Colour(0xff17191c) : col::legend);
    }
    for (auto &s : slots)
        drawSlot(g, s);
    /* the name at the upper left; what it is beside it; the maker at the lower right */
    drawWordmark(g, {X0 + 4.0f, 23.0f, 470.0f, 31.0f}, "SYSTEMFEHLER");
    drawWordmark(g, {cx(13) - 36.0f, TL - 6.5f, 72.0f, 12.5f}, "ERROR");
    drawLegend(g, "POLYPHONIC SYNTHESIZER", {X0 + 496.0f, 30.0f, 220.0f, 18.0f}, LS, Justification::centredLeft, col::legend.withAlpha(0.85f));
    drawTag(g, {cx(13) - 44.0f, R6 - 4.0f, 88.0f, 40.0f});
    {   /* dust and fluff, between the parts */
        std::vector<Rectangle<float>> parts;
        for (auto *c : getChildren())
            if (auto *b = dynamic_cast<Btn *>(c))
                parts.push_back((b->face() + b->getPosition().toFloat()).expanded(3.0f));
            else if (auto *e = dynamic_cast<Encoder *>(c))
                parts.push_back(Rectangle<float>(KE * 2.3f, KE * 2.3f).withCentre(e->at));
            else if (auto *k = dynamic_cast<Knob *>(c))
                parts.push_back(Rectangle<float>(KB * 2.6f, KB * 2.6f).withCentre(k->at));
            else if (dynamic_cast<Led *>(c) == nullptr && dynamic_cast<Fader *>(c) == nullptr)
                parts.push_back(c->getBounds().toFloat().expanded(1.0f));
        for (auto &q : slots)
            parts.push_back(Rectangle<float>(CAP_W + 4.0f, SLOT_H + 6.0f).withCentre(q));
        std::vector<Rectangle<float>> print{{X0, 18.0f, 700.0f, 42.0f}, {cx(13) - 46.0f, R6 - 6.0f, 92.0f, 44.0f}, {HELPX - 40.0f, HELPY - 18.0f, 80.0f, 36.0f}};
        for (auto &l : legends) {
            const float tw = l.icon >= 0 ? l.r.getWidth() : textWidth(font(Face::title, l.size), l.text) * 1.05f + (l.box ? 14.0f : 0.0f);
            print.push_back(l.just == Justification::centredLeft || l.icon >= 0 ? l.r.withWidth(tw) : l.just == Justification::centredRight ? l.r.withLeft(l.r.getRight() - tw) : l.r.withSizeKeepingCentre(tw, l.r.getHeight()));
        }
        for (auto *c : getChildren())
            if (dynamic_cast<Led *>(c) != nullptr)
                print.push_back(Rectangle<float>(12.0f, 12.0f).withCentre(c->getBounds().toFloat().getCentre()));
        drawDust(g, up.reduced(2.0f, 3.0f), parts, print, 520, 4, 4711);
        drawDust(g, lo.reduced(2.0f, 3.0f), parts, print, 340, 2, 23);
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
        if (auto *l = dynamic_cast<Digit *>(&c))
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
