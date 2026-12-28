#include <cmath>
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    struct Preset
    {
        const char* name;
        float trim, threshold, ratio, attack, release, makeup, mix, output;
        bool  sidechain, scOn;
    };

    // Attack en ms, release en ms; threshold en dB; ratio como relación (1 a 10)
    const Preset kPresets[] =
    {
        { "Init",            0.0f, -12.0f, 2.0f, 10.0f, 150.0f, 2.0f, 1.00f, 0.0f, false, false },
        { "Mezcla suave",    0.0f,  -8.0f, 2.0f, 30.0f, 300.0f, 2.0f, 0.80f, 0.0f, true,  true  },
        { "Pegada de rock",  0.0f, -10.0f, 4.0f, 15.0f, 200.0f, 4.0f, 0.90f, 0.0f, true,  true  },
        { "Batería",         0.0f,  -9.0f, 4.0f,  5.0f, 120.0f, 3.0f, 1.00f, 0.0f, true,  true  },
        { "Pop brillante",   0.0f, -10.0f, 3.0f, 20.0f, 180.0f, 3.0f, 0.85f, 0.0f, true,  true  },
        { "Glue",            0.0f,  -6.0f, 2.5f, 25.0f, 250.0f, 2.5f, 0.70f, 0.0f, true,  true  }
    };

    constexpr int kNumPresets = (int) (sizeof (kPresets) / sizeof (kPresets[0]));
}

//==============================================================================
VictorBussProcessor::VictorBussProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout VictorBussProcessor::createLayout()
{
    using F = juce::AudioParameterFloat;
    using B = juce::AudioParameterBool;

    juce::AudioProcessorValueTreeState::ParameterLayout l;

    l.add (std::make_unique<F> (VBu::trim,      "Trim",       -12.0f, 12.0f, 0.0f));
    l.add (std::make_unique<F> (VBu::threshold, "Threshold",  -30.0f,  0.0f, -12.0f));
    l.add (std::make_unique<F> (VBu::ratio,     "Ratio",        1.0f, 10.0f,  2.0f));
    l.add (std::make_unique<F> (VBu::attack,    "Attack",       1.0f, 100.0f, 10.0f));
    l.add (std::make_unique<F> (VBu::release,   "Release",     50.0f, 1000.0f, 150.0f));
    l.add (std::make_unique<F> (VBu::makeup,    "Make-up",     0.0f,  12.0f,  2.0f));
    l.add (std::make_unique<F> (VBu::mix,       "Mix",          0.0f,   1.0f,  1.0f));
    l.add (std::make_unique<F> (VBu::output,    "Output",     -12.0f, 12.0f,  0.0f));

    l.add (std::make_unique<B> (VBu::sidechain, "Sidechain HP", false));
    l.add (std::make_unique<B> (VBu::scOn,      "Comp On",      true));
    l.add (std::make_unique<B> (VBu::bypass,    "Bypass",       false));

    return l;
}

bool VictorBussProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo();
}

//==============================================================================
void VictorBussProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate = sr;
    const juce::dsp::ProcessSpec stereo { sr, (juce::uint32) samplesPerBlock, 2 };

    trimGain.prepare (stereo);
    makeupGain.prepare (stereo);
    outGain.prepare (stereo);
    scHP.prepare (stereo);
    comp.prepare (stereo);
}

//==============================================================================
void VictorBussProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    auto get = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };
    const int n = buffer.getNumSamples();

    inPeak.store (buffer.getMagnitude (0, 0, n));

    if (get (VBu::bypass) > 0.5f)
    {
        outPeak.store (inPeak.load());
        return;
    }

    // --- Trim de entrada ---
    trimGain.setGainDecibels (get (VBu::trim));

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> ctx (block);
    trimGain.process (ctx);

    // --- Compresor de bus ---
    // Guardamos la señal seca para la mezcla paralela
    juce::AudioBuffer<float> dry (buffer);

    if (get (VBu::scOn) > 0.5f)
    {
        comp.setThreshold (get (VBu::threshold));
        comp.setRatio (get (VBu::ratio));
        comp.setAttack (get (VBu::attack));
        comp.setRelease (get (VBu::release));
        comp.setKnee (6.0f);

        comp.process (ctx);

        // Reducción de ganancia aproximada para el medidor
        gainRed.store (juce::Decibels::gainToDecibels (
            juce::jmax (0.0001f, buffer.getMagnitude (0, 0, n) / juce::jmax (0.0001f, dry.getMagnitude (0, 0, n)))));

        makeupGain.setGainDecibels (get (VBu::makeup));
        makeupGain.process (ctx);
    }

    // --- Mezcla paralela ---
    const float wet = get (VBu::mix);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.applyGain (ch, 0, n, 1.0f);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* out = buffer.getWritePointer (ch);
        auto* seco = dry.getReadPointer (ch);
        for (int i = 0; i < n; ++i)
            out[i] = seco[i] * (1.0f - wet) + out[i] * wet;
    }

    // --- Salida ---
    outGain.setGainDecibels (get (VBu::output));
    outGain.process (ctx);

    outPeak.store (buffer.getMagnitude (0, 0, n));
}

//==============================================================================
juce::AudioProcessorEditor* VictorBussProcessor::createEditor()
{
    return new VictorBussEditor (*this);
}

void VictorBussProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, dest);
}

void VictorBussProcessor::setStateInformation (const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, size));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::StringArray VictorBussProcessor::getPresetNames()
{
    juce::StringArray names;
    for (auto& p : kPresets) names.add (p.name);
    return names;
}

void VictorBussProcessor::setParam (const juce::String& id, float value)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void VictorBussProcessor::applyPreset (int index)
{
    if (index < 0 || index >= kNumPresets) return;
    const auto& p = kPresets[index];

    setParam (VBu::trim,      p.trim);
    setParam (VBu::threshold, p.threshold);
    setParam (VBu::ratio,     p.ratio);
    setParam (VBu::attack,    p.attack);
    setParam (VBu::release,   p.release);
    setParam (VBu::makeup,    p.makeup);
    setParam (VBu::mix,       p.mix);
    setParam (VBu::output,    p.output);

    setParam (VBu::sidechain, p.sidechain ? 1.0f : 0.0f);
    setParam (VBu::scOn,      p.scOn      ? 1.0f : 0.0f);
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VictorBussProcessor();
}
