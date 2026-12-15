// Ferramenta de desenvolvimento: abre um .vst3 como uma DAW, mostra a janela, fecha e descarrega.
// Um plugin que ainda segura a placa de vídeo nessa hora trava a DAW ao fechar: aqui, vira FALHA.
// Uso: lusverb_unload plugin.vst3 [vezes]
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <windows.h>

// Com o plugin travado, nem a saída normal do programa termina.
[[noreturn]] static void quit (int code) { TerminateProcess (GetCurrentProcess(), (UINT) code); std::abort(); }

int main (int argc, char** argv)
{
    if (argc < 2) return 2;
    const int times = argc > 2 ? std::atoi (argv[2]) : 2;
    std::atomic<int> step { 0 };
    std::atomic<bool> done { false };
    std::thread guard ([&] { // se um passo passar de 20 s, travou
        int last = -1, same = 0;
        while (! done)
        {
            std::this_thread::sleep_for (std::chrono::milliseconds (100));
            same = step == last ? same + 1 : 0;
            last = step;
            if (same > 200) { std::cout << "FALHA: travou " << (last % 2 == 1 ? "ao descarregar o plugin" : "com a janela aberta") << std::endl; quit (1); }
        }
    });
    {
        juce::ScopedJuceInitialiser_GUI gui;
        juce::VST3PluginFormat format;
        for (int k = 0; k < times; ++k)
        {
            juce::OwnedArray<juce::PluginDescription> found;
            format.findAllTypesForFile (found, juce::String::fromUTF8 (argv[1]));
            juce::String error;
            auto plugin = found.isEmpty() ? nullptr : format.createInstanceFromDescription (*found[0], 48000.0, 512, error);
            if (plugin == nullptr) { std::cout << "nao abriu: " << error << std::endl; quit (2); }
            plugin->prepareToPlay (48000.0, 512);
            {
                std::unique_ptr<juce::AudioProcessorEditor> ed (plugin->createEditorIfNeeded());
                ed->setTopLeftPosition (60, 60);
                ed->addToDesktop (juce::ComponentPeer::windowHasTitleBar);
                ed->setVisible (true);
                juce::AudioBuffer<float> audio (2, 512);
                juce::MidiBuffer midi;
                for (int i = 0; i < 60; ++i)
                {
                    audio.clear();
                    plugin->processBlock (audio, midi);
                    juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
                }
            }
            ++step;
            plugin.reset();  // a última instância: aqui o .vst3 sai da memória
            juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
            ++step;
        }
    }
    done = true;
    guard.join();
    std::cout << "ok: abriu, fechou e descarregou " << times << " vez(es)" << std::endl;
    return 0;
}
