#pragma once
// Parâmetros do lusVERB: nomes, faixas, textos. Faixas e formatos de docs/ui/lusVERB/SPEC_UI.md.

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <cmath>

namespace ids
{
inline const juce::String distance { "distance" }, type { "type" }, decay { "decay" }, tone { "tone" },
    preDelay { "preDelay" }, preSync { "preSync" }, preNote { "preNote" }, mix { "mix" }, output { "output" },
    deEss { "deEss" }, ducking { "ducking" }, hpf { "hpf" }, lpf { "lpf" }, motion { "motion" }, width { "width" },
    lowMono { "lowMono" }, monoCheck { "monoCheck" }, bypass { "bypass" };
}

namespace params
{
inline const juce::StringArray typeNames { "Room", "Chamber", "Plate", "Hall" };
inline const juce::StringArray noteNames { "1/64", "1/32", "1/16", "1/8" };
// Duração de cada nota do Sync, em semínimas.
inline constexpr std::array<float, 4> noteQuarters { 0.0625f, 0.125f, 0.25f, 0.5f };

// Tipos que já têm motor aprovado. Os outros aparecem apagados na interface.
inline bool typeReady (int t) { return t == 1; }

// O que um preset guarda. Mix, Out, Bypass e Mono Check ficam de fora: dependem da sessão.
inline const std::array<juce::String, 14> presetIds { ids::distance, ids::type, ids::decay, ids::tone, ids::preDelay,
    ids::preSync, ids::preNote, ids::deEss, ids::ducking, ids::hpf, ids::lpf, ids::motion, ids::width, ids::lowMono };

// ---------------------------------------------------------------- textos
inline const juce::String minus() { return juce::String::fromUTF8 ("\xe2\x88\x92"); }
inline juce::String whole (float v) { return juce::String (juce::roundToInt (v)); }
inline juce::String percent (float v) { return whole (v) + "%"; }
inline juce::String ms (float v) { return whole (v) + " ms"; }
inline juce::String seconds (float s)
{
    if (s < 0.9995f) return whole (s * 1000.0f) + " ms";
    return juce::String (s, s < 9.995f ? 2 : 1) + " s";
}
inline juce::String tone (float v)
{
    const int n = juce::roundToInt (v);
    return n == 0 ? juce::String ("0") : n < 0 ? "Dark " + juce::String (-n) : "Bright " + juce::String (n);
}
inline juce::String outDb (float v)
{
    if (std::abs (v) < 0.05f) return "0.0 dB";
    return (v < 0 ? minus() : juce::String()) + juce::String (std::abs (v), 1) + " dB";
}
inline juce::String deEss (float v) { return v < 0.05f ? juce::String ("Off") : minus() + juce::String (v, 1) + " dB"; }
inline juce::String hertz (float h)
{
    if (h < 999.5f) return whole (h) + " Hz";
    return juce::String (h / 1000.0f, h >= 9950.0f ? 0 : 1) + " kHz";
}
inline bool hpOff (float h) { return h < 20.0f; }
inline bool lpOff (float h) { return h >= 19990.0f; }
inline juce::String hp (float h) { return hpOff (h) ? juce::String ("Off") : hertz (h); }
inline juce::String lp (float h) { return lpOff (h) ? juce::String ("Off") : hertz (h); }

// ---------------------------------------------------------------- faixas
// Decay: s = 0,2 * 50^x
inline juce::NormalisableRange<float> decayRange()
{
    return { 0.2f, 10.0f,
             [] (float a, float, float x) { return a * std::pow (50.0f, x); },
             [] (float a, float, float v) { return std::log (v / a) / std::log (50.0f); },
             [] (float a, float b, float v) { return juce::jlimit (a, b, std::round (v * 100.0f) * 0.01f); } };
}
// HP: os primeiros 2% do curso são Off (0); o resto vai de 20 a 500 Hz em escala logarítmica.
inline juce::NormalisableRange<float> hpRange()
{
    return { 0.0f, 500.0f,
             [] (float, float, float x) { return x < 0.02f ? 0.0f : 20.0f * std::pow (25.0f, (x - 0.02f) / 0.98f); },
             [] (float, float, float v) { return v < 20.0f ? 0.0f : 0.02f + 0.98f * std::log (v / 20.0f) / std::log (25.0f); },
             [] (float, float b, float v) { return v < 20.0f ? 0.0f : juce::jmin (b, std::round (v)); } };
}
// LP: de 2 a 20 kHz em escala logarítmica; o último 1,5% do curso é Off (20 kHz).
inline juce::NormalisableRange<float> lpRange()
{
    return { 2000.0f, 20000.0f,
             [] (float a, float b, float x) { return x >= 0.985f ? b : a * std::pow (10.0f, x / 0.985f); },
             [] (float a, float, float v) { return lpOff (v) ? 1.0f : 0.985f * std::log10 (v / a); },
             [] (float a, float b, float v) { return lpOff (v) ? b : juce::jlimit (a, b, std::round (v * 0.1f) * 10.0f); } };
}

// Número digitado na DAW ("320 ms", "1.5 s", "-6 dB", "Off", "8 kHz").
inline float number (const juce::String& s) { return s.replace (minus(), "-").replaceCharacter (',', '.').retainCharacters ("0123456789.-").getFloatValue(); }

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto add = [&layout] (const String& id, const String& name, NormalisableRange<float> r, float def,
                          String (*show) (float), float (*read) (const String&))
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([show] (float v, int) { return show (v); })
                                           .withValueFromStringFunction ([read] (const String& s) { return read (s); })));
    };
    auto toggle = [&layout] (const String& id, const String& name)
    { layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, false)); };
    const NormalisableRange<float> r100 (0.0f, 100.0f, 1.0f);

    add (ids::distance, "Distance", r100, 35.0f, whole, number);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::type, 1 }, "Type", typeNames, 1));
    add (ids::decay, "Decay", decayRange(), 1.5f, seconds,
         [] (const String& s) { return number (s) * (s.containsIgnoreCase ("ms") ? 0.001f : 1.0f); });
    add (ids::tone, "Tone", { -100.0f, 100.0f, 1.0f }, 0.0f, tone,
         [] (const String& s) { return number (s) * (s.containsIgnoreCase ("dark") ? -1.0f : 1.0f); });
    add (ids::preDelay, "Pre-delay", { 0.0f, 200.0f, 1.0f }, 10.0f, ms, number);
    toggle (ids::preSync, "Pre-delay Sync");
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::preNote, 1 }, "Pre-delay Note", noteNames, 2));
    add (ids::mix, "Mix", r100, 100.0f, percent, number);
    add (ids::output, "Out", { -12.0f, 12.0f, 0.1f }, 0.0f, outDb, number);
    add (ids::deEss, "De-ess", { 0.0f, 12.0f, 0.5f }, 0.0f, deEss, [] (const String& s) { return std::abs (number (s)); });
    add (ids::ducking, "Ducking", r100, 0.0f, percent, number);
    add (ids::hpf, "HP", hpRange(), 0.0f, hp, number);
    add (ids::lpf, "LP", lpRange(), 20000.0f, lp, [] (const String& s) {
        return s.containsIgnoreCase ("off") ? 20000.0f : number (s) * (s.containsIgnoreCase ("k") ? 1000.0f : 1.0f); });
    add (ids::motion, "Motion", r100, 0.0f, whole, number);
    add (ids::width, "Width", { 0.0f, 150.0f, 1.0f }, 100.0f, percent, number);
    toggle (ids::lowMono, "Low Mono");
    toggle (ids::monoCheck, "Mono Check");
    toggle (ids::bypass, "Bypass");
    return layout;
}
} // namespace params
