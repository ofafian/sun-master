// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "PluginProcessor.h"
#include "Theme.h"

/** Main display: live spectrum, long-term reference / project curves, the correction as a
    filled boost (mint) / cut (rose) area, predicted result, draggable range limits and a match score. */
class SpectrumView : public juce::Component, private juce::Timer
{
public:
    explicit SpectrumView (SunMasterProcessor&);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hoverX = -1; if (onHover) onHover (-1.f); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool dropHighlight = false;
    void setHover (float x) { hoverX = x; }
    std::function<void (float)> onHover; // x in this component's coordinates, -1 when the mouse leaves

private:
    void timerCallback() override;
    void updateLive (bool output);
    juce::Rectangle<float> plotArea() const;
    float xOf (double hz) const;
    double hzOf (float x) const;
    float yOf (float db) const;
    int limitAt (float x) const;
    void paintEmptyState (juce::Graphics&, juce::Rectangle<float>);
    void paintScore (juce::Graphics&, juce::Rectangle<float>, double before, double after);

    using Curve = std::array<float, sunmaster::Signature::numPoints>;
    SunMasterProcessor& processor;
    sunmaster::FFT fft { SunMasterProcessor::liveSize };
    std::vector<double> window, power;
    std::vector<float> samples;
    std::vector<sunmaster::Complex> work;
    Curve liveIn {}, liveOut {};
    float liveAlpha = 0.f, liveOffset = 0.f, rangeDb = 24.f, hoverX = -1.f;
    int dragging = 0; // 1 = low limit, 2 = high limit
};

/** Dedicated EQ view: the correction curve on its own dB scale, sharing the frequency axis and hover
    cursor with the spectrum view. It is also editable: double-click adds a manual bell band on top of
    the automatic match, drag moves it, the wheel changes its width, double-click on a band removes it. */
class EqView : public juce::Component, private juce::Timer
{
public:
    explicit EqView (SunMasterProcessor& p) : processor (p) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragNode = -1; }
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseExit (const juce::MouseEvent&) override { hoverX = -1; hoverNode = -1; if (onHover) onHover (-1.f); }
    void setHover (float x) { hoverX = x; }
    std::function<void (float)> onHover;

private:
    using Curve = std::array<float, sunmaster::Signature::numPoints>;
    void timerCallback() override { repaint(); }
    juce::Rectangle<float> plotArea() const;
    juce::Rectangle<float> clearButton() const;
    float xOf (double hz) const;
    double hzOf (float x) const;
    float rangeDb() const;
    float yOfDb (float db) const;
    float dbOfY (float y) const;
    Curve totalCurve (const std::vector<sunmaster::ManualBand>&) const;
    int nodeAt (juce::Point<float>) const;

    SunMasterProcessor& processor;
    float hoverX = -1.f;
    int hoverNode = -1, dragNode = -1;
};

/** Seven tonal-balance tiles showing what the match does to each region of the spectrum. */
class BalanceStrip : public juce::Component, private juce::Timer
{
public:
    explicit BalanceStrip (SunMasterProcessor& p) : processor (p) { startTimerHz (10); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    SunMasterProcessor& processor;
};

/** Two vertical peak meters: input and output. */
class LevelMeter : public juce::Component, private juce::Timer
{
public:
    explicit LevelMeter (SunMasterProcessor& p) : processor (p) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    SunMasterProcessor& processor;
    float inDb = -100.f, outDb = -100.f, inHold = -100.f, outHold = -100.f;
};

/** Clickable "reference track" chip; also the visual target for drag and drop. */
class ReferenceChip : public juce::Component
{
public:
    explicit ReferenceChip (SunMasterProcessor& p) : processor (p) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void()> onChoose;
    bool dropHighlight = false;
private:
    SunMasterProcessor& processor;
};

class LearnButton : public juce::ToggleButton, private juce::Timer
{
public:
    explicit LearnButton (SunMasterProcessor& p) : processor (p) { startTimerHz (20); }
    void paintButton (juce::Graphics&, bool, bool) override;
private:
    void timerCallback() override { phase += 0.2f; repaint(); }
    SunMasterProcessor& processor;
    float phase = 0.f;
};

class SunMasterEditor : public juce::AudioProcessorEditor,
                        public juce::FileDragAndDropTarget,
                        private juce::Timer
{
public:
    explicit SunMasterEditor (SunMasterProcessor&);
    ~SunMasterEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { setDrop (true); }
    void fileDragExit (const juce::StringArray&) override { setDrop (false); }
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void timerCallback() override { repaint (header); }
    void setDrop (bool);
    void addKnob (Knob&, const juce::String& id, const juce::String& name);
    void chooseReference();
    void drawGroup (juce::Graphics&, juce::Rectangle<int>, const juce::String& title);

    SunMasterProcessor& processor;
    theme::SunLookAndFeel look;
    SpectrumView view;
    EqView eq;
    BalanceStrip balance;
    LevelMeter meter;
    ReferenceChip chip;
    LearnButton learnButton;
    juce::TextButton resetButton { "Reset" };
    juce::ToggleButton matchButton { "MATCH" };
    juce::ComboBox phaseBox;
    Knob amount, smoothing, boost, cut, low, high, gain;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> learnAttachment, matchAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> phaseAttachment;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> header, groupMatch, groupLimits, groupOutput;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SunMasterEditor)
};
