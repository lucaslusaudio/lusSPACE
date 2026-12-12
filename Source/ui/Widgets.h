#pragma once
// Controles da linha lus (base do lusLAYERS): sem knobs, só sliders, pílulas e botões.
// Medidas em px de docs/ui/lusVERB/SPEC_UI.md.

#include "Theme.h"
#include "../Params.h"

namespace ui
{
// Texto de ajuda mostrado na barra inferior quando o mouse passa sobre o controle.
inline void setHelp (juce::Component& c, const juce::String& s) { c.getProperties().set ("help", s); }

// Fundo de pílula com borda fina.
inline void pill (juce::Graphics& g, juce::Rectangle<float> b, juce::Colour fill = col::pill, juce::Colour edge = col::border)
{
    g.setColour (fill);
    g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
    g.setColour (edge);
    g.drawRoundedRectangle (b.reduced (0.5f), b.getHeight() * 0.5f - 0.5f, 1.0f);
}

// Botão branco dos trilhos, com sombra leve.
inline void thumb (juce::Graphics& g, float x, float y, float d)
{
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillEllipse (x - d * 0.5f - 1.0f, y - d * 0.5f, d + 2.0f, d + 2.0f);
    g.setColour (col::bright);
    g.fillEllipse (x - d * 0.5f, y - d * 0.5f, d, d);
}

// Base: um controle ligado a um parâmetro do plugin (com gestos para automação).
class ParamControl : public juce::Component
{
public:
    explicit ParamControl (juce::RangedAudioParameter& p)
        : param (p), attachment (p, [this] (float v) { value = v; repaint(); }, nullptr)
    {
        attachment.sendInitialUpdate();
    }

protected:
    float defaultValue() const { return param.convertFrom0to1 (param.getDefaultValue()); }
    float norm() const { return param.convertTo0to1 (value); }
    bool isOn() const { return value > 0.5f; }
    void toggleIfInside (const juce::MouseEvent& e)
    {
        if (getLocalBounds().contains (e.getPosition())) attachment.setValueAsCompleteGesture (isOn() ? 0.0f : 1.0f);
    }

    juce::RangedAudioParameter& param;
    float value = 0.0f;
    juce::ParameterAttachment attachment;
};

// Arrasto horizontal com Shift = ajuste fino e duplo clique = padrão.
class HorizontalDrag : public ParamControl
{
public:
    using ParamControl::ParamControl;

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto t = track();
        attachment.beginGesture();
        position = norm();
        if (std::abs (e.position.x - thumbX()) > 14.0f && t.expanded (4, 14).contains (e.position))
        {
            position = juce::jlimit (0.0f, 1.0f, (e.position.x - t.getX()) / t.getWidth());
            attachment.setValueAsPartOfGesture (param.convertFrom0to1 (position));
        }
        lastX = e.position.x;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float step = (e.position.x - lastX) / track().getWidth() * (e.mods.isShiftDown() ? 0.2f : 1.0f);
        lastX = e.position.x;
        position += step;
        attachment.setValueAsPartOfGesture (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, position)));
    }
    void mouseUp (const juce::MouseEvent&) override { attachment.endGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override // chega com o gesto do segundo clique aberto
    {
        position = param.getDefaultValue();
        attachment.setValueAsPartOfGesture (defaultValue());
    }

protected:
    virtual juce::Rectangle<float> track() const = 0;
    float thumbX() const { const auto t = track(); return t.getX() + t.getWidth() * norm(); }

private:
    float position = 0.0f, lastX = 0.0f;
};

// Slider grande da Distance: degradê do âmbar (perto) ao azul-escuro (longe), sobre uma régua fina.
// O componente vai 24 px além do trilho de cada lado, para o halo do botão não ser cortado.
class DistanceSlider : public HorizontalDrag
{
public:
    static constexpr int kSide = 24;
    using HorizontalDrag::HorizontalDrag;

    void paint (juce::Graphics& g) override
    {
        const auto t = track();
        text (g, "DISTANCE", { t.getX(), 14, 160, 16 }, font (W::medium, 12, 0.24f), col::text);
        text (g, params::whole (value), { t.getRight() - 120, 0, 120, 40 }, font (W::light, 34), col::bright,
              juce::Justification::centredRight);

        juce::ColourGradient grad (col::amber, t.getX(), 0, col::blueDeep, t.getRight(), 0, false);
        grad.addColour (0.32, juce::Colour (0xffb39a5e));
        grad.addColour (0.58, juce::Colour (0xff6e7c8e));
        grad.addColour (0.82, col::blue);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (t, t.getHeight() * 0.5f);

        g.setColour (col::track);
        for (int i = 0; i <= 10; ++i)
            g.fillRect (t.getX() + (t.getWidth() - 1.0f) * (float) i * 0.1f, t.getBottom() + 6.0f, 1.0f, i % 5 == 0 ? 8.0f : 5.0f);

        const float x = thumbX(), y = t.getCentreY();
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillEllipse (x - 23, y - 23, 46, 46);
        thumb (g, x, y, 28);

        const auto lf = font (W::regular, 11, 0.16f);
        text (g, "NEAR", { t.getX(), t.getBottom() + 20, 100, 15 }, lf, col::muted);
        text (g, "FAR", { t.getRight() - 100, t.getBottom() + 20, 102, 15 }, lf, col::muted, juce::Justification::centredRight);
    }

protected:
    juce::Rectangle<float> track() const override
    {
        return { (float) kSide, 62.0f, (float) (getWidth() - 2 * kSide), 8.0f };
    }
};

// Rótulo, trilho fino e valor: as pílulas da linha de baixo e as linhas do Advanced.
class LineSlider : public HorizontalDrag
{
public:
    struct Layout
    {
        float label = 24, trackL = 92, trackR = 88, value = 22; // value < 0: valor alinhado à esquerda em -value
        bool pill = true, bipolar = false;
        float thumb = 16, px = 13;
    };

    LineSlider (juce::RangedAudioParameter& p, juce::String name, juce::String (*show) (float), Layout l)
        : HorizontalDrag (p), label (std::move (name)), format (show), lay (l)
    {
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        if (lay.pill) pill (g, b);
        const auto lf = font (W::medium, 11, 0.16f);
        const auto vf = font (W::regular, lay.px);
        text (g, label, { lay.label, 0, lay.trackL, b.getHeight() }, lf, col::muted);
        if (lay.value >= 0) text (g, format (value), { b.getRight() - lay.value - 90, 0, 90, b.getHeight() }, vf, col::text, juce::Justification::centredRight);
        else text (g, format (value), { -lay.value, 0, 60, b.getHeight() }, vf, col::text);

        const auto t = track();
        g.setColour (col::track);
        g.fillRoundedRectangle (t, 1.5f);
        const float x = thumbX(), c = t.getCentreX();
        if (lay.bipolar)
        {
            g.setColour (col::notch);
            g.fillRect (c - 0.5f, t.getY() - 4.0f, 1.0f, 11.0f);
            g.setColour (col::amber);
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (c, x), t.getY(), juce::jmax (c, x), t.getBottom()));
        }
        else
        {
            g.setColour (col::amber);
            g.fillRoundedRectangle (t.withRight (x), 1.5f);
        }
        thumb (g, x, t.getCentreY(), lay.thumb);
    }

protected:
    juce::Rectangle<float> track() const override
    {
        return { lay.trackL, (float) getHeight() * 0.5f - 1.5f, juce::jmax (10.0f, (float) getWidth() - lay.trackL - lay.trackR), 3.0f };
    }

private:
    juce::String label;
    juce::String (*format) (float);
    Layout lay;
};

// Botão-pílula liga/desliga (Sync, Low Mono, Mono Check).
class TogglePill : public ParamControl
{
public:
    TogglePill (juce::RangedAudioParameter& p, juce::String name, bool smallSync = false)
        : ParamControl (p), label (std::move (name)), small (smallSync) {}

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        pill (g, b, isOn() ? col::onFill : small ? col::ink : col::pill, isOn() ? col::amber.withAlpha (0.75f) : col::border);
        text (g, label, b, small ? font (W::bold, 10.5f, 0.16f) : font (W::bold, 11, 0.18f),
              isOn() ? col::amber : small ? col::muted : col::text, juce::Justification::centred);
    }
    void mouseUp (const juce::MouseEvent& e) override { toggleIfInside (e); }

private:
    juce::String label;
    bool small;
};

// Pre-delay: em ms, ou em notas do andamento quando o Sync está ligado.
class PreDelayPill : public juce::Component
{
public:
    explicit PreDelayPill (juce::AudioProcessorValueTreeState& s)
        : time (*s.getParameter (ids::preDelay), "PRE-DELAY", params::ms, layout()),
          note (*s.getParameter (ids::preNote), "PRE-DELAY", [] (float v) { return params::noteNames[juce::roundToInt (v)]; }, layout()),
          sync (*s.getParameter (ids::preSync), "SYNC", true),
          watch (*s.getParameter (ids::preSync), [this] (float v) { time.setVisible (v < 0.5f); note.setVisible (v > 0.5f); }, nullptr)
    {
        addChildComponent (time);
        addChildComponent (note);
        addAndMakeVisible (sync);
        watch.sendInitialUpdate();
    }
    void resized() override
    {
        time.setBounds (getLocalBounds());
        note.setBounds (getLocalBounds());
        sync.setBounds (getWidth() - 8 - 56, (getHeight() - 28) / 2, 56, 28);
    }

    LineSlider time, note;
    TogglePill sync;

private:
    static LineSlider::Layout layout() { LineSlider::Layout l; l.trackL = 112; l.trackR = 130; l.value = -169; return l; }
    juce::ParameterAttachment watch;
};

// Seletor do tipo de espaço. Os tipos sem motor aparecem apagados e não respondem ao clique.
class TypeSelector : public ParamControl
{
public:
    explicit TypeSelector (juce::RangedAudioParameter& p) : ParamControl (p)
    {
        const auto f = font (W::medium, 12.5f);
        float x = 17.0f + textWidth (font (W::medium, 11, 0.16f), "TYPE") + 10.0f;
        for (int i = 0; i < 4; ++i)
        {
            const float w = std::round (textWidth (f, params::typeNames[i])) + 26.0f;
            cells[(size_t) i] = { x, 4.0f, w, 28.0f };
            x += w + 2.0f;
        }
        idealWidth = juce::roundToInt (x - 2.0f + 4.0f);
    }

    void paint (juce::Graphics& g) override
    {
        pill (g, getLocalBounds().toFloat());
        text (g, "TYPE", { 17, 0, 60, (float) getHeight() }, font (W::medium, 11, 0.16f), col::muted);
        for (int i = 0; i < 4; ++i)
        {
            const bool on = juce::roundToInt (value) == i;
            if (on) { g.setColour (col::amber); g.fillRoundedRectangle (cells[(size_t) i], 14.0f); }
            text (g, params::typeNames[i], cells[(size_t) i], font (on ? W::bold : W::medium, 12.5f),
                  on ? col::ink : params::typeReady (i) ? col::soft : col::notch, juce::Justification::centred);
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < 4; ++i)
            if (params::typeReady (i) && cells[(size_t) i].contains (e.position)) attachment.setValueAsCompleteGesture ((float) i);
    }

    int idealWidth = 340;

private:
    std::array<juce::Rectangle<float>, 4> cells;
};

// Pílula de valor no topo (Mix, Out): arrasto vertical, Shift = fino, duplo clique = padrão.
class DragPill : public ParamControl
{
public:
    DragPill (juce::RangedAudioParameter& p, juce::String name, juce::String (*show) (float), float unitsPerPixel)
        : ParamControl (p), label (std::move (name)), format (show), step (unitsPerPixel)
    {
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        pill (g, b);
        text (g, label, { 19, 0, 48, b.getHeight() }, font (W::medium, 11, 0.16f), col::muted);
        text (g, format (value), { 50, 0, b.getWidth() - 69, b.getHeight() }, font (W::regular, 13), col::text,
              juce::Justification::centredRight);
    }
    void mouseDown (const juce::MouseEvent& e) override { attachment.beginGesture(); position = value; lastY = e.position.y; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        position += (lastY - e.position.y) * step * (e.mods.isShiftDown() ? 0.2f : 1.0f);
        lastY = e.position.y;
        const auto& r = param.getNormalisableRange();
        attachment.setValueAsPartOfGesture (juce::jlimit (r.start, r.end, position));
    }
    void mouseUp (const juce::MouseEvent&) override { attachment.endGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { position = defaultValue(); attachment.setValueAsPartOfGesture (position); }

private:
    juce::String label;
    juce::String (*format) (float);
    float step, position = 0.0f, lastY = 0.0f;
};

// Botão de bypass (ícone de power). Aceso = plugin ligado.
class BypassButton : public ParamControl
{
public:
    using ParamControl::ParamControl;
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const bool active = ! isOn();
        pill (g, b, active ? col::powerFill : col::pill, active ? col::amber.withAlpha (0.55f) : col::border);
        juce::Path p;
        const auto c = b.getCentre();
        p.startNewSubPath (c.x, c.y - 6.5f);
        p.lineTo (c.x, c.y - 0.5f);
        p.addCentredArc (c.x, c.y + 0.2f, 6.0f, 6.0f, 0.0f, juce::MathConstants<float>::pi * 0.22f,
                         juce::MathConstants<float>::pi * 1.78f, true);
        g.setColour (active ? col::amber : col::dim);
        g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    void mouseUp (const juce::MouseEvent& e) override { toggleIfInside (e); }
};

// Botão redondo "⋯" que abre o painel Advanced.
class MoreButton : public juce::Component
{
public:
    std::function<void()> onClick;
    bool lit = false;
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        pill (g, b, col::pill, lit ? col::amber.withAlpha (0.8f) : col::border);
        g.setColour (col::bright);
        for (int i = -1; i <= 1; ++i) g.fillEllipse (b.getCentreX() + (float) i * 8.0f - 2.4f, b.getCentreY() - 2.4f, 4.8f, 4.8f);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (getLocalBounds().contains (e.getPosition()) && onClick) onClick();
    }
};

// A | B
class ABSwitch : public juce::Component
{
public:
    std::function<bool()> isB;
    std::function<void (bool)> select;
    void paint (juce::Graphics& g) override
    {
        pill (g, getLocalBounds().toFloat());
        const bool b2 = isB && isB();
        for (int i = 0; i < 2; ++i)
        {
            const auto r = half (i);
            const bool on = (i == 1) == b2;
            if (on) { g.setColour (col::amber); g.fillEllipse (r); }
            text (g, i == 0 ? "A" : "B", r, font (on ? W::bold : W::medium, 13), on ? col::ink : col::soft, juce::Justification::centred);
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < 2; ++i)
            if (half (i).contains (e.position) && select) { select (i == 1); repaint(); }
    }

private:
    juce::Rectangle<float> half (int i) const
    {
        return { i == 0 ? 4.0f : (float) getWidth() - 40.0f, 4.0f, 36.0f, 36.0f };
    }
};
} // namespace ui
