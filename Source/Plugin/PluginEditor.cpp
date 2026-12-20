#include "PluginEditor.h"

using namespace sunmaster;

namespace
{
const juce::Colour bg { 0xff14171c }, panel { 0xff1d2128 }, refColour { 0xffff9f43 }, srcColour { 0xff4dd0e1 },
                   corrColour { 0xffa5e86a }, textColour { 0xffd7dde5 };
constexpr float plotRangeDb = 24.0f;

float meanOf (const Signature& s)
{
    double m = 0;
    for (auto v : s.dB) m += v;
    return (float) (m / s.dB.size());
}
} // namespace

//==============================================================================
SpectrumView::SpectrumView (SunMasterProcessor& p) : processor (p) { startTimerHz (15); }

void SpectrumView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (r, 6.0f);
    r.reduce (36.0f, 14.0f);

    auto xOf = [&] (double hz) { return r.getX() + r.getWidth() * (float) (std::log2 (hz / Signature::minHz) / std::log2 ((double) Signature::maxHz / Signature::minHz)); };
    auto yOf = [&] (float db) { return r.getCentreY() - juce::jlimit (-plotRangeDb * 1.2f, plotRangeDb * 1.2f, db) * r.getHeight() * 0.5f / plotRangeDb; };

    g.setFont (11.0f);
    for (float f : { 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f })
    {
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawVerticalLine ((int) xOf (f), r.getY(), r.getBottom());
        g.setColour (textColour.withAlpha (0.5f));
        g.drawText (f >= 1000 ? juce::String (f / 1000) + "k" : juce::String ((int) f), (int) xOf (f) - 20, (int) r.getBottom() + 1, 40, 12, juce::Justification::centred);
    }
    for (int db = -plotRangeDb; db <= plotRangeDb; db += 12)
    {
        g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.18f : 0.07f));
        g.drawHorizontalLine ((int) yOf ((float) db), r.getX(), r.getRight());
        g.setColour (textColour.withAlpha (0.5f));
        g.drawText (juce::String (db), 2, (int) yOf ((float) db) - 6, 30, 12, juce::Justification::right);
    }

    auto path = [&] (const std::array<float, Signature::numPoints>& v, float offset)
    {
        juce::Path p;
        for (int i = 0; i < Signature::numPoints; ++i)
        {
            const float x = xOf (Signature::freqAt (i)), y = yOf (v[(size_t) i] - offset);
            i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        return p;
    };

    const auto ref = processor.getReference(), src = processor.getSource();
    if (ref.valid) { g.setColour (refColour); g.strokePath (path (ref.dB, meanOf (ref)), juce::PathStrokeType (1.6f)); }
    if (src.valid) { g.setColour (srcColour); g.strokePath (path (src.dB, meanOf (src)), juce::PathStrokeType (1.6f)); }
    if (ref.valid && src.valid)
    {
        g.setColour (corrColour);
        g.strokePath (path (processor.getCorrection(), 0.0f), juce::PathStrokeType (2.4f));
    }

    g.setFont (12.0f);
    int x = (int) r.getX() + 8;
    for (auto [colour, name] : { std::pair { refColour, "Reference" }, std::pair { srcColour, "Your project" }, std::pair { corrColour, "Correction (applied EQ)" } })
    {
        g.setColour (colour);
        g.fillRect (x, (int) r.getY() + 6, 12, 3);
        g.setColour (textColour);
        const int w = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), name) + 6;
        g.drawText (name, x + 16, (int) r.getY(), w, 14, juce::Justification::left);
        x += 16 + w + 12;
    }
}

//==============================================================================
SunMasterEditor::SunMasterEditor (SunMasterProcessor& p) : AudioProcessorEditor (&p), processor (p), view (p)
{
    setSize (820, 520);
    addAndMakeVisible (view);

    for (auto* b : { &loadButton, &clearRefButton, &clearSourceButton }) addAndMakeVisible (b);
    learnButton.setClickingTogglesState (true);
    learnButton.setColour (juce::TextButton::buttonOnColourId, srcColour.darker (0.3f));
    addAndMakeVisible (learnButton);
    learnButton.setTooltip ("Play the loudest, most representative part of your project through the plugin");

    loadButton.onClick = [this] { chooseReference(); };
    clearRefButton.onClick = [this] { processor.clearReference(); };
    clearSourceButton.onClick = [this] { processor.clearSource(); };
    learnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, "learn", learnButton);

    for (auto* l : { &refLabel, &srcLabel })
    {
        l->setFont (juce::FontOptions (13.0f));
        l->setColour (juce::Label::textColourId, textColour);
        addAndMakeVisible (l);
    }

    phaseBox.addItemList ({ "Linear (latency)", "Minimum (zero latency)" }, 1);
    addAndMakeVisible (phaseBox);
    phaseLabel.setColour (juce::Label::textColourId, textColour);
    phaseLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (phaseLabel);
    phaseAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, "phase", phaseBox);

    addKnob (amount, "amount", "Amount");
    addKnob (smoothing, "smoothing", "Smoothing");
    addKnob (boost, "maxBoost", "Max boost");
    addKnob (cut, "maxCut", "Max cut");
    addKnob (low, "lowLimit", "Low limit");
    addKnob (high, "highLimit", "High limit");
    addKnob (gain, "outGain", "Output");

    startTimerHz (4);
    timerCallback();
}

void SunMasterEditor::addKnob (Knob& k, const juce::String& id, const juce::String& name)
{
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, corrColour);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, textColour);
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, id, k.slider);
}

void SunMasterEditor::chooseReference()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a reference track", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a;*.aac");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult().existsAsFile()) processor.loadReferenceFile (fc.getResult());
                          });
}

void SunMasterEditor::timerCallback()
{
    juce::String text = "Reference: ";
    switch (processor.getReferenceStatus())
    {
        case SunMasterProcessor::RefStatus::none:    text << "none loaded"; break;
        case SunMasterProcessor::RefStatus::loading: text << "analysing..."; break;
        default:                                     text << processor.getReferenceName(); break;
    }
    refLabel.setText (text, juce::dontSendNotification);

    const auto secs = processor.getAnalysedSeconds();
    srcLabel.setText (processor.getSource().valid || secs > 0
                          ? "Project: " + juce::String (secs, 1) + " s analysed" + (learnButton.getToggleState() ? " (learning...)" : "")
                          : "Project: press Learn and play your mix",
                      juce::dontSendNotification);
}

void SunMasterEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (textColour);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("SunMaster Match", 16, 8, 300, 28, juce::Justification::left);
}

void SunMasterEditor::resized()
{
    auto r = getLocalBounds().reduced (14);
    r.removeFromTop (28);

    auto top = r.removeFromTop (30);
    loadButton.setBounds (top.removeFromLeft (140));
    top.removeFromLeft (6);
    clearRefButton.setBounds (top.removeFromLeft (60));
    top.removeFromLeft (14);
    refLabel.setBounds (top.removeFromLeft (300));
    top.removeFromLeft (10);
    learnButton.setBounds (top.removeFromLeft (80));
    top.removeFromLeft (6);
    clearSourceButton.setBounds (top.removeFromLeft (60));

    srcLabel.setBounds (r.removeFromTop (22));
    r.removeFromTop (4);

    auto bottom = r.removeFromBottom (130);
    view.setBounds (r);

    bottom.removeFromTop (6);
    auto phaseRow = bottom.removeFromBottom (26);
    phaseLabel.setBounds (phaseRow.removeFromLeft (60));
    phaseRow.removeFromLeft (6);
    phaseBox.setBounds (phaseRow.removeFromLeft (200));

    const int w = bottom.getWidth() / 7;
    for (auto* k : { &amount, &smoothing, &boost, &cut, &low, &high, &gain })
    {
        auto c = bottom.removeFromLeft (w);
        k->label.setBounds (c.removeFromTop (16));
        k->slider.setBounds (c);
    }
}
