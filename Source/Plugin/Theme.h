// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace theme
{
const juce::Colour bg        { 0xff0b0d12 };
const juce::Colour panel     { 0xff141821 };
const juce::Colour panelHi   { 0xff1c222e };
const juce::Colour stroke    { 0xff2a3242 };
const juce::Colour text      { 0xffe6ebf2 };
const juce::Colour textDim   { 0xff8b95a7 };
const juce::Colour reference { 0xffffb347 };   // warm amber
const juce::Colour project   { 0xff4fd6ee };   // cyan
const juce::Colour boost     { 0xff5eead4 };   // mint
const juce::Colour cut       { 0xfffb7185 };   // rose
const juce::Colour sun       { 0xffffc857 };

/** Custom look: glowing rotary knobs, pill switches, flat dark buttons / combo box. */
class SunLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SunLookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId, text);
        setColour (juce::ComboBox::backgroundColourId, panelHi);
        setColour (juce::ComboBox::outlineColourId, stroke);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, panelHi);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (10.0f);
        const float d = juce::jmin (b.getWidth(), b.getHeight()), r = d * 0.5f, thick = juce::jmax (3.0f, d * 0.085f);
        const auto c = b.getCentre();
        const float arcR = r - thick * 0.5f;
        const float angle = a0 + pos * (a1 - a0);
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float from = bipolar ? a0 + (a1 - a0) * (float) s.valueToProportionOfLength (0.0) : a0;

        juce::Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, a1, true);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const auto accent = s.isEnabled() ? sun : textDim;
        if (std::abs (angle - from) > 0.001f)
        {
            juce::Path val;
            val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
            g.setColour (accent.withAlpha (0.18f));
            g.strokePath (val, juce::PathStrokeType (thick * 2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setGradientFill (juce::ColourGradient (accent, c.x - r, c.y + r, boost, c.x + r, c.y - r, false));
            g.strokePath (val, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const float bodyR = r - thick - 3.0f;
        g.setGradientFill (juce::ColourGradient (panelHi.brighter (0.15f), c.x, c.y - bodyR, panel.darker (0.3f), c.x, c.y + bodyR, false));
        g.fillEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2, bodyR * 2);
        g.setColour (stroke);
        g.drawEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2, bodyR * 2, 1.0f);

        const float ps = std::sin (angle), pc = -std::cos (angle);
        g.setColour (text);
        g.drawLine (c.x + ps * bodyR * 0.35f, c.y + pc * bodyR * 0.35f, c.x + ps * bodyR * 0.88f, c.y + pc * bodyR * 0.88f, 2.4f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hover, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        auto fill = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : panelHi;
        if (hover) fill = fill.brighter (0.12f);
        if (down) fill = fill.darker (0.15f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (b.getToggleState() ? fill.brighter (0.3f) : stroke);
        g.drawRoundedRectangle (r, 7.0f, 1.0f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (13.0f, juce::Font::bold)); }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hover, bool) override
    {
        auto r = b.getLocalBounds().toFloat();
        auto pill = r.removeFromLeft (38.0f).withSizeKeepingCentre (38.0f, 20.0f);
        const bool on = b.getToggleState();
        g.setColour (on ? boost.withAlpha (hover ? 0.9f : 0.75f) : stroke);
        g.fillRoundedRectangle (pill, 10.0f);
        const float kx = on ? pill.getRight() - 10.0f - 2.0f : pill.getX() + 12.0f;
        g.setColour (on ? juce::Colour (0xff04201c) : textDim);
        g.fillEllipse (kx - 8.0f, pill.getCentreY() - 8.0f, 16.0f, 16.0f);
        g.setColour (text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (8.0f), juce::Justification::centredLeft);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (stroke);
        g.drawRoundedRectangle (r, 7.0f, 1.0f);
        juce::Path arrow;
        const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
        arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
        g.setColour (textDim);
        g.fillPath (arrow);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (juce::FontOptions (13.0f)); }
};
} // namespace theme
