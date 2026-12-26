/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SYSTEMFEHLER) */
/* A picture of the editor (a PNG), without a window: for checking the panel's drawing.
 *   SystemfehlerShot out.png scale page [x y w h: that part of the panel, at the scale]
 *   SF_PATCH=n, SF_SET="cutoff=300,err_on=1": what it shows; SF_ZOOM=n: that section zoomed; SF_WELCOME=1: the first start's card */
#include "PluginEditor.h"

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String out = argc > 1 ? argv[1] : "shot.png";
    const float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    const int page = argc > 3 ? std::atoi(argv[3]) : 0;
    SystemfehlerProcessor proc;
    auto seen = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("SYSTEMFEHLER").getChildFile("welcome.txt");
    if (juce::SystemStats::getEnvironmentVariable("SF_WELCOME", "").isEmpty())
        seen.replaceWithText("seen");
    else
        seen.replaceWithText("new");
    /* a chord held, so the display shows a wave and the voices' lamps burn. SF_PATCH, SF_SET (part-parameter=value,...) for other views */
    proc.setCurrentProgram(juce::SystemStats::getEnvironmentVariable("SF_PATCH", "1").getIntValue());
    for (auto &t : juce::StringArray::fromTokens(juce::SystemStats::getEnvironmentVariable("SF_SET", ""), ",", ""))
        for (int i = 0; i < sf::NPARAM; i++)
            if (t.upToFirstOccurrenceOf("=", false, false) == sf::PARAMS[i].id)
                proc.setValue(0, i, t.fromFirstOccurrenceOf("=", false, false).getIntValue());
    proc.setPlayConfigDetails(0, 2, 48000.0, 512);
    proc.prepareToPlay(48000.0, 512);
    juce::AudioBuffer<float> b(2, 512);
    juce::MidiBuffer m;
    for (int n : {48, 55, 60, 64})
        m.addEvent(juce::MidiMessage::noteOn(1, n, 0.9f), 0);
    for (int i = 0; i < 60; i++) {
        proc.processBlock(b, m);
        m.clear();
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(SystemfehlerPanel::W, SystemfehlerPanel::H);
    auto &pn = dynamic_cast<SystemfehlerEditor *>(ed.get())->getPanel();
    if (page > 0)
        pn.setPage(page);
    std::function<void(juce::Component &)> poll = [&](juce::Component &c) {
        for (auto *k : c.getChildren()) {
            if (auto *lv = dynamic_cast<SystemfehlerPanel::Live *>(k))
                for (int i = 0; i < 12; i++)
                    lv->poll();
            poll(*k);
        }
    };
    poll(pn);
    if (const auto z = juce::SystemStats::getEnvironmentVariable("SF_ZOOM", ""); z.isNotEmpty())
        dynamic_cast<SystemfehlerEditor *>(ed.get())->zoomTo(z.getIntValue());
    juce::Rectangle<int> r(0, 0, SystemfehlerPanel::W, SystemfehlerPanel::H);
    if (argc > 7)
        r = {std::atoi(argv[4]), std::atoi(argv[5]), std::atoi(argv[6]), std::atoi(argv[7])};
    juce::Image img(juce::Image::RGB, (int)((float)r.getWidth() * scale), (int)((float)r.getHeight() * scale), true);
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::translation((float)-r.getX(), (float)-r.getY()).scaled(scale));
        ed->paintEntireComponent(g, true);
    }
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
    f.deleteFile();
    juce::FileOutputStream os{f};
    juce::PNGImageFormat().writeImageToStream(img, os);
    return 0;
}
