#pragma once
// Motor PROVISÓRIO do lusVERB. O som passa intacto; o que existe aqui é só o modelo do mockup
// (docs/ui/lusVERB/mockup/common.js) que alimenta a área visual, movido pelo nível real da entrada.
// O motor do Chamber substitui este arquivo mantendo describe() e Live.
// Sem dependência do JUCE, para poder ser testado sozinho.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace lus
{
struct Settings
{
    float distance = 35.0f;  // 0 a 100
    int type = 1;            // 0 Room, 1 Chamber, 2 Plate, 3 Hall
    float decay = 1.5f;      // s
    float tone = 0.0f;       // -100 a +100
    float preMs = 10.0f;     // já resolvido (com o Sync, pelo andamento)
    float deEssDb = 0.0f, ducking = 0.0f;
    float hpHz = 0.0f, lpHz = 20000.0f; // 0 e 20000 = Off
    float motion = 0.0f, width = 100.0f;
    bool lowMono = false, monoCheck = false, bypass = false;

    bool operator== (const Settings&) const = default;
};

enum Band { low, mid, high };

// O que a área visual precisa saber da resposta do reverb, em dB em relação à voz.
struct Response
{
    struct Reflection { float ms, db, pan; };
    std::array<Reflection, 16> early {};
    int numEarly = 0;
    float earlySpanMs = 0.0f;           // quanto duram as primeiras reflexões
    float preMs = 0.0f;
    std::array<float, 3> rt {};         // tempo de queda (60 dB) do grave, médio e agudo, em s
    std::array<float, 3> offset {};     // nível de cada banda em relação ao médio, em dB
    float tailDb = -12.0f;              // nível de início da cauda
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
    struct Spec { int n; float span, build; uint32_t seed; };
    static constexpr Spec specs[4] { { 9, 28, 5, 11 }, { 12, 52, 14, 23 }, { 0, 0, 2, 37 }, { 14, 88, 38, 41 } };
    const auto& T = specs[std::clamp (s.type, 0, 3)];
    const float d = s.distance / 100.0f, tone = s.tone / 100.0f;

    Response r;
    r.preMs = s.preMs;
    const float lowMul = 1.12f + 0.08f * d;
    r.rt = { s.decay * lowMul, s.decay, s.decay * std::max (0.22f, 0.66f + 0.34f * tone) * (1.0f - 0.2f * d) };
    r.tailDb = -16.0f + 11.0f * d;
    const float lowCut = s.hpHz >= 20.0f ? -16.0f * std::log (s.hpHz / 20.0f) / std::log (25.0f) - 2.0f : 0.0f;
    const float highCut = s.lpHz < 19990.0f ? -16.0f * (1.0f - std::log10 (s.lpHz / 2000.0f)) - 2.0f : 0.0f;
    r.offset = { lowCut + 1.0f, 0.0f, highCut - 2.0f - 6.0f * d };
    r.buildS = T.build * (1.0f + 0.6f * d) / 1000.0f;
    r.tailEnd = s.decay * lowMul * 1.03f;
    r.earlySpanMs = T.span * (1.0f - 0.35f * d);

    uint32_t a = T.seed; // mesmo sorteio do mockup: as reflexões são sempre as mesmas
    auto rnd = [&a] {
        a += 0x6D2B79F5u;
        uint32_t t = a;
        t = (t ^ (t >> 15)) * (t | 1u);
        t ^= t + (t ^ (t >> 7)) * (t | 61u);
        return (float) ((double) (t ^ (t >> 14)) / 4294967296.0);
    };
    const float w = std::min (1.5f, s.width / 100.0f);
    r.numEarly = T.n;
    for (int i = 0; i < T.n; ++i)
    {
        const float f = std::pow (std::clamp (((float) i + 0.5f + 0.7f * (rnd() - 0.5f)) / (float) T.n, 0.02f, 1.0f), 1.25f);
        auto& e = r.early[(size_t) i];
        e.ms = 1.5f + r.earlySpanMs * f;
        e.db = -3.0f - 11.0f * d - 15.0f * f - 4.0f * rnd() - (i % 3 != 0 ? 2.0f : 0.0f);
        e.pan = (rnd() * 2.0f - 1.0f) * w * 0.9f;
        rnd();
    }
    return r;
}

// Valores ao vivo, escritos pelo áudio e lidos pela interface.
struct Live
{
    std::atomic<float> voice { 0.0f };    // nível que entra, 0 a 1 (1 = 0 dB na área visual)
    std::atomic<float> early { 0.0f };    // brilho das primeiras reflexões, 0 a 1
    std::atomic<float> tail { -90.0f };   // nível da cauda em dB, sem o nível de início da cauda
    std::atomic<float> duckDb { 0.0f }, deEssDb { 0.0f };
    std::atomic<uint32_t> tick { 0 };     // muda enquanto o áudio estiver rodando
};

class VerbEngine
{
public:
    // Pico de entrada que chega ao topo (0 dB) da área visual.
    static constexpr float kTopDbfs = -6.0f;

    Live live;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        chunk = std::max (1, (int) std::round (fs * 0.005)); // um passo do modelo a cada 5 ms
        history.assign ((size_t) std::ceil (2.0 / 0.005) + 1, {});
        hpCoef = 1.0f - std::exp (-6.2831853f * 5000.0f / (float) fs);
        reset();
    }

    void reset()
    {
        std::fill (history.begin(), history.end(), In {});
        head = count = 0;
        peak = sPeak = lpState = voice = follow = early = deEss = 0.0f;
        energy = 0.0f;
        publish (0.0f);
    }

    void setSettings (const Settings& s) { set = s; }

    // Só lê a entrada: o áudio não é tocado.
    void analyse (const float* l, const float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float x = r != nullptr ? 0.5f * (l[i] + r[i]) : l[i];
            lpState += hpCoef * (x - lpState);
            peak = std::max (peak, std::abs (x));
            sPeak = std::max (sPeak, std::abs (x - lpState));
            if (++count >= chunk) { step(); count = 0; peak = sPeak = 0.0f; }
        }
    }

private:
    struct In { float level = 0.0f; bool sibilant = false; };

    void step()
    {
        const float dt = (float) chunk / (float) fs;
        const float ref = std::pow (10.0f, kTopDbfs / 20.0f);
        const float in = std::isfinite (peak) ? std::min (1.0f, peak / ref) : 0.0f;
        voice = std::max (in, voice * std::exp (-dt / 0.05f));
        head = (head + 1) % (int) history.size();
        history[(size_t) head] = { in, in > 0.02f && sPeak > 0.6f * peak };

        const int size = (int) history.size();
        const int back = std::clamp ((int) std::lround (set.preMs / 1000.0f / dt), 0, size - 1);
        const auto& h = history[(size_t) ((head - back + size) % size)];

        const float ess = h.sibilant ? -0.85f * set.deEssDb : 0.0f;
        deEss += (ess - deEss) * (1.0f - std::exp (-dt / 0.02f));
        const float wet = set.bypass ? 0.0f : h.level * std::pow (10.0f, deEss / 20.0f);
        follow += (voice - follow) * (1.0f - std::exp (-dt / (voice > follow ? 0.02f : 0.35f)));

        const float k = std::exp (-13.8155f * dt / std::max (0.05f, set.decay)); // 60 dB no Decay
        energy = energy * k + (1.0f - k) * wet * wet;
        early = std::max (early * std::exp (-dt / 0.07f), wet);
        publish (-(set.ducking / 100.0f) * 14.0f * std::min (1.0f, follow * 1.3f));
    }

    void publish (float duck)
    {
        const auto o = std::memory_order_relaxed;
        live.voice.store (voice, o);
        live.early.store (early, o);
        live.tail.store (10.0f * std::log10 (energy + 1.0e-9f), o);
        live.duckDb.store (duck, o);
        live.deEssDb.store (deEss, o);
        live.tick.fetch_add (1, o);
    }

    Settings set;
    double fs = 48000.0;
    int chunk = 240, count = 0, head = 0;
    float hpCoef = 0.5f, lpState = 0.0f, peak = 0.0f, sPeak = 0.0f;
    float voice = 0.0f, follow = 0.0f, early = 0.0f, deEss = 0.0f, energy = 0.0f;
    std::vector<In> history;
};
} // namespace lus
