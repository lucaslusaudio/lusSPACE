#pragma once
// Motor do lusVERB. Primeiro tipo: Chamber. Só C++20, sem JUCE: roda sozinho em tools/render.cpp.
//
//   entrada -> pre-delay -> de-ess -+-> primeiras reflexões ------------------+
//                                   +-> difusor (4 estágios) -+-> começo denso -+-> cor -> ... -> Mix/Out
//                                                             +-> cauda (32 linhas com realimentação)
//
// - Latência zero. O processamento anda em passos de controle fixos no tempo: o resultado não
//   depende do tamanho do buffer.
// - Nenhum tempo de atraso "escorrega": toda mudança de tempo é uma troca com fade, sem estalo nem
//   desafinação. Com Motion em 0 tudo fica parado de verdade.
// - Tempos em ms e filtros calculados pela frequência real: mesmo som de 44,1 a 192 kHz.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <vector>

namespace lus::reverb
{
struct Params
{
    float distance = 35.0f;   // 0 a 100
    float decay = 1.5f;       // s
    float tone = 0.0f;        // -100 a +100
    float preMs = 10.0f;      // já resolvido (com o Sync, pelo andamento)
    float deEssDb = 0.0f, ducking = 0.0f;
    float hpHz = 0.0f, lpHz = 20000.0f; // abaixo de 20 e a partir de 19990 = Off
    float motion = 0.0f, width = 100.0f;
    float mix = 100.0f, outDb = 0.0f;
    bool lowMono = false, monoCheck = false, bypass = false;

    bool operator== (const Params&) const = default;
};

// Um valor que muda com a Distance: perto (0), padrão (35) e longe (100), com passagem suave.
struct Curve
{
    float nearV, midV, farV;
    float at (float d) const
    {
        constexpr float m = 0.35f;
        const float s0 = (midV - nearV) / m, s1 = (farV - midV) / (1.0f - m);
        const float sm = s0 * s1 <= 0.0f ? 0.0f : 2.0f * s0 * s1 / (s0 + s1); // inclinação no meio, sem passar do ponto
        const bool lo = d < m;
        const float h = lo ? m : 1.0f - m, u = lo ? d / m : (d - m) / h;
        const float a = lo ? nearV : midV, b = lo ? midV : farV;
        const float ta = (lo ? 1.5f * s0 - 0.5f * sm : sm) * h, tb = (lo ? sm : 1.5f * s1 - 0.5f * sm) * h;
        return a + u * (ta + u * ((3.0f * (b - a) - 2.0f * ta - tb) + u * (2.0f * (a - b) + ta + tb)));
    }
};

// Os números que fazem o Chamber soar como soa.
struct Tuning
{
    // Difusor: duração total, em ms. É ele que decide quando a energia chega ao pico.
    Curve diffMs { 10.0f, 26.0f, 105.0f };
    // Níveis antes da normalização, em dB: reflexões e começo denso contra a cauda.
    Curve earlyDb { 2.5f, -5.0f, -14.0f };
    Curve bodyDb { 2.0f, -12.0f, -20.0f };
    Curve earlySpanMs { 46.0f, 42.0f, 34.0f };
    Curve shelfDb { 1.0f, -0.5f, -4.5f };  // 8 kHz conforme a distância
    Curve trimDb { -1.3f, 0.0f, 0.2f };   // acerto fino do volume percebido
    float lineMinMs = 37.0f, lineMaxMs = 113.0f;
    float sizePower = 0.5f, sizeMin = 0.3f, sizeMax = 1.6f, sizeRef = 1.5f; // o ambiente encolhe com o Decay
    float diffPerDecay = 0.13f;           // difusor: no máximo esta parte do Decay
    float spanPerDecay = 0.06f;           // primeiras reflexões: idem
    float trebleDark = 0.35f, trebleMid = 0.83f, trebleBright = 1.02f; // RT60 em 4 kHz contra o médio
    float dampHz = 8000.0f;
    float colourHz = 7200.0f;             // cor fixa do ambiente (dois polos)
    float toneShelfDb = 2.5f;             // quanto o Tone já muda no começo, em 8 kHz
    float subHz = 38.0f;
    float levelDb = -1.5f;                // energia do reverb contra a da entrada (mediana das referências)
    float duckDb = 14.0f;                 // Ducking em 100%
    float motionMs = 0.55f;
};

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float lerp (float a, float b, float t) { return a + (b - a) * t; }

// ---------------------------------------------------------------- o ajuste traduzido em física
struct Design
{
    static constexpr int kLines = 32, kDiff = 8, kStages = 4, kEarly = 16;

    float size = 1, diffMs = 26, spanMs = 42;
    float earlyGain = 1, bodyGain = 1, tailGain = 1; // já normalizados
    float trebleRatio = 0.83f, shelfDb = 0, dampHz = 8000;
    float tailEnergy = 0;   // dB: nível da cauda contra uma voz sustentada
    float decay = 1.5f;

    struct Reflection { float ms, gain, pan; bool flip; };

    // Desenho das reflexões: posição relativa (0 a 1), nível em dB, lado e polaridade.
    static const std::array<std::array<float, 4>, kEarly>& pattern()
    {
        static const std::array<std::array<float, 4>, kEarly> p { {
            { 0.000f, 0.0f, -0.72f, 1 },  { 0.047f, -1.0f, 0.80f, 1 },  { 0.103f, -2.2f, -0.95f, -1 }, { 0.149f, -1.6f, 0.97f, -1 },
            { 0.214f, -3.0f, 0.70f, 1 },  { 0.268f, -2.6f, -0.85f, 1 }, { 0.331f, -4.4f, 0.92f, -1 },  { 0.379f, -3.6f, -0.70f, -1 },
            { 0.452f, -5.2f, 0.98f, 1 },  { 0.507f, -5.0f, -0.98f, 1 }, { 0.581f, -6.6f, 0.75f, -1 },  { 0.643f, -6.2f, -0.88f, -1 },
            { 0.729f, -7.8f, 0.85f, 1 },  { 0.806f, -8.0f, -0.78f, 1 }, { 0.902f, -9.6f, 0.95f, -1 },  { 1.000f, -10.0f, -0.95f, -1 } } };
        return p;
    }

    static float lineMs (const Tuning& t, int i) // distribuição logarítmica, sem múltiplos em comum
    {
        static constexpr std::array<float, kLines> jitter { 0.11f, -0.23f, 0.31f, -0.08f, 0.19f, -0.34f, 0.05f, 0.27f, -0.17f, 0.36f, -0.29f,
            0.02f, 0.22f, -0.13f, 0.33f, -0.37f, 0.14f, -0.04f, 0.25f, -0.26f, 0.09f, 0.35f, -0.19f, -0.32f, 0.29f, 0.01f, -0.11f, 0.17f, -0.22f,
            0.07f, 0.38f, -0.06f };
        const float u = ((float) i + 0.5f + jitter[(size_t) i]) / (float) kLines;
        return t.lineMinMs * std::pow (t.lineMaxMs / t.lineMinMs, u);
    }

    // Onde cada linha é ouvida, de 0 (entrada dela) a 1 (fim). Espalhados por igual, a cauda começa
    // logo e cai sem falha; ouvindo só o fim das linhas sobra um buraco depois do ataque.
    static float spot (int i) { const float u = 0.5f + 0.6180340f * (float) i; return 0.98f * (u - std::floor (u)); }

    static Design make (const Tuning& t, float distance, float decay, float tone)
    {
        Design r;
        const float d = std::clamp (distance * 0.01f, 0.0f, 1.0f), tn = std::clamp (tone * 0.01f, -1.0f, 1.0f);
        r.decay = std::clamp (decay, 0.2f, 10.0f);
        r.size = std::clamp (std::pow (r.decay / t.sizeRef, t.sizePower), t.sizeMin, t.sizeMax);
        r.diffMs = softMin (t.diffMs.at (d), t.diffPerDecay * r.decay * 1000.0f);
        r.spanMs = softMin (t.earlySpanMs.at (d), t.spanPerDecay * r.decay * 1000.0f);
        r.trebleRatio = tn < 0 ? t.trebleMid * std::pow (t.trebleDark / t.trebleMid, -tn) : lerp (t.trebleMid, t.trebleBright, tn);
        r.shelfDb = t.shelfDb.at (d) + t.toneShelfDb * tn;
        // O filtro de primeira ordem só corta até certo ponto em 4 kHz: com muita perda por volta
        // (Tone escuro, Decay curto) o canto dele desce o necessário.
        const float loss = std::pow (10.0f, -0.003f * t.lineMaxMs * r.size * (1.0f / r.trebleRatio - 1.0f) / r.decay) * 0.97f;
        r.dampHz = loss < 1.0f ? std::clamp (4000.0f / std::sqrt (1.0f / (loss * loss) - 1.0f), 1200.0f, t.dampHz) : t.dampHz;

        // Energia de cada parte por faixa, com o peso de uma voz: o volume não muda com os controles.
        static constexpr std::array<float, 7> freq { 125, 250, 500, 1000, 2000, 4000, 8000 }, weight { 0.6f, 0.9f, 1, 1, 0.8f, 0.5f, 0.2f };
        float pattEnergy = 0;
        for (const auto& p : pattern()) pattEnergy += std::pow (10.0f, p[1] * 0.1f);
        const float ge = dbToGain (t.earlyDb.at (d)) / std::sqrt (pattEnergy), gb = dbToGain (t.bodyDb.at (d));
        float total = 0, tail = 0, sum = 0;
        for (size_t b = 0; b < freq.size(); ++b)
        {
            const float col = std::pow (10.0f, 0.1f * r.shelfDb * shelfShape (freq[b])) * weight[b];
            const float rt = r.decay / (1.0f + (1.0f / r.trebleRatio - 1.0f) * dampShape (r.dampHz, freq[b]));
            float loop = 0;
            for (int i = 1; i < kLines; i += 3)
            {
                const float turns = 0.006f * lineMs (t, i) * r.size / rt; // queda por volta, em potências de 10
                loop += std::pow (10.0f, -turns * spot (i)) / (1.0f - std::pow (10.0f, -turns));
            }
            loop /= 11.0f;
            total += col * (ge * ge * pattEnergy + gb * gb + loop);
            tail += col * loop;
            sum += weight[b];
        }
        const float k = std::sqrt (std::pow (10.0f, (t.levelDb + t.trimDb.at (d)) * 0.1f) * sum / total);
        r.earlyGain = ge * k;
        r.bodyGain = gb * k;
        r.tailGain = k;
        r.tailEnergy = 10.0f * std::log10 (std::max (1.0e-9f, k * k * tail / sum));
        return r;
    }

    static float softMin (float a, float b) { return a * b / std::pow (std::pow (a, 4.0f) + std::pow (b, 4.0f), 0.25f); }
    static float dampShape (float corner, float f) // perda extra do agudo: 0 no grave, 1 em 4 kHz
    {
        auto s = [&] (float x) { return x * x / (x * x + corner * corner); };
        return s (f) / s (4000.0f);
    }
    static float shelfShape (float f) { auto s = [] (float x) { return x * x / (x * x + 3000.0f * 3000.0f); }; return s (f) / s (8000.0f); }
};

// ---------------------------------------------------------------- peças
// Filtro de segunda ordem estável com coeficientes que mudam (TPT).
struct Svf
{
    double a1 = 1, a2 = 0, a3 = 0, k = 1.4142, ic1 = 0, ic2 = 0; // dupla: filtros graves sem chiado de arredondamento
    void set (float hz, float q, double fs)
    {
        const double g = std::tan (3.14159265358979 * std::min ((double) hz, 0.47 * fs) / fs);
        k = 1.0 / q;
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void tick (float x, float& lp, float& hp)
    {
        const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1;
        ic2 = 2 * v2 - ic2;
        lp = (float) v2;
        hp = (float) (x - k * v1 - v2);
    }
    void reset() { ic1 = ic2 = 0; }
};

// Prateleira de agudos que se move com o de-ess (a mesma do lusDS): transparente com ganho 1.
struct MovingShelf
{
    double t = 0.2, ic1 = 0, ic2 = 0;
    void set (double hz, double fs) { t = std::tan (3.14159265358979 * hz / fs); }
    float tick (float x, float gain)
    {
        const double k = 1.41421356, A = std::sqrt ((double) gain), g = t * std::sqrt (A);
        const double a1 = 1.0 / (1.0 + g * (g + k)), v3 = x - ic2, v1 = a1 * ic1 + g * a1 * v3, v2 = ic2 + g * v1;
        ic1 = 2 * v1 - ic1;
        ic2 = 2 * v2 - ic2;
        return (float) (A * A * x + k * (1 - A) * A * v1 + (1 - A * A) * v2);
    }
    void reset() { ic1 = ic2 = 0; }
};

// Passa-baixa de primeira ordem com a mesma curva em qualquer taxa (casada no zero e em Nyquist).
struct OnePole
{
    float b0 = 1, b1 = 0, a1 = 0, x1 = 0, y1 = 0;
    void set (double hz, double fs)
    {
        const double p = std::exp (-6.283185307 * hz / fs), ny = 1.0 / std::sqrt (1.0 + 0.25 * fs * fs / (hz * hz));
        const double s = 1.0 - p, d = ny * (1.0 + p); // H(0)=1, |H(Nyquist)|=ny
        b0 = (float) (0.5 * (s + d));
        b1 = (float) (0.5 * (s - d));
        a1 = (float) p;
    }
    std::complex<double> response (double hz, double fs) const
    {
        const auto z = std::polar (1.0, -6.283185307 * hz / fs);
        return ((double) b0 + (double) b1 * z) / (1.0 - (double) a1 * z);
    }
    float tick (float x)
    {
        y1 = b0 * x + b1 * x1 + a1 * y1;
        x1 = x;
        return y1;
    }
    void reset() { x1 = y1 = 0; }
};

// Memória circular de um canal, com cópia no fim para ler trechos sem dar a volta.
struct Ring
{
    std::vector<float> b;
    int size = 0, w = 0;
    static constexpr int kPad = 160;
    void init (int n) { size = n; b.assign ((size_t) (n + kPad), 0.0f); w = 0; }
    void clear() { std::fill (b.begin(), b.end(), 0.0f); }
    void write (const float* x, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const int p = w + i < size ? w + i : w + i - size;
            b[(size_t) p] = x[i];
            if (p < kPad) b[(size_t) (size + p)] = x[i];
        }
        w = w + n < size ? w + n : w + n - size;
    }
    // n amostras que terminam `delay` atrás da última escrita (delay 0 = o bloco recém-escrito).
    const float* read (int delay, int n) const
    {
        int p = w - n - delay;
        while (p < 0) p += size;
        return b.data() + p;
    }
};

// ---------------------------------------------------------------- o motor
class Engine
{
public:
    static constexpr int kLines = Design::kLines, kDiff = Design::kDiff, kStages = Design::kStages, kEarly = Design::kEarly;
    static constexpr int kMaxStep = 128;

    // Valores ao vivo para a área visual.
    struct Live
    {
        std::atomic<float> voice { 0 }, early { 0 }, tail { -90 }, duckDb { 0 }, deEssDb { 0 };
        std::atomic<uint32_t> tick { 0 };
    } live;

    Tuning tuning;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        step = 32 * std::clamp ((int) std::lround (fs / 48000.0), 1, 4);
        const double ms = fs / 1000.0;
        for (auto& r : in) r.init ((int) (ms * 2100.0) + 4 * kMaxStep); // pre-delay com Sync em andamento lento
        essGain.init ((int) (ms * 2100.0) + 4 * kMaxStep);
        for (auto& st : diff) for (auto& r : st) r.init ((int) (ms * 90.0) + 4 * kMaxStep);
        for (auto& r : pre) r.init ((int) (ms * 120.0) + 4 * kMaxStep);
        for (auto& r : line) r.init ((int) (ms * (tuning.lineMaxMs * 1.1f * tuning.sizeMax + 4.0)) + 4 * kMaxStep);
        for (int p = 0; p <= kPhases; ++p) // interpolação para o Motion (seno cardinal de 8 pontos)
        {
            double sum = 0, c[8];
            for (int i = 0; i < 8; ++i)
            {
                const double x = i - 3 - (double) p / kPhases, px = 3.14159265358979 * x;
                const double win = std::abs (x) < 4 ? 0.5 + 0.5 * std::cos (px / 4) : 0;
                c[i] = (std::abs (x) < 1e-9 ? 1.0 : std::sin (px) / px) * win;
                sum += c[i];
            }
            for (int i = 0; i < 8; ++i) sinc[(size_t) p][(size_t) i] = (float) (c[i] / sum);
        }
        for (size_t k = 0; k < kEarly; ++k) earlyAmp[k] = 1.4142136f * dbToGain (Design::pattern()[k][1]) * Design::pattern()[k][3];
        fadeStep = (float) step / (float) (0.04 * fs);
        reset();
    }

    void set (const Params& p) { target = p; }

    void reset()
    {
        for (auto& r : in) r.clear();
        essGain.b.assign (essGain.b.size(), 1.0f);
        for (auto& st : diff) for (auto& r : st) r.clear();
        for (auto& r : pre) r.clear();
        for (auto& r : line) r.clear();
        for (auto& f : lineLp) f.reset();
        for (auto* f : { &shelf[0], &shelf[1], &sub[0], &sub[1], &hp[0], &hp[1], &lp[0], &lp[1], &side, &essIn[0], &essIn[1] }) f->reset();
        for (auto& f : earlyLp) f.reset();
        for (auto& f : essCut) f.reset();
        for (auto& c : colour) for (auto& f : c) f.reset();
        phase = 0;
        lfo = 0;
        essFull = essHigh = 0;
        essNow = 1;
        voice = follow = earlyGlow = energy = duckLevel = 0;
        now = target;
        mod = target.motion * 0.01f;
        modFrom.fill (0);
        modTo.fill (0);
        peak = wetEnergy = duckNow = 0;
        hpTo = target.hpHz >= 20.0f ? 1.0f : 0.0f;
        lpTo = target.lpHz < 19990.0f ? 1.0f : 0.0f;
        hpOct = std::log2 (std::max (20.0f, target.hpHz));
        lpOct = std::log2 (target.lpHz);
        design = Design::make (tuning, now.distance, now.decay, now.tone);
        times.cur = times.next = makeTimes();
        times.pos = 1;
        tones();
        gains (true);
    }

    // Estéreo no mesmo buffer ou em outro. r pode ser igual a l na entrada (fonte mono).
    void process (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        for (int done = 0; done < n;)
        {
            if (phase == 0) control();
            const int m = std::min (n - done, step - phase);
            run (inL + done, inR + done, outL + done, outR + done, m);
            done += m;
            phase += m;
            if (phase == step) phase = 0;
        }
    }

    static float tailSeconds (const Params& p) { return p.preMs * 0.001f + p.decay * 1.2f; }
    bool silent() const { return energy < 1.0e-7f; }

private:
    static constexpr int kPhases = 128;

    struct Times // tudo o que é tempo, em amostras
    {
        int pre = 0;
        std::array<std::array<int, kDiff>, kStages> diff {};
        std::array<int, kEarly> early {};
        std::array<int, kLines> line {}, out {};
        bool operator== (const Times&) const = default;
    };

    // Troca de tempos com fade: lê dos dois lugares enquanto passa de um para o outro.
    struct { Times cur, next; float pos = 1; } times;

    Times makeTimes() const
    {
        static constexpr std::array<float, kStages> share { 0.46f, 0.28f, 0.17f, 0.09f };
        static constexpr std::array<std::array<float, kDiff>, kStages> spot { {
            { 0.02f, 0.71f, 0.31f, 0.95f, 0.17f, 0.56f, 0.83f, 0.42f }, { 0.44f, 0.09f, 0.97f, 0.63f, 0.78f, 0.23f, 0.03f, 0.52f },
            { 0.88f, 0.36f, 0.05f, 0.58f, 0.27f, 0.99f, 0.47f, 0.69f }, { 0.21f, 0.93f, 0.66f, 0.04f, 0.49f, 0.35f, 0.79f, 0.12f } } };
        Times t;
        const double ms = fs / 1000.0;
        t.pre = (int) std::lround (std::clamp (now.preMs, 0.0f, 2000.0f) * ms);
        for (size_t s = 0; s < kStages; ++s)
            for (size_t c = 0; c < kDiff; ++c) t.diff[s][c] = (int) std::lround (design.diffMs * share[s] * spot[s][c] * ms);
        for (size_t i = 0; i < kEarly; ++i) t.early[i] = (int) std::lround ((0.8 + design.spanMs * Design::pattern()[i][0]) * ms);
        for (int i = 0; i < kLines; ++i) t.line[(size_t) i] = std::max (kMaxStep + 8, (int) std::lround (Design::lineMs (tuning, i) * design.size * ms)) | 1;
        for (int i = 0; i < kLines; ++i) t.out[(size_t) i] = (int) ((float) t.line[(size_t) i] * Design::spot (i));
        return t;
    }

    // ------------------------------------------------ a cada passo de controle (0,67 ms)
    void control()
    {
        auto glide = [&] (float& v, float to, float ms, float eps) {
            v += (to - v) * (1.0f - std::exp (-(float) step / (float) (0.001 * ms * fs)));
            if (std::abs (v - to) < eps) v = to;
        };
        const auto before = now;
        glide (now.distance, target.distance, 60, 0.02f);
        glide (now.tone, target.tone, 60, 0.02f);
        float ld = std::log (now.decay);
        glide (ld, std::log (target.decay), 60, 0.0005f);
        now.decay = ld == std::log (target.decay) ? target.decay : std::exp (ld);
        now.preMs = target.preMs;
        if (now.distance != before.distance || now.decay != before.decay || now.tone != before.tone)
        {
            design = Design::make (tuning, now.distance, now.decay, now.tone);
            tones();
        }
        if (times.pos >= 1.0f)
        {
            times.cur = times.next;
            const auto t = makeTimes();
            if (! (t == times.cur)) { times.next = t; times.pos = 0; }
        }
        fadeFrom = times.pos;
        times.pos = std::min (1.0f, times.pos + fadeStep);
        fadeTo = times.pos;

        // Filtros de HP e LP: a frequência desliza em oitavas; Off é desligado de verdade.
        const bool hpOn = target.hpHz >= 20.0f, lpOn = target.lpHz < 19990.0f;
        if (hpOn) { if (hpBlend <= 0) hpOct = std::log2 (target.hpHz); glide (hpOct, std::log2 (target.hpHz), 30, 0.001f); }
        if (lpOn) { if (lpBlend <= 0) lpOct = std::log2 (target.lpHz); glide (lpOct, std::log2 (target.lpHz), 30, 0.001f); }
        for (auto& f : hp) f.set (std::exp2 (hpOct), 0.7071f, fs);
        for (auto& f : lp) f.set (std::exp2 (lpOct), 0.7071f, fs);
        hpTo = hpOn ? 1.0f : 0.0f;
        lpTo = lpOn ? 1.0f : 0.0f;

        // Motion: cada linha respira no seu tempo.
        glide (mod, target.motion * 0.01f, 120, 1.0e-4f);
        const float depth = tuning.motionMs * (float) (fs / 1000.0) * mod * (0.35f + 0.65f * mod);
        for (int i = 0; i < kLines; ++i)
        {
            const double rate = 0.11 + 0.67 * ((i * 13) % kLines) / (double) kLines;
            modFrom[(size_t) i] = modTo[(size_t) i];
            modTo[(size_t) i] = depth * (float) (0.5 + 0.5 * std::sin (6.283185307 * (rate * lfo + i * 0.61803)));
        }
        lfo += step / fs;

        // Ducking: segue a voz que entra.
        const float lvl = duckLevel > 1.0e-5f ? std::clamp ((20.0f * std::log10 (duckLevel) + 48.0f) / 24.0f, 0.0f, 1.0f) : 0.0f;
        glide (follow, lvl, lvl > follow ? 25.0f : 280.0f, 1.0e-5f);
        duckNow = -tuning.duckDb * target.ducking * 0.01f * follow;
        duckLevel *= std::exp (-(float) step / (float) (0.030 * fs));

        gains (false);
        publish();
    }

    void tones()
    {
        for (auto& c : colour) for (auto& f : c) f.set (tuning.colourHz, fs);
        for (auto& f : shelf) f.set (3000.0f, 0.5f, fs);
        for (auto& f : sub) f.set (tuning.subHz, 0.7071f, fs);
        side.set (150.0f, 0.7071f, fs);
        for (auto& f : essIn) f.set (4500.0f, 0.7071f, fs);
        for (auto& f : essCut) f.set (4500.0 * 0.7071, fs);
        for (auto& f : earlyLp) f.set (lerp (11000.0f, 6000.0f, now.distance * 0.01f), fs);
        shelfGain = dbToGain (design.shelfDb) - 1.0f;

        // Absorção de cada linha: RT60 exato em 350 Hz e em 4 kHz, em qualquer taxa.
        OnePole ref;
        ref.set (design.dampHz, fs);
        const auto hMid = 1.0 - ref.response (350.0, fs), hTop = 1.0 - ref.response (4000.0, fs); // o que o agudo "sobra" do passa-baixa
        for (int i = 0; i < kLines; ++i)
        {
            auto& f = lineLp[(size_t) i];
            f.b0 = ref.b0; f.b1 = ref.b1; f.a1 = ref.a1;
            const double sec = std::max (kMaxStep + 8.0, Design::lineMs (tuning, i) * design.size * fs / 1000.0) / fs;
            const double mid = std::pow (10.0, -3.0 * sec / design.decay), top = std::pow (10.0, -3.0 * sec / (design.decay * design.trebleRatio));
            // |1 + c*hTop|^2 = ratio^2 * |1 + c*hMid|^2, c = ganho do agudo - 1
            const double q = (top / mid) * (top / mid);
            const double A = std::norm (hTop) - q * std::norm (hMid), B = 2 * (hTop.real() - q * hMid.real()), C = 1 - q;
            const double disc = B * B - 4 * A * C;
            double c = disc > 0 ? (-B + std::sqrt (disc)) / (2 * A) : -1.0;
            c = std::clamp (c, -1.0, 0.3);
            cut[(size_t) i] = (float) c;
            loopGain[(size_t) i] = (float) (mid / std::abs (1.0 + c * hMid));
            outGain[(size_t) i] = (float) std::pow (mid, (double) Design::spot (i));
        }
    }

    void gains (bool snap)
    {
        const float wet = std::min (1.0f, target.mix * 0.02f), dry = std::min (1.0f, 2.0f - target.mix * 0.02f), out = dbToGain (target.outDb);
        const float w = target.width * 0.01f, wn = std::sqrt (2.0f / (1.0f + w * w)), duck = dbToGain (duckNow);
        const std::array<float, kGains> to { design.earlyGain * dbToGain (0.3f * duckNow), design.bodyGain * duck, design.tailGain * duck,
            target.bypass ? 0.0f : wet * out, target.bypass ? 1.0f : dry * out, wn, w * wn * (target.monoCheck ? 0.0f : 1.0f),
            target.lowMono ? 1.0f : 0.0f, target.bypass ? 0.0f : 1.0f, hpTo, lpTo };
        const float c = 1.0f - std::exp (-(float) step / (float) (0.015 * fs));
        gFrom = snap ? to : gTo;
        for (size_t i = 0; i < to.size(); ++i)
        {
            gTo[i] = snap ? to[i] : gFrom[i] + (to[i] - gFrom[i]) * c;
            if (std::abs (gTo[i] - to[i]) < 1.0e-6f) gTo[i] = to[i];
        }
        hpBlend = gTo[kHp];
        lpBlend = gTo[kLp];
    }

    // ------------------------------------------------ áudio
    template <typename Fn> void ramp (int n, float from, float to, Fn&& fn) const
    {
        const float d = (to - from) / (float) step;
        for (int i = 0; i < n; ++i) fn (i, from + d * (float) (phase + i));
    }
    // Lê um atraso, com fade se os tempos estiverem trocando.
    void tap (const Ring& r, int a, int b, float* y, int n) const
    {
        const float* x = r.read (a, n);
        if (a == b || fadeFrom >= 1.0f) { std::memcpy (y, a == b ? x : r.read (b, n), sizeof (float) * (size_t) n); return; }
        const float* z = r.read (b, n);
        ramp (n, fadeFrom, fadeTo, [&] (int i, float f) { f = f * f * (3 - 2 * f); y[i] = x[i] + (z[i] - x[i]) * f; });
    }
    static void hadamard (float (*v)[kMaxStep], int size, int n, float scale)
    {
        for (int h = 1; h < size; h *= 2)
            for (int i = 0; i < size; i += 2 * h)
                for (int j = i; j < i + h; ++j)
                {
                    float* a = v[j];
                    float* b = v[j + h];
                    for (int k = 0; k < n; ++k) { const float p = a[k], q = b[k]; a[k] = p + q; b[k] = p - q; }
                }
        for (int j = 0; j < size; ++j) for (int k = 0; k < n; ++k) v[j][k] *= scale;
    }

    void run (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        float dl[kMaxStep], dr[kMaxStep], xl[kMaxStep], xr[kMaxStep], g[kMaxStep];
        std::memcpy (dl, inL, sizeof (float) * (size_t) n);
        std::memcpy (dr, inR, sizeof (float) * (size_t) n);

        // Entrada: limpa (NaN não entra na cauda), com o bypass fechando a porta do reverb.
        ramp (n, gFrom[kOpen], gTo[kOpen], [&] (int i, float o) {
            xl[i] = std::isfinite (dl[i]) ? dl[i] * o : 0.0f;
            xr[i] = std::isfinite (dr[i]) ? dr[i] * o : 0.0f;
        });
        detect (xl, xr, g, n);
        in[0].write (xl, n);
        in[1].write (xr, n);
        essGain.write (g, n);

        // Pre-delay e de-ess. O detector ouve antes: com pre-delay de 4 ms ou mais, o corte já chega pronto.
        const int ahead = (int) std::lround (0.004 * fs), pa = times.cur.pre, pb = times.next.pre;
        tap (in[0], pa, pb, xl, n);
        tap (in[1], pa, pb, xr, n);
        tap (essGain, std::max (0, pa - ahead), std::max (0, pb - ahead), g, n);
        for (int i = 0; i < n; ++i)
        {
            xl[i] = essCut[0].tick (xl[i], g[i]);
            xr[i] = essCut[1].tick (xr[i], g[i]);
        }
        pre[0].write (xl, n);
        pre[1].write (xr, n);

        // Primeiras reflexões
        float el[kMaxStep] {}, er[kMaxStep] {}, t[kMaxStep], u[kMaxStep];
        for (int k = 0; k < kEarly; ++k)
        {
            const auto& p = Design::pattern()[(size_t) k];
            const int same = p[2] < 0 ? 0 : 1;
            tap (pre[(size_t) same], times.cur.early[(size_t) k], times.next.early[(size_t) k], t, n);
            tap (pre[(size_t) (1 - same)], times.cur.early[(size_t) k], times.next.early[(size_t) k], u, n);
            const float a = earlyAmp[(size_t) k], gl = a * std::sqrt (0.5f * (1 - p[2])), gr = a * std::sqrt (0.5f * (1 + p[2]));
            for (int i = 0; i < n; ++i)
            {
                const float s = 0.72f * t[i] + 0.28f * u[i];
                el[i] += gl * s;
                er[i] += gr * s;
            }
        }
        for (int i = 0; i < n; ++i) { el[i] = earlyLp[0].tick (el[i]); er[i] = earlyLp[1].tick (er[i]); }

        // Difusor: atrasos curtos e mistura, quatro vezes
        static constexpr float flip[kStages][kDiff] { { 1, 1, -1, 1, 1, -1, 1, 1 }, { 1, -1, 1, 1, -1, 1, 1, 1 }, { -1, 1, 1, 1, 1, 1, -1, 1 }, { 1, 1, 1, -1, 1, 1, 1, -1 } };
        alignas (32) float v[kDiff][kMaxStep], q[kLines][kMaxStep];
        for (int c = 0; c < kDiff; ++c)
        {
            const float* s = c % 2 == 0 ? xl : xr;
            for (int i = 0; i < n; ++i) v[c][i] = 0.5f * s[i];
        }
        for (int s = 0; s < kStages; ++s)
        {
            for (int c = 0; c < kDiff; ++c)
            {
                auto& r = diff[(size_t) s][(size_t) c];
                r.write (v[c], n);
                tap (r, times.cur.diff[(size_t) s][(size_t) c], times.next.diff[(size_t) s][(size_t) c], v[c], n);
                if (flip[s][c] < 0) for (int i = 0; i < n; ++i) v[c][i] = -v[c][i];
            }
            hadamard (v, kDiff, n, 0.35355339f);
        }
        float bl[kMaxStep], br[kMaxStep], tl[kMaxStep] {}, tr[kMaxStep] {};
        for (int i = 0; i < n; ++i)
        {
            bl[i] = (v[0][i] + v[2][i] - v[5][i] + v[7][i]);
            br[i] = (v[1][i] - v[3][i] + v[4][i] + v[6][i]);
        }

        // Cauda: 32 linhas que se realimentam misturadas
        const bool moving = mod > 0.0f || modFrom[0] != 0.0f || modTo[0] != 0.0f;
        for (int k = 0; k < kLines; ++k)
        {
            const auto i0 = (size_t) k;
            if (moving) readMoving (line[i0], k, q[k], n);
            else tap (line[i0], times.cur.line[i0] - n, times.next.line[i0] - n, q[k], n);
            auto f = lineLp[i0];
            const float c = cut[i0], lg = loopGain[i0];
            for (int i = 0; i < n; ++i)
            {
                const float x = q[k][i];
                q[k][i] = lg * (x + c * (x - f.tick (x)));
            }
            lineLp[i0] = f;
        }
        hadamard (q, kLines, n, 0.1767766953f);
        for (int k = 0; k < kLines; ++k)
        {
            const float s = signs (k, 2), z = 0.5f * signs (k, 3);
            const float* d = v[k % kDiff];
            for (int i = 0; i < n; ++i) q[k][i] = s * q[k][i] + z * d[i];
            line[(size_t) k].write (q[k], n);
            tap (line[(size_t) k], times.cur.out[(size_t) k], times.next.out[(size_t) k], t, n);
            const float sl = signs (k, 0) * outGain[(size_t) k], sr = signs (k, 1) * outGain[(size_t) k];
            for (int i = 0; i < n; ++i) { tl[i] += sl * t[i]; tr[i] += sr * t[i]; }
        }

        // Soma, cor do ambiente e controles do retorno
        const float inv = 1.0f / (float) step;
        auto g0 = [&] (int id, int i) { return gFrom[(size_t) id] + (gTo[(size_t) id] - gFrom[(size_t) id]) * (float) (phase + i) * inv; };
        float ee = 0;
        for (int i = 0; i < n; ++i)
        {
            const float ge = g0 (kEarlyG, i), gb = g0 (kBodyG, i), gt = 0.7071068f * g0 (kTailG, i);
            float w[2] { ge * el[i] + gb * bl[i] + gt * tl[i], ge * er[i] + gb * br[i] + gt * tr[i] };
            for (size_t c = 0; c < 2; ++c)
            {
                float lo, hi;
                sub[c].tick (colour[c][1].tick (colour[c][0].tick (w[c])), lo, w[c]);
                shelf[c].tick (w[c], lo, hi);
                w[c] += shelfGain * (w[c] - lo);
                hp[c].tick (w[c], lo, hi);
                w[c] += (hi - w[c]) * g0 (kHp, i);
                lp[c].tick (w[c], lo, hi);
                w[c] += (lo - w[c]) * g0 (kLp, i);
            }
            const float m = 0.5f * (w[0] + w[1]);
            float s = 0.5f * (w[0] - w[1]), lo, hi;
            side.tick (s, lo, hi);
            s += (hi - s) * g0 (kLowMono, i);
            const float mm = m * g0 (kMid, i), ss = s * g0 (kSide, i), wet = g0 (kWet, i), dry = g0 (kDry, i);
            ee += mm * mm + ss * ss;
            outL[i] = (mm + ss) * wet + (dry > 0 ? dl[i] * dry : 0.0f);
            outR[i] = (mm - ss) * wet + (dry > 0 ? dr[i] * dry : 0.0f);
        }
        wetEnergy += ee;
    }

    // Sinais fixos: 0 e 1 = saídas L e R (sem nada em comum), 2 = realimentação, 3 = entrada das linhas.
    static float signs (int k, int set)
    {
        static constexpr uint32_t bits[4] { 0x5a3c96f1u, 0x3369a5c2u, 0x1d8b47e2u, 0x74e2d1b8u };
        return ((bits[set] >> k) & 1u) != 0 ? 1.0f : -1.0f;
    }

    void readMoving (const Ring& r, int k, float* y, int n) const
    {
        const auto i0 = (size_t) k;
        const int a = times.cur.line[i0], b = times.next.line[i0];
        const bool fading = a != b && fadeFrom < 1.0f;
        ramp (n, modFrom[i0], modTo[i0], [&] (int i, float m) {
            const int whole = (int) m;
            const float ph = (m - (float) whole) * kPhases;
            const int p0 = (int) ph;
            const float pf = ph - (float) p0;
            const auto &c0 = sinc[(size_t) p0], &c1 = sinc[(size_t) std::min (kPhases, p0 + 1)];
            auto at = [&] (int delay) {
                // 8 pontos em volta de (delay + whole + fração) atrás da amostra i
                const float* x = r.read (delay + whole - n + (n - 1 - i) - 3 + 0, 8);
                float s = 0;
                for (int j = 0; j < 8; ++j) s += x[7 - j] * (c0[(size_t) j] + (c1[(size_t) j] - c0[(size_t) j]) * pf);
                return s;
            };
            float s = fading ? at (a) : at (b);
            if (fading)
            {
                float f = fadeFrom + (fadeTo - fadeFrom) * (float) (phase + i) / (float) step;
                f = f * f * (3 - 2 * f);
                s += (at (b) - s) * f;
            }
            y[i] = s;
        });
    }

    // De-ess: um "s" é um som quase todo agudo. Mesmo critério do lusDS, sem latência.
    void detect (const float* l, const float* r, float* g, int n)
    {
        const float fast = 1.0f - std::exp (-1.0f / (float) (0.001 * fs)), att = 1.0f - std::exp (-1.0f / (float) (0.0008 * fs)),
                    rel = 1.0f - std::exp (-1.0f / (float) (0.030 * fs));
        const bool on = target.deEssDb > 0.05f;
        for (int i = 0; i < n; ++i)
        {
            const float a = std::max (std::abs (l[i]), std::abs (r[i]));
            duckLevel = std::max (duckLevel, a);
            peak = std::max (peak, a);
            if (! on && essNow > 0.9999f) { g[i] = essNow = 1.0f; continue; }
            float lo, h0, h1;
            essIn[0].tick (l[i], lo, h0);
            essIn[1].tick (r[i], lo, h1);
            essFull += fast * (l[i] * l[i] + r[i] * r[i] - essFull);
            essHigh += fast * (h0 * h0 + h1 * h1 - essHigh);
            float e = 0;
            if (on && essFull > 1.0e-7f && essHigh > 0.16f * essFull)
            {
                e = std::clamp ((10.0f * std::log10 (essHigh / essFull) + 8.0f) * 0.25f, 0.0f, 1.0f);
                e *= std::clamp ((10.0f * std::log10 (essFull) + 60.0f) * 0.1f, 0.0f, 1.0f);
                e = e * e * (3 - 2 * e);
            }
            const float want = e > 0 ? dbToGain (-target.deEssDb * e) : 1.0f;
            essNow += (want - essNow) * (want < essNow ? att : rel);
            g[i] = essNow;
        }
    }

    void publish()
    {
        const float dt = (float) (step / fs);
        voice = std::max (std::min (1.0f, peak * 2.0f), voice * std::exp (-dt / 0.05f));
        earlyGlow = std::max (earlyGlow * std::exp (-dt / 0.07f), target.bypass ? 0.0f : std::min (1.0f, peak * 2.0f));
        energy += (wetEnergy / (float) step - energy) * (1.0f - std::exp (-dt / 0.02f));
        peak = 0;
        wetEnergy = 0;
        const auto o = std::memory_order_relaxed;
        live.voice.store (voice, o);
        live.early.store (earlyGlow, o);
        live.tail.store (10.0f * std::log10 (energy * 4.0f + 1.0e-9f), o); // 0 dB = o topo da voz
        live.duckDb.store (duckNow, o);
        live.deEssDb.store (20.0f * std::log10 (std::max (0.01f, essNow)), o);
        live.tick.fetch_add (1, o);
    }

    enum { kEarlyG, kBodyG, kTailG, kWet, kDry, kMid, kSide, kLowMono, kOpen, kHp, kLp, kGains };

    double fs = 48000, lfo = 0;
    int step = 32, phase = 0;
    Params target, now;
    Design design;
    float fadeStep = 0.01f, fadeFrom = 1, fadeTo = 1, shelfGain = 0, mod = 0, duckNow = 0, follow = 0, duckLevel = 0;
    float hpOct = 5, lpOct = 14, hpBlend = 0, lpBlend = 0, hpTo = 0, lpTo = 0;
    float essFull = 0, essHigh = 0, essNow = 1, peak = 0, voice = 0, earlyGlow = 0, energy = 0, wetEnergy = 0;
    std::array<float, kEarly> earlyAmp {};
    std::array<float, kGains> gFrom {}, gTo {};
    std::array<float, kLines> cut {}, loopGain {}, outGain {}, modFrom {}, modTo {};
    std::array<std::array<float, 8>, kPhases + 1> sinc {};
    std::array<Ring, 2> in, pre;
    Ring essGain;
    std::array<std::array<Ring, kDiff>, kStages> diff;
    std::array<Ring, kLines> line;
    std::array<OnePole, kLines> lineLp;
    std::array<OnePole, 2> earlyLp;
    std::array<std::array<OnePole, 2>, 2> colour;
    std::array<Svf, 2> shelf, sub, hp, lp, essIn;
    std::array<MovingShelf, 2> essCut;
    Svf side;
};
} // namespace lus::reverb
