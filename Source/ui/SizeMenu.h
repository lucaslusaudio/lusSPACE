#pragma once
// Botão de tamanho da janela, ao lado do canto de redimensionar: cinco tamanhos prontos e "Custom Size",
// que é o último tamanho feito arrastando o canto.

#include "Look.h"
#include "Widgets.h"

namespace ui
{
struct WindowSize { const char* name; int width; };
inline constexpr std::array<WindowSize, 5> windowSizes { { { "Mini", 700 }, { "Small", 850 }, { "Medium", 1000 }, { "Large", 1300 }, { "Very Large", 1600 } } };

// Índice do tamanho pronto, ou -1 (Custom). A DAW pode arredondar a janela em 1 ou 2 px.
inline int windowSizeIndex (int width)
{
    for (size_t i = 0; i < windowSizes.size(); ++i)
        if (std::abs (windowSizes[i].width - width) <= 2) return (int) i;
    return -1;
}

class SizeButton : public juce::Component
{
public:
    std::function<int()> currentWidth, customWidth, largestWidth; // customWidth: 0 = ainda não existe
    std::function<void (int)> choose;

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const bool over = isMouseOver();
        pill (g, b, col::pill, over ? col::notch : col::border);
        g.setColour (over ? col::bright : col::soft);
        const auto c = b.getCentre();
        for (const float s : { -1.0f, 1.0f }) // duas setas na diagonal, para fora
        {
            const juce::Point<float> tip { c.x + 5.0f * s, c.y + 5.0f * s };
            juce::Path p;
            p.startNewSubPath (tip.x - 4.0f * s, tip.y);
            p.lineTo (tip);
            p.lineTo (tip.x, tip.y - 4.0f * s);
            p.startNewSubPath (tip);
            p.lineTo (c.x + 1.3f * s, c.y + 1.3f * s);
            g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
        }
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (getLocalBounds().contains (e.getPosition())) showMenu();
    }

    void showMenu()
    {
        const int now = windowSizeIndex (currentWidth()), custom = customWidth();
        auto item = [] (int id, const juce::String& name, int width, bool enabled, bool ticked) {
            juce::PopupMenu::Item i (name);
            i.itemID = id;
            i.isEnabled = enabled;
            i.isTicked = ticked;
            if (width > 0) i.shortcutKeyDescription = juce::String (juce::roundToInt (width / 10.0f)) + "%";
            return i;
        };
        juce::PopupMenu m;
        m.setLookAndFeel (&look.get());
        m.addItem (item (100, "Custom Size", custom, custom > 0, now < 0));
        for (int i = 0; i < (int) windowSizes.size(); ++i) // os que não cabem na tela ficam apagados
            m.addItem (item (1 + i, windowSizes[(size_t) i].name, windowSizes[(size_t) i].width, windowSizes[(size_t) i].width <= largestWidth(), now == i));
        juce::Component::SafePointer<SizeButton> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (170), [safe, custom] (int r) {
            if (safe == nullptr || r == 0) return;
            safe->choose (r == 100 ? custom : windowSizes[(size_t) (r - 1)].width);
        });
    }

private:
    juce::SharedResourcePointer<Look> look;
};
} // namespace ui
