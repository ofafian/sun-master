#pragma once
#include "PluginProcessor.h"

/** Log-frequency plot: reference (orange), project/source (cyan) and the correction curve (green). */
class SpectrumView : public juce::Component, private juce::Timer
{
public:
    explicit SpectrumView (SunMasterProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override { repaint(); }
    SunMasterProcessor& processor;
};

class SunMasterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SunMasterEditor (SunMasterProcessor&);
    ~SunMasterEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void timerCallback() override;
    void addKnob (Knob&, const juce::String& paramId, const juce::String& name);
    void chooseReference();

    SunMasterProcessor& processor;
    SpectrumView view;
    juce::TextButton loadButton { "Load reference..." }, clearRefButton { "Clear" },
                     learnButton { "Learn" }, clearSourceButton { "Reset" };
    juce::Label refLabel, srcLabel;
    juce::ComboBox phaseBox;
    juce::Label phaseLabel { {}, "Phase" };
    Knob amount, smoothing, boost, cut, low, high, gain;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> learnAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> phaseAttachment;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SunMasterEditor)
};
