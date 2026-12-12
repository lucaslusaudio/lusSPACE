#pragma once
// Área visual (direção B): a voz, o vão do pre-delay, as primeiras reflexões e a cauda caindo, em dB
// ao longo do tempo. Port de docs/ui/lusVERB/mockup/draw_timeline.js.
// Régua em duas zonas: o começo ampliado nos primeiros 30% da largura, a cauda no resto.

#include "Theme.h"
#include "../PluginProcessor.h"

namespace ui
{
class Timeline : public juce::Component
{
public:
    explicit Timeline (LusVerbProcessor& p)
        : proc (p), distance (attach (ids::distance)), decay (attach (ids::decay)), pre (attach (ids::preDelay))
    {
        refresh();
    }

    // Chamado ~30 vezes por segundo pela janela. Só redesenha quando algo mudou.
    void refresh()
    {
        const auto before = shown;
        auto raw = [this] (const juce::String& id) { return proc.apvts.getRawParameterValue (id)->load(); };
        shown.set = proc.readSettings();
        shown.note = raw (ids::preSync) > 0.5f ? juce::roundToInt (raw (ids::preNote)) : -1;

        const auto& live = proc.engine.live;
        const auto tick = live.tick.load();
        idle = tick != lastTick ? 0 : juce::jmin (idle + 1, 1000);
        lastTick = tick;
        auto q = [] (float v, float steps) { return std::round (v * steps) / steps; };
        if (idle < 6)
        {
            shown.voice = q (live.voice.load(), 500);
            shown.early = q (live.early.load(), 100);
            shown.tail = q (live.tail.load(), 10);
            shown.duck = q (live.duckDb.load(), 20);
            shown.deEss = q (live.deEssDb.load(), 20);
        }
        else // o áudio parou (DAW sem processar): tudo se apaga em vez de congelar
        {
            shown.voice = q (shown.voice * 0.7f, 500);
            shown.early = q (shown.early * 0.7f, 100);
            shown.tail = juce::jmax (-90.0f, shown.tail - 2.0f);
            shown.duck = q (shown.duck * 0.7f, 20);
            shown.deEss = q (shown.deEss * 0.7f, 20);
        }
        const bool moving = shown.set.motion > 0.0f && ! shown.set.bypass;
        if (moving) phase += 1.0f / 30.0f;
        if (moving || ! (shown == before)) repaint();
    }

    // Para a ferramenta de foto: mostra as alças como se o mouse estivesse em cima.
    void showHandles (bool b) { shown.hot = b; repaint(); }

    void paint (juce::Graphics& g) override
    {
        using juce::Colour;
        const auto& s = shown.set;
        const auto r = lus::describe (s);
        const auto G = geometry (r, drag.mode == Drag::none ? nullptr : &drag.ruler);
        const float d = s.distance / 100.0f, tone = s.tone / 100.0f, tp = r.preMs / 1000.0f;
        const float x0 = G.x0, x1 = G.x1, yTop = G.yTop, yBot = G.yBot;
        const Colour cStart = mix (col::amber, col::blue, d);
        const Colour cBase = mix (cStart, Colour (0xff16223a), 0.35f);
        const Colour cEnd = tone >= 0 ? mix (cBase, cream, tone) : mix (cBase, Colour (0xff0c1424), -tone);
        const auto white = juce::Colours::white;

        header (g, r, mix (cStart, cEnd, 0.3f));

        // Linhas do tempo e de nível
        const auto small = font (W::regular, 10, 0.08f);
        float lastX = -99.0f;
        auto timeLine = [&] (float t) {
            const float x = G.X (t);
            g.setColour (white.withAlpha (0.035f));
            g.fillRect (x - 0.5f, yTop - 8, 1.0f, yBot - yTop + 8);
            if (x - lastX > 40 && x < x1 + 2) { at (g, timeLabel (t), x, yBot + 14, small, col::axis, 0); lastX = x; }
        };
        for (float t : niceTicks (0, G.ts, 3)) if (t > 0 && t < G.ts * 0.92f) timeLine (t);
        for (float t : niceTicks (G.ts, G.T, 5)) if (t > G.ts * 1.08f) timeLine (t);
        g.setColour (white.withAlpha (0.18f)); // "//": aqui a escala muda
        g.drawLine (G.xs - 4, yBot + 4, G.xs - 1, yBot - 4, 1.0f);
        g.drawLine (G.xs + 1, yBot + 4, G.xs + 4, yBot - 4, 1.0f);
        g.setColour (white.withAlpha (0.025f));
        for (float db : { -20.0f, -40.0f }) g.fillRect (x0, G.Y (db) - 0.5f, x1 - x0, 1.0f);
        g.setColour (white.withAlpha (0.07f));
        g.fillRect (x0 - 16, yBot - 0.5f, x1 - x0 + 16, 1.0f);
        at (g, "0 dB", x0 - 22, G.Y (0) + 1, small, col::axis, 1);

        // Vão do pre-delay
        const float xp = G.X (tp);
        if (xp - x0 > 2)
        {
            g.setColour (white.withAlpha (0.022f));
            g.fillRect (x0, yTop - 8, xp - x0, yBot - yTop + 8);
            g.setColour (col::amber.withAlpha (0.55f));
            const float dash[2] { 3, 3 };
            g.drawDashedLine ({ xp + 0.5f, yTop - 8, xp + 0.5f, yBot }, dash, 2, 1.0f);
            if (xp - x0 > 44) at (g, "PRE", (x0 + xp) * 0.5f, yTop + 4, font (W::medium, 10, 0.14f), col::amber.withAlpha (0.85f), 0);
        }

        // Cauda: o médio preenchido, o grave e o agudo em linhas. O Ducking abaixa, o Motion ondula.
        const float bright = juce::jlimit (0.0f, 1.0f, (shown.tail + shown.duck + 40.0f) / 40.0f);
        constexpr int N = 160;
        std::array<std::array<juce::Point<float>, N + 1>, 3> pts;
        for (size_t b = 0; b < 3; ++b)
        {
            const float end = juce::jmax (0.001f, juce::jmin (G.T - tp, r.rt[b] * 1.02f));
            for (int i = 0; i <= N; ++i)
            {
                const float t = end * std::pow ((float) i / (float) N, 1.6f);
                const float wob = s.motion <= 0 ? 0.0f
                    : s.motion / 100.0f * 1.8f * std::sin (juce::MathConstants<float>::twoPi * (0.7f * phase + t * 3.1f)) * juce::jmin (1.0f, t * 4.0f);
                pts[b][(size_t) i] = { G.X (tp + t), G.Y (r.levelAt (t, (lus::Band) b) + shown.duck + wob) };
            }
        }
        auto curve = [] (const std::array<juce::Point<float>, N + 1>& p) {
            juce::Path path;
            path.startNewSubPath (p[0]);
            for (size_t i = 1; i < p.size(); ++i) path.lineTo (p[i]);
            return path;
        };
        const float xEnd = juce::jmax (xp + 1.0f, G.X (tp + r.rt[lus::mid]));
        const auto midPath = curve (pts[lus::mid]);
        auto fill = midPath;
        fill.lineTo (pts[lus::mid][N].x, yBot);
        fill.lineTo (xp, yBot);
        fill.closeSubPath();
        g.setGradientFill ({ cStart.withAlpha (0.20f + 0.42f * bright), xp, 0, cEnd.withAlpha (0.10f + 0.14f * bright), xEnd, 0, false });
        g.fillPath (fill);
        g.setGradientFill ({ cStart.withAlpha (0.95f), xp, 0, cEnd.withAlpha (0.9f), xEnd, 0, false });
        g.strokePath (midPath, juce::PathStrokeType (1.6f));
        g.setColour (col::blueDeep.withAlpha (0.9f));
        g.strokePath (curve (pts[lus::low]), juce::PathStrokeType (1.1f));
        const Colour cHigh = tone >= 0 ? mix (cEnd, cream, 0.4f) : mix (cStart, Colour (0xff788caa), 0.5f);
        {
            juce::Path dashed;
            const float dash[2] { 4, 3 };
            juce::PathStrokeType (1.1f).createDashedStroke (dashed, curve (pts[lus::high]), dash, 2);
            g.setColour (cHigh.withAlpha (0.75f));
            g.fillPath (dashed);
        }
        const auto tag = font (W::medium, 9.5f, 0.126f);
        constexpr size_t iTag = 99; // 62% da curva
        at (g, "HIGHS", pts[lus::high][iTag].x + 4, pts[lus::high][iTag].y - 5, tag, cHigh.withAlpha (0.8f), -1);
        at (g, "LOWS", pts[lus::low][iTag].x + 4, pts[lus::low][iTag].y - 5, tag, Colour (0xff466eaa).withAlpha (0.8f), -1);

        // Primeiras reflexões: brilham quando a voz canta
        for (int i = 0; i < r.numEarly; ++i)
        {
            const auto& e = r.early[(size_t) i];
            const float x = G.X (tp + e.ms / 1000.0f), y = G.Y (e.db + shown.duck * 0.3f);
            g.setColour (col::amber.withAlpha (0.22f + 0.55f * shown.early));
            g.fillRect (x - 0.6f, y, 1.2f, yBot - y);
            glow (g, x, y, 10.8f, col::amber, 0.45f * shown.early * (0.6f + 0.4f * shown.early));
            g.setColour (col::amber.withAlpha (0.6f + 0.4f * shown.early));
            g.fillEllipse (x - 2.4f, y - 2.4f, 4.8f, 4.8f);
        }

        // A voz em t = 0, com o nível que está entrando
        const float yv = juce::jmin (yBot - 1.0f, G.Y (juce::Decibels::gainToDecibels (shown.voice, -100.0f)));
        g.setGradientFill ({ col::bright.withAlpha (0.25f), 0, yBot, col::bright.withAlpha (0.95f), 0, yv, false });
        g.fillRoundedRectangle (x0 - 3, yv, 6, yBot - yv, juce::jmin (3.0f, (yBot - yv) * 0.5f));

        // Medidor da cauda, na borda direita
        const float mx = (float) getWidth() - 30, yl = G.Y (juce::jlimit (r.tailDb - 60.0f, 0.0f, shown.tail + r.tailDb + shown.duck));
        g.setColour (white.withAlpha (0.05f));
        g.fillRoundedRectangle (mx - 2, yTop, 4, yBot - yTop, 2);
        if (yBot - yl > 0.5f)
        {
            g.setColour (cStart.withAlpha (0.95f));
            g.fillRoundedRectangle (mx - 2, yl, 4, yBot - yl, juce::jmin (2.0f, (yBot - yl) * 0.5f));
        }
        at (g, "TAIL", mx, yBot + 14, font (W::regular, 9, 0.133f), col::axis, 0);

        // Alças: fim da cauda (Decay) e borda do vão (Pre-delay)
        const bool hot = shown.hot || drag.mode != Drag::none;
        const float hx = G.X (tp + s.decay), hr = hot ? 5.0f : 4.0f;
        g.setColour (col::ink);
        g.fillEllipse (hx - hr, yBot - hr, hr * 2, hr * 2);
        g.setColour (col::bright.withAlpha (hot ? 0.9f : 0.35f));
        g.drawEllipse (hx - hr, yBot - hr, hr * 2, hr * 2, 1.4f);
        if (hot)
        {
            at (g, params::seconds (s.decay), hx, yBot - 13, font (W::medium, 10, 0.1f), col::text, 0);
            if (shown.note < 0)
            {
                g.setColour (col::amber.withAlpha (0.9f));
                g.fillEllipse (xp - 3.5f, yTop - 11.5f, 7, 7);
            }
        }
        if (s.bypass) { g.setColour (col::bgEdge.withAlpha (0.55f)); g.fillRect (getLocalBounds()); }
    }

    // ------------------------------------------------------------ arrastar no desenho
    void mouseEnter (const juce::MouseEvent& e) override { shown.hot = true; cursor (e); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { shown.hot = false; repaint(); }
    void mouseMove (const juce::MouseEvent& e) override { cursor (e); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        shown.set = proc.readSettings();
        const auto G = geometry (lus::describe (shown.set), nullptr);
        drag.mode = hit (e.position.x);
        drag.ruler = { G.T, G.ts };
        drag.start = drag.last = drag.at = e.position;
        drag.value = target().param.convertFrom0to1 (target().param.getValue());
        target().attachment.beginGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (drag.mode == Drag::none) return;
        drag.at += (e.position - drag.last) * (e.mods.isShiftDown() ? 0.2f : 1.0f); // Shift = ajuste fino
        drag.last = e.position;
        const auto r = lus::describe (proc.readSettings());
        const float t = geometry (r, &drag.ruler).tOf (drag.at.x);
        const float v = drag.mode == Drag::decayEnd ? t - r.preMs / 1000.0f
                      : drag.mode == Drag::preEdge  ? t * 1000.0f
                                                    : drag.value - (drag.at.y - drag.start.y) * 0.6f; // para cima = longe
        target().attachment.setValueAsPartOfGesture (target().param.getNormalisableRange().snapToLegalValue (v));
    }
    void mouseUp (const juce::MouseEvent&) override { finish(); }
    void mouseDoubleClick (const juce::MouseEvent&) override // chega com o gesto do segundo clique aberto
    {
        if (drag.mode == Drag::none) return;
        auto& t = target();
        t.attachment.setValueAsPartOfGesture (t.param.convertFrom0to1 (t.param.getDefaultValue()));
        finish();
    }

private:
    static inline const juce::Colour cream { 0xfff4e4c4 };

    struct Ruler { float T = 1, ts = 0.1f; };
    struct Geometry
    {
        float T, ts, x0, x1, xs, yTop, yBot, range;
        float X (float t) const { return t <= ts ? x0 + (xs - x0) * juce::jmax (0.0f, t) / ts : xs + (x1 - xs) * (t - ts) / (T - ts); }
        float tOf (float x) const { return x <= xs ? (x - x0) / (xs - x0) * ts : ts + (x - xs) / (x1 - xs) * (T - ts); }
        float Y (float db) const { return yTop + (yBot - yTop) * juce::jlimit (0.0f, 1.0f, -db / range); }
    };
    Geometry geometry (const lus::Response& r, const Ruler* fixed) const
    {
        Geometry G;
        G.x0 = 70;
        G.x1 = (float) getWidth() - 58;
        G.yTop = 40;
        G.yBot = (float) getHeight() - 30;
        const float tp = r.preMs / 1000.0f;
        G.ts = fixed != nullptr ? fixed->ts : juce::jmax (0.03f, tp + r.earlySpanMs / 1000.0f + 0.02f);
        G.T = fixed != nullptr ? fixed->T : juce::jmax (G.ts * 1.6f, (tp + r.tailEnd) * 1.05f);
        G.xs = G.x0 + (G.x1 - G.x0) * 0.3f;
        G.range = 60.0f - r.tailDb; // a base é onde a cauda caiu 60 dB: a curva encosta nela no Decay
        return G;
    }

    struct Attached
    {
        juce::RangedAudioParameter& param;
        juce::ParameterAttachment attachment;
        explicit Attached (juce::RangedAudioParameter& p) : param (p), attachment (p, [] (float) {}, nullptr) {}
    };
    std::unique_ptr<Attached> attach (const juce::String& id) const { return std::make_unique<Attached> (*proc.apvts.getParameter (id)); }

    struct Drag
    {
        enum Mode { none, decayEnd, preEdge, away };
        Mode mode = none;
        Ruler ruler; // a régua fica parada durante o arraste
        juce::Point<float> start, last, at;
        float value = 0;
    };
    Attached& target() const { return drag.mode == Drag::decayEnd ? *decay : drag.mode == Drag::preEdge ? *pre : *distance; }
    void finish()
    {
        if (drag.mode == Drag::none) return;
        target().attachment.endGesture();
        drag.mode = Drag::none;
        repaint();
    }
    Drag::Mode hit (float x) const
    {
        const auto r = lus::describe (shown.set);
        const auto G = geometry (r, nullptr);
        const float tp = r.preMs / 1000.0f;
        if (std::abs (x - G.X (tp + shown.set.decay)) < 18) return Drag::decayEnd;
        if (shown.note < 0 && std::abs (x - G.X (tp)) < 12) return Drag::preEdge;
        return Drag::away;
    }
    void cursor (const juce::MouseEvent& e)
    {
        setMouseCursor (hit (e.position.x) == Drag::away ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::LeftRightResizeCursor);
    }

    static juce::Colour mix (juce::Colour a, juce::Colour b, float t) { return a.interpolatedWith (b, juce::jlimit (0.0f, 1.0f, t)); }

    // Texto centrado na vertical em y. side: -1 começa em x, 0 centrado, 1 termina em x.
    static void at (juce::Graphics& g, const juce::String& s, float x, float y, const juce::Font& f, juce::Colour c, int side)
    {
        constexpr float w = 400;
        text (g, s, { side < 0 ? x : side == 0 ? x - w * 0.5f : x - w, y - 10, w, 20 }, f, c,
              side < 0 ? juce::Justification::centredLeft : side == 0 ? juce::Justification::centred : juce::Justification::centredRight);
    }
    static void glow (juce::Graphics& g, float x, float y, float radius, juce::Colour c, float alpha)
    {
        if (alpha < 0.005f) return;
        g.setGradientFill ({ c.withAlpha (alpha), x, y, c.withAlpha (0.0f), x + radius, y, true });
        g.fillEllipse (x - radius, y - radius, radius * 2, radius * 2);
    }
    static juce::String timeLabel (float t)
    {
        if (t < 0.9995f) return juce::String (juce::roundToInt (t * 1000.0f)) + " ms";
        const int tenths = juce::roundToInt (t * 10.0f);
        return (tenths % 10 == 0 ? juce::String (tenths / 10) : juce::String ((float) tenths * 0.1f, 1)) + " s";
    }
    static std::vector<float> niceTicks (float a, float b, int n)
    {
        const double raw = (double) (b - a) / n, mag = std::pow (10.0, std::floor (std::log10 (raw)));
        double step = 10 * mag;
        for (double k : { 10.0, 5.0, 2.5, 2.0, 1.0 }) if (k * mag >= raw) step = k * mag;
        std::vector<float> out;
        for (double i = std::ceil ((double) a / step - 1e-9); i * step <= (double) b + 1e-9; ++i) out.push_back ((float) (i * step));
        return out;
    }

    void header (juce::Graphics& g, const lus::Response& r, juce::Colour tailColour) const
    {
        const auto f = font (W::regular, 11, 0.164f);
        float x = 24;
        const std::pair<juce::Colour, const char*> legend[3] { { col::bright, "VOICE" }, { col::amber, "EARLY" }, { tailColour, "TAIL" } };
        for (const auto& [c, name] : legend)
        {
            g.setColour (c);
            g.fillEllipse (x, 12, 8, 8);
            at (g, name, x + 15, 16.5f, f, col::dim, -1);
            x += 30 + textWidth (f, name);
        }
        const auto dot = juce::String::fromUTF8 ("  \xc2\xb7  ");
        auto db = [] (float v) { return (v < -0.05f ? params::minus() : juce::String()) + juce::String (std::abs (v), 1) + " DB"; };
        auto s = "DECAY " + params::seconds (shown.set.decay).toUpperCase() + dot + "PRE ";
        if (shown.note >= 0) s << params::noteNames[shown.note] << " = ";
        s << juce::roundToInt (r.preMs) << " MS";
        if (shown.set.ducking > 0) s << dot << "DUCK " << db (shown.duck);
        if (shown.set.deEssDb > 0) s << dot << "DE-ESS " << db (shown.deEss);
        text (g, s, { 324, 6.5f, (float) getWidth() - 348, 20 }, f, col::dim, juce::Justification::centredRight);
    }

    struct Shown // tudo o que o desenho usa
    {
        lus::Settings set;
        int note = -1; // -1 = Sync desligado
        float voice = 0, early = 0, tail = -90, duck = 0, deEss = 0;
        bool hot = false;
        bool operator== (const Shown&) const = default;
    };

    LusVerbProcessor& proc;
    std::unique_ptr<Attached> distance, decay, pre;
    Shown shown;
    Drag drag;
    float phase = 0;
    uint32_t lastTick = 0;
    int idle = 1000;
};
} // namespace ui
