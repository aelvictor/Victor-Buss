#include "PluginEditor.h"

namespace
{
    const juce::Colour kBg     (0xff1a1a1c);
    const juce::Colour kPanel  (0xff26262a);
    const juce::Colour kCream  (0xffe8e2d0);
    const juce::Colour kRed    (0xffc8402c);
    const juce::Colour kGreen  (0xff7ce05a);
    const juce::Colour kSlot   (0xff0b0b0d);
    const juce::Colour kBtnOff (0xff3c3c42);

    void drawMeter (juce::Graphics& g, juce::Rectangle<float> r, float level)
    {
        g.setColour (kSlot);
        g.fillRoundedRectangle (r, 3.0f);

        const float db   = juce::Decibels::gainToDecibels (level, -60.0f);
        const float norm = juce::jmap (juce::jlimit (-60.0f, 6.0f, db), -60.0f, 6.0f, 0.0f, 1.0f);

        g.setColour (norm > 0.85f ? kRed : kGreen);
        g.fillRect (r.withTop (r.getBottom() - r.getHeight() * norm));
    }
}

//==============================================================================
VictorBussLookAndFeel::VictorBussLookAndFeel() {}

void VictorBussLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h,
                                              float pos, float, float,
                                              juce::Slider::SliderStyle style, juce::Slider&)
{
    if (style != juce::Slider::LinearVertical)
        return;

    const float cx = x + w * 0.5f;

    g.setColour (kSlot);
    g.fillRoundedRectangle (cx - 3.0f, (float) y, 6.0f, (float) h, 3.0f);

    g.setColour (kCream.withAlpha (0.3f));
    for (int i = 0; i <= 8; ++i)
    {
        const float ty = y + h * (i / 8.0f);
        g.drawHorizontalLine ((int) ty, cx + 8.0f, cx + 14.0f);
    }

    const float capW = juce::jmin (36.0f, w - 4.0f), capH = 30.0f;
    g.setColour (kCream);
    g.fillRoundedRectangle (cx - capW * 0.5f, pos - capH * 0.5f, capW, capH, 5.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (cx - capW * 0.5f, pos - capH * 0.5f, capW, capH, 5.0f, 1.0f);
    g.drawHorizontalLine ((int) pos, cx - capW * 0.4f, cx + capW * 0.4f);
}

void VictorBussLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                              float pos, float startA, float endA, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const auto c = b.getCentre();
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;

    g.setColour (kSlot);
    g.fillEllipse (b);

    juce::Path value;
    value.addCentredArc (c.x, c.y, r, r, 0.0f, startA, pos, true);
    g.setColour (kGreen);
    g.strokePath (value, juce::PathStrokeType (2.5f));

    g.setColour (kCream);
    g.drawLine (c.x, c.y, c.x + std::sin (pos) * r * 0.7f, c.y - std::cos (pos) * r * 0.7f, 2.5f);
}

void VictorBussLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                                  const juce::Colour&, bool, bool)
{
    auto r = button.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (button.getToggleState() ? kGreen : kBtnOff);
    g.fillRoundedRectangle (r, 4.0f);
}

void VictorBussLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    g.setColour (button.getToggleState() ? juce::Colour (0xff102010) : kCream);
    g.setFont (getTextButtonFont (button, button.getHeight()));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds(),
                      juce::Justification::centred, 1);
}

juce::Font VictorBussLookAndFeel::getTextButtonFont (juce::TextButton&, int)
{
    return juce::Font (juce::FontOptions (10.0f, juce::Font::bold));
}

//==============================================================================
VictorBussEditor::VictorBussEditor (VictorBussProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    setSize (920, 560);

    presetBox.addItemList (juce::StringArray { "Init", "Mezcla suave", "Pegada de rock",
                                               "Batería", "Pop brillante", "Glue" }, 1);
    presetBox.setSelectedItemIndex (0, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.applyPreset (presetBox.getSelectedItemIndex()); };
    addAndMakeVisible (presetBox);

    saveBtn.onClick = [this] { saveState(); };
    loadBtn.onClick = [this] { loadState(); };
    addAndMakeVisible (saveBtn);
    addAndMakeVisible (loadBtn);

    auto setupFader = [this] (juce::Slider& s, const juce::String& id)
    {
        s.setSliderStyle (juce::Slider::LinearVertical);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (s);
        sliderAtt.push_back (std::make_unique<SliderAtt> (proc.apvts, id, s));
    };
    setupFader (trimFader,      VBu::trim);
    setupFader (thresholdFader, VBu::threshold);
    setupFader (ratioFader,     VBu::ratio);
    setupFader (attackFader,    VBu::attack);
    setupFader (releaseFader,   VBu::release);
    setupFader (makeupFader,    VBu::makeup);
    setupFader (mixFader,       VBu::mix);
    setupFader (outputFader,    VBu::output);

    auto setupButton = [this] (juce::TextButton& b, const juce::String& id)
    {
        b.setClickingTogglesState (true);
        addAndMakeVisible (b);
        buttonAtt.push_back (std::make_unique<ButtonAtt> (proc.apvts, id, b));
    };
    setupButton (bypassBtn, VBu::bypass);
    setupButton (compBtn,   VBu::scOn);
    setupButton (scBtn,     VBu::sidechain);

    startTimerHz (30);
}

VictorBussEditor::~VictorBussEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VictorBussEditor::timerCallback()
{
    inDisplay  = juce::jmax (proc.inPeak.load(),  inDisplay  * 0.88f);
    outDisplay = juce::jmax (proc.outPeak.load(), outDisplay * 0.88f);
    repaint();
}

//==============================================================================
void VictorBussEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);

    g.setColour (kPanel);
    g.fillRoundedRectangle (20.0f,  90.0f, 130.0f, 440.0f, 10.0f);
    g.fillRoundedRectangle (165.0f, 90.0f, 540.0f, 440.0f, 10.0f);
    g.fillRoundedRectangle (720.0f, 90.0f, 180.0f, 440.0f, 10.0f);

    g.setColour (kCream);
    g.setFont (juce::Font (juce::FontOptions ("Georgia", 32.0f, juce::Font::italic)));
    g.drawText ("Victor Buss", 30, 16, 400, 50, juce::Justification::centredLeft);

    drawMeter (g, { 40.0f,  180.0f, 14.0f, 240.0f }, inDisplay);
    drawMeter (g, { 745.0f, 180.0f, 30.0f, 240.0f }, outDisplay);

    g.setColour (kCream);
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.drawText ("TRIM",       20,  465, 130, 18, juce::Justification::centred);
    g.drawText ("SALIDA",     720, 465, 180, 18, juce::Justification::centred);
    g.drawText ("UMBRAL",     190, 465,  60, 18, juce::Justification::centred);
    g.drawText ("RATIO",      255, 465,  60, 18, juce::Justification::centred);
    g.drawText ("ATAQUE",     320, 465,  60, 18, juce::Justification::centred);
    g.drawText ("RELEASE",    385, 465,  60, 18, juce::Justification::centred);
    g.drawText ("MAKE-UP",    450, 465,  60, 18, juce::Justification::centred);
    g.drawText ("MIX",        515, 465,  60, 18, juce::Justification::centred);
}

void VictorBussEditor::resized()
{
    presetBox.setBounds (420, 22, 160, 28);
    saveBtn.setBounds   (600, 22, 60, 28);
    loadBtn.setBounds   (666, 22, 60, 28);

    trimFader.setBounds (70, 170, 30, 260);

    thresholdFader.setBounds (205, 170, 30, 260);
    ratioFader.setBounds     (270, 170, 30, 260);
    attackFader.setBounds    (335, 170, 30, 260);
    releaseFader.setBounds   (400, 170, 30, 260);
    makeupFader.setBounds    (465, 170, 30, 260);
    mixFader.setBounds       (530, 170, 30, 260);

    outputFader.setBounds (780, 200, 30, 240);

    bypassBtn.setBounds (740, 100, 150, 28);
    compBtn.setBounds   (195, 120, 90, 28);
    scBtn.setBounds     (300, 120, 110, 28);
}

//==============================================================================
void VictorBussEditor::saveState()
{
    chooser = std::make_unique<juce::FileChooser> ("Guardar preset",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
            .getChildFile ("Victor Buss.vapreset"), "*.vapreset");

    chooser->launchAsync (juce::FileBrowserComponent::saveMode
                          | juce::FileBrowserComponent::warnAboutOverwriting,
        [this] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File{}) return;
            auto xml = proc.apvts.copyState().createXml();
            xml->writeTo (f);
        });
}

void VictorBussEditor::loadState()
{
    chooser = std::make_unique<juce::FileChooser> ("Cargar preset",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.vapreset");

    chooser->launchAsync (juce::FileBrowserComponent::openMode
                          | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File{}) return;
            if (auto xml = juce::XmlDocument::parse (f))
                if (xml->hasTagName (proc.apvts.state.getType()))
                    proc.apvts.replaceState (juce::ValueTree::fromXml (*xml));
        });
}
