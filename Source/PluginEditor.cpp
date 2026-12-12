#include "PluginEditor.h"
#include "ui/Help.h"

using namespace ui;

namespace
{
juce::RangedAudioParameter& P (juce::AudioProcessorValueTreeState& s, const juce::String& id) { return *s.getParameter (id); }

LineSlider::Layout decayRow() { return {}; }
LineSlider::Layout toneRow()
{
    LineSlider::Layout l;
    l.trackL = 84;
    l.trackR = 96;
    l.bipolar = true;
    return l;
}
LineSlider::Layout advancedRow()
{
    LineSlider::Layout l;
    l.label = 0;
    l.trackL = 96;
    l.trackR = 78;
    l.value = 0;
    l.pill = false;
    l.thumb = 14;
    l.px = 12.5f;
    return l;
}
constexpr int kHelpX = 62, kHelpY = 482, kHelpH = 32;
constexpr double kRatio = (double) MainView::kBaseW / MainView::kBaseH;
}

//==============================================================================
AdvancedPanel::AdvancedPanel (juce::AudioProcessorValueTreeState& s)
    : deEss (P (s, ids::deEss), "DE-ESS", params::deEss, advancedRow()),
      ducking (P (s, ids::ducking), "DUCKING", params::percent, advancedRow()),
      hpf (P (s, ids::hpf), "HP", params::hp, advancedRow()),
      lpf (P (s, ids::lpf), "LP", params::lp, advancedRow()),
      motion (P (s, ids::motion), "MOTION", params::whole, advancedRow()),
      width (P (s, ids::width), "WIDTH", params::percent, advancedRow()),
      lowMono (P (s, ids::lowMono), "LOW MONO"),
      monoCheck (P (s, ids::monoCheck), "MONO CHECK")
{
    setHelp (deEss, help::deEss);
    setHelp (ducking, help::duck);
    setHelp (hpf, help::hp);
    setHelp (lpf, help::lp);
    setHelp (motion, help::motion);
    setHelp (width, help::width);
    setHelp (lowMono, help::lowMono);
    setHelp (monoCheck, help::monoCheck);
    for (auto* c : std::initializer_list<juce::Component*> { &deEss, &ducking, &hpf, &lpf, &motion, &width, &lowMono, &monoCheck })
        addAndMakeVisible (c);
}

void AdvancedPanel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (col::popover);
    g.fillRoundedRectangle (b, 18.0f);
    g.setColour (col::border);
    g.drawRoundedRectangle (b.reduced (0.5f), 17.5f, 1.0f);
    text (g, "ADVANCED", { 26, 20, 200, 16 }, font (W::bold, 11, 0.22f), col::amber);
    text (g, help::u ("reverb only · the dry voice is never touched"), { 300, 20, b.getWidth() - 326, 16 }, font (W::regular, 11), col::muted,
          juce::Justification::centredRight);
}

void AdvancedPanel::resized()
{
    const int pad = 26, gap = 32, w = getWidth() - 2 * pad, colW = (w - 2 * gap) / 3;
    juce::Component* grid[2][3] { { &deEss, &hpf, &motion }, { &ducking, &lpf, &width } };
    for (int row = 0; row < 2; ++row)
        for (int c = 0; c < 3; ++c)
            grid[row][c]->setBounds (pad + c * (colW + gap), 51 + row * 38, colW, 32);
    const int half = (w - 12) / 2;
    lowMono.setBounds (pad, 133, half, 38);
    monoCheck.setBounds (pad + half + 12, 133, half, 38);
}

//==============================================================================
MainView::MainView (LusVerbProcessor& p)
    : timeline (p), presets (p.apvts), proc (p), apvts (p.apvts),
      mix (P (apvts, ids::mix), "MIX", params::percent, 0.5f),
      output (P (apvts, ids::output), "OUT", params::outDb, 0.1f),
      bypass (P (apvts, ids::bypass)),
      distance (P (apvts, ids::distance)),
      type (P (apvts, ids::type)),
      decay (P (apvts, ids::decay), "DECAY", params::seconds, decayRow()),
      tone (P (apvts, ids::tone), "TONE", params::tone, toneRow()),
      preDelay (apvts),
      advanced (p.apvts)
{
    setHelp (timeline, help::display);
    setHelp (presets, help::presets);
    setHelp (mix, help::mix);
    setHelp (output, help::out);
    setHelp (ab, help::ab);
    setHelp (bypass, help::bypass);
    setHelp (distance, help::distance);
    setHelp (type, help::type);
    setHelp (decay, help::decay);
    setHelp (tone, help::tone);
    setHelp (preDelay, help::pre);
    setHelp (preDelay.sync, help::sync);
    setHelp (more, help::more);
    setHelp (size, help::size);

    ab.isB = [this] { return proc.isB(); };
    ab.select = [this] (bool b) { proc.selectAB (b); presets.refresh(); };
    more.onClick = [this] { showAdvanced (! advanced.isVisible()); };

    for (auto* c : std::initializer_list<juce::Component*> { &timeline, &presets, &mix, &output, &ab, &bypass, &distance, &type,
                                                             &decay, &tone, &preDelay, &more, &size })
        addAndMakeVisible (c);
    addChildComponent (advanced);

    addMouseListener (this, true); // para a barra de ajuda saber o que está sob o mouse
    setSize (kBaseW, kBaseH);
    startTimerHz (30);
}

MainView::~MainView()
{
    stopTimer();
    removeMouseListener (this);
}

void MainView::showAdvanced (bool show)
{
    if (show == advanced.isVisible()) return;
    advanced.setVisible (show);
    timeline.setVisible (! show); // o painel não cobre as bordas: sem isto sobra um pedaço do desenho
    more.lit = show;
    more.repaint();
    repaint();
}

void MainView::refreshDisplays()
{
    if (! advanced.isVisible()) timeline.refresh();
    presets.refresh();
}

// Fundo, cartão dos controles e marca: desenhados uma vez por tamanho de janela.
void MainView::drawBackground (float scale)
{
    background = juce::Image (juce::Image::RGB, juce::roundToInt (kBaseW * scale), juce::roundToInt (kBaseH * scale), false);
    juce::Graphics g (background);
    g.addTransform (juce::AffineTransform::scale (scale));
    const juce::Rectangle<float> all { 0, 0, (float) kBaseW, (float) kBaseH };

    juce::ColourGradient grad (col::bgCenter, 500, 218, col::bgEdge, 500 + 780, 218, true);
    grad.addColour (0.55, col::bgMid);
    juce::FillType ellipse (grad);
    ellipse.transform = juce::AffineTransform::scale (1.0f, 374.0f / 780.0f, 500, 218);
    g.setFillType (ellipse);
    g.fillRect (all);
    g.setTiledImageFill (grain(), 0, 0, 1.0f); // granulado leve
    g.fillRect (all);

    const juce::Rectangle<float> card { 22, 255, 956, 216 };
    g.setColour (col::dock);
    g.fillRoundedRectangle (card, 18);
    g.setColour (col::border);
    g.drawRoundedRectangle (card.reduced (0.5f), 17.5f, 1.0f);

    const auto light = font (W::light, 24, -0.01f);
    text (g, "lus", { 26, 20, 100, 32 }, light, col::text);
    text (g, "VERB", { 26 + textWidth (light, "lus"), 20, 120, 32 }, font (W::bold, 24, -0.01f), col::amber);
}

void MainView::paint (juce::Graphics& g)
{
    const float scale = juce::jlimit (1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (background.getWidth() != juce::roundToInt (kBaseW * scale)) drawBackground (scale);
    g.drawImage (background, getLocalBounds().toFloat());

    if (advanced.isVisible())
        juce::DropShadow (juce::Colours::black.withAlpha (0.5f), 30, { 0, 10 }).drawForRectangle (g, advanced.getBounds());

    // Barra de ajuda: no máximo 2 linhas
    g.setFont (font (W::regular, 12));
    g.setColour (col::muted);
    g.drawFittedText (help.isEmpty() ? help::idle : help, kHelpX, kHelpY, kBaseW - 2 * kHelpX, kHelpH, juce::Justification::centred, 2, 1.0f);
}

void MainView::resized()
{
    presets.setBounds (214, 18, 270, 44);
    mix.setBounds (552, 18, 122, 44);
    output.setBounds (684, 18, 134, 44);
    ab.setBounds (828, 18, 92, 44);
    bypass.setBounds (930, 18, 44, 44);
    timeline.setBounds (0, 68, 1000, 178);
    advanced.setBounds (22, 64, 956, 186);

    size.setBounds (950, 485, 26, 26);

    const int x = 52, y = 255; // margem interna do cartão
    distance.setBounds (x - DistanceSlider::kSide, y + 13, 896 + 2 * DistanceSlider::kSide, 110);
    type.setBounds (452, y + 17, type.idealWidth, 36);
    decay.setBounds (x, y + 140, 262, 56);
    tone.setBounds (x + 272, y + 140, 262, 56);
    preDelay.setBounds (x + 544, y + 140, 286, 56);
    more.setBounds (x + 840, y + 140, 56, 56);
}

void MainView::showHelp (const juce::String& s)
{
    if (s == help) return;
    help = s;
    repaint (0, kHelpY, getWidth(), kHelpH);
}

void MainView::mouseEnter (const juce::MouseEvent& e)
{
    for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
        if (c->getProperties().contains ("help")) { showHelp (c->getProperties()["help"].toString()); return; }
}

void MainView::mouseExit (const juce::MouseEvent&) { showHelp ({}); }

void MainView::mouseDown (const juce::MouseEvent& e)
{
    // Clique fora do painel Advanced (e fora do botão) fecha o painel.
    if (! advanced.isVisible()) return;
    for (auto* c = e.eventComponent; c != nullptr; c = c->getParentComponent())
        if (c == &advanced || c == &more) return;
    showAdvanced (false);
}

//==============================================================================
LusVerbEditor::LusVerbEditor (LusVerbProcessor& p)
    : AudioProcessorEditor (&p), proc (p), main (p)
{
    setLookAndFeel (&look.get());
    // Lê o último tamanho usado ANTES de configurar os limites (que já disparam um resize).
    const int w = juce::jlimit (700, 1700, (int) proc.apvts.state.getProperty ("uiWidth", 1000));
    addAndMakeVisible (main);
    setResizable (true, true);
    setResizeLimits (700, (int) std::round (700 / kRatio), 1700, (int) std::round (1700 / kRatio));
    getConstrainer()->setFixedAspectRatio (kRatio);
    main.size.currentWidth = [this] { return getWidth(); };
    main.size.customWidth = [this] { return (int) proc.apvts.state.getProperty ("uiCustomWidth", 0); };
    main.size.largestWidth = [this] { return largestWidth(); };
    main.size.choose = [this] (int width) { chooseWidth (width); };
    setSize (w, (int) std::round (w / kRatio));
}

void LusVerbEditor::chooseWidth (int width) { setSize (width, (int) std::round (width / kRatio)); }

int LusVerbEditor::largestWidth() const
{
    const auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds());
    if (d == nullptr) return 1700;
    return juce::jmin (d->userArea.getWidth(), (int) (d->userArea.getHeight() * kRatio));
}

LusVerbEditor::~LusVerbEditor() { setLookAndFeel (nullptr); }

void LusVerbEditor::resized()
{
    main.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) MainView::kBaseW));
    main.setBounds (0, 0, MainView::kBaseW, MainView::kBaseH);
    proc.apvts.state.setProperty ("uiWidth", getWidth(), nullptr);
    if (windowSizeIndex (getWidth()) < 0) proc.apvts.state.setProperty ("uiCustomWidth", getWidth(), nullptr);
}
