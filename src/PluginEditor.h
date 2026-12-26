/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
/* The editor: SYSTEMFEHLER's front panel, drawn at 1960 x 676 and scaled to the window (drag the corner). The panel
 * follows the prologue-16's: three rows of controls from the MASTER column over the oscillators, the mixer, the
 * filter, the envelopes and the LFO to the effects and the L.F. COMP with its meter, thin lines between the sections;
 * below them the voice modes, the arpeggiator, the display with its PROGRAM EDIT pages, the programs. Black hairline
 * aluminium, narrow orange-red wooden cheeks, tall
 * black knobs without a scale, chrome levers, flat smoked keys, red light. */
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
    static constexpr int W = 1960, H = 676;
    enum Page { PG_PLAY, PG_VOICE, PG_WHEEL, PG_LFO, PG_MULTI, PG_MODFX, PG_DELAY, PG_GLOBAL, NPAGES };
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
    juce::String shown() const;                  /* (what the display's top line says now; empty: nothing touched) */
    juce::String textOf(juce::RangedAudioParameter *p) const;   /* a value in words */
    juce::String multiName() const;
    void programMenu(juce::Rectangle<int> screen);
    void stepProgram(int d);
    void writeDialog();
    void setPage(int p);
    int page() const { return pageNow; }
    juce::RangedAudioParameter *cellParam(int i, juce::String &name) const;

private:
    void timerCallback() override;
    void build();
    void paintBackground(juce::Graphics &, float sc);

    struct Legend {
        juce::String text;
        juce::Rectangle<float> r;
        float size;
        int icon = -1;                           /* a wave symbol instead of text */
        juce::Justification just = juce::Justification::centred;
    };
    struct Slot {
        juce::Point<float> c;
        float h;
    };
    std::vector<Legend> legends;
    std::vector<Slot> slots;
    std::vector<juce::Line<float>> lines;        /* the print between the sections */
    std::vector<szoom::Section> sections;
    std::vector<juce::Rectangle<float>> keyRows;
    juce::Rectangle<float> vu;

    juce::String shownLabel, shownValue, msg;
    swtd::ParamWatch watch;                      /* (MIDI learn, host automation: shown as if turned by hand) */
    double shownAt = -10.0;
    int pageNow = PG_PLAY;
    sfui::Look look;
    std::vector<std::unique_ptr<juce::Component>> comps;
    std::vector<Live *> live;
    std::vector<juce::Component *> cells;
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
