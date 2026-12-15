#include "PluginProcessor.h"
#include "PluginEditor.h"

LusVerbProcessor::LusVerbProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "lusVERB", params::createLayout())
{
}

lus::Settings LusVerbProcessor::readSettings() const
{
    auto get = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load (std::memory_order_relaxed); };
    lus::Settings s;
    s.distance = get (ids::distance);
    s.type = juce::roundToInt (get (ids::type));
    s.decay = get (ids::decay);
    s.tone = get (ids::tone);
    const auto note = (size_t) juce::jlimit (0, 3, juce::roundToInt (get (ids::preNote)));
    s.preMs = get (ids::preSync) > 0.5f ? params::noteQuarters[note] * 60000.0f / bpm.load (std::memory_order_relaxed)
                                        : get (ids::preDelay);
    s.deEssDb = get (ids::deEss);
    s.ducking = get (ids::ducking);
    s.hpHz = get (ids::hpf);
    s.lpHz = get (ids::lpf);
    s.motion = get (ids::motion);
    s.width = get (ids::width);
    s.mix = get (ids::mix);
    s.outDb = get (ids::output);
    s.lowMono = get (ids::lowMono) > 0.5f;
    s.monoCheck = get (ids::monoCheck) > 0.5f;
    s.bypass = get (ids::bypass) > 0.5f;
    return s;
}

void LusVerbProcessor::prepareToPlay (double sampleRate, int)
{
    engine.set (readSettings());
    engine.prepare (sampleRate);
    wasPlaying = false;
}

bool LusVerbProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void LusVerbProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels();
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || numIn < 1) { buffer.clear(); return; }

    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            if (auto t = pos->getBpm())
                if (*t > 1.0) bpm.store ((float) *t, std::memory_order_relaxed);
        }
    engine.set (readSettings());

    // Renders sempre iguais, também com Motion: quando o transporte começa, o reverb recomeça do zero.
    // Tocando ao vivo, só se a cauda já tiver acabado, para não cortá-la.
    const bool started = playing && ! wasPlaying;
    wasPlaying = playing;
    if (resetNow.exchange (false) || (started && (isNonRealtime() || engine.silent()))) engine.reset();

    const float* l = buffer.getReadPointer (0);
    engine.process (l, numIn > 1 ? buffer.getReadPointer (1) : l, buffer.getWritePointer (0), buffer.getWritePointer (1), n);
}

juce::AudioProcessorEditor* LusVerbProcessor::createEditor()
{
    return new LusVerbEditor (*this);
}

//==============================================================================
namespace
{
juce::ValueTree findParam (const juce::ValueTree& tree, const juce::String& id) { return tree.getChildWithProperty ("id", id); }

void setParam (juce::ValueTree& tree, const juce::String& id, float v)
{
    auto p = findParam (tree, id);
    if (! p.isValid())
    {
        p = juce::ValueTree ("PARAM");
        p.setProperty ("id", id, nullptr);
        tree.appendChild (p, nullptr);
    }
    p.setProperty ("value", v, nullptr);
}

// O Mono Check é só para conferir: não é salvo.
juce::ValueTree withoutMonoCheck (juce::ValueTree tree)
{
    tree.removeChild (findParam (tree, ids::monoCheck), nullptr);
    return tree;
}
}

void LusVerbProcessor::restore (juce::ValueTree tree)
{
    // O JUCE não volta ao padrão quando um parâmetro falta no estado salvo.
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! findParam (tree, r->getParameterID()).isValid())
                setParam (tree, r->getParameterID(), r->convertFrom0to1 (r->getDefaultValue()));
    apvts.replaceState (tree);
}

void LusVerbProcessor::selectAB (bool b)
{
    if (b == abIsB) return;
    auto current = apvts.copyState();
    auto next = otherSlot.isValid() ? otherSlot.createCopy() : current.createCopy();
    for (const auto& id : { ids::bypass, ids::monoCheck }) // comuns às duas memórias
        setParam (next, id, apvts.getRawParameterValue (id)->load());
    for (const auto* size : { "uiWidth", "uiCustomWidth" })
        if (current.hasProperty (size)) next.setProperty (size, current.getProperty (size), nullptr);
    otherSlot = current;
    abIsB = b;
    restore (next);
}

void LusVerbProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root ("lusVERB_state");
    root.setProperty ("ab", abIsB ? "B" : "A", nullptr);
    root.appendChild (withoutMonoCheck (apvts.copyState()), nullptr);
    if (otherSlot.isValid())
    {
        juce::ValueTree other ("other");
        other.appendChild (withoutMonoCheck (otherSlot.createCopy()), nullptr);
        root.appendChild (other, nullptr);
    }
    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, destData);
}

void LusVerbProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr) return;
    auto root = juce::ValueTree::fromXml (*xml);
    if (! root.hasType ("lusVERB_state")) return;
    auto main = root.getChildWithName (apvts.state.getType());
    if (! main.isValid()) return;
    abIsB = root.getProperty ("ab").toString() == "B";
    auto other = root.getChildWithName ("other");
    otherSlot = other.getNumChildren() > 0 ? other.getChild (0).createCopy() : juce::ValueTree();
    restore (main.createCopy());
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new LusVerbProcessor();
}
