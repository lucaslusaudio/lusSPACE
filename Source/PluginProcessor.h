#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "dsp/VerbEngine.h"

class LusVerbProcessor : public juce::AudioProcessor
{
public:
    LusVerbProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return lus::VerbEngine::tailSeconds (readSettings()); }
    void reset() override { resetNow.store (true); }

    // O bypass da DAW é o Bypass do plugin.
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter (ids::bypass); }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // A/B: duas memórias de ajuste. Bypass, Mono Check e o tamanho da janela são comuns às duas.
    void selectAB (bool b);
    bool isB() const { return abIsB; }

    // Ajuste atual, com o pre-delay já resolvido em ms (pelo andamento, com o Sync ligado).
    lus::Settings readSettings() const;

    juce::AudioProcessorValueTreeState apvts;
    lus::VerbEngine engine;

private:
    void restore (juce::ValueTree tree); // completa o que faltar com o padrão e aplica

    std::atomic<float> bpm { 120.0f };
    std::atomic<bool> resetNow { false };
    bool wasPlaying = false;
    juce::ValueTree otherSlot; // o ajuste que não está ativo (A ou B)
    bool abIsB = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LusVerbProcessor)
};
