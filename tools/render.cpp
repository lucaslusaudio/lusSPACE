// Ferramenta de desenvolvimento: passa arquivos .wav pelo motor do lusVERB, sem DAW.
// Uso: lusverb_render [chave=valor ...] entrada.wav saida.wav [entrada2.wav saida2.wav ...]
//   Ajustes: distance decay tone pre deess duck hp lp motion width mix out lowmono monocheck bypass
//   bs=256 (buffer; 0 = tamanhos sorteados)   auto=chave:valor@segundos (muda um ajuste no meio)
//   t.<nome>=valor (números internos do Chamber, para afinar)   bench=1 (mede a velocidade)
#include "../Source/dsp/ReverbEngine.h"
#include <chrono>
#include <cstdio>
#include <map>
#include <string>
#if defined(_M_X64) || defined(__x86_64__)
 #include <immintrin.h>
#endif

struct Wav { int rate = 48000; std::vector<float> l, r; };

static bool load (const std::string& path, Wav& w)
{
    FILE* f = std::fopen (path.c_str(), "rb");
    if (f == nullptr) return false;
    std::vector<uint8_t> d;
    std::fseek (f, 0, SEEK_END);
    d.resize ((size_t) std::ftell (f));
    std::fseek (f, 0, SEEK_SET);
    const bool ok = std::fread (d.data(), 1, d.size(), f) == d.size();
    std::fclose (f);
    if (! ok || d.size() < 44 || std::memcmp (d.data(), "RIFF", 4) != 0) return false;
    auto u16 = [&] (size_t p) { return (int) (d[p] | (d[p + 1] << 8)); };
    auto u32 = [&] (size_t p) { return (uint32_t) d[p] | ((uint32_t) d[p + 1] << 8) | ((uint32_t) d[p + 2] << 16) | ((uint32_t) d[p + 3] << 24); };
    int fmt = 0, ch = 0, bits = 0;
    for (size_t p = 12; p + 8 <= d.size();)
    {
        const size_t len = u32 (p + 4), q = p + 8;
        if (std::memcmp (&d[p], "fmt ", 4) == 0)
        {
            fmt = u16 (q); ch = u16 (q + 2); w.rate = (int) u32 (q + 4); bits = u16 (q + 14);
            if (fmt == 0xfffe) fmt = u16 (q + 24);
        }
        else if (std::memcmp (&d[p], "data", 4) == 0)
        {
            const size_t bytes = (size_t) bits / 8, n = std::min (len, d.size() - q) / (bytes * (size_t) ch);
            auto at = [&] (size_t i, int c) {
                const size_t o = q + (i * (size_t) ch + (size_t) c) * bytes;
                if (fmt == 3) { float x; std::memcpy (&x, &d[o], 4); return x; }
                if (bits == 16) return (float) (int16_t) u16 (o) / 32768.0f;
                if (bits == 24) return (float) ((int32_t) ((uint32_t) (d[o] | (d[o + 1] << 8) | (d[o + 2] << 16)) << 8) >> 8) / 8388608.0f;
                return (float) (int32_t) u32 (o) / 2147483648.0f;
            };
            w.l.resize (n); w.r.resize (n);
            for (size_t i = 0; i < n; ++i) { w.l[i] = at (i, 0); w.r[i] = ch > 1 ? at (i, 1) : w.l[i]; }
            return n > 0;
        }
        p = q + len + (len & 1);
    }
    return false;
}

static bool save (const std::string& path, const Wav& w)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr) return false;
    const uint32_t bytes = (uint32_t) (w.l.size() * 8);
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f); u32 (16);
    u16 (3); u16 (2); u32 ((uint32_t) w.rate); u32 ((uint32_t) w.rate * 8); u16 (8); u16 (32);
    std::fwrite ("data", 1, 4, f); u32 (bytes);
    std::vector<float> x (w.l.size() * 2);
    for (size_t i = 0; i < w.l.size(); ++i) { x[2 * i] = w.l[i]; x[2 * i + 1] = w.r[i]; }
    const bool ok = std::fwrite (x.data(), 4, x.size(), f) == x.size();
    std::fclose (f);
    return ok;
}

static void apply (lus::reverb::Params& p, const std::string& k, float v)
{
    std::map<std::string, float*> f { { "distance", &p.distance }, { "decay", &p.decay }, { "tone", &p.tone }, { "pre", &p.preMs }, { "deess", &p.deEssDb },
        { "duck", &p.ducking }, { "hp", &p.hpHz }, { "lp", &p.lpHz }, { "motion", &p.motion }, { "width", &p.width }, { "mix", &p.mix }, { "out", &p.outDb } };
    std::map<std::string, bool*> b { { "lowmono", &p.lowMono }, { "monocheck", &p.monoCheck }, { "bypass", &p.bypass } };
    if (f.count (k)) *f[k] = v;
    else if (b.count (k)) *b[k] = v > 0.5f;
    else { std::fprintf (stderr, "ajuste desconhecido: %s\n", k.c_str()); std::exit (2); }
}

static void tune (lus::reverb::Tuning& t, const std::string& k, float v)
{
    std::map<std::string, float*> f { { "lineMin", &t.lineMinMs }, { "lineMax", &t.lineMaxMs }, { "sizePower", &t.sizePower }, { "sizeMin", &t.sizeMin },
        { "sizeMax", &t.sizeMax }, { "diffPerDecay", &t.diffPerDecay }, { "spanPerDecay", &t.spanPerDecay }, { "trebleDark", &t.trebleDark }, { "trebleMid", &t.trebleMid },
        { "trebleBright", &t.trebleBright }, { "damp", &t.dampHz }, { "colour", &t.colourHz }, { "toneShelf", &t.toneShelfDb },
        { "sub", &t.subHz }, { "level", &t.levelDb }, { "motionMs", &t.motionMs } };
    const std::map<std::string, lus::reverb::Curve*> c { { "diff", &t.diffMs }, { "early", &t.earlyDb }, { "body", &t.bodyDb }, { "span", &t.earlySpanMs }, { "shelf", &t.shelfDb } };
    for (auto& [name, q] : c) { f[name + "0"] = &q->nearV; f[name + "1"] = &q->midV; f[name + "2"] = &q->farV; }
    if (! f.count (k)) { std::fprintf (stderr, "numero interno desconhecido: %s\n", k.c_str()); std::exit (2); }
    *f[k] = v;
}

int main (int argc, char** argv)
{
   #if defined(_M_X64) || defined(__x86_64__)
    _mm_setcsr (_mm_getcsr() | 0x8040); // como o plugin: sem números denormais
   #endif
    lus::reverb::Params base;
    lus::reverb::Engine e;
    std::vector<std::string> files;
    struct Change { std::string key; float value; double at; };
    std::vector<Change> changes;
    int bs = 256;
    bool bench = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        const auto eq = a.find ('=');
        if (eq == std::string::npos) { files.push_back (a); continue; }
        const std::string k = a.substr (0, eq), v = a.substr (eq + 1);
        if (k == "bs") bs = std::stoi (v);
        else if (k == "bench") bench = v == "1";
        else if (k == "auto")
        {
            const auto c = v.find (':'), t = v.find ('@');
            changes.push_back ({ v.substr (0, c), std::stof (v.substr (c + 1, t - c - 1)), std::stod (v.substr (t + 1)) });
        }
        else if (k.rfind ("t.", 0) == 0) tune (e.tuning, k.substr (2), std::stof (v));
        else apply (base, k, std::stof (v));
    }
    if (files.empty() || files.size() % 2 != 0) { std::fprintf (stderr, "faltam arquivos: entrada.wav saida.wav\n"); return 2; }

    for (size_t f = 0; f < files.size(); f += 2)
    {
        Wav w;
        if (! load (files[f], w)) { std::fprintf (stderr, "nao abriu %s\n", files[f].c_str()); return 1; }
        auto p = base;
        e.set (p);
        e.prepare (w.rate);
        const auto t0 = std::chrono::steady_clock::now();
        uint32_t seed = 12345;
        std::vector<bool> did (changes.size(), false);
        for (size_t i = 0; i < w.l.size();)
        {
            for (size_t c = 0; c < changes.size(); ++c)
                if (! did[c] && (double) i >= changes[c].at * w.rate) { apply (p, changes[c].key, changes[c].value); e.set (p); did[c] = true; }
            seed = seed * 1664525u + 1013904223u;
            size_t n = bs > 0 ? (size_t) bs : 1 + (seed >> 8) % 1500;
            n = std::min (n, w.l.size() - i);
            for (size_t c = 0; c < changes.size(); ++c) // a mudança cai no mesmo lugar com qualquer buffer
                if (! did[c]) n = std::min (n, std::max<size_t> (1, (size_t) std::ceil (changes[c].at * w.rate) - i));
            e.process (&w.l[i], &w.r[i], &w.l[i], &w.r[i], (int) n);
            i += n;
        }
        if (bench)
        {
            const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("%s: %.2f%% de um nucleo\n", files[f].c_str(), 100.0 * s * w.rate / (double) w.l.size());
        }
        if (! save (files[f + 1], w)) { std::fprintf (stderr, "nao salvou %s\n", files[f + 1].c_str()); return 1; }
    }
    return 0;
}
