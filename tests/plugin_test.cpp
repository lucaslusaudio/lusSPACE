// Testes do lusVERB (som limpo, parâmetros, sessão, A/B, presets e interface). Termina em "ALL PASSED".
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

// ---------------------------------------------------------------- som limpo
static void passThrough()
{
    juce::Random rnd (7);
    juce::MidiBuffer midi;
    for (const int channels : { 2, 1 })
        for (const double fs : { 44100.0, 96000.0 })
        {
            LusVerbProcessor p;
            p.setPlayConfigDetails (channels, 2, fs, 1024);
            p.prepareToPlay (fs, 1024);
            bool same = true;
            for (int k = 0; k < 400; ++k)
            {
                if (k % 10 == 0)
                    for (auto* prm : p.getParameters()) prm->setValueNotifyingHost (rnd.nextFloat());
                const int n = 1 + rnd.nextInt (1024);
                juce::AudioBuffer<float> buf (2, n);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < n; ++i) buf.setSample (c, i, c < channels ? rnd.nextFloat() * 4.0f - 2.0f : 0.0f);
                const juce::AudioBuffer<float> in (buf);
                p.processBlock (buf, midi);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < n; ++i)
                        same = same && juce::exactlyEqual (buf.getSample (c, i), in.getSample (channels == 1 ? 0 : c, i));
            }
            check (same, "som passa identico, entrada com " + juce::String (channels) + " canal(is), " + juce::String (fs) + " Hz, parametros mudando");
            check (p.getLatencySamples() == 0, "latencia zero");
        }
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

// ---------------------------------------------------------------- modelo provisório
static void model()
{
    lus::Settings s;
    s.preMs = 50;
    s.decay = 1.0f;
    const auto r = lus::describe (s);
    check (near (r.levelAt (1.0f, lus::mid), r.tailDb - 60), "a cauda cai 60 dB no Decay");

    { // De-ess e Ducking só aparecem quando têm o que fazer
        auto feed = [] (bool ess, lus::Settings c) {
            lus::VerbEngine e;
            e.prepare (48000);
            e.setSettings (c);
            juce::Random rnd (5);
            std::vector<float> x (24000);
            for (size_t i = 0; i < x.size(); ++i) x[i] = ess ? 0.3f * (rnd.nextFloat() * 2 - 1) : 0.4f * std::sin (0.0288f * (float) i);
            e.analyse (x.data(), nullptr, (int) x.size());
            return std::pair { e.live.deEssDb.load(), e.live.duckDb.load() };
        };
        lus::Settings c;
        c.deEssDb = 6;
        c.ducking = 50;
        check (feed (true, c).first < -4.5f && near (feed (false, c).first, 0), "De-ess age no \"s\" e nao na nota");
        check (near (feed (false, c).second, -7, 0.5f) && near (feed (false, {}).second, 0), "Ducking de 50% abaixa " + juce::String (feed (false, c).second, 1) + " dB");
    }

    auto run = [&] (int bs) { // nível da cauda meio Decay depois de um trecho de voz
        lus::VerbEngine e;
        e.prepare (48000);
        e.setSettings (s);
        std::vector<float> x (48000 * 2);
        for (size_t i = 0; i < 48000; ++i) x[i] = 0.5f * std::sin (0.0288f * (float) i);
        for (size_t i = 0; i < x.size(); i += (size_t) bs) e.analyse (x.data() + i, nullptr, (int) std::min ((size_t) bs, x.size() - i));
        return e.live.tail.load();
    };
    const float a = run (64), b = run (64 * 7 + 1);
    check (near (a, b, 0.001f), "area visual igual com qualquer buffer");
    check (near (a, -57.0f, 1.5f), "medidor da cauda: " + juce::String (a, 1) + " dB, 0,95 s depois da voz com Decay de 1 s");
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    passThrough();
    parameters();
    session();
    presets();
    model();
    interfaceTests();
    std::cout << (failures == 0 ? "ALL PASSED" : juce::String (failures) + " FALHA(S)") << "\n";
    return failures == 0 ? 0 : 1;
}
