/* SYSTEMFEHLER program tests (the plugin's processor, no editor) */
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "SwtdHelp.h"
#include <cstdio>
using namespace sf;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %d ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); fails++; } } while (0)

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    /* (the welcome card of a machine's first start would lie over the panel and take the clicks) */
    auto seen = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("SYSTEMFEHLER").getChildFile("welcome.txt");
    seen.getParentDirectory().createDirectory();
    seen.replaceWithText("seen");
    {   /* a fresh plugin is INIT, every value of it */
        SystemfehlerProcessor f;
        CHECK(f.getCurrentProgram() == 0, "a fresh plugin starts on program %d", f.getCurrentProgram());
        for (int i = 0; i < NPARAM; i++) CHECK(f.value(0, i) == PARAMS[i].def, "fresh: %s", PARAMS[i].id);
    }
    for (auto &t : kTips) {   /* every tooltip can be found: its key is spelled as describe() looks for it */
        auto k = juce::String(t.key).toUpperCase().replaceCharacters("_-/.:", "     ").retainCharacters("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 +>&").trim();
        CHECK(k == t.key, "tooltip key %s", t.key);
    }
    SystemfehlerProcessor p;
    /* the LOWER part, its type, split point and balance travel with a written patch; a single one switches it off */
    p.setGlobal(G_EDIT, 0);
    p.setGlobal(G_DUAL, 1);
    p.setGlobal(G_TYPE, PT_SPLIT);
    p.setGlobal(G_SPLIT, 55);
    p.setGlobal(G_BALANCE, 40);
    p.setValue(1, P_CUTOFF, 333);
    p.setProgramName(1, "PadB");
    CHECK(p.writeProgram(0, "zz test layer") >= 0, "could not write");
    p.setGlobal(G_DUAL, 0);
    CHECK(p.writeProgram(0, "zz test single") >= 0, "could not write");
    int layered = -1;
    for (int i = 0; i < p.getNumPrograms(); i++)
        if (p.getProgramName(i) == "zz test layer") layered = i;
    p.setGlobal(G_TYPE, 0);
    p.setGlobal(G_BALANCE, 64);
    p.setCurrentProgram(layered);
    CHECK(p.gvalue(G_DUAL) == 1 && p.gvalue(G_TYPE) == PT_SPLIT && p.gvalue(G_SPLIT) == 55 && p.gvalue(G_BALANCE) == 40, "layer came back as %d %d %d %d",
          p.gvalue(G_DUAL), p.gvalue(G_TYPE), p.gvalue(G_SPLIT), p.gvalue(G_BALANCE));
    CHECK(p.value(1, P_CUTOFF) == 333, "LOWER cutoff %d", p.value(1, P_CUTOFF));
    CHECK(p.programName(1) == "PadB", "LOWER name %s", p.programName(1).toRawUTF8());
    CHECK(!p.edited(0) && !p.edited(1), "loaded counts as edited");
    p.setCurrentProgram(1);                      /* one of the synth's own: single */
    CHECK(p.gvalue(G_DUAL) == 0, "a single patch left LOWER on");
    p.setCurrentProgram(layered);
    p.setGlobal(G_EDIT, 1);                      /* a patch loaded into LOWER leaves UPPER alone */
    p.setCurrentProgram(2);
    CHECK(p.gvalue(G_DUAL) == 1 && p.programName(0) == "zz test layer", "loading into LOWER changed UPPER");
    p.setGlobal(G_EDIT, 0);
    {   /* the project's state: saved, loaded into a fresh instance, everything the same */
        p.setValue(0, P_O1_COLOR, 700);
        juce::MemoryBlock mb;
        p.getStateInformation(mb);
        SystemfehlerProcessor q;
        q.setStateInformation(mb.getData(), (int)mb.getSize());
        int diff = 0;
        for (int part = 0; part < 2; part++)
            for (int i = 0; i < NPARAM; i++) diff += p.value(part, i) != q.value(part, i);
        for (int g = 0; g < NGLOBAL; g++) diff += p.gvalue(g) != q.gvalue(g);
        CHECK(diff == 0 && q.programName(0) == p.programName(0), "state: %d differ", diff);
    }
    {   /* the INIT program's values are the ones a parameter is born with */
        p.setCurrentProgram(0);
        for (int i = 0; i < NPARAM; i++) CHECK(p.value(0, i) == PARAMS[i].def, "init: %s", PARAMS[i].id);
    }
    {   /* a CC 74 moves nothing (it is MPE's slide), notes sound through the processor, editor opens and closes */
        p.setPlayConfigDetails(0, 2, 48000.0, 256);
        p.prepareToPlay(48000.0, 256);
        juce::AudioBuffer<float> b(2, 256);
        juce::MidiBuffer m;
        m.addEvent(juce::MidiMessage::controllerEvent(1, 74, 3), 0);
        m.addEvent(juce::MidiMessage::noteOn(1, 60, 0.9f), 0);
        float pk = 0;
        for (int i = 0; i < 40; i++) { p.processBlock(b, m); m.clear(); pk = juce::jmax(pk, b.getMagnitude(0, 256)); }
        CHECK(p.value(0, P_CUTOFF) == 1023 && pk > 0.05f, "cc 74 / note: %d %.3f", p.value(0, P_CUTOFF), pk);
        for (int i = 0; i < 3; i++) {
            std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
            auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
            CHECK(ed->getWidth() <= juce::jmin(1560, area.getWidth()) && ed->getHeight() <= area.getHeight(), "window %d x %d", ed->getWidth(), ed->getHeight());
        }
    }
    {   /* the panel: clicks and drags arrive where the print says they do */
        p.setCurrentProgram(0);
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        ed->setVisible(true);
        const float s = (float)ed->getWidth() / (float)SystemfehlerPanel::W;
        auto &panel = dynamic_cast<SystemfehlerEditor *>(ed.get())->getPanel();
        for (auto *c : ed->getChildren())        /* "?" and Ko-fi sit beside the maker's tag from the first moment, before any resize */
            if (dynamic_cast<swtd::HelpButton *>(c) != nullptr || dynamic_cast<swtd::KofiButton *>(c) != nullptr)
                CHECK(std::abs((float)c->getBounds().getCentreX() - 1481.0f * s) < 22.0f * s && std::abs((float)c->getBounds().getCentreY() - 601.0f * s) < 3.0f, "a help button at %d %d", c->getBounds().getCentreX(), c->getBounds().getCentreY());
        auto press = [&](const juce::String &name, float dy) {
            juce::Point<float> at(-1.0f, -1.0f);
            for (auto &sp : panel.spots) if (sp.name == name) { at = sp.at * s; break; }
            CHECK(at.x >= 0.0f, "no control called %s", name.toRawUTF8());
            auto *c = ed->getComponentAt(at);
            CHECK(c != nullptr && c != ed.get() && c != &panel, "nothing at %s", name.toRawUTF8());
            if (c == nullptr) return;
            const auto q = c->getLocalPoint(ed.get(), at);
            auto src = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            auto ev = [&](juce::Point<float> w) {
                return juce::MouseEvent(src, w, juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, c, c, now, q, now, 1, w != q);
            };
            c->mouseDown(ev(q));
            if (dy != 0.0f) c->mouseDrag(ev(q.translated(0.0f, dy)));
            c->mouseUp(ev(q.translated(0.0f, dy)));
        };
        struct K { const char *name; int param; };   /* every knob: up goes up, down comes down */
        const K knobs[] = {
            {"FADE TIME", P_LFO_FADE}, {"LFO RATE", P_LFO_RATE}, {"LFO PITCH", P_LFO_PITCH}, {"LFO FILTER", P_LFO_FILT}, {"LFO AMP", P_LFO_AMP},
            {"PITCH ENV", P_PE_INT}, {"PITCH ATTACK", P_PE_A}, {"PITCH DECAY", P_PE_D}, {"ERROR AMOUNT", P_ERR_AMT},
            {"OSC 1 WAVE", P_O1_WAVE}, {"OSC 1 COLOR", P_O1_COLOR}, {"OSC 1 COARSE TUNE", P_O1_COARSE}, {"OSC 1 FINE TUNE", P_O1_FINE}, {"CROSS MOD", P_O1_XMOD},
            {"OSC 2 WAVE", P_O2_WAVE}, {"OSC 2 COLOR", P_O2_COLOR}, {"OSC 2 COARSE TUNE", P_O2_COARSE}, {"OSC 2 FINE TUNE", P_O2_FINE},
            {"OSC 3 COLOR", P_O3_COLOR}, {"OSC 3 TUNE", P_O3_TUNE}, {"OSC 1 LEVEL", P_MIX_1}, {"OSC 2 LEVEL", P_MIX_2}, {"OSC 3 LEVEL", P_MIX_3}, {"NOISE LEVEL", P_MIX_N},
            {"FILTER TYPE", P_F_TYPE}, {"CUTOFF", P_CUTOFF}, {"RESONANCE", P_RESO}, {"HPF CUTOFF", P_HPF}, {"FILTER ENV", P_F_ENV}, {"FILTER KEY", P_F_KEY}, {"FILTER VELOCITY SENS", P_F_VEL},
            {"TONE", P_TONE}, {"LEVEL", P_LEVEL}, {"EFFECT TONE", P_FX_TONE}, {"EFFECT DEPTH", P_FX_DEPTH},
            {"DELAY CHORUS TIME", P_DC_TIME}, {"DELAY CHORUS FEEDBACK", P_DC_FB}, {"DELAY CHORUS LEVEL", P_DC_LEVEL}, {"REVERB TIME", P_RV_TIME}, {"REVERB LEVEL", P_RV_LEVEL},
            {"FILTER ATTACK", P_FA}, {"FILTER DECAY", P_FD}, {"FILTER SUSTAIN", P_FS}, {"FILTER RELEASE", P_FR}, {"AMP ATTACK", P_AA}, {"AMP DECAY", P_AD}, {"AMP SUSTAIN", P_AS}, {"AMP RELEASE", P_AR}, {"PORTAMENTO", P_PORTA}};
        for (auto &k : knobs) {
            const int d = PARAMS[k.param].def;
            press(k.name, -600.0f);
            CHECK(p.value(0, k.param) == PARAMS[k.param].hi, "%s: up went to %d", PARAMS[k.param].id, p.value(0, k.param));
            press(k.name, 1200.0f);
            CHECK(p.value(0, k.param) == PARAMS[k.param].lo, "%s: down went to %d", PARAMS[k.param].id, p.value(0, k.param));
            p.setValue(0, k.param, d);
        }
        struct B { const char *name; int param; };   /* every switch: on, off */
        const B switches[] = {{"KEY TRIG", P_LFO_KTRIG}, {"TRIG ENV", P_LFO_TENV}, {"RING", P_O2_RING}, {"SYNC", P_O2_SYNC}, {"NOISE TYPE", P_NOISE}, {"ARPEGGIO", P_ARP_ON},
                              {"LEGATO", P_LEGATO}, {"CHORD MEMORY", P_CHORD}, {"TEMPO SYNC", P_TSYNC}, {"ERROR", P_ERR_ON}};
        for (auto &b : switches) {
            const int d = p.value(0, b.param);
            press(b.name, 0.0f);
            CHECK(p.value(0, b.param) == !d, "%s: a click", PARAMS[b.param].id);
            press(b.name, 0.0f);
            CHECK(p.value(0, b.param) == d, "%s: a second click", PARAMS[b.param].id);
        }
        for (int k = 0; k < NLFO; k++) {         /* the section shows one LFO of four: its controls turn that one and no other */
            press("LFO " + juce::String(k + 1), 0.0f);
            press("LFO RATE", -600.0f);
            press("LFO WAVE #3", 0.0f);
            press("KEY TRIG", 0.0f);
            for (int i = 0; i < NLFO; i++) {
                const int q = lfoP(i, P_LFO_RATE), w = lfoP(i, P_LFO_WAVE), t = lfoP(i, P_LFO_KTRIG);
                CHECK((p.value(0, q) == 1023) == (i == k) && (p.value(0, w) == LW_SQR) == (i == k) && (p.value(0, t) == 1) == (i == k), "LFO %d on the panel, LFO %d: %d %d %d", k + 1, i + 1, p.value(0, q), p.value(0, w), p.value(0, t));
            }
            for (int q : {lfoP(k, P_LFO_RATE), lfoP(k, P_LFO_WAVE), lfoP(k, P_LFO_KTRIG)}) p.setValue(0, q, PARAMS[q].def);
        }
        press("LFO 1", 0.0f);
        for (int want : {2, 3, 0, 1}) {          /* VOICES: 16 to begin with, then round */
            press("VOICES", 0.0f);
            CHECK(p.gvalue(G_VOICES) == want, "VOICES %d, not %d", p.gvalue(G_VOICES), want);
        }
        const K lists[] = {{"LFO VARIATION", P_LFO_VAR}, {"LFO WAVE", P_LFO_WAVE}, {"ARP TYPE", P_ARP_TYPE}, {"ARP STEP", P_ARP_STEP}, {"OSC 1 VARIATION", P_O1_VAR}, {"OSC 1 OCTAVE", P_O1_OCT}, {"OSC 1 COLOR MOD", P_O1_MOD},
                           {"OSC 2 VARIATION", P_O2_VAR}, {"OSC 2 OCTAVE", P_O2_OCT}, {"OSC 2 COLOR MOD", P_O2_MOD}, {"OSC 3 WAVE", P_O3_WAVE}, {"FILTER VARIATION", P_F_VAR}, {"EFFECT TYPE", P_FX_TYPE}, {"DELAY CHORUS TYPE", P_DC_TYPE}, {"REVERB TYPE", P_RV_TYPE}};
        for (auto &l : lists) {                  /* a lamp clicked is that choice */
            const int d = p.value(0, l.param);
            for (int i = PARAMS[l.param].hi - PARAMS[l.param].lo; i >= 0; i--) {
                press(juce::String(l.name) + " #" + juce::String(i), 0.0f);
                CHECK(p.value(0, l.param) == PARAMS[l.param].lo + i, "%s: lamp %d gave %d", PARAMS[l.param].id, i, p.value(0, l.param));
            }
            p.setValue(0, l.param, d);
        }
        for (int m : {MD_ACHTER, MD_SECHSER, MD_SYSTEM}) {
            press(m == MD_ACHTER ? "MODEL ACHTER" : m == MD_SECHSER ? "MODEL SECHSER" : "MODEL SYSTEM", 0.0f);
            CHECK(p.value(0, P_MODEL) == m, "MODEL %d is %d", m, p.value(0, P_MODEL));
        }
        for (int want : {VM_MONO, VM_UNISON, VM_POLY}) {
            press("KEY MODE", 0.0f);
            CHECK(p.value(0, P_VMODE) == want, "KEY MODE %d, not %d", p.value(0, P_VMODE), want);
        }
        press("PARTS LAYER", 0.0f);            /* LAYER, the panel on LOWER: it edits that part, and only that */
        press("PANEL LOWER", 0.0f);
        CHECK(p.gvalue(G_DUAL) == 1 && p.gvalue(G_TYPE) == PT_LAYER && p.gvalue(G_EDIT) == 1, "LAYER and LOWER: %d %d %d", p.gvalue(G_DUAL), p.gvalue(G_TYPE), p.gvalue(G_EDIT));
        const int up = p.value(0, P_RESO);
        press("RESONANCE", -600.0f);
        CHECK(p.value(1, P_RESO) == 1023 && p.value(0, P_RESO) == up, "RESO on LOWER: %d, UPPER %d", p.value(1, P_RESO), p.value(0, P_RESO));
        press("PANEL LOWER", 0.0f);
        CHECK(p.gvalue(G_EDIT) == 0, "LOWER pressed again");
        press("PARTS SINGLE", 0.0f);
        CHECK(p.gvalue(G_DUAL) == 0 && p.gvalue(G_EDIT) == 0, "PATCH left LOWER on");
        p.setValue(1, P_RESO, PARAMS[P_RESO].def);
        press("OCTAVE UP", 0.0f);
        CHECK(p.gvalue(G_OCTAVE) == 1, "OCTAVE UP");
        press("OCTAVE DOWN", 0.0f);
        CHECK(p.gvalue(G_OCTAVE) == 0, "OCTAVE DOWN");
        {   /* CHORD MEMORY with a chord held: that chord is learned */
            juce::AudioBuffer<float> b(2, 256);
            juce::MidiBuffer m;
            for (int n : {50, 57, 60, 65}) m.addEvent(juce::MidiMessage::noteOn(1, n, 0.8f), 0);
            p.processBlock(b, m);
            press("CHORD MEMORY", 0.0f);
            CHECK(p.value(0, P_CHORD) == 1 && p.value(0, P_CH1) == 0 && p.value(0, P_CH1 + 1) == 7 && p.value(0, P_CH1 + 2) == 10 && p.value(0, P_CH1 + 3) == 15 && p.value(0, P_CH1 + 4) == CH_NONE,
                  "chord learned: %d: %d %d %d %d %d", p.value(0, P_CHORD), p.value(0, P_CH1), p.value(0, P_CH1 + 1), p.value(0, P_CH1 + 2), p.value(0, P_CH1 + 3), p.value(0, P_CH1 + 4));
            m.clear();
            for (int n : {50, 57, 60, 65}) m.addEvent(juce::MidiMessage::noteOff(1, n), 0);
            p.processBlock(b, m);
        }
        /* everything that can be moved says in a tooltip of its own what it does */
        auto *e = dynamic_cast<SystemfehlerEditor *>(ed.get());
        int told = 0;
        std::function<void(juce::Component &)> walk = [&](juce::Component &c) {
            const auto f = e->getTips().getFinder()(c, {});
            if (f.label.isNotEmpty() || f.param != nullptr) {
                auto t = e->getTips().describe(f.label);
                if (t.isEmpty() && f.param != nullptr) t = e->getTips().describe(f.param->getName(64));
                CHECK(t.isNotEmpty(), "no tooltip for %s / %s", f.label.toRawUTF8(), f.param ? f.param->getName(64).toRawUTF8() : "");
                told++;
            }
            for (auto *k : c.getChildren()) walk(*k);
        };
        for (int page = 0; page < 5; page++) {
            e->getPanel().setPage(page);
            walk(e->getPanel());
        }
        CHECK(told > 100, "only %d controls have a name", told);
    }
    for (auto n : {"zz test layer", "zz test single"})
        SystemfehlerProcessor::programFolder().getChildFile(juce::String(n) + ".systemfehler").deleteFile();
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
