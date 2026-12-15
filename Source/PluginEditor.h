#pragma once

#include "PluginProcessor.h"
#include "ui/Presets.h"
#include "ui/SizeMenu.h"
#include "ui/Timeline.h"
#include "ui/Widgets.h"

// Painel "Advanced", por cima da área visual: três colunas de duas linhas e dois botões.
class AdvancedPanel : public juce::Component
{
public:
    explicit AdvancedPanel (juce::AudioProcessorValueTreeState& s);
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    ui::LineSlider deEss, ducking, hpf, lpf, motion, width;
    ui::TogglePill lowMono, monoCheck;
};

// Todo o conteúdo da janela, desenhado num tamanho base fixo (kBaseW x kBaseH).
// A janela escala esse conteúdo por inteiro, então redimensionar não desalinha nada.
class MainView : public juce::Component, private juce::Timer
{
public:
    static constexpr int kBaseW = 1000, kBaseH = 520;

    explicit MainView (LusVerbProcessor&);
    ~MainView() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;

    void refreshDisplays(); // chamado pelo timer (público para a ferramenta de foto)
    void showAdvanced (bool show);
    void showHelp (const juce::String& s);

    ui::Timeline timeline;
    ui::PresetBar presets;
    ui::SizeButton size;

private:
    void timerCallback() override { refreshDisplays(); }
    void drawBackground (float scale);

    LusVerbProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;

    ui::DragPill mix, output;
    ui::ABSwitch ab;
    ui::BypassButton bypass;
    ui::DistanceSlider distance;
    ui::TypeSelector type;
    ui::LineSlider decay, tone;
    ui::PreDelayPill preDelay;
    ui::MoreButton more;
    AdvancedPanel advanced;

    juce::String help;
    juce::Image background; // fundo pronto, para não refazer o degradê a cada quadro
};

class LusVerbEditor : public juce::AudioProcessorEditor
{
public:
    explicit LusVerbEditor (LusVerbProcessor&);
    ~LusVerbEditor() override;
    void resized() override;

    MainView& view() { return main; }
    void chooseWidth (int width);

private:
    int largestWidth() const; // o que cabe na tela em que a janela está

    LusVerbProcessor& proc;
    juce::SharedResourcePointer<ui::Fonts> fonts; // antes de tudo: só sai da memória depois da janela
    juce::SharedResourcePointer<ui::Look> look;
    MainView main;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LusVerbEditor)
};
