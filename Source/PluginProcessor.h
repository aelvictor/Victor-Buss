#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

namespace VBu
{
    inline const juce::String trim     { "trim" },     threshold { "threshold" },
                              ratio    { "ratio" },    attack    { "attack" },
                              release  { "release" },  makeup    { "makeup" },
                              mix      { "mix" },      output    { "output" },
                              sidechain{ "sidechain" }, bypass   { "bypass" },
                              scOn     { "scOn" };
}

class VictorBussProcessor : public juce::AudioProcessor
{
public:
    VictorBussProcessor();
    ~VictorBussProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Victor Buss"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::StringArray getPresetNames();
    void applyPreset (int index);

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> inPeak { 0.0f }, outPeak { 0.0f }, gainRed { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void setParam (const juce::String& id, float value);

    using Filter = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
                                                  juce::dsp::IIR::Coefficients<float>>;

    double sampleRate = 44100.0;

    juce::dsp::Gain<float> trimGain, makeupGain, outGain;
    Filter scHP;
    juce::dsp::Compressor<float> comp;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VictorBussProcessor)
};
