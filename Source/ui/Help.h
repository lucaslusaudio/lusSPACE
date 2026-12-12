#pragma once
// Textos da barra de ajuda (docs/ui/lusVERB/mockup/common.js). No máximo 2 linhas.

#include <juce_core/juce_core.h>

namespace ui::help
{
inline juce::String u (const char* s) { return juce::String::fromUTF8 (s); }

inline const juce::String
    idle = u ("Hover a control to see what it does · Drag to adjust · Shift = fine · Double-click = default · Drag the corner to resize"),
    presets = u ("Presets — arrows step through them; click the name for the list. Your own presets live in Documents/Lucas Lus Audio/lusVERB."),
    mix = u ("Mix — dry/wet balance. On an aux send keep it at 100% (reverb only); lower it only when lusVERB sits on the track."),
    out = u ("Out — output level of the plugin, ±12 dB."),
    ab = u ("A/B — two complete settings to compare; click the other letter to switch."),
    bypass = u ("Bypass — lit = lusVERB is on. Off = the signal passes untouched."),
    distance = u ("Distance — moves the voice from near to far: fewer early reflections, more tail, a darker and denser space. Pre-delay stays as you set it."),
    type = u ("Type — the kind of space: Room (small, short, down to 0.2 s), Chamber (dense and smooth), Plate (instant, no early echoes), Hall (large, slow bloom)."),
    decay = u ("Decay — how long the tail lasts (time to fall 60 dB), 0.2 to 10 s."),
    tone = u ("Tone — how the tail colours while it falls: Dark lets the highs die first, Bright keeps them to the end."),
    pre = u ("Pre-delay — the gap between the voice and the reverb, 0 to 200 ms. With Sync on, in notes of the song tempo (1/64 to 1/8)."),
    sync = u ("Sync — pre-delay in notes of the song tempo instead of milliseconds."),
    more = u ("Advanced — De-ess, Ducking, HP/LP, Motion, Width, Low Mono and Mono Check."),
    deEss = u ("De-ess — holds the \"s\" sounds back before they enter the reverb, up to 12 dB. The dry voice is never touched."),
    duck = u ("Ducking — the reverb steps back while the voice sings and comes back in the gaps."),
    hp = u ("HP — cuts the lows of the reverb (Off to 500 Hz). The dry voice is never touched."),
    lp = u ("LP — cuts the highs of the reverb (Off to 2 kHz). The dry voice is never touched."),
    motion = u ("Motion — slow movement in the tail (modulation). 0 = still, like most of your presets."),
    width = u ("Width — stereo opening of the reverb: 0% = mono, 100% = natural, up to 150%."),
    lowMono = u ("Low Mono — keeps the lows of the tail in mono (below 150 Hz). Off by default."),
    size = u ("Size — window size: Mini to Very Large, or Custom Size, the last one you made by dragging the corner."),
    monoCheck = u ("Mono Check — listens to the reverb folded to mono, to check it. Not saved with the session."),
    display = u ("Display — voice, pre-delay gap, early reflections and the tail falling. Drag the tail end = Decay · the gap edge = Pre-delay · up/down = Distance");

inline const juce::StringArray all { idle, presets, mix, out, ab, bypass, distance, type, decay, tone, pre, sync, more, deEss, duck, hp, lp, motion, width, lowMono, monoCheck, display, size };
} // namespace ui::help
