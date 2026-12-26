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
            CHECK(ed->getWidth() <= juce::jmin(1600, area.getWidth()) && ed->getHeight() <= area.getHeight(), "window %d x %d", ed->getWidth(), ed->getHeight());
        }
    }
    {   /* the panel: clicks and drags arrive where the print says they do */
        p.setCurrentProgram(0);
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        ed->setVisible(true);
        const float s = (float)ed->getWidth() / 1600.0f;
        auto col = [](int c) { return 44.0f + 108.0f * ((float)c + 0.5f); };
        const float R1 = 164, R2 = 288, R3 = 412, S1 = 546, S2 = 656, R4 = 806, R5 = 930, R6 = 1054;
        for (auto *c : ed->getChildren())        /* "?" and Ko-fi sit in the head from the first moment, before any resize */
            if (dynamic_cast<swtd::HelpButton *>(c) != nullptr || dynamic_cast<swtd::KofiButton *>(c) != nullptr)
                CHECK(std::abs((float)c->getBounds().getCentreX() - 1432.0f * s) < 40.0f * s && std::abs((float)c->getBounds().getCentreY() - 39.0f * s) < 4.0f, "a help button at %d %d", c->getBounds().getCentreX(), c->getBounds().getCentreY());
        auto press = [&](float x, float y, float dy) {
            const juce::Point<float> at(x * s, y * s);
            auto *c = ed->getComponentAt(at);
            CHECK(c != nullptr && c != ed.get(), "nothing at %.0f %.0f", x, y);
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
        struct K { float x, y; int param; };     /* every knob: up goes up, down comes down */
        const K knobs[] = {
            {col(1), R2, P_LFO_FADE}, {col(1), R3, P_LFO_RATE}, {col(2), R1, P_LFO_PITCH}, {col(2), R2, P_LFO_FILT}, {col(2), R3, P_LFO_AMP}, {col(1), R1, P_LFO_WAVE},
            {col(4), R1, P_O1_WAVE}, {col(5), R1, P_O1_OCT}, {col(4), R2, P_O1_COLOR}, {col(4), R3 + 4, P_O1_MOD}, {col(5), R2, P_O1_COARSE}, {col(5), R3, P_O1_FINE}, {col(3), R3, P_O1_XMOD},
            {col(7), R1, P_O2_WAVE}, {col(8), R1, P_O2_OCT}, {col(7), R2, P_O2_COLOR}, {col(7), R3 + 4, P_O2_MOD}, {col(8), R2, P_O2_COARSE}, {col(8), R3, P_O2_FINE},
            {col(9), R1, P_O3_WAVE}, {col(9), R2, P_O3_COLOR}, {col(9), R3, P_O3_TUNE}, {col(10), R1, P_MIX_1}, {col(11), R1, P_MIX_2}, {col(10), R2, P_MIX_3}, {col(11), R2, P_MIX_N}, {col(10), R3, P_COND},
            {44 + 108 * 13, R1, P_PE_INT}, {col(1), S1, P_ARP_TYPE}, {col(2), S1, P_ARP_STEP}, {col(3), S1, P_PORTA},
            {col(1), R4, P_CUTOFF}, {col(1), R5 + 2, P_F_TYPE}, {col(1), R6, P_HPF}, {col(0), R6, P_F_VEL}, {col(2), R4, P_RESO}, {col(3), R4, P_F_ENV}, {col(4), R4, P_F_KEY},
            {col(5), R4, P_A_VEL}, {col(6), R4, P_TONE}, {col(7), R4, P_LEVEL}, {col(8), R4, P_FX_TYPE}, {col(8), R5, P_FX_TONE}, {col(8), R6, P_FX_DEPTH},
            {col(9), R4, P_DC_TYPE}, {col(9), R5, P_DC_TIME}, {col(9), R6, P_DC_LEVEL}, {col(10), R4, P_RV_TYPE}, {col(10), R5, P_RV_TIME}, {col(10), R6, P_RV_LEVEL}, {col(12), R4, P_BEND_RNG}, {col(13), R5, P_ERR_AMT}};
        for (auto &k : knobs) {
            const int d = PARAMS[k.param].def;
            press(k.x, k.y, -600.0f);
            CHECK(p.value(0, k.param) == PARAMS[k.param].hi, "%s: up went to %d", PARAMS[k.param].id, p.value(0, k.param));
            press(k.x, k.y, 1200.0f);
            CHECK(p.value(0, k.param) == PARAMS[k.param].lo, "%s: down went to %d", PARAMS[k.param].id, p.value(0, k.param));
            p.setValue(0, k.param, d);
        }
        struct B { float x, y; int param; };     /* every switch: on, off */
        const B switches[] = {{col(0), R3 - 18, P_LFO_KTRIG}, {col(0), R3 + 34, P_LFO_TENV}, {col(6), R3 - 18, P_O2_RING}, {col(6), R3 + 34, P_O2_SYNC}, {col(11), R3 - 2, P_NOISE}, {col(0), S1 - 6, P_ARP_ON},
                              {col(4), S1 - 6, P_LEGATO}, {col(1), S2 + 6, P_CHORD}, {col(11), R4 - 2, P_TSYNC}, {col(13), R4 - 4, P_ERR_ON}};
        for (auto &b : switches) {
            const int d = p.value(0, b.param);
            press(b.x, b.y, 0.0f);
            CHECK(p.value(0, b.param) == !d, "%s: a click", PARAMS[b.param].id);
            press(b.x, b.y, 0.0f);
            CHECK(p.value(0, b.param) == d, "%s: a second click", PARAMS[b.param].id);
        }
        for (int v = 0; v < 4; v++) {            /* VARIATION: a click steps on, round and round */
            const int prm = v == 0 ? P_LFO_VAR : v == 1 ? P_O1_VAR : v == 2 ? P_O2_VAR : P_F_VAR, n = PARAMS[prm].hi - PARAMS[prm].lo + 1, d = p.value(0, prm);
            for (int i = 1; i <= n; i++) {
                press(v == 3 ? col(0) : col(3 * v), v == 3 ? R5 : R2, 0.0f);
                CHECK(p.value(0, prm) == PARAMS[prm].lo + (d - PARAMS[prm].lo + i) % n, "%s: step %d gave %d", PARAMS[prm].id, i, p.value(0, prm));
            }
        }
        for (int m : {MD_ACHTER, MD_SECHSER, MD_SYSTEM}) {
            press(col(9 + m), S1 + 6, 0.0f);
            CHECK(p.value(0, P_MODEL) == m, "MODEL %d is %d", m, p.value(0, P_MODEL));
        }
        for (int want : {VM_MONO, VM_UNISON, VM_POLY}) {
            press(col(4), S2 + 6, 0.0f);
            CHECK(p.value(0, P_VMODE) == want, "KEY MODE %d, not %d", p.value(0, P_VMODE), want);
        }
        press(col(10), S2 + 6, 0.0f);            /* LAYER, the panel on LOWER: it edits that part, and only that */
        press(col(12) - 26, S2 + 6, 0.0f);
        CHECK(p.gvalue(G_DUAL) == 1 && p.gvalue(G_TYPE) == PT_LAYER && p.gvalue(G_EDIT) == 1, "LAYER and LOWER: %d %d %d", p.gvalue(G_DUAL), p.gvalue(G_TYPE), p.gvalue(G_EDIT));
        const int up = p.value(0, P_RESO);
        press(col(2), R4, -600.0f);
        CHECK(p.value(1, P_RESO) == 1023 && p.value(0, P_RESO) == up, "RESO on LOWER: %d, UPPER %d", p.value(1, P_RESO), p.value(0, P_RESO));
        press(col(9), S2 + 6, 0.0f);
        CHECK(p.gvalue(G_DUAL) == 0 && p.gvalue(G_EDIT) == 0, "PATCH left LOWER on");
        p.setValue(1, P_RESO, PARAMS[P_RESO].def);
        press(col(3) + 26, S2 + 6, 0.0f);
        CHECK(p.gvalue(G_OCTAVE) == 1, "OCTAVE UP");
        press(col(3) - 26, S2 + 6, 0.0f);
        CHECK(p.gvalue(G_OCTAVE) == 0, "OCTAVE DOWN");
        {   /* CHORD MEMORY with a chord held: that chord is learned */
            juce::AudioBuffer<float> b(2, 256);
            juce::MidiBuffer m;
            for (int n : {50, 57, 60, 65}) m.addEvent(juce::MidiMessage::noteOn(1, n, 0.8f), 0);
            p.processBlock(b, m);
            press(col(1), S2 + 6, 0.0f);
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
