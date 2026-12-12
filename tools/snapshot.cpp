// Ferramenta de desenvolvimento: abre o plugin, toca um sinal parecido com voz e salva a janela em PNG.
// Uso: lusverb_snapshot saida.png [parametro=valor ...] [adv=1] [hover=1] [help=numero do texto em Help.h] [w=1000] [scale=1] [silence=1] [menu=size|presets]
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ui/Help.h"
#include <iostream>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) return 1;
    LusVerbProcessor proc;
    constexpr int bs = 256;
    proc.setPlayConfigDetails (2, 2, 48000.0, bs);
    proc.prepareToPlay (48000.0, bs);

    std::map<juce::String, juce::String> opt;
    for (int i = 2; i < argc; ++i)
    {
        const juce::String a = juce::String::fromUTF8 (argv[i]);
        const auto key = a.upToFirstOccurrenceOf ("=", false, false), val = a.fromFirstOccurrenceOf ("=", false, false);
        if (auto* p = proc.apvts.getParameter (key)) p->setValueNotifyingHost (p->convertTo0to1 (val.getFloatValue()));
        else opt[key] = val;
    }
    auto num = [&] (const char* k, float def) { return opt.count (k) ? opt[k].getFloatValue() : def; };

    std::unique_ptr<LusVerbEditor> ed (dynamic_cast<LusVerbEditor*> (proc.createEditor()));
    const int w = (int) num ("w", 1000);
    ed->setSize (w, juce::roundToInt (w * 520.0 / 1000.0));
    ed->view().showAdvanced (num ("adv", 0) > 0);
    ed->view().timeline.showHandles (num ("hover", 0) > 0);
    if (opt.count ("help")) ed->view().showHelp (ui::help::all[opt["help"].getIntValue()]);

    // Frases curtas com "s" no fim, terminando no meio de uma nota para os medidores estarem vivos.
    juce::AudioBuffer<float> buf (2, bs);
    juce::MidiBuffer midi;
    juce::Random rnd (1);
    double phase = 0.0, worst = 0.0;
    const double end = 4.4;
    for (int block = 0; block * bs < end * 48000.0; ++block)
    {
        for (int i = 0; i < bs; ++i)
        {
            const double t = (block * bs + i) / 48000.0, u = std::fmod (t, 0.8);
            phase += 220.0 * (1.0 + 0.01 * std::sin (34.5 * t)) / 48000.0;
            const float tone = u < 0.6 ? 0.36f * (float) std::sin (6.283185307 * phase) : 0.0f;
            const float ess = u >= 0.6 && u < 0.68 ? 0.2f * (rnd.nextFloat() * 2.0f - 1.0f) : 0.0f;
            const float x = num ("silence", 0) > 0 ? 0.0f : tone + ess;
            buf.setSample (0, i, x);
            buf.setSample (1, i, x);
        }
        proc.processBlock (buf, midi);
        if (block % 6 == 0) ed->view().refreshDisplays();
    }
    ed->view().refreshDisplays();

    const float scale = num ("scale", 1);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
    if (opt.count ("menu")) // abre o menu de verdade por um instante e cola a foto dele em cima
    {
        ed->setTopLeftPosition (100, 100);
        ed->addToDesktop (0);
        auto& desktop = juce::Desktop::getInstance();
        const int before = desktop.getNumComponents();
        auto& v = ed->view();
        if (opt["menu"] == "size") v.size.showMenu(); else v.presets.showMenu();
        for (int i = before; i < desktop.getNumComponents(); ++i)
        {
            auto* c = desktop.getComponent (i);
            if (juce::jmin (c->getWidth(), c->getHeight()) < 20) continue; // sombras do menu
            const auto r = ((c->getScreenBounds() - ed->getScreenPosition()).toFloat() * scale).toNearestInt();
            juce::Image all (juce::Image::RGB, juce::jmax (img.getWidth(), r.getRight()), juce::jmax (img.getHeight(), r.getBottom()), true);
            juce::Graphics g (all);
            g.fillAll (juce::Colour (0xff3a3a3a)); // fora da janela do plugin
            g.drawImageAt (img, 0, 0);
            g.drawImageAt (c->createComponentSnapshot (c->getLocalBounds(), true, scale), r.getX(), r.getY());
            img = all;
        }
        juce::PopupMenu::dismissAllActiveMenus();
    }
    for (int k = 0; k < 20; ++k) // custo de redesenhar só a área visual
    {
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        ed->createComponentSnapshot ({ 0, 68 * w / 1000, w, 178 * w / 1000 }, true, 1.0f);
        if (k > 0) worst = juce::jmax (worst, juce::Time::getMillisecondCounterHiRes() - t0);
    }
    std::cout << "area visual: no maximo " << worst << " ms por quadro\n";

    const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1]));
    out.deleteFile();
    juce::FileOutputStream os (out);
    return juce::PNGImageFormat().writeImageToStream (img, os) ? 0 : 1;
}
