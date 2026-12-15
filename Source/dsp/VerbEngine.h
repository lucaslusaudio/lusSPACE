#pragma once
// O motor visto pelo plugin: os ajustes, o áudio e o que a área visual desenha.
// O som está em ReverbEngine.h. Por enquanto só existe o Chamber: os outros tipos soam como ele.

#include "ReverbEngine.h"

namespace lus
{
struct Settings : reverb::Params
{
    int type = 1; // 0 Room, 1 Chamber, 2 Plate, 3 Hall
    bool operator== (const Settings&) const = default;
};

enum Band { low, mid, high };

// A resposta do reverb para a área visual, calculada dos mesmos números que o áudio usa.
// Níveis em dB em relação à voz.
struct Response
{
    struct Reflection { float ms, db, pan; };
    std::array<Reflection, reverb::Design::kEarly> early {};
    int numEarly = 0;
    float earlySpanMs = 0.0f;           // quanto duram as primeiras reflexões
    float preMs = 0.0f;
    std::array<float, 3> rt {};         // tempo de queda (60 dB) do grave, médio e agudo, em s
    std::array<float, 3> offset {};     // nível de cada banda em relação ao médio, em dB
    float tailDb = -12.0f;              // nível da cauda quando a voz para
    float buildS = 0.01f;               // quanto a cauda demora a crescer
    float tailEnd = 1.5f;               // fim da banda mais longa, em s

    // Nível da cauda (dB) num tempo depois do pre-delay.
    float levelAt (float t, Band b) const
    {
        const float grow = t < buildS ? std::max (-30.0f, 20.0f * std::log10 (std::max (t, 1.0e-4f) / buildS)) : 0.0f;
        return tailDb + offset[b] + grow - 60.0f * t / rt[b];
    }
};

inline Response describe (const Settings& s)
{
    static const reverb::Tuning tuning;
    const auto d = reverb::Design::make (tuning, s.distance, s.decay, s.tone);

    Response r;
    r.preMs = s.preMs;
    r.rt = { d.decay, d.decay, d.decay * d.trebleRatio };
    r.tailDb = d.tailEnergy;
    r.buildS = 0.0006f * d.diffMs; // a energia do difusor se concentra perto do meio dele
    r.tailEnd = d.decay * 1.03f;
    r.earlySpanMs = 0.8f + d.spanMs;

    // Cor do ambiente em 4 kHz, e HP e LP de 12 dB por oitava vistos em 125 Hz e 4 kHz
    const float pole = 4000.0f / tuning.colourHz;
    const float colour = -20.0f * std::log10 (1.0f + pole * pole) + d.shelfDb * reverb::Design::shelfShape (4000.0f);
    const float hp = s.hpHz >= 20.0f ? -10.0f * std::log10 (1.0f + std::pow (s.hpHz / 125.0f, 4.0f)) : 0.0f;
    const float lp = s.lpHz < 19990.0f ? -10.0f * std::log10 (1.0f + std::pow (4000.0f / s.lpHz, 4.0f)) : 0.0f;
    r.offset = { 1.0f + hp, 0.0f, colour + lp };

    const float w = std::min (1.5f, s.width * 0.01f);
    for (const auto& p : reverb::Design::pattern())
        r.early[(size_t) r.numEarly++] = { 0.8f + d.spanMs * p[0], 20.0f * std::log10 (d.earlyGain) + p[1], p[2] * w };
    return r;
}

using VerbEngine = reverb::Engine;
} // namespace lus
