// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginEditor.h"

using namespace sunmaster;
using juce::Colour;
using juce::Justification;
using juce::Rectangle;
using juce::String;

namespace
{
using Curve = std::array<float, Signature::numPoints>;

juce::Font font (float h, int style = juce::Font::plain) { return juce::Font (juce::FontOptions (h, style)); }

float meanOf (const Curve& c)
{
    double m = 0;
    for (auto v : c) m += v;
    return (float) (m / (double) c.size());
}

/** Analyser slope compensation: +4.5 dB/octave around 1 kHz, so typical music looks roughly flat. */
float tiltDb (double hz) { return (float) (4.5 * std::log2 (juce::jmax (1.0, hz) / 1000.0)); }

Curve tilted (const Curve& c, float offset)
{
    Curve o = c;
    for (int i = 0; i < Signature::numPoints; ++i) o[(size_t) i] = c[(size_t) i] - offset + tiltDb (Signature::freqAt (i));
    return o;
}

String fmtFreq (double hz)
{
    return hz >= 1000.0 ? juce::String (hz / 1000.0, hz >= 10000.0 ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz";
}

String fmtDb (float db) { return (db >= 0 ? "+" : "") + juce::String (db, 1); }

/** 100 % = identical shape, ~37 % at 4 dB average error. Level is ignored. */
void matchScores (const Signature& ref, const Signature& src, const Curve& corr, double lo, double hi, double& before, double& after)
{
    std::vector<double> b, a;
    for (int i = 0; i < Signature::numPoints; ++i)
        if (const double f = Signature::freqAt (i); f >= lo && f <= hi)
        {
            const double d = ref.dB[(size_t) i] - src.dB[(size_t) i];
            b.push_back (d);
            a.push_back (d - corr[(size_t) i]);
        }
    auto score = [] (const std::vector<double>& v)
    {
        if (v.empty()) return 0.0;
        double m = 0, e = 0;
        for (auto x : v) m += x;
        m /= (double) v.size();
        for (auto x : v) e += std::abs (x - m);
        return 100.0 * std::exp (-(e / (double) v.size()) / 4.0);
    };
    before = score (b);
    after = score (a);
}
} // namespace

//==============================================================================
// SpectrumView
//==============================================================================
SpectrumView::SpectrumView (SunMasterProcessor& p)
    : processor (p), window ((size_t) SunMasterProcessor::liveSize), power ((size_t) SunMasterProcessor::liveSize / 2 + 1),
      samples ((size_t) SunMasterProcessor::liveSize), work ((size_t) SunMasterProcessor::liveSize)
{
    const double pi = std::acos (-1.0);
    for (int i = 0; i < SunMasterProcessor::liveSize; ++i) window[(size_t) i] = 0.5 - 0.5 * std::cos (2 * pi * i / SunMasterProcessor::liveSize);
    startTimerHz (30);
}

Rectangle<float> SpectrumView::plotArea() const
{
    return getLocalBounds().toFloat().withTrimmedLeft (40).withTrimmedRight (14).withTrimmedTop (14).withTrimmedBottom (24);
}

float SpectrumView::xOf (double hz) const
{
    const auto r = plotArea();
    return r.getX() + r.getWidth() * (float) (std::log2 (juce::jmax (1.0, hz) / Signature::minHz) / std::log2 ((double) Signature::maxHz / Signature::minHz));
}

double SpectrumView::hzOf (float x) const
{
    const auto r = plotArea();
    return Signature::minHz * std::pow ((double) Signature::maxHz / Signature::minHz, juce::jlimit (0.0, 1.0, (double) ((x - r.getX()) / r.getWidth())));
}

float SpectrumView::yOf (float db) const
{
    const auto r = plotArea();
    return r.getCentreY() - juce::jlimit (-rangeDb * 1.3f, rangeDb * 1.3f, db) * r.getHeight() * 0.5f / rangeDb;
}

void SpectrumView::updateLive (bool output)
{
    processor.copyLive (output, samples.data());
    const int n = SunMasterProcessor::liveSize;
    for (int i = 0; i < n; ++i) work[(size_t) i] = samples[(size_t) i] * window[(size_t) i];
    fft.forward (work.data());
    for (int k = 0; k <= n / 2; ++k) power[(size_t) k] = std::norm (work[(size_t) k]) / n;
    const double sr = processor.getSampleRate() > 0 ? processor.getSampleRate() : 44100.0;
    const auto sig = powerToSignature (power, sr, n, 1.0f / 6.0f);
    auto& dst = output ? liveOut : liveIn;
    const bool fresh = liveAlpha < 0.05f;
    for (int i = 0; i < Signature::numPoints; ++i)
    {
        const float t = sig.dB[(size_t) i], old = dst[(size_t) i];
        dst[(size_t) i] = fresh ? t : old + (t - old) * (t > old ? 0.5f : 0.14f);
    }
}

void SpectrumView::timerCallback()
{
    processor.copyLive (false, samples.data());
    double ms = 0;
    for (auto v : samples) ms += (double) v * v;
    const bool active = ms / (double) samples.size() > 1.0e-8;
    if (active)
    {
        updateLive (false);
        updateLive (true);
    }
    liveAlpha += ((active ? 1.f : 0.f) - liveAlpha) * (active ? 0.3f : 0.07f);
    repaint();
}

int SpectrumView::limitAt (float x) const
{
    const float lo = xOf (*processor.apvts.getRawParameterValue ("lowLimit")), hi = xOf (*processor.apvts.getRawParameterValue ("highLimit"));
    if (std::abs (x - lo) < 8.0f) return 1;
    if (std::abs (x - hi) < 8.0f) return 2;
    return 0;
}

void SpectrumView::mouseMove (const juce::MouseEvent& e)
{
    hoverX = e.position.x;
    if (onHover) onHover (hoverX);
    setMouseCursor (limitAt (e.position.x) != 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::CrosshairCursor);
}

void SpectrumView::mouseDown (const juce::MouseEvent& e)
{
    dragging = limitAt (e.position.x);
    if (dragging != 0)
        if (auto* p = processor.apvts.getParameter (dragging == 1 ? "lowLimit" : "highLimit")) p->beginChangeGesture();
}

void SpectrumView::mouseDrag (const juce::MouseEvent& e)
{
    hoverX = e.position.x;
    if (onHover) onHover (hoverX);
    if (dragging == 0) return;
    if (auto* p = processor.apvts.getParameter (dragging == 1 ? "lowLimit" : "highLimit"))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) hzOf (e.position.x)));
}

void SpectrumView::mouseUp (const juce::MouseEvent&)
{
    if (dragging != 0)
        if (auto* p = processor.apvts.getParameter (dragging == 1 ? "lowLimit" : "highLimit")) p->endChangeGesture();
    dragging = 0;
}

void SpectrumView::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    rangeDb = w.deltaY > 0 ? juce::jmax (12.f, rangeDb - 12.f) : juce::jmin (36.f, rangeDb + 12.f);
}

void SpectrumView::paintScore (juce::Graphics& g, Rectangle<float> area, double before, double after)
{
    g.setColour (theme::bg.withAlpha (0.72f));
    g.fillRoundedRectangle (area.expanded (6.0f, 4.0f), 12.0f);
    const auto c = area.getCentre().translated (0, -6.0f);
    const float r = juce::jmin (area.getWidth(), area.getHeight() - 14.0f) * 0.5f - 4.0f, th = 7.0f;
    const float a0 = juce::MathConstants<float>::pi * 1.2f, a1 = juce::MathConstants<float>::pi * 2.8f;
    juce::Path track, val;
    track.addCentredArc (c.x, c.y, r, r, 0, a0, a1, true);
    val.addCentredArc (c.x, c.y, r, r, 0, a0, a0 + (a1 - a0) * (float) after / 100.0f, true);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const Colour col = after > 75 ? theme::boost : after > 45 ? theme::sun : theme::cut;
    g.setColour (col.withAlpha (0.25f));
    g.strokePath (val, juce::PathStrokeType (th * 2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col);
    g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (theme::text);
    g.setFont (font (r * 0.8f, juce::Font::bold));
    g.drawText (juce::String (juce::roundToInt (after)), area.withY (c.y - r * 0.55f).withHeight (r * 1.0f), Justification::centred);
    g.setColour (theme::textDim);
    g.setFont (font (11.0f, juce::Font::bold));
    g.drawText ("MATCH %", area.withY (c.y + r * 0.35f).withHeight (14.0f), Justification::centred);
    g.setFont (font (11.0f));
    g.drawText ("was " + juce::String (juce::roundToInt (before)) + "%", area.withY (area.getBottom() - 12.0f).withHeight (14.0f), Justification::centred);
}

void SpectrumView::paintEmptyState (juce::Graphics& g, Rectangle<float> r)
{
    auto box = r.withSizeKeepingCentre (juce::jmin (440.0f, r.getWidth() - 40.0f), 150.0f);
    g.setColour (theme::bg.withAlpha (0.55f));
    g.fillRoundedRectangle (box, 14.0f);
    juce::Path p;
    p.addRoundedRectangle (box, 14.0f);
    juce::Path dashed;
    const float dashes[] { 7.0f, 6.0f };
    juce::PathStrokeType (1.5f).createDashedStroke (dashed, p, dashes, 2);
    g.setColour (theme::reference.withAlpha (0.7f));
    g.fillPath (dashed);

    // note icon
    const auto ic = box.getCentre().translated (0, -34);
    g.setColour (theme::reference);
    g.fillEllipse (ic.x - 14, ic.y + 2, 14, 11);
    g.fillRect (ic.x - 2.5f, ic.y - 20, 2.5f, 27.0f);
    juce::Path flag;
    flag.startNewSubPath (ic.x, ic.y - 20);
    flag.quadraticTo (ic.x + 14, ic.y - 14, ic.x + 11, ic.y - 3);
    g.strokePath (flag, juce::PathStrokeType (2.5f));

    g.setColour (theme::text);
    g.setFont (font (18.0f, juce::Font::bold));
    g.drawText ("Drop a reference track here", box.withTrimmedTop (74).withHeight (26), Justification::centred);
    g.setColour (theme::textDim);
    g.setFont (font (12.5f));
    g.drawText ("or click the REFERENCE box  -  MP3, WAV, FLAC, OGG, AIFF", box.withTrimmedTop (102).withHeight (20), Justification::centred);
}

void SpectrumView::paint (juce::Graphics& g)
{
    const auto full = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (theme::panelHi.darker (0.15f), 0, 0, theme::panel.darker (0.4f), 0, full.getBottom(), false));
    g.fillRoundedRectangle (full, 12.0f);

    const auto r = plotArea();
    const double lowHz = *processor.apvts.getRawParameterValue ("lowLimit"), highHz = *processor.apvts.getRawParameterValue ("highLimit");
    const auto ref = processor.getReference(), src = processor.getSource();
    const bool both = ref.valid && src.valid;
    const Curve corr = processor.getCorrection();

    // ---- grid
    g.setFont (font (10.5f));
    for (float f : { 30.f, 50.f, 100.f, 200.f, 300.f, 500.f, 1000.f, 2000.f, 3000.f, 5000.f, 10000.f, 20000.f })
    {
        const bool major = f == 100.f || f == 1000.f || f == 10000.f;
        g.setColour (juce::Colours::white.withAlpha (major ? 0.11f : 0.05f));
        g.drawVerticalLine ((int) xOf (f), r.getY(), r.getBottom());
        if (major || f == 50.f || f == 500.f || f == 5000.f || f == 20000.f)
        {
            g.setColour (theme::textDim);
            g.drawText (f >= 1000 ? juce::String (juce::roundToInt (f / 1000)) + "k" : juce::String ((int) f), (int) xOf (f) - 20, (int) r.getBottom() + 4, 40, 14, Justification::centred);
        }
    }
    for (float db = -rangeDb; db <= rangeDb + 0.1f; db += rangeDb / 2)
    {
        g.setColour (juce::Colours::white.withAlpha (db == 0.f ? 0.22f : 0.06f));
        g.drawHorizontalLine ((int) yOf (db), r.getX(), r.getRight());
        g.setColour (theme::textDim);
        g.drawText ((db > 0 ? "+" : "") + juce::String (juce::roundToInt (db)), 4, (int) yOf (db) - 7, 32, 14, Justification::right);
    }

    // ---- out-of-range shading and draggable limits
    {
        const float xl = xOf (lowHz), xh = xOf (highHz);
        g.setColour (juce::Colours::black.withAlpha (0.38f));
        g.fillRect (r.withRight (xl));
        g.fillRect (r.withLeft (xh));
        const float dashes[] { 4.0f, 4.0f };
        for (int k = 0; k < 2; ++k)
        {
            const float x = k == 0 ? xl : xh;
            g.setColour (theme::sun.withAlpha (0.7f));
            g.drawDashedLine ({ x, r.getY() + 16.0f, x, r.getBottom() }, dashes, 2, 1.0f);
            auto tag = Rectangle<float> (0, 0, 62.0f, 17.0f).withCentre ({ x, r.getY() + 8.0f });
            tag.setX (juce::jlimit (r.getX(), r.getRight() - tag.getWidth(), tag.getX()));
            g.fillRoundedRectangle (tag, 5.0f);
            g.setColour (Colour (0xff1a1305));
            g.setFont (font (10.5f, juce::Font::bold));
            g.drawText (fmtFreq (k == 0 ? lowHz : highHz), tag, Justification::centred);
        }
    }

    g.saveState();
    g.reduceClipRegion (r.expanded (2.0f).toNearestInt());

    auto curvePath = [&] (const Curve& v, float offset)
    {
        juce::Path p;
        for (int i = 0; i < Signature::numPoints; ++i)
        {
            const float x = xOf (Signature::freqAt (i)), y = yOf (v[(size_t) i] - offset);
            i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        return p;
    };
    auto glowLine = [&] (const juce::Path& p, Colour c, float w)
    {
        g.setColour (c.withAlpha (0.16f));
        g.strokePath (p, juce::PathStrokeType (w * 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };

    // ---- live spectrum (what is playing right now)
    if (liveAlpha > 0.02f)
    {
        const float off = meanOf (liveIn);
        auto line = curvePath (tilted (liveIn, off), 0.f);
        auto fill = line;
        fill.lineTo (r.getRight(), r.getBottom());
        fill.lineTo (r.getX(), r.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (theme::project.withAlpha (0.30f * liveAlpha), 0, r.getY(), theme::project.withAlpha (0.0f), 0, r.getBottom(), false));
        g.fillPath (fill);
        g.setColour (theme::project.withAlpha (0.55f * liveAlpha));
        g.strokePath (line, juce::PathStrokeType (1.2f));
        g.setColour (juce::Colours::white.withAlpha (0.5f * liveAlpha));
        g.strokePath (curvePath (tilted (liveOut, off), 0.f), juce::PathStrokeType (1.0f));
    }

    Curve refN {}, srcN {};
    if (ref.valid) refN = tilted (ref.dB, meanOf (ref.dB));
    if (src.valid) srcN = tilted (src.dB, meanOf (src.dB));

    // ---- long-term curves
    if (src.valid) glowLine (curvePath (srcN, 0.f), theme::project, 2.0f);
    if (ref.valid) glowLine (curvePath (refN, 0.f), theme::reference, 2.0f);

    if (both)
    {
        Curve pred {};
        for (int i = 0; i < Signature::numPoints; ++i) pred[(size_t) i] = srcN[(size_t) i] + corr[(size_t) i];
        juce::Path dashed;
        const float dashes[] { 5.0f, 4.0f };
        juce::PathStrokeType (1.4f).createDashedStroke (dashed, curvePath (pred, 0.f), dashes, 2);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillPath (dashed);
    }
    g.restoreState();

    // ---- legend
    {
        float x = r.getX() + 8.0f;
        const float y = r.getY() + 26.0f;
        auto item = [&] (Colour c, const String& name, bool dashed)
        {
            g.setColour (c);
            if (dashed) { g.drawDashedLine ({ x, y + 6, x + 16, y + 6 }, std::array<float, 2> { 4.f, 3.f }.data(), 2, 1.6f); }
            else g.fillRoundedRectangle (x, y + 4.5f, 16.0f, 3.0f, 1.5f);
            g.setColour (theme::text);
            g.setFont (font (11.5f));
            const int w = juce::GlyphArrangement::getStringWidthInt (font (11.5f), name) + 4;
            g.drawText (name, (int) x + 22, (int) y - 1, w, 14, Justification::left);
            x += 22.0f + (float) w + 14.0f;
        };
        item (theme::project.withAlpha (0.7f), "Live input", false);
        item (theme::project, "Your project", false);
        item (theme::reference, "Reference", false);
        item (juce::Colours::white, "Result after EQ", true);
    }

    // ---- hover read-out
    if (hoverX >= r.getX() && hoverX <= r.getRight() && both)
    {
        const double hz = hzOf (hoverX);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawVerticalLine ((int) hoverX, r.getY(), r.getBottom());
        const float rv = (float) Signature::interpolate (refN, hz) - tiltDb (hz), sv = (float) Signature::interpolate (srcN, hz) - tiltDb (hz), cv = (float) Signature::interpolate (corr, hz);
        auto box = Rectangle<float> (0, 0, 132.0f, 84.0f).withPosition (hoverX + 12.0f, r.getY() + 46.0f);
        if (box.getRight() > r.getRight()) box.setX (hoverX - 12.0f - box.getWidth());
        g.setColour (theme::bg.withAlpha (0.92f));
        g.fillRoundedRectangle (box, 8.0f);
        g.setColour (theme::stroke);
        g.drawRoundedRectangle (box, 8.0f, 1.0f);
        g.setFont (font (12.0f, juce::Font::bold));
        g.setColour (theme::text);
        g.drawText (fmtFreq (hz), box.withTrimmedLeft (10).withHeight (22), Justification::centredLeft);
        int row = 0;
        for (auto [c, n, v] : { std::tuple { theme::reference, "Reference", rv }, std::tuple { theme::project, "Project", sv }, std::tuple { cv >= 0 ? theme::boost : theme::cut, "EQ", cv } })
        {
            const auto line = box.withTrimmedLeft (10).withTrimmedRight (10).withTop (box.getY() + 24.0f + 19.0f * (float) row).withHeight (18);
            g.setColour (c);
            g.fillEllipse (line.getX(), line.getCentreY() - 3.5f, 7, 7);
            g.setColour (theme::textDim);
            g.setFont (font (12.0f));
            g.drawText (n, line.withTrimmedLeft (14), Justification::centredLeft);
            g.setColour (theme::text);
            g.drawText (fmtDb (v) + " dB", line, Justification::centredRight);
            ++row;
        }
    }

    // ---- score + empty states
    if (both)
    {
        double before = 0, after = 0;
        matchScores (ref, src, corr, lowHz, highHz, before, after);
        if (const float sh = juce::jmin (108.0f, r.getHeight() - 40.0f); sh > 60.0f)
            paintScore (g, Rectangle<float> (sh * 0.85f, sh).withRightX (r.getRight() - 14.0f).withY (r.getY() + 32.0f), before, after);
    }
    if (! ref.valid)
        paintEmptyState (g, r);
    else if (! src.valid && liveAlpha < 0.05f)
    {
        auto banner = Rectangle<float> (juce::jmin (420.0f, r.getWidth() - 40.0f), 34.0f).withCentre ({ r.getCentreX(), r.getCentreY() });
        g.setColour (theme::bg.withAlpha (0.7f));
        g.fillRoundedRectangle (banner, 17.0f);
        g.setColour (theme::project);
        g.setFont (font (13.0f, juce::Font::bold));
        g.drawText ("Press LEARN and play your mix", banner, Justification::centred);
    }
    else if (! src.valid)
    {
        g.setColour (theme::project);
        g.setFont (font (12.0f, juce::Font::bold));
        g.drawText ("Press LEARN to capture your mix's spectrum", r.withTrimmedBottom (r.getHeight() - 30.0f).withTrimmedTop (4.0f), Justification::centred);
    }

    if (dropHighlight)
    {
        g.setColour (theme::reference.withAlpha (0.14f));
        g.fillRoundedRectangle (full, 12.0f);
        g.setColour (theme::reference);
        g.drawRoundedRectangle (full.reduced (2.0f), 12.0f, 2.5f);
        g.setFont (font (22.0f, juce::Font::bold));
        g.drawText ("Drop to use as reference", full, Justification::centred);
    }
    g.setColour (theme::stroke);
    g.drawRoundedRectangle (full.reduced (0.5f), 12.0f, 1.0f);
}

//==============================================================================
// EqView
//==============================================================================
Rectangle<float> EqView::plotArea() const
{
    return getLocalBounds().toFloat().withTrimmedLeft (40).withTrimmedRight (14).withTrimmedTop (30).withTrimmedBottom (22);
}

Rectangle<float> EqView::clearButton() const
{
    return Rectangle<float> (92.0f, 20.0f).withRightX ((float) getWidth() - 16.0f).withY (6.0f);
}

float EqView::xOf (double hz) const
{
    const auto r = plotArea();
    return r.getX() + r.getWidth() * (float) (std::log2 (juce::jmax (1.0, hz) / Signature::minHz) / std::log2 ((double) Signature::maxHz / Signature::minHz));
}

double EqView::hzOf (float x) const
{
    const auto r = plotArea();
    return Signature::minHz * std::pow ((double) Signature::maxHz / Signature::minHz, juce::jlimit (0.0, 1.0, (double) ((x - r.getX()) / r.getWidth())));
}

float EqView::rangeDb() const
{
    // follows the limits (not the data) so the picture does not jump while learning; never below the +-12 dB a band can reach
    auto& ap = processor.apvts;
    const float lim = juce::jmax (ap.getRawParameterValue ("maxBoost")->load(), ap.getRawParameterValue ("maxCut")->load());
    return juce::jlimit (maxManualGainDb, 18.0f, std::ceil (lim / 3.0f) * 3.0f);
}

float EqView::yOfDb (float db) const
{
    const auto r = plotArea();
    const float range = rangeDb();
    return r.getCentreY() - juce::jlimit (-range * 1.15f, range * 1.15f, db) * r.getHeight() * 0.5f / range;
}

float EqView::dbOfY (float y) const
{
    const auto r = plotArea();
    return (r.getCentreY() - y) * 2.0f * rangeDb() / r.getHeight();
}

EqView::Curve EqView::totalCurve (const std::vector<ManualBand>& bands) const
{
    Curve c = processor.getAutoCorrection();
    const auto m = manualCurveDb (bands);
    for (size_t i = 0; i < c.size(); ++i) c[i] = juce::jlimit (-30.0f, 30.0f, c[i] + m[i]);
    return c;
}

int EqView::nodeAt (juce::Point<float> p) const
{
    const auto bands = processor.getManualBands();
    if (bands.empty()) return -1;
    const auto total = totalCurve (bands);
    int best = -1;
    float bestD = 12.0f;
    for (int i = 0; i < (int) bands.size(); ++i)
    {
        const float x = xOf (bands[(size_t) i].freqHz), y = yOfDb ((float) Signature::interpolate (total, bands[(size_t) i].freqHz));
        if (const float d = p.getDistanceFrom ({ x, y }); d < bestD) { bestD = d; best = i; }
    }
    return best;
}

void EqView::mouseMove (const juce::MouseEvent& e)
{
    hoverX = e.position.x;
    hoverNode = nodeAt (e.position);
    if (onHover) onHover (hoverX);
    setMouseCursor (hoverNode >= 0 ? juce::MouseCursor::DraggingHandCursor
                                   : clearButton().contains (e.position) ? juce::MouseCursor::PointingHandCursor
                                                                          : juce::MouseCursor::NormalCursor);
}

void EqView::mouseDown (const juce::MouseEvent& e)
{
    if (clearButton().contains (e.position) && ! processor.getManualBands().empty())
    {
        processor.setManualBands ({});
        hoverNode = dragNode = -1;
        return;
    }
    dragNode = nodeAt (e.position);
    hoverNode = dragNode;
}

void EqView::mouseDrag (const juce::MouseEvent& e)
{
    hoverX = e.position.x;
    if (onHover) onHover (hoverX);
    if (dragNode < 0) return;
    auto bands = processor.getManualBands();
    if (dragNode >= (int) bands.size()) return;

    auto& b = bands[(size_t) dragNode];
    b.freqHz = (float) juce::jlimit (25.0, 19000.0, hzOf (e.position.x));
    // move the gain so the band's handle (which sits on the total curve) follows the mouse
    const float current = (float) Signature::interpolate (totalCurve (bands), b.freqHz);
    b.gainDb = juce::jlimit (-maxManualGainDb, maxManualGainDb, b.gainDb + (dbOfY (e.position.y) - current));
    processor.setManualBands (bands);
}

void EqView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (clearButton().contains (e.position)) return;
    auto bands = processor.getManualBands();
    if (const int n = nodeAt (e.position); n >= 0)
    {
        bands.erase (bands.begin() + n);
        hoverNode = dragNode = -1;
    }
    else if (plotArea().contains (e.position) && (int) bands.size() < maxManualBands)
    {
        ManualBand b;
        b.freqHz = (float) hzOf (e.position.x);
        const float current = (float) Signature::interpolate (totalCurve (bands), b.freqHz);
        b.gainDb = juce::jlimit (-maxManualGainDb, maxManualGainDb, dbOfY (e.position.y) - current);
        bands.push_back (b);
        hoverNode = (int) bands.size() - 1;
    }
    processor.setManualBands (bands);
}

void EqView::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    auto bands = processor.getManualBands();
    if (hoverNode < 0 || hoverNode >= (int) bands.size() || w.deltaY == 0.0f) return;
    auto& width = bands[(size_t) hoverNode].widthOct;
    width = juce::jlimit (0.25f, 4.0f, width * (w.deltaY > 0 ? 1.15f : 1.0f / 1.15f));
    processor.setManualBands (bands);
}

void EqView::paint (juce::Graphics& g)
{
    const auto full = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (theme::panelHi.darker (0.15f), 0, 0, theme::panel.darker (0.4f), 0, full.getBottom(), false));
    g.fillRoundedRectangle (full, 12.0f);

    auto& ap = processor.apvts;
    const double lowHz = *ap.getRawParameterValue ("lowLimit"), highHz = *ap.getRawParameterValue ("highLimit");
    const float maxBoost = *ap.getRawParameterValue ("maxBoost"), maxCut = *ap.getRawParameterValue ("maxCut");
    const bool on = *ap.getRawParameterValue ("matchOn") > 0.5f;
    const bool autoReady = processor.getReference().valid && processor.getSource().valid;
    const auto bands = processor.getManualBands();
    const bool ready = autoReady || ! bands.empty();
    const Curve autoCurve = processor.getAutoCorrection();
    const Curve corr = totalCurve (bands);

    const auto r = plotArea();
    const float range = rangeDb();
    auto yOf = [&] (float db) { return yOfDb (db); };

    // title, peak read-outs, edit controls
    g.setFont (font (11.0f, juce::Font::bold));
    g.setColour (theme::textDim);
    g.drawText (bands.empty() ? "EQ CURVE" : "EQ CURVE  +  " + juce::String ((int) bands.size()) + (bands.size() == 1 ? " BAND" : " BANDS"),
                (int) full.getX() + 16, 8, 170, 16, Justification::centredLeft);
    float chipX = full.getX() + (bands.empty() ? 100.0f : 180.0f);
    if (ready)
    {
        int iMax = 0, iMin = 0;
        for (int i = 0; i < Signature::numPoints; ++i)
        {
            if (corr[(size_t) i] > corr[(size_t) iMax]) iMax = i;
            if (corr[(size_t) i] < corr[(size_t) iMin]) iMin = i;
        }
        auto chip = [&] (Colour c, const String& label)
        {
            g.setColour (c);
            g.fillEllipse (chipX, 12.0f, 8, 8);
            g.setColour (theme::text);
            g.setFont (font (12.0f));
            const int w = juce::GlyphArrangement::getStringWidthInt (font (12.0f), label) + 4;
            g.drawText (label, (int) chipX + 13, 8, w, 16, Justification::centredLeft);
            chipX += 13.0f + (float) w + 18.0f;
        };
        if (corr[(size_t) iMax] > 0.3f) chip (theme::boost, "Max boost " + fmtDb (corr[(size_t) iMax]) + " dB @ " + fmtFreq (Signature::freqAt (iMax)));
        if (corr[(size_t) iMin] < -0.3f) chip (theme::cut, "Max cut " + fmtDb (corr[(size_t) iMin]) + " dB @ " + fmtFreq (Signature::freqAt (iMin)));
    }
    if (! bands.empty())
    {
        const auto b = clearButton();
        const bool over = b.contains (getMouseXYRelative().toFloat());
        g.setColour (over ? theme::panelHi.brighter (0.2f) : theme::panelHi);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (theme::stroke);
        g.drawRoundedRectangle (b, 6.0f, 1.0f);
        g.setColour (theme::text);
        g.setFont (font (11.5f, juce::Font::bold));
        g.drawText ("Clear edits", b, Justification::centred);
    }
    else if (full.getWidth() - chipX > 400.0f)
    {
        g.setColour (theme::textDim.withAlpha (0.8f));
        g.setFont (font (11.5f));
        g.drawText ("Double-click to add a band  -  drag to move  -  wheel = width", Rectangle<float> (chipX, 6.0f, full.getRight() - chipX - 16.0f, 20.0f), Justification::centredRight);
    }

    // grid
    g.setFont (font (10.5f));
    for (float f : { 30.f, 50.f, 100.f, 200.f, 300.f, 500.f, 1000.f, 2000.f, 3000.f, 5000.f, 10000.f, 20000.f })
    {
        const bool major = f == 100.f || f == 1000.f || f == 10000.f;
        g.setColour (juce::Colours::white.withAlpha (major ? 0.11f : 0.05f));
        g.drawVerticalLine ((int) xOf (f), r.getY(), r.getBottom());
        if (major || f == 50.f || f == 500.f || f == 5000.f || f == 20000.f)
        {
            g.setColour (theme::textDim);
            g.drawText (f >= 1000 ? juce::String (juce::roundToInt (f / 1000)) + "k" : juce::String ((int) f), (int) xOf (f) - 20, (int) r.getBottom() + 4, 40, 14, Justification::centred);
        }
    }
    const float step = range > 12.0f ? 6.0f : 3.0f;
    for (float db = -range; db <= range + 0.01f; db += step)
    {
        g.setColour (juce::Colours::white.withAlpha (db == 0.f ? 0.28f : 0.06f));
        g.drawHorizontalLine ((int) yOf (db), r.getX(), r.getRight());
        g.setColour (theme::textDim);
        g.setFont (font (10.5f));
        g.drawText ((db > 0 ? "+" : "") + juce::String (juce::roundToInt (db)), 4, (int) yOf (db) - 7, 32, 14, Justification::right);
    }

    // limits (max boost / max cut guides) and matching range
    {
        const float dashes[] { 4.0f, 4.0f };
        g.setColour (theme::boost.withAlpha (0.45f));
        g.drawDashedLine ({ r.getX(), yOf (maxBoost), r.getRight(), yOf (maxBoost) }, dashes, 2, 1.0f);
        g.setColour (theme::cut.withAlpha (0.45f));
        g.drawDashedLine ({ r.getX(), yOf (-maxCut), r.getRight(), yOf (-maxCut) }, dashes, 2, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.38f));
        g.fillRect (r.withRight (xOf (lowHz)));
        g.fillRect (r.withLeft (xOf (highHz)));
        g.setColour (theme::sun.withAlpha (0.6f));
        g.drawDashedLine ({ xOf (lowHz), r.getY(), xOf (lowHz), r.getBottom() }, dashes, 2, 1.0f);
        g.drawDashedLine ({ xOf (highHz), r.getY(), xOf (highHz), r.getBottom() }, dashes, 2, 1.0f);
    }

    g.saveState();
    g.reduceClipRegion (r.expanded (2.0f).toNearestInt());
    const float dim = on ? 1.0f : 0.3f;

    auto point = [&] (int i, float v) { return juce::Point<float> (xOf (Signature::freqAt (i)), yOf (v)); };
    if (ready)
    {
        const float y0 = yOf (0.f);
        for (int pass = 0; pass < 2; ++pass)
        {
            const bool up = pass == 0;
            juce::Path area;
            for (int i = 0; i < Signature::numPoints; ++i)
            {
                const float v = up ? juce::jmax (0.f, corr[(size_t) i]) : juce::jmin (0.f, corr[(size_t) i]);
                const auto p = point (i, v);
                i == 0 ? area.startNewSubPath (p) : area.lineTo (p);
            }
            area.lineTo (xOf (Signature::maxHz), y0);
            area.lineTo (xOf (Signature::minHz), y0);
            area.closeSubPath();
            const Colour c = up ? theme::boost : theme::cut;
            const float reach = range * 0.75f;
            g.setGradientFill (juce::ColourGradient (c.withAlpha ((up ? 0.85f : 0.12f) * dim), 0, up ? yOf (reach) : y0, c.withAlpha ((up ? 0.12f : 0.85f) * dim), 0, up ? y0 : yOf (-reach), false));
            g.fillPath (area);
        }
    }

    // the focused band's own bell, so its width is visible
    if (const int focus = dragNode >= 0 ? dragNode : hoverNode; focus >= 0 && focus < (int) bands.size())
    {
        const auto bell = manualCurveDb ({ bands[(size_t) focus] });
        juce::Path p;
        p.startNewSubPath (xOf (Signature::minHz), yOf (0.f));
        for (int i = 0; i < Signature::numPoints; ++i) p.lineTo (point (i, bell[(size_t) i]));
        p.lineTo (xOf (Signature::maxHz), yOf (0.f));
        p.closeSubPath();
        g.setColour (theme::sun.withAlpha (0.16f));
        g.fillPath (p);
        g.setColour (theme::sun.withAlpha (0.55f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }

    // automatic part alone, when manual bands change it
    if (! bands.empty() && autoReady)
    {
        juce::Path ap;
        for (int i = 0; i < Signature::numPoints; ++i)
        {
            const auto p = point (i, autoCurve[(size_t) i]);
            i == 0 ? ap.startNewSubPath (p) : ap.lineTo (p);
        }
        juce::Path dashed;
        const float dashes[] { 3.0f, 4.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, ap, dashes, 2);
        g.setColour (theme::textDim);
        g.fillPath (dashed);
    }

    juce::Path line;
    for (int i = 0; i < Signature::numPoints; ++i)
    {
        const auto p = point (i, ready ? corr[(size_t) i] : 0.f);
        i == 0 ? line.startNewSubPath (p) : line.lineTo (p);
    }
    g.setColour (theme::text.withAlpha (0.14f * dim));
    g.strokePath (line, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (theme::text.withAlpha (ready ? dim : 0.35f));
    g.strokePath (line, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.restoreState();

    if (! ready)
    {
        g.setColour (theme::textDim);
        g.setFont (font (13.0f));
        g.drawText ("The EQ curve appears once a reference is loaded and your project has been learned  -  or double-click to draw your own",
                    r.withTrimmedTop (r.getHeight() * 0.5f - 24).withHeight (22), Justification::centred);
    }
    else if (! on)
    {
        auto tag = Rectangle<float> (150.0f, 24.0f).withCentre (r.getCentre());
        g.setColour (theme::bg.withAlpha (0.8f));
        g.fillRoundedRectangle (tag, 12.0f);
        g.setColour (theme::sun);
        g.setFont (font (12.0f, juce::Font::bold));
        g.drawText ("MATCH BYPASSED", tag, Justification::centred);
    }

    // band handles
    for (int i = 0; i < (int) bands.size(); ++i)
    {
        const auto& b = bands[(size_t) i];
        const juce::Point<float> c (xOf (b.freqHz), yOf ((float) Signature::interpolate (corr, b.freqHz)));
        const bool active = i == hoverNode || i == dragNode;
        const float rad = active ? 8.0f : 6.5f;
        g.setColour (theme::sun.withAlpha (active ? 0.35f : 0.18f));
        g.fillEllipse (c.x - rad * 1.9f, c.y - rad * 1.9f, rad * 3.8f, rad * 3.8f);
        g.setColour (theme::bg);
        g.fillEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2);
        g.setColour (theme::sun);
        g.drawEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2, 2.2f);
        g.setFont (font (9.5f, juce::Font::bold));
        g.drawText (juce::String (i + 1), Rectangle<float> (rad * 2, rad * 2).withCentre (c), Justification::centred);
    }

    // hover: cursor line, dot on the curve and read-out
    if (hoverX >= r.getX() && hoverX <= r.getRight())
    {
        const bool onBand = hoverNode >= 0 && hoverNode < (int) bands.size();
        const double hz = onBand ? (double) bands[(size_t) hoverNode].freqHz : hzOf (hoverX);
        const float v = (float) Signature::interpolate (corr, hz);
        const float x = onBand ? xOf (hz) : hoverX, y = yOf (v);
        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        if (ready && ! onBand)
        {
            const Colour c = v >= 0 ? theme::boost : theme::cut;
            g.setColour (c.withAlpha (0.35f));
            g.fillEllipse (x - 8, y - 8, 16, 16);
            g.setColour (c);
            g.fillEllipse (x - 4.5f, y - 4.5f, 9, 9);
        }
        if (ready || onBand)
        {
            const String t = onBand ? "Band " + juce::String (hoverNode + 1) + "   " + fmtFreq (hz) + "   " + fmtDb (bands[(size_t) hoverNode].gainDb) + " dB   " + juce::String (bands[(size_t) hoverNode].widthOct, 2) + " oct"
                                    : fmtFreq (hz) + "   " + fmtDb (v) + " dB";
            const float w = (float) juce::GlyphArrangement::getStringWidthInt (font (12.5f, juce::Font::bold), t) + 18.0f;
            auto box = Rectangle<float> (w, 22.0f).withPosition (x + 14.0f, juce::jlimit (r.getY(), r.getBottom() - 22.0f, y - 34.0f));
            if (box.getRight() > r.getRight()) box.setX (x - 14.0f - w);
            g.setColour (theme::bg.withAlpha (0.92f));
            g.fillRoundedRectangle (box, 7.0f);
            g.setColour (onBand ? theme::sun : theme::stroke);
            g.drawRoundedRectangle (box, 7.0f, 1.0f);
            g.setColour (theme::text);
            g.setFont (font (12.5f, juce::Font::bold));
            g.drawText (t, box, Justification::centred);
        }
    }

    g.setColour (theme::stroke);
    g.drawRoundedRectangle (full.reduced (0.5f), 12.0f, 1.0f);
}

//==============================================================================
// BalanceStrip
//==============================================================================
void BalanceStrip::paint (juce::Graphics& g)
{
    struct Band { const char* name; double lo, hi; const char* range; };
    static const Band bands[] { { "SUB", 20, 60, "20-60 Hz" }, { "BASS", 60, 250, "60-250" }, { "LOW MID", 250, 500, "250-500" },
                                { "MID", 500, 2000, "0.5-2k" }, { "HIGH MID", 2000, 4000, "2-4k" }, { "PRESENCE", 4000, 8000, "4-8k" },
                                { "AIR", 8000, 20000, "8-20k" } };
    const bool ok = (processor.getReference().valid && processor.getSource().valid) || ! processor.getManualBands().empty();
    const auto corr = processor.getCorrection();
    const int n = (int) std::size (bands);
    const float gap = 8.0f, w = ((float) getWidth() - gap * (float) (n - 1)) / (float) n;

    for (int b = 0; b < n; ++b)
    {
        auto tile = Rectangle<float> ((float) b * (w + gap), 0.0f, w, (float) getHeight());
        g.setColour (theme::panel);
        g.fillRoundedRectangle (tile, 10.0f);
        g.setColour (theme::stroke);
        g.drawRoundedRectangle (tile.reduced (0.5f), 10.0f, 1.0f);

        double sum = 0; int cnt = 0;
        for (int i = 0; i < Signature::numPoints; ++i)
            if (const double f = Signature::freqAt (i); f >= bands[b].lo && f < bands[b].hi) { sum += corr[(size_t) i]; ++cnt; }
        const float v = cnt ? (float) (sum / cnt) : 0.f;
        const Colour c = ! ok ? theme::textDim : v > 0.4f ? theme::boost : v < -0.4f ? theme::cut : theme::textDim;

        g.setColour (theme::textDim);
        g.setFont (font (10.5f, juce::Font::bold));
        g.drawText (bands[b].name, tile.withTrimmedLeft (12).withHeight (22).translated (0, 4), Justification::centredLeft);
        g.setFont (font (10.0f));
        g.drawText (bands[b].range,
                    tile.withTrimmedRight (10).withHeight (22).translated (0, 4), Justification::centredRight);
        g.setColour (c);
        g.setFont (font (24.0f, juce::Font::bold));
        g.drawText (ok ? fmtDb (v) : "-", tile.withTrimmedLeft (12).withTrimmedTop (22).withHeight (30), Justification::centredLeft);
        if (ok)
        {
            g.setFont (font (11.0f));
            g.setColour (theme::textDim);
            g.drawText ("dB", tile.withTrimmedRight (12).withTrimmedTop (30).withHeight (22), Justification::centredRight);
        }
        // bidirectional bar
        auto bar = Rectangle<float> (tile.getX() + 12, tile.getBottom() - 12, tile.getWidth() - 24, 5.0f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRoundedRectangle (bar, 2.5f);
        if (ok)
        {
            const float half = bar.getWidth() * 0.5f, len = juce::jlimit (-1.f, 1.f, v / 9.0f) * half;
            g.setColour (c);
            g.fillRoundedRectangle (len >= 0 ? Rectangle<float> (bar.getCentreX(), bar.getY(), len, bar.getHeight())
                                             : Rectangle<float> (bar.getCentreX() + len, bar.getY(), -len, bar.getHeight()), 2.5f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.fillRect (bar.getCentreX() - 0.5f, bar.getY() - 1, 1.0f, bar.getHeight() + 2);
    }
}

//==============================================================================
// LevelMeter
//==============================================================================
void LevelMeter::timerCallback()
{
    auto toDb = [] (float p) { return juce::Decibels::gainToDecibels (p, -100.0f); };
    auto step = [] (float& cur, float& hold, float db)
    {
        cur = db > cur ? db : juce::jmax (db, cur - 1.6f);
        hold = db > hold ? db : juce::jmax (cur, hold - 0.25f);
    };
    step (inDb, inHold, toDb (processor.takeInputPeak()));
    step (outDb, outHold, toDb (processor.takeOutputPeak()));
    repaint();
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto full = getLocalBounds().toFloat();
    g.setColour (theme::panel);
    g.fillRoundedRectangle (full, 12.0f);
    g.setColour (theme::stroke);
    g.drawRoundedRectangle (full.reduced (0.5f), 12.0f, 1.0f);

    auto area = full.reduced (6.0f, 10.0f).withTrimmedBottom (18.0f);
    auto yDb = [&] (float db) { return area.getBottom() - juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f) * area.getHeight(); };

    g.setFont (font (9.5f));
    for (float db : { 0.f, -6.f, -12.f, -24.f, -48.f })
    {
        g.setColour (theme::textDim.withAlpha (0.8f));
        g.drawText (juce::String ((int) db), (int) area.getCentreX() - 14, (int) yDb (db) - 6, 28, 12, Justification::centred);
    }
    for (int k = 0; k < 2; ++k)
    {
        auto bar = Rectangle<float> (k == 0 ? area.getX() + 1 : area.getRight() - 9, area.getY(), 8.0f, area.getHeight());
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRoundedRectangle (bar, 3.0f);
        const float db = k == 0 ? inDb : outDb, hold = k == 0 ? inHold : outHold;
        auto lvl = bar.withTop (yDb (db));
        juce::ColourGradient gr (theme::cut, 0, yDb (0), theme::boost, 0, yDb (-30), false);
        gr.addColour (0.12, theme::sun);
        g.setGradientFill (gr);
        g.fillRoundedRectangle (lvl, 3.0f);
        g.setColour (theme::text);
        g.fillRect (bar.getX(), yDb (hold) - 1, bar.getWidth(), 2.0f);
        g.setColour (theme::textDim);
        g.setFont (font (10.0f, juce::Font::bold));
        g.drawText (k == 0 ? "IN" : "OUT", (int) bar.getCentreX() - 14, (int) area.getBottom() + 4, 28, 12, Justification::centred);
    }
}

//==============================================================================
// ReferenceChip / LearnButton
//==============================================================================
void ReferenceChip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const auto status = processor.getReferenceStatus();
    const bool loaded = status == SunMasterProcessor::RefStatus::ready;
    g.setColour (dropHighlight ? theme::reference.withAlpha (0.25f) : theme::panelHi);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (loaded || dropHighlight ? theme::reference.withAlpha (0.8f) : theme::stroke);
    g.drawRoundedRectangle (r, 10.0f, 1.2f);

    // little record icon
    const auto ic = Rectangle<float> (30.0f, 30.0f).withCentre ({ r.getX() + 26.0f, r.getCentreY() });
    g.setGradientFill (juce::ColourGradient (theme::reference, ic.getX(), ic.getY(), theme::reference.darker (0.6f), ic.getRight(), ic.getBottom(), false));
    g.fillEllipse (ic);
    g.setColour (theme::panelHi);
    g.fillEllipse (ic.reduced (11.0f));

    auto textArea = r.withTrimmedLeft (50.0f).withTrimmedRight (loaded ? 32.0f : 10.0f);
    g.setColour (theme::reference);
    g.setFont (font (10.0f, juce::Font::bold));
    g.drawText ("REFERENCE", textArea.withHeight (r.getHeight() * 0.45f).translated (0, 3), Justification::bottomLeft);
    g.setColour (loaded ? theme::text : theme::textDim);
    g.setFont (font (13.5f, loaded ? juce::Font::bold : juce::Font::plain));
    String msg = status == SunMasterProcessor::RefStatus::loading ? "Analysing..." : loaded ? processor.getReferenceName()
              : status == SunMasterProcessor::RefStatus::failed ? processor.getReferenceName() : "Drop a track or click to load";
    g.drawText (msg, textArea.withTrimmedTop (r.getHeight() * 0.5f), Justification::centredLeft, true);

    if (loaded)
    {
        const auto x = Rectangle<float> (18.0f, 18.0f).withCentre ({ r.getRight() - 20.0f, r.getCentreY() });
        g.setColour (theme::textDim);
        g.drawLine (x.getX() + 4, x.getY() + 4, x.getRight() - 4, x.getBottom() - 4, 1.8f);
        g.drawLine (x.getRight() - 4, x.getY() + 4, x.getX() + 4, x.getBottom() - 4, 1.8f);
    }
}

void ReferenceChip::mouseUp (const juce::MouseEvent& e)
{
    if (processor.getReferenceStatus() == SunMasterProcessor::RefStatus::ready && e.position.x > (float) getWidth() - 36.0f)
        processor.clearReference();
    else if (onChoose)
        onChoose();
    repaint();
}

void LearnButton::paintButton (juce::Graphics& g, bool hover, bool)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    g.setColour (on ? theme::cut.withAlpha (0.16f) : hover ? theme::panelHi.brighter (0.1f) : theme::panelHi);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (on ? theme::cut : theme::stroke);
    g.drawRoundedRectangle (r, 10.0f, 1.2f);

    const auto dot = juce::Point<float> (r.getX() + 24.0f, r.getCentreY() - 3.0f);
    const float pulse = on ? 1.0f + 0.25f * std::sin (phase) : 1.0f;
    if (on) { g.setColour (theme::cut.withAlpha (0.25f)); g.fillEllipse (dot.x - 11 * pulse, dot.y - 11 * pulse, 22 * pulse, 22 * pulse); }
    g.setColour (on ? theme::cut : theme::textDim);
    g.fillEllipse (dot.x - 6, dot.y - 6, 12, 12);

    const double secs = processor.getAnalysedSeconds();
    g.setColour (theme::text);
    g.setFont (font (14.0f, juce::Font::bold));
    g.drawText (on ? "LEARNING" : "LEARN", r.withTrimmedLeft (44).withHeight (r.getHeight() * 0.55f).translated (0, 2), Justification::centredLeft);
    g.setColour (theme::textDim);
    g.setFont (font (10.5f));
    g.drawText (secs > 0 ? juce::String (secs, 1) + " s analysed" : "play your mix", r.withTrimmedLeft (44).withTrimmedTop (r.getHeight() * 0.5f).withTrimmedBottom (8.0f), Justification::centredLeft);

    // confidence bar: ~30 s of music is plenty
    auto bar = Rectangle<float> (r.getX() + 12, r.getBottom() - 6, r.getWidth() - 24, 3.0f);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.fillRoundedRectangle (bar, 1.5f);
    g.setColour (secs >= 20 ? theme::boost : theme::sun);
    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) juce::jlimit (0.0, 1.0, secs / 30.0)), 1.5f);
}

//==============================================================================
// Editor
//==============================================================================
SunMasterEditor::SunMasterEditor (SunMasterProcessor& p)
    : AudioProcessorEditor (&p), processor (p), view (p), eq (p), balance (p), meter (p), chip (p), learnButton (p)
{
    setLookAndFeel (&look);
    setResizable (true, true);
    setResizeLimits (860, 690, 1800, 1300);
    setSize (1040, 790);

    for (auto* c : std::initializer_list<juce::Component*> { &view, &eq, &balance, &meter, &chip, &learnButton, &resetButton, &matchButton, &phaseBox })
        addAndMakeVisible (c);

    view.onHover = [this] (float x) { eq.setHover (x); };
    eq.onHover = [this] (float x) { view.setHover (x); };
    chip.onChoose = [this] { chooseReference(); };
    resetButton.setTooltip ("Forget the analysed project spectrum");
    resetButton.onClick = [this] { processor.clearSource(); };
    learnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, "learn", learnButton);
    matchAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, "matchOn", matchButton);

    phaseBox.addItemList ({ "Linear phase", "Minimum phase" }, 1);
    phaseAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, "phase", phaseBox);

    addKnob (amount, "amount", "AMOUNT");
    addKnob (smoothing, "smoothing", "SMOOTHING");
    addKnob (boost, "maxBoost", "MAX BOOST");
    addKnob (cut, "maxCut", "MAX CUT");
    addKnob (low, "lowLimit", "LOW LIMIT");
    addKnob (high, "highLimit", "HIGH LIMIT");
    addKnob (gain, "outGain", "GAIN");
    startTimerHz (5);
}

void SunMasterEditor::addKnob (Knob& k, const juce::String& id, const juce::String& name)
{
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    k.slider.setScrollWheelEnabled (false);
    k.slider.setColour (juce::Slider::textBoxTextColourId, theme::text);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setFont (font (10.5f, juce::Font::bold));
    k.label.setColour (juce::Label::textColourId, theme::textDim);
    k.label.setJustificationType (Justification::centred);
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

bool SunMasterEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a;aac")) return true;
    return false;
}

void SunMasterEditor::filesDropped (const juce::StringArray& files, int, int)
{
    setDrop (false);
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a;aac")) { processor.loadReferenceFile (juce::File (f)); break; }
}

void SunMasterEditor::setDrop (bool on)
{
    view.dropHighlight = chip.dropHighlight = on;
    view.repaint();
    chip.repaint();
}

void SunMasterEditor::drawGroup (juce::Graphics& g, Rectangle<int> r, const juce::String& title)
{
    g.setColour (theme::panel);
    g.fillRoundedRectangle (r.toFloat(), 12.0f);
    g.setColour (theme::stroke);
    g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 12.0f, 1.0f);
    g.setColour (theme::sun);
    g.setFont (font (10.5f, juce::Font::bold));
    g.drawText (title, r.withTrimmedLeft (14).withHeight (22).translated (0, 3), Justification::centredLeft);
}

void SunMasterEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (theme::bg.brighter (0.05f), 0, 0, theme::bg, 0, (float) getHeight(), false));
    g.fillAll();

    // sun logo
    const juce::Point<float> c (38.0f, 34.0f);
    g.setGradientFill (juce::ColourGradient (theme::sun, c.x - 10, c.y - 10, Colour (0xffff7a45), c.x + 10, c.y + 10, false));
    g.fillEllipse (c.x - 10, c.y - 10, 20, 20);
    g.setColour (theme::sun);
    for (int i = 0; i < 8; ++i)
    {
        const float a = (float) i * juce::MathConstants<float>::pi / 4.0f;
        g.drawLine (c.x + std::cos (a) * 14.0f, c.y + std::sin (a) * 14.0f, c.x + std::cos (a) * 19.0f, c.y + std::sin (a) * 19.0f, 2.0f);
    }
    g.setColour (theme::text);
    g.setFont (font (20.0f, juce::Font::bold));
    g.drawText ("SunMaster", 66, 14, 140, 24, Justification::left);
    g.setColour (theme::sun);
    g.setFont (font (11.0f, juce::Font::bold));
    g.drawText ("M A T C H", 67, 36, 140, 14, Justification::left);

    drawGroup (g, groupMatch, "MATCH");
    drawGroup (g, groupLimits, "LIMITS");
    drawGroup (g, groupOutput, "OUTPUT");
}

void SunMasterEditor::resized()
{
    auto r = getLocalBounds().reduced (14);

    header = r.removeFromTop (56);
    {
        auto h = header;
        h.removeFromLeft (212);
        matchButton.setBounds (h.removeFromRight (112).withSizeKeepingCentre (112, 32));
        h.removeFromRight (8);
        const int chipW = juce::jlimit (190, 340, h.getWidth() - 170 - 8 - 56 - 18);
        chip.setBounds (h.removeFromLeft (chipW).withSizeKeepingCentre (chipW, 48));
        h.removeFromLeft (10);
        learnButton.setBounds (h.removeFromLeft (160).withSizeKeepingCentre (160, 48));
        h.removeFromLeft (8);
        resetButton.setBounds (h.removeFromLeft (56).withSizeKeepingCentre (56, 32));
    }
    r.removeFromTop (8);

    auto controls = r.removeFromBottom (168);
    r.removeFromBottom (10);
    balance.setBounds (r.removeFromBottom (74));
    r.removeFromBottom (10);
    meter.setBounds (r.removeFromRight (62));
    r.removeFromRight (10);
    eq.setBounds (r.removeFromBottom (juce::jlimit (150, 230, juce::roundToInt ((float) r.getHeight() * 0.36f))));
    r.removeFromBottom (10);
    view.setBounds (r);

    const int gap = 10, avail = controls.getWidth() - 2 * gap;
    const float unit = (float) avail / 8.0f; // 2 + 4 + 2
    groupMatch = controls.removeFromLeft (juce::roundToInt (unit * 2));
    controls.removeFromLeft (gap);
    groupLimits = controls.removeFromLeft (juce::roundToInt (unit * 4));
    controls.removeFromLeft (gap);
    groupOutput = controls;

    auto place = [] (Rectangle<int> group, std::initializer_list<Knob*> knobs)
    {
        auto area = group.withTrimmedTop (24).reduced (6, 2);
        const int w = area.getWidth() / (int) knobs.size();
        for (auto* k : knobs)
        {
            auto slot = area.removeFromLeft (w);
            k->label.setBounds (slot.removeFromTop (16));
            k->slider.setBounds (slot);
        }
    };
    place (groupMatch, { &amount, &smoothing });
    place (groupLimits, { &boost, &cut, &low, &high });
    {
        auto area = groupOutput.withTrimmedTop (24).reduced (6, 2);
        auto left = area.removeFromLeft (area.getWidth() / 2);
        gain.label.setBounds (left.removeFromTop (16));
        gain.slider.setBounds (left);
        phaseBox.setBounds (area.withSizeKeepingCentre (area.getWidth() - 4, 30));
    }
}
