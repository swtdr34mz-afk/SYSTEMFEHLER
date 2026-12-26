/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
/* The editor: the front panel, drawn at W x H and scaled to the window (drag the corner). The panel follows the
 * SYSTEM-8's sections, its two halves stood one above the other so that every control is large: LFO, OSC 1, OSC 2,
 * OSC 3, MIXER and PITCH on top, FILTER, AMP, the effects, the lever's settings and ERROR below, and between them the
 * strip with the arpeggiator, the display with its pages, the MODEL and the parts. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include "ui/Look.h"
#include "SectionZoom.h"
#include "SwtdWelcome.h"
#include "../common/SwtdPicture.h"

namespace swtdkeep { struct Face { juce::Image img; float scale = 0; }; }   /* the panel's picture, kept between windows */

class SystemfehlerPanel : public juce::Component, private juce::Timer
{
public:
    std::function<void()> onTick;                /* (the editor's, 30 times a second) */
    static constexpr int W = 1560, H = 640;   /* (as wide as PROBLEM 6) */
    enum Page { PG_PLAY, PG_PATCH, PG_KEYS, PG_CHORD, PG_GLOBAL, NPAGES };
    static constexpr int NCELLS = 8;
    explicit SystemfehlerPanel(SystemfehlerProcessor &);
    ~SystemfehlerPanel() override;
    void paint(juce::Graphics &) override;

    SystemfehlerProcessor &proc;
    szoom::Sharp sharp;
    std::vector<szoom::Section> zoomSections();

    struct Live {
        virtual ~Live() = default;
        virtual void poll() = 0;
    };
    /* a control touched: its name and value on the display for a moment */
    void touch(const juce::String &label, juce::RangedAudioParameter *p);
    void message(const juce::String &m);
    juce::String shown() const;                  /* (what the display's second line says now; empty: nothing touched) */
    juce::String textOf(juce::RangedAudioParameter *p) const;   /* a value in words */
    juce::String wordFor(juce::RangedAudioParameter *p, int value) const;
    std::vector<float> probe(int what, int part);   /* a small screen's picture */
    /* every control's name and place (the tests press them) */
    struct Spot { juce::String name; juce::Point<float> at; };
    std::vector<Spot> spots;
    void programMenu(juce::Rectangle<int> screen);
    void stepProgram(int d);
    void writeDialog();
    void setPage(int p);
    int page() const { return pageNow; }
    juce::RangedAudioParameter *cellParam(int i, juce::String &name) const;
    /* has this control anything to do right now? (MODEL switches parts of the panel off: their lights go out) */
    bool useful(int param) const;
    bool busy(int lfo) const;
    double now() const { return clock; }         /* (seconds; stands still for the snapshots) */
    float fault() const { return faultNow; }     /* how much ERROR is at work, 0..1 */

private:
    void timerCallback() override;
    void build();
    void paintBackground(juce::Graphics &, float sc);

    struct Legend {
        juce::String text;
        juce::Rectangle<float> r;
        float size;
    };
    struct Head { juce::String title; juce::Rectangle<float> r; float tw; };
    std::vector<Legend> legends;
    std::vector<Head> heads;
    std::vector<juce::Line<float>> lines, ticks;   /* (the knobs' middles; the sliders' scales) */
    std::vector<juce::Point<float>> dots, slots;
    std::vector<juce::Rectangle<float>> windows;   /* the displays' */
    juce::Rectangle<float> nameAt;
    std::vector<szoom::Section> sections;

    juce::String shownLabel, shownValue, msg;
    swtd::ParamWatch watch;                      /* (MIDI learn, host automation: shown as if turned by hand) */
    double shownAt = -10.0, clock = 0.0;
    float faultNow = 0.0f;
    int pageNow = PG_PLAY, lfoNow = 0;           /* (lfoNow: the LFO its section shows) */
    sfui::Look look;
    std::unique_ptr<sf::Engine> prober;
    std::vector<std::unique_ptr<juce::Component>> comps;
    std::vector<Live *> live;
    juce::Image background;
    juce::SharedResourcePointer<swtdkeep::Face> keptFace;
    bool keptTried = false;
    float backgroundScale = 0.0f;
    juce::Component::SafePointer<juce::AlertWindow> dialog;
    template <class T, class... A> T *add(A &&...a);
    friend class SystemfehlerEditor;
};

class SystemfehlerEditor : public juce::AudioProcessorEditor
{
public:
    explicit SystemfehlerEditor(SystemfehlerProcessor &);
    void resized() override;
    bool sized = false;
    SystemfehlerPanel &getPanel() { return panel; }
    const swtd::Tips &getTips() const { return tips; }
    void zoomTo(int section) { zoom.zoomTo(section); }

private:
    SystemfehlerProcessor &proc;
    juce::SharedResourcePointer<sfui::UiResources> resources;   // (before the panel: freed after it)
    SystemfehlerPanel panel;
    szoom::Driver zoom{*this, panel, (float)SystemfehlerPanel::W, (float)SystemfehlerPanel::H, sfui::col::legend, sfui::col::legend, &panel.sharp};
    swtd::Tips tips{this, "systemfehler", kTips};
    swtd::ValueEntry values{this, tips};
    void placeHelp();
    swtd::HelpButton help{"systemfehler"};
    std::unique_ptr<welcome::Card> welcomeCard;
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SystemfehlerEditor)
};
