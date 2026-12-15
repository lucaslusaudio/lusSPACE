#pragma once
// Cores e fontes da linha lus: o Theme do lusLAYERS, com os tons de docs/ui/lusVERB/SPEC_UI.md.

#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

namespace ui
{
namespace col
{
inline const juce::Colour
    text { 0xffdcdcdc }, bright { 0xfff2f2f2 }, soft { 0xffa8a8a8 }, muted { 0xff858585 }, dim { 0xff7a7a7a },
    amber { 0xfff2b53b }, ink { 0xff141414 },
    blue { 0xff2d5a94 },
    blueDeep { 0xff193863 },  // fim do degradê da Distance
    bgCenter { 0xff1b1b1b }, bgMid { 0xff131313 }, bgEdge { 0xff0e0e0e },
    dock { 0xff171717 }, popover { 0xff1c1c1c }, pill { 0xff1a1a1a },
    border { 0xff2a2a2a }, track { 0xff303030 }, notch { 0xff4a4a4a }, axis { 0xff5e5e5e },
    onFill { 0xff3a2e17 }, powerFill { 0xff2a2214 };   // fundos acesos: botões e bypass
}

// NUNCA guardar imagem, fonte ou outro recurso gráfico em variável static: ele só seria solto quando a DAW
// descarrega o plugin, e aí o driver de vídeo trava o processo ("Reaper fechado, mas rodando").
// Conferir com tools/unload_test.cpp.

// Granulado leve, igual em toda abertura (sem aleatoriedade de verdade). Uma imagem nova a cada chamada.
inline juce::Image grain()
{
    juce::Image im (juce::Image::ARGB, 192, 192, true, juce::SoftwareImageType());
    uint32_t s = 0x2545F491u;
    for (int y = 0; y < im.getHeight(); ++y)
        for (int x = 0; x < im.getWidth(); ++x)
        {
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            const auto v = (juce::uint8) (s >> 24);
            im.setPixelAt (x, y, juce::Colour (255, 255, 255).withAlpha (0.009f + (float) v / 255.0f * 0.032f));
        }
    return im;
}

// As fontes vivem enquanto houver uma janela aberta (a janela segura um SharedResourcePointer<Fonts>).
struct Fonts
{
    juce::Typeface::Ptr light, regular, medium, bold;

    Fonts()
    {
        light = juce::Typeface::createSystemTypefaceFor (BinaryData::SatoshiLight_otf, BinaryData::SatoshiLight_otfSize);
        regular = juce::Typeface::createSystemTypefaceFor (BinaryData::SatoshiRegular_otf, BinaryData::SatoshiRegular_otfSize);
        medium = juce::Typeface::createSystemTypefaceFor (BinaryData::SatoshiMedium_otf, BinaryData::SatoshiMedium_otfSize);
        bold = juce::Typeface::createSystemTypefaceFor (BinaryData::SatoshiBold_otf, BinaryData::SatoshiBold_otfSize);
    }
};

enum class W { light, regular, medium, bold };

// Tamanho em px e espaçamento em em, como na especificação (no JUCE a altura da fonte inclui as
// folgas de cima e de baixo, então os números não são os mesmos).
inline juce::Font font (W w, float px, float spacing = 0.0f)
{
    const juce::SharedResourcePointer<Fonts> shared;
    const auto& f = shared.get();
    auto tf = w == W::light ? f.light : w == W::medium ? f.medium : w == W::bold ? f.bold : f.regular;
    const juce::Font base (juce::FontOptions (tf).withPointHeight (px));
    return base.withExtraKerningFactor (spacing * px / base.getHeight());
}

inline float textWidth (const juce::Font& f, const juce::String& s)
{
    return juce::GlyphArrangement::getStringWidth (f, s);
}

inline void text (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, const juce::Font& f,
                  juce::Colour c, juce::Justification j = juce::Justification::centredLeft)
{
    g.setFont (f);
    g.setColour (c);
    g.drawText (s, r, j, false);
}
} // namespace ui
