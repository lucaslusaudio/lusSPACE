#pragma once
// Presets de fábrica e do usuário. Não mexem em Mix, Out, Bypass nem Mono Check (dependem da sessão).
// Os do usuário ficam em Documentos/Lucas Lus Audio/lusVERB, um arquivo por preset.

#include "Look.h"
#include "Widgets.h"

namespace ui
{
using Values = std::map<juce::String, float>; // parâmetro -> valor; o que faltar fica no padrão

struct Preset { juce::String name; Values values; };

// Provisórios (os do mockup): os definitivos saem quando o motor existir. Só entram na lista os
// de tipos que já têm motor.
inline std::vector<Preset> factoryPresets()
{
    const std::vector<Preset> all {
        { "Default", {} },
        { "Vocal Chamber", { { ids::distance, 42.0f }, { ids::decay, 1.25f }, { ids::tone, -35.0f }, { ids::preDelay, 20.0f } } },
        { "Tight Room", { { ids::type, 0.0f }, { ids::distance, 22.0f }, { ids::decay, 0.32f }, { ids::tone, -20.0f }, { ids::preDelay, 0.0f } } },
        { "Drum Room", { { ids::type, 0.0f }, { ids::distance, 58.0f }, { ids::decay, 0.75f }, { ids::tone, -10.0f }, { ids::preDelay, 4.0f } } },
        { "Dark Plate", { { ids::type, 2.0f }, { ids::distance, 45.0f }, { ids::decay, 2.1f }, { ids::tone, -55.0f }, { ids::preDelay, 30.0f } } },
        { "Ducked Vocal Hall", { { ids::type, 3.0f }, { ids::distance, 70.0f }, { ids::decay, 2.9f }, { ids::tone, -30.0f }, { ids::preDelay, 0.0f },
                                 { ids::preSync, 1.0f }, { ids::ducking, 45.0f }, { ids::deEss, 6.0f } } },
    };
    std::vector<Preset> ready;
    for (auto& p : all)
    {
        const auto t = p.values.find (ids::type);
        if (t == p.values.end() || params::typeReady ((int) t->second)) ready.push_back (p);
    }
    return ready;
}

// Guarda, carrega e compara presets. Sem interface, para poder ser testado sozinho.
class PresetStore
{
public:
    explicit PresetStore (juce::AudioProcessorValueTreeState& s, juce::File dir = defaultFolder()) : apvts (s), folder (std::move (dir)) {}

    static juce::File defaultFolder()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Lucas Lus Audio").getChildFile ("lusVERB");
    }
    juce::File getFolder() const { return folder; }

    juce::Array<juce::File> userFiles() const
    {
        auto f = folder.findChildFiles (juce::File::findFiles, false, "*.lusverb");
        f.sort();
        return f;
    }

    juce::String currentName() const { return apvts.state.getProperty ("presetName", "Default").toString(); }

    void apply (const Preset& p)
    {
        for (const auto& id : params::presetIds)
        {
            auto* prm = apvts.getParameter (id);
            const auto v = p.values.find (id);
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (v != p.values.end() ? prm->convertTo0to1 (v->second) : prm->getDefaultValue());
            prm->endChangeGesture();
        }
        remember (p.name);
    }

    bool load (const juce::File& f)
    {
        const auto xml = juce::XmlDocument::parse (f);
        if (xml == nullptr || ! xml->hasTagName ("lusVERB_preset")) return false;
        Preset p { f.getFileNameWithoutExtension(), {} };
        for (const auto& id : params::presetIds)
            if (xml->hasAttribute (id)) p.values[id] = (float) xml->getDoubleAttribute (id);
        apply (p);
        return true;
    }

    juce::File fileFor (const juce::String& name) const { return folder.getChildFile (juce::File::createLegalFileName (name.trim()) + ".lusverb"); }

    bool save (const juce::String& rawName)
    {
        const auto name = juce::File::createLegalFileName (rawName.trim());
        if (name.isEmpty() || ! folder.createDirectory()) return false;
        juce::XmlElement xml ("lusVERB_preset");
        for (const auto& id : params::presetIds) xml.setAttribute (id, (double) value (id));
        if (! xml.writeTo (fileFor (name))) return false;
        remember (name);
        return true;
    }

    // Mudou algo desde que o preset foi carregado?
    bool modified() const
    {
        const auto kept = juce::StringArray::fromTokens (apvts.state.getProperty ("presetValues").toString(), " ", {});
        for (size_t i = 0; i < params::presetIds.size(); ++i)
        {
            auto* prm = apvts.getParameter (params::presetIds[i]);
            const float ref = (int) i < kept.size() ? kept[(int) i].getFloatValue() : prm->getDefaultValue();
            if (std::abs (prm->getValue() - ref) > 1.0e-4f) return true;
        }
        return false;
    }

private:
    float value (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }
    void remember (const juce::String& name)
    {
        juce::StringArray v;
        for (const auto& id : params::presetIds) v.add (juce::String (apvts.getParameter (id)->getValue(), 6));
        apvts.state.setProperty ("presetName", name, nullptr);
        apvts.state.setProperty ("presetValues", v.joinIntoString (" "), nullptr);
    }

    juce::AudioProcessorValueTreeState& apvts;
    juce::File folder;
};

class PresetBar : public juce::Component
{
public:
    explicit PresetBar (juce::AudioProcessorValueTreeState& s) : store (s) { refresh(); }

    void paint (juce::Graphics& g) override
    {
        pill (g, getLocalBounds().toFloat());
        const auto af = font (W::regular, 16), nf = font (W::medium, 13);
        text (g, juce::String::fromUTF8 ("\xe2\x80\xb9"), left(), af, col::muted, juce::Justification::centred);
        text (g, juce::String::fromUTF8 ("\xe2\x80\xba"), right(), af, col::muted, juce::Justification::centred);
        const auto mid = getLocalBounds().toFloat().reduced (40, 0);
        const float w = juce::jmin (mid.getWidth() - 12.0f, textWidth (nf, name) + 1.0f);
        g.setFont (nf);
        g.setColour (col::text);
        g.drawText (name, mid.withSizeKeepingCentre (w, mid.getHeight()), juce::Justification::centredLeft, true);
        if (dirty)
        {
            g.setColour (col::amber);
            g.fillEllipse (mid.getCentreX() + w * 0.5f + 6.0f, mid.getCentreY() - 2.0f, 4.5f, 4.5f);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (left().contains (e.position)) step (-1);
        else if (right().contains (e.position)) step (1);
        else if (getLocalBounds().contains (e.getPosition())) showMenu();
    }

    void refresh()
    {
        const auto n = store.currentName();
        const bool d = store.modified();
        if (n == name && d == dirty) return;
        name = n;
        dirty = d;
        repaint();
    }

    void showMenu()
    {
        juce::PopupMenu m, del;
        m.setLookAndFeel (&look.get());
        const auto factory = factoryPresets();
        const auto user = store.userFiles();
        m.addSectionHeader ("FACTORY");
        for (int i = 0; i < (int) factory.size(); ++i) m.addItem (100 + i, factory[(size_t) i].name, true, factory[(size_t) i].name == name);
        m.addSeparator();
        m.addSectionHeader ("MY PRESETS");
        if (user.isEmpty()) m.addItem (1, "No saved presets yet", false);
        for (int i = 0; i < user.size(); ++i)
        {
            const auto n = user[i].getFileNameWithoutExtension();
            m.addItem (1000 + i, n, true, n == name);
            del.addItem (5000 + i, n);
        }
        m.addSeparator();
        m.addItem (2, juce::String::fromUTF8 ("Save current settings\xe2\x80\xa6"));
        m.addSubMenu ("Delete a preset", del, ! user.isEmpty());
        m.addItem (3, "Open presets folder");
        juce::Component::SafePointer<PresetBar> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()), [safe, factory, user] (int r) {
            if (safe == nullptr || r == 0) return;
            if (r >= 5000) safe->askDelete (user[r - 5000]);
            else if (r >= 1000) safe->store.load (user[r - 1000]);
            else if (r >= 100) safe->store.apply (factory[(size_t) (r - 100)]);
            else if (r == 2) safe->askName();
            else if (r == 3 && safe->store.getFolder().createDirectory()) safe->store.getFolder().startAsProcess();
            safe->refresh();
        });
    }

    PresetStore store;

private:
    // Janelinha com o visual do plugin.
    struct Dialog : juce::AlertWindow
    {
        Dialog (const juce::String& title, const juce::String& message, juce::Component* owner)
            : AlertWindow (title, message, juce::MessageBoxIconType::NoIcon, owner) { setLookAndFeel (&look.get()); }
        ~Dialog() override { setLookAndFeel (nullptr); }
        juce::SharedResourcePointer<Look> look;
    };

    juce::Rectangle<float> left() const { return { 7, 6, 32, 32 }; }
    juce::Rectangle<float> right() const { return { (float) getWidth() - 39, 6, 32, 32 }; }

    // Fábrica e depois os do usuário, na ordem do menu.
    void step (int dir)
    {
        const auto factory = factoryPresets();
        const auto user = store.userFiles();
        const int nf = (int) factory.size(), total = nf + user.size();
        int at = -1;
        for (int i = 0; i < nf; ++i) if (factory[(size_t) i].name == name) at = i;
        for (int i = 0; i < user.size(); ++i) if (user[i].getFileNameWithoutExtension() == name) at = nf + i;
        at = at < 0 ? (dir > 0 ? 0 : total - 1) : (at + dir + total) % total;
        if (at < nf) store.apply (factory[(size_t) at]); else store.load (user[at - nf]);
        refresh();
    }

    void askName()
    {
        auto* w = new Dialog ("Save preset", "Name for these settings:", this);
        w->addTextEditor ("name", name == "Default" ? juce::String() : name);
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<PresetBar> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r) {
            if (safe == nullptr || r != 1) return;
            const auto n = w->getTextEditorContents ("name").trim();
            if (n.isEmpty()) return;
            if (safe->store.fileFor (n).existsAsFile()) safe->askReplace (n);
            else safe->store.save (n);
            safe->refresh();
        }), true);
    }

    void askReplace (const juce::String& n)
    {
        ask ("Replace preset", "\"" + n + "\" already exists. Replace it?", "Replace", [n] (PresetBar& b) { b.store.save (n); });
    }
    void askDelete (const juce::File& f)
    {
        ask ("Delete preset", "Delete \"" + f.getFileNameWithoutExtension() + "\"? It goes to the Recycle Bin.", "Delete",
             [f] (PresetBar&) { f.moveToTrash(); });
    }
    void ask (const juce::String& title, const juce::String& message, const juce::String& yes, std::function<void (PresetBar&)> act)
    {
        auto* w = new Dialog (title, message, this);
        w->addButton (yes, 1);
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<PresetBar> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, act] (int r) {
            if (safe == nullptr || r != 1) return;
            act (*safe);
            safe->refresh();
        }), true);
    }

    juce::SharedResourcePointer<Look> look;
    juce::String name;
    bool dirty = false;
};
} // namespace ui
