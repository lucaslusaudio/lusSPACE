// Testes do lusVERB (som, parâmetros, sessão, A/B, presets e interface). Termina em "ALL PASSED".
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ui/Help.h"
#include <iostream>

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "ok    " : "FALHA ") << what << "\n";
    if (! ok) ++failures;
}

static float get (LusVerbProcessor& p, const juce::String& id) { return p.apvts.getRawParameterValue (id)->load(); }
static void set (LusVerbProcessor& p, const juce::String& id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}
static bool near (float a, float b, float tol = 0.01f) { return std::abs (a - b) <= tol; }

// ---------------------------------------------------------------- som
static juce::AudioBuffer<float> noise (int n, int channels, int seed = 7, int length = -1)
{
    juce::Random rnd (seed);
    juce::AudioBuffer<float> x (2, n);
    x.clear();
    for (int c = 0; c < channels; ++c)
        for (int i = 0; i < (length < 0 ? n : length); ++i) x.setSample (c, i, rnd.nextFloat() - 0.5f);
    return x;
}
// Passa x pelo plugin; bs = 0 sorteia o tamanho do buffer.
static juce::AudioBuffer<float> render (LusVerbProcessor& p, juce::AudioBuffer<float> x, int channels, double fs, int bs)
{
    p.setPlayConfigDetails (channels, 2, fs, 1024);
    p.prepareToPlay (fs, 1024);
    juce::MidiBuffer midi;
    juce::Random rnd (3);
    for (int i = 0; i < x.getNumSamples();)
    {
        const int n = juce::jmin (x.getNumSamples() - i, bs > 0 ? bs : 1 + rnd.nextInt (1024));
        float* ch[2] { x.getWritePointer (0, i), x.getWritePointer (1, i) };
        juce::AudioBuffer<float> part (ch, 2, n);
        p.processBlock (part, midi);
        i += n;
    }
    return x;
}
static float difference (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    float d = 0;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < a.getNumSamples(); ++i) d = juce::jmax (d, std::abs (a.getSample (c, i) - b.getSample (c, i)));
    return d;
}
static float rmsDb (const juce::AudioBuffer<float>& a, int from, int n)
{
    return juce::Decibels::gainToDecibels (0.7071f * std::hypot (a.getRMSLevel (0, from, n), a.getRMSLevel (1, from, n)), -300.0f);
}

static void sound()
{
    for (const int channels : { 2, 1 })
    {
        const auto x = noise (48000, channels);
        auto dry = x;
        if (channels == 1) dry.copyFrom (1, 0, x, 0, 0, x.getNumSamples());
        LusVerbProcessor p;
        set (p, ids::bypass, 1);
        check (juce::exactlyEqual (difference (render (p, x, channels, 48000, 0), dry), 0.0f), "Bypass passa identico, entrada com " + juce::String (channels) + " canal(is)");
        set (p, ids::bypass, 0);
        set (p, ids::mix, 0);
        check (juce::exactlyEqual (difference (render (p, x, channels, 48000, 0), dry), 0.0f), "Mix 0% passa identico, entrada com " + juce::String (channels) + " canal(is)");
        check (p.getLatencySamples() == 0, "latencia zero");
    }
    const auto x = noise (96000, 2, 7, 24000);
    LusVerbProcessor p;
    set (p, ids::motion, 70);
    set (p, ids::deEss, 6);
    set (p, ids::ducking, 40);
    const auto a = render (p, x, 2, 48000, 512);
    check (rmsDb (a, 24000, 4800) > -40, "tem reverb depois do som (" + juce::String (rmsDb (a, 24000, 4800), 1) + " dB)");
    check (juce::exactlyEqual (difference (a, render (p, x, 2, 48000, 0)), 0.0f) && juce::exactlyEqual (difference (a, render (p, x, 2, 48000, 64)), 0.0f),
           "o resultado nao muda com o buffer, com Motion ligado");

    LusVerbProcessor q;
    set (q, ids::decay, 1.0f);
    const auto y = render (q, x, 2, 48000, 256);
    const float fall = rmsDb (y, 26400, 4800) - rmsDb (y, 50400, 4800); // meio segundo
    check (near (fall, 30, 3), "a cauda cai no tempo do Decay (" + juce::String (fall, 1) + " dB em meio segundo com Decay de 1 s)");
    check (near ((float) q.getTailLengthSeconds(), 1.21f, 0.02f), "a DAW sabe quanto dura a cauda");
    auto bad = x;
    bad.setSample (0, 1000, std::numeric_limits<float>::quiet_NaN());
    bad.setSample (1, 2000, std::numeric_limits<float>::infinity());
    const auto z = render (q, bad, 2, 48000, 256);
    bool finite = true;
    for (int c = 0; c < 2; ++c) for (int i = 0; i < z.getNumSamples(); ++i) finite = finite && std::isfinite (z.getSample (c, i));
    check (finite, "entrada invalida nao estraga a saida");
    check (rmsDb (render (q, noise (48000, 2, 7, 0), 2, 48000, 256), 0, 48000) < -299, "silencio na entrada, silencio na saida");
}

// Um transporte que para e volta a tocar: o segundo render tem de sair igual ao primeiro.
static void transport()
{
    struct Head : juce::AudioPlayHead
    {
        bool playing = false;
        juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setIsPlaying (playing); i.setBpm (90.0); return i; }
    } head;
    LusVerbProcessor p;
    p.setPlayHead (&head);
    p.setNonRealtime (true);
    set (p, ids::motion, 80);
    p.setPlayConfigDetails (2, 2, 48000, 512);
    p.prepareToPlay (48000, 512);
    juce::MidiBuffer midi;
    auto pass = [&] {
        auto x = noise (512 * 60, 2);
        for (int i = 0; i < 60; ++i)
        {
            float* ch[2] { x.getWritePointer (0, i * 512), x.getWritePointer (1, i * 512) };
            juce::AudioBuffer<float> part (ch, 2, 512);
            p.processBlock (part, midi);
        }
        return x;
    };
    head.playing = true;
    const auto a = pass();
    head.playing = false;
    pass();
    head.playing = true;
    check (juce::exactlyEqual (difference (a, pass()), 0.0f), "dois renders seguidos saem iguais, com Motion ligado");
    set (p, ids::preSync, 1);
    check (near (p.readSettings().preMs, 166.67f, 0.1f), "o Sync segue o andamento da DAW (1/16 a 90 bpm = " + juce::String (p.readSettings().preMs, 1) + " ms)");
}

// ---------------------------------------------------------------- parâmetros
static void parameters()
{
    LusVerbProcessor p;
    check (near (get (p, ids::distance), 35) && near (get (p, ids::type), 1) && near (get (p, ids::decay), 1.5f) && near (get (p, ids::tone), 0)
               && near (get (p, ids::preDelay), 10) && near (get (p, ids::preSync), 0) && near (get (p, ids::preNote), 2) && near (get (p, ids::mix), 100)
               && near (get (p, ids::output), 0) && near (get (p, ids::deEss), 0) && near (get (p, ids::hpf), 0) && near (get (p, ids::lpf), 20000)
               && near (get (p, ids::motion), 0) && near (get (p, ids::width), 100) && near (get (p, ids::lowMono), 0),
           "padroes da especificacao");
    auto at = [&] (const juce::String& id, float x) { return p.apvts.getParameter (id)->convertFrom0to1 (x); };
    check (near (at (ids::decay, 0), 0.2f, 1e-4f) && near (at (ids::decay, 1), 10, 1e-3f) && near (at (ids::decay, 0.5f), 1.41f, 0.011f), "Decay de 0,2 a 10 s, logaritmico");
    check (near (at (ids::hpf, 0), 0) && near (at (ids::hpf, 0.021f), 20, 1) && near (at (ids::hpf, 1), 500), "HP: Off, 20 a 500 Hz");
    check (near (at (ids::lpf, 0), 2000) && near (at (ids::lpf, 1), 20000) && near (at (ids::lpf, 0.4925f), 6320, 10), "LP: 2 a 20 kHz, Off");
    bool round = true, texts = true;
    for (auto* q : p.getParameters())
    {
        auto* r = dynamic_cast<juce::RangedAudioParameter*> (q);
        for (int i = 0; i <= 100; ++i)
        {
            const float v = r->convertFrom0to1 ((float) i / 100.0f), n = r->convertTo0to1 (v);
            if (! near (r->convertFrom0to1 (n), v, 1e-3f * juce::jmax (1.0f, std::abs (v)))) { round = false; std::cout << r->getParameterID() << " " << v << "\n"; }
            const auto s = r->getText (n, 64);
            if (r->getText (r->getValueForText (s), 64) != s) { texts = false; std::cout << r->getParameterID() << " '" << s << "'\n"; }
        }
    }
    check (round, "todos os valores vao e voltam");
    check (texts, "o texto mostrado na DAW pode ser digitado de volta");
    check (params::seconds (0.32f) == "320 ms" && params::seconds (1.5f) == "1.50 s" && params::seconds (10) == "10.0 s", "textos do Decay");
    check (params::tone (0) == "0" && params::tone (-35) == "Dark 35" && params::tone (20) == "Bright 20", "textos do Tone");

    set (p, ids::preSync, 1);
    check (near (p.readSettings().preMs, 125), "Sync: 1/16 = 125 ms a 120 bpm");
    set (p, ids::preNote, 0);
    check (near (p.readSettings().preMs, 31.25f), "Sync: 1/64 = 31,25 ms a 120 bpm");
    set (p, ids::preSync, 0);
    set (p, ids::distance, 90);
    check (near (p.readSettings().preMs, 10), "Distance nao mexe no pre-delay");
}

// ---------------------------------------------------------------- sessão e A/B
static void session()
{
    juce::Random rnd (3);
    LusVerbProcessor a, b;
    for (auto* q : a.getParameters()) q->setValueNotifyingHost (rnd.nextFloat());
    set (a, ids::monoCheck, 1);
    set (a, ids::bypass, 1);
    const float decayA = get (a, ids::decay);
    a.selectAB (true);
    check (a.isB() && near (get (a, ids::decay), decayA), "B nasce igual ao A");
    set (a, ids::decay, 3);
    set (a, ids::bypass, 0);
    a.selectAB (false);
    check (near (get (a, ids::decay), decayA) && get (a, ids::bypass) < 0.5f && get (a, ids::monoCheck) > 0.5f, "A/B troca o ajuste; Bypass e Mono Check sao comuns");

    juce::MemoryBlock mb;
    a.getStateInformation (mb);
    set (b, ids::monoCheck, 1);
    b.setStateInformation (mb.getData(), (int) mb.getSize());
    bool same = true;
    for (int i = 0; i < a.getParameters().size(); ++i)
    {
        auto* pa = dynamic_cast<juce::RangedAudioParameter*> (a.getParameters()[i]);
        if (pa->getParameterID() == ids::monoCheck) continue;
        const auto id = pa->getParameterID(); // o valor que o plugin usa (um botao e sempre 0 ou 1)
        if (! near (pa->convertTo0to1 (get (a, id)), pa->convertTo0to1 (get (b, id)), 1e-4f)) { same = false; std::cout << id << "\n"; }
    }
    check (same, "a sessao abre com o mesmo ajuste");
    check (get (b, ids::monoCheck) < 0.5f, "Mono Check nao e salvo");
    b.selectAB (true);
    check (near (get (b, ids::decay), 3), "o B tambem e salvo");
}

// ---------------------------------------------------------------- presets
static void presets()
{
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lusverb_test", "");
    {
        LusVerbProcessor p;
        ui::PresetStore store (p.apvts, dir);
        check (! store.modified() && store.currentName() == "Default", "abre no Default, sem ponto");
        set (p, ids::mix, 30);
        set (p, ids::output, -3);
        check (! store.modified(), "Mix e Out nao marcam o preset como alterado");
        const auto f = ui::factoryPresets();
        bool onlyReady = true;
        for (auto& x : f) { store.apply (x); onlyReady = onlyReady && params::typeReady ((int) get (p, ids::type)); }
        check (onlyReady && f.size() >= 2, "a fabrica so tem presets de tipos prontos (" + juce::String ((int) f.size()) + ")");
        check (near (get (p, ids::decay), 1.25f) && near (get (p, ids::tone), -35) && ! store.modified(), "preset de fabrica carregado");
        check (near (get (p, ids::mix), 30) && near (get (p, ids::output), -3), "preset nao mexe em Mix e Out");
        set (p, ids::decay, 2);
        check (store.modified(), "ajuste alterado acende o ponto");
        check (store.save ("Meu / teste") && ! store.modified() && store.userFiles().size() == 1, "salvar preset do usuario");
        store.apply (f[0]);
        check (store.load (store.userFiles()[0]) && near (get (p, ids::decay), 2) && near (get (p, ids::tone), -35), "carregar preset do usuario");
        p.selectAB (true);
        store.apply (f[0]);
        p.selectAB (false);
        check (near (get (p, ids::decay), 2) && store.currentName() != "Default", "o nome do preset acompanha o A/B");
    }
    dir.deleteRecursively();
}

// ---------------------------------------------------------------- interface
static juce::MouseEvent mouse (juce::Component& c, juce::Point<float> pos, juce::Point<float> down, int mods = 0, int clicks = 1)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), pos, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | mods),
             0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, down, now, clicks, pos != down };
}
static void dragOn (juce::Component& c, juce::Point<float> a, juce::Point<float> b, int mods = 0)
{
    c.mouseDown (mouse (c, a, a, mods));
    for (int i = 1; i <= 10; ++i) c.mouseDrag (mouse (c, a + (b - a) * ((float) i / 10.0f), a, mods));
    c.mouseUp (mouse (c, b, a, mods));
}

static void interfaceTests()
{
    const auto f = ui::font (ui::W::regular, 12);
    bool fits = true;
    for (auto& s : ui::help::all)
    {
        juce::AttributedString as;
        as.append (s, f);
        juce::TextLayout l;
        l.createLayout (as, 876);
        if (l.getNumLines() > 2) { fits = false; std::cout << s << "\n"; }
    }
    check (fits, "textos de ajuda em no maximo 2 linhas");
    juce::Font probe (f);
    check (near (ui::font (ui::W::regular, 24).getHeight() * 0.5f, probe.getHeight(), 0.05f), "tamanho da fonte em px");

    LusVerbProcessor p;
    p.prepareToPlay (48000, 256);
    std::unique_ptr<LusVerbEditor> ed (dynamic_cast<LusVerbEditor*> (p.createEditor()));
    auto& v = ed->view();
    auto under = [&] (int x, int y) { return v.getComponentAt (x, y); };
    auto local = [&] (juce::Component* c, float x, float y) { return c->getLocalPoint (&v, juce::Point<float> (x, y)); };
    auto click = [&] (float x, float y) { auto* c = under ((int) x, (int) y); const auto q = local (c, x, y); c->mouseDown (mouse (*c, q, q)); c->mouseUp (mouse (*c, q, q)); };
    auto drag = [&] (float x, float y, float x2, float y2, int mods = 0) { auto* c = under ((int) x, (int) y); dragOn (*c, local (c, x, y), local (c, x2, y2), mods); };
    auto twice = [&] (float x, float y) {
        auto* c = under ((int) x, (int) y); const auto q = local (c, x, y);
        c->mouseDown (mouse (*c, q, q)); c->mouseUp (mouse (*c, q, q));
        c->mouseDown (mouse (*c, q, q, 0, 2)); c->mouseDoubleClick (mouse (*c, q, q, 0, 2)); c->mouseUp (mouse (*c, q, q, 0, 2));
    };

    // Distance: trilho de 52 a 948, centro em y = 334
    click (52 + 896 * 0.8f, 334);
    check (near (get (p, ids::distance), 80), "clique no trilho da Distance");
    drag (52 + 896 * 0.8f, 334, 52 + 896 * 0.5f, 334);
    check (near (get (p, ids::distance), 50), "arrastar a Distance");
    drag (52 + 896 * 0.5f, 334, 52 + 896, 334, juce::ModifierKeys::shiftModifier);
    check (near (get (p, ids::distance), 60), "Shift = fino (5 vezes mais devagar)");
    twice (52 + 896 * 0.2f, 334);
    check (near (get (p, ids::distance), 35), "duplo clique volta ao padrao");

    // Tipos: só o Chamber responde
    click (530, 290);
    check (near (get (p, ids::type), 1), "tipo apagado nao responde");

    // Pre-delay e Sync
    click (52 + 544 + 286 - 40, 423);
    check (get (p, ids::preSync) > 0.5f, "botao Sync");
    const float tl = 596 + 112, tr = 596 + 286 - 130;
    drag (tl + (tr - tl) * 2 / 3, 423, tr + 4, 423);
    check (near (get (p, ids::preNote), 3) && near (get (p, ids::preDelay), 10), "com Sync o slider anda nas notas (" + juce::String (get (p, ids::preNote)) + ")");
    click (52 + 544 + 286 - 40, 423);

    const float valueEnd = 169 + ui::textWidth (ui::font (ui::W::regular, 13), "200 ms");
    check (valueEnd <= 286 - 8 - 56 - 4, "\"200 ms\" cabe antes do botao Sync (sobram " + juce::String (222 - valueEnd, 1) + " px)");

    // Topo
    drag (600, 40, 600, 80);
    check (near (get (p, ids::mix), 80), "Mix na vertical");
    click (952, 40);
    check (get (p, ids::bypass) > 0.5f, "Bypass");
    click (952, 40);
    click (897, 40);
    check (p.isB(), "botao B");
    click (851, 40);
    check (! p.isB(), "botao A");

    // Área visual: medidas na régua do próprio desenho
    v.refreshDisplays();
    auto& t = v.timeline;
    auto xOf = [&] (float sec) { // mesma régua de SPEC_UI.md
        const auto r = lus::describe (p.readSettings());
        const float ts = juce::jmax (0.03f, r.preMs / 1000 + r.earlySpanMs / 1000 + 0.02f), T = juce::jmax (ts * 1.6f, (r.preMs / 1000 + r.tailEnd) * 1.05f);
        return sec <= ts ? 70 + 872 * 0.3f * sec / ts : 70 + 872 * 0.3f + 872 * 0.7f * (sec - ts) / (T - ts);
    };
    const float xd = xOf (0.01f + 1.5f), xTarget = xOf (0.01f + 1.0f);
    dragOn (t, { xd, 148 }, { xTarget, 148 });
    check (near (get (p, ids::decay), 1.0f, 0.011f), "arrastar o fim da cauda = Decay (" + juce::String (get (p, ids::decay), 3) + " s)");
    v.refreshDisplays();
    const float x40 = xOf (0.04f);
    dragOn (t, { xOf (0.01f), 60 }, { x40, 60 });
    check (near (get (p, ids::preDelay), 40, 1), "arrastar a borda do vao = Pre-delay (" + juce::String (get (p, ids::preDelay)) + " ms)");
    dragOn (t, { 500, 100 }, { 500, 50 });
    check (near (get (p, ids::distance), 65), "arrastar para cima = mais longe (" + juce::String (get (p, ids::distance)) + ")");
    set (p, ids::preSync, 1);
    v.refreshDisplays();
    const float before = get (p, ids::preDelay);
    dragOn (t, { xOf (0.125f), 60 }, { xOf (0.125f) + 30, 60 });
    check (near (get (p, ids::preDelay), before), "com Sync a borda do vao nao arrasta");
    set (p, ids::preSync, 0);

    // Advanced
    click (920, 423);
    auto* row = under (22 + 26 + 100, 64 + 51 + 16);
    drag (22 + 26 + 96 + 2, 64 + 51 + 16, 22 + 26 + 96 + 2 + 53, 64 + 51 + 16);
    check (dynamic_cast<ui::LineSlider*> (row) != nullptr && near (get (p, ids::deEss), 6, 0.51f), "painel Advanced abre e o De-ess anda (" + juce::String (get (p, ids::deEss)) + " dB)");
    click (22 + 26 + 100, 64 + 133 + 19);
    click (22 + 26 + 600, 64 + 133 + 19);
    check (get (p, ids::lowMono) > 0.5f && get (p, ids::monoCheck) > 0.5f, "Low Mono e Mono Check");
    click (920, 423);
    check (under (148, 131) == &t, "Advanced fecha");

    // Tamanhos prontos e Custom Size
    bool sizes = true;
    ed->setSize (1400, 728);
    for (auto& w : ui::windowSizes)
    {
        ed->chooseWidth (w.width);
        sizes = sizes && ed->getWidth() == w.width && near ((float) ed->getHeight(), (float) w.width * 0.52f, 0.5f) && ui::windowSizeIndex (ed->getWidth()) >= 0;
    }
    check (sizes, "os cinco tamanhos prontos, na mesma proporcao");
    p.selectAB (! p.isB());
    check (ed->view().size.customWidth() == 1400, "Custom Size lembra o ultimo tamanho arrastado, tambem no A/B");
    check (under (963, 498) == &v.size, "botao de tamanho no lugar");
    ed->chooseWidth (ed->view().size.customWidth());
    juce::MemoryBlock mb;
    p.getStateInformation (mb);
    LusVerbProcessor q;
    q.setStateInformation (mb.getData(), (int) mb.getSize());
    std::unique_ptr<juce::AudioProcessorEditor> ed2 (q.createEditor());
    check (ed2->getWidth() == 1400, "a janela reabre no tamanho salvo");
}

// ---------------------------------------------------------------- o que a área visual recebe
static void display()
{
    lus::Settings s;
    s.decay = 1.0f;
    const auto r = lus::describe (s);
    check (near (r.levelAt (1.0f, lus::mid), r.tailDb - 60), "o desenho cai 60 dB no Decay");
    auto run = [] (lus::Settings c, bool ess, double seconds) {
        lus::VerbEngine e;
        e.set (c);
        e.prepare (48000);
        juce::Random rnd (5);
        std::vector<float> l (96000), q (96000);
        for (size_t i = 0; i < 48000; ++i)
            l[i] = q[i] = ess ? 0.3f * (rnd.nextFloat() * 2 - 1) : 0.15f * (std::sin (0.0288f * (float) i) + std::sin (0.0431f * (float) i) + std::sin (0.0773f * (float) i));
        e.process (l.data(), q.data(), l.data(), q.data(), (int) (seconds * 48000));
        return std::array<float, 3> { e.live.tail.load(), e.live.deEssDb.load(), e.live.duckDb.load() };
    };
    const float sung = run (s, false, 0.99)[0], later = run (s, false, 1.51)[0];
    check (sung > -30 && sung < 0, "medidor da cauda com voz: " + juce::String (sung, 1) + " dB (desenho: " + juce::String (r.tailDb, 1) + " dB)");
    check (near (sung - later, 30, 5), "medidor da cauda cai " + juce::String (sung - later, 1) + " dB em meio Decay");
    s.deEssDb = 6;
    s.ducking = 50;
    check (run (s, true, 0.9)[1] < -4.5f && near (run (s, false, 0.9)[1], 0), "De-ess age no \"s\" e nao na nota");
    check (run (s, false, 0.9)[2] < -4, "Ducking de 50% abaixa " + juce::String (run (s, false, 0.9)[2], 1) + " dB");
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    sound();
    transport();
    parameters();
    session();
    presets();
    display();
    interfaceTests();
    std::cout << (failures == 0 ? "ALL PASSED" : juce::String (failures) + " FALHA(S)") << "\n";
    return failures == 0 ? 0 : 1;
}
