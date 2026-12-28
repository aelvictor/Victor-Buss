#pragma once

#include "PluginProcessor.h"

class VictorBussLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VictorBussLookAndFeel();

    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float sliderPos,
                           float minPos, float maxPos, juce::Slider::SliderStyle,
                           juce::Slider&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float sliderPos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
};

class VictorBussEditor : public juce::AudioProcessorEditor,
                         private juce::Timer
{
public:
    explicit VictorBussEditor (VictorBussProcessor&);
    ~VictorBussEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void saveState();
    void loadState();

    VictorBussProcessor& proc;
    VictorBussLookAndFeel laf;

    juce::ComboBox presetBox;
    juce::TextButton saveBtn { "Guardar" }, loadBtn { "Cargar" };

    juce::Slider trimFader, thresholdFader, ratioFader, attackFader, releaseFader,
                 makeupFader, mixFader, outputFader;

    juce::TextButton bypassBtn { "BYPASS" }, compBtn { "COMP" }, scBtn { "SIDECHAIN" };

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::vector<std::unique_ptr<SliderAtt>> sliderAtt;
    std::vector<std::unique_ptr<ButtonAtt>> buttonAtt;

    std::unique_ptr<juce::FileChooser> chooser;

    float inDisplay = 0.0f, outDisplay = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VictorBussEditor)
};
