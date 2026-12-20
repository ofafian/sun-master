// SPDX-License-Identifier: AGPL-3.0-or-later
// Headless tests for the DSP core (no JUCE needed).
#define _USE_MATH_DEFINES // M_PI on MSVC
#include "../Source/Core/MatchFilter.h"
#include "../Source/Core/SpectrumAccumulator.h"
#include <cstdio>
#include <random>

using namespace sunmaster;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("FAIL %s:%d  ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    static Biquad peak (double sr, double f, double gainDb, double q)
    {
        const double A = std::pow (10, gainDb / 40), w = 2 * M_PI * f / sr, al = std::sin (w) / (2 * q), c = std::cos (w);
        const double a0 = 1 + al / A;
        return { (1 + al * A) / a0, -2 * c / a0, (1 - al * A) / a0, -2 * c / a0, (1 - al / A) / a0 };
    }
    static Biquad lowpass (double sr, double f, double q)
    {
        const double w = 2 * M_PI * f / sr, al = std::sin (w) / (2 * q), c = std::cos (w), a0 = 1 + al;
        return { (1 - c) / 2 / a0, (1 - c) / a0, (1 - c) / 2 / a0, -2 * c / a0, (1 - al) / a0 };
    }
    float process (float x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }
};

static std::vector<float> noise (int n, unsigned seed, double sr, bool shapedReference)
{
    std::mt19937 rng (seed);
    std::normal_distribution<float> nd (0.f, 0.1f);
    std::vector<float> x ((size_t) n);
    Biquad a = Biquad::peak (sr, 80, shapedReference ? 6 : 0, 0.8), b = Biquad::peak (sr, 3000, shapedReference ? -7 : 0, 1.0),
           c = Biquad::peak (sr, 9000, shapedReference ? 4 : 0, 0.7);
    for (auto& v : x) v = c.process (b.process (a.process (nd (rng))));
    return x;
}

static std::vector<float> convolve (const std::vector<float>& x, const std::vector<float>& h)
{
    std::vector<float> y (x.size(), 0.f);
    for (size_t i = 0; i < x.size(); ++i)
    {
        double acc = 0;
        const size_t m = std::min (h.size(), i + 1);
        for (size_t k = 0; k < m; ++k) acc += (double) h[k] * x[i - k];
        y[i] = (float) acc;
    }
    return y;
}

static Signature analyse (const std::vector<float>& x, double sr)
{
    SpectrumAccumulator acc (8192);
    acc.reset (sr);
    acc.push (x.data(), (int) x.size());
    return acc.signature (1.0f / 6.0f);
}

/** Mean absolute dB difference between two signatures after removing their mean offset, over [lo, hi] Hz. */
static double spectralDistance (const Signature& a, const Signature& b, double lo, double hi)
{
    double off = 0, cnt = 0;
    for (int i = 0; i < Signature::numPoints; ++i)
        if (Signature::freqAt (i) >= lo && Signature::freqAt (i) <= hi) { off += a.dB[(size_t) i] - b.dB[(size_t) i]; ++cnt; }
    off /= cnt;
    double err = 0;
    for (int i = 0; i < Signature::numPoints; ++i)
        if (Signature::freqAt (i) >= lo && Signature::freqAt (i) <= hi) err += std::abs (a.dB[(size_t) i] - b.dB[(size_t) i] - off);
    return err / cnt;
}

static void testMatching (bool linearPhase, double sr)
{
    const int len = (int) (sr * 3);
    const auto refAudio = noise (len, 1, sr, true);
    const auto srcAudio = noise (len, 2, sr, false);
    const Signature ref = analyse (refAudio, sr), src = analyse (srcAudio, sr);

    MatchSettings s;
    s.sampleRate = sr;
    s.firLength = 4096;
    s.linearPhase = linearPhase;
    s.maxBoostDb = s.maxCutDb = 20;
    s.smoothingOct = 1.0f / 6.0f;

    const double before = spectralDistance (ref, src, 60, 15000);
    const auto corr = computeCorrectionDb (ref, src, s);
    const auto fir = designFir (corr, s);
    const double after = spectralDistance (ref, analyse (convolve (srcAudio, fir), sr), 60, 15000);

    std::printf ("[%s %.0f Hz] distance to reference: %.2f dB -> %.2f dB\n", linearPhase ? "linear " : "minphase", sr, before, after);
    CHECK (before > 2.0, "test signals should differ (%.2f)", before);
    CHECK (after < 1.0, "matched signal should be within 1 dB of reference on average (%.2f)", after);
    CHECK (after < before * 0.3, "matching must reduce the error substantially");

    // filter must not change overall level much (level-normalised correction)
    double e0 = 0, e1 = 0;
    const auto out = convolve (srcAudio, fir);
    for (size_t i = 8192; i < out.size(); ++i) { e0 += srcAudio[i] * srcAudio[i]; e1 += out[i] * out[i]; }
    const double gainDb = 10 * std::log10 (e1 / e0);
    CHECK (std::abs (gainDb) < 3.0, "overall gain change %.2f dB", gainDb);

    if (linearPhase)
        for (int i = 1; i < 100; ++i)
            CHECK (std::abs (fir[(size_t) (s.firLength / 2 + i)] - fir[(size_t) (s.firLength / 2 - i)]) < 1e-4f, "FIR not symmetric at %d", i);
    else
    {
        double head = 0, total = 0;
        for (size_t i = 0; i < fir.size(); ++i) { total += fir[i] * fir[i]; if (i < 256) head += fir[i] * fir[i]; }
        CHECK (head / total > 0.9, "min-phase energy should be at the start (%.2f)", head / total);
    }
}

int main()
{
    testMatching (true, 44100);
    testMatching (false, 44100);
    testMatching (true, 48000);

    // identical signatures -> flat correction -> pure delay
    {
        const auto a = analyse (noise (44100 * 2, 3, 44100, true), 44100);
        MatchSettings s;
        const auto corr = computeCorrectionDb (a, a, s);
        for (auto v : corr) CHECK (std::abs (v) < 1e-4f, "identity correction not flat: %f", v);
        const auto fir = designFir (corr, s);
        CHECK (std::abs (fir[(size_t) s.firLength / 2] - 1.0f) < 1e-3f, "delta peak %f", fir[(size_t) s.firLength / 2]);
    }

    // invalid signatures -> no correction
    {
        Signature none;
        MatchSettings s;
        for (auto v : computeCorrectionDb (none, none, s)) CHECK (v == 0.0f, "expected zeros");
    }

    // limiter and amount
    {
        const double sr = 44100;
        const auto ref = analyse (noise (44100 * 3, 1, sr, true), sr), src = analyse (noise (44100 * 3, 2, sr, false), sr);
        MatchSettings s; s.maxBoostDb = 3; s.maxCutDb = 3;
        for (auto v : computeCorrectionDb (ref, src, s)) CHECK (std::abs (v) <= 3.0f + 1e-4f, "limit exceeded: %f", v);
        s.amount = 0;
        for (auto v : computeCorrectionDb (ref, src, s)) CHECK (std::abs (v) < 1e-6f, "amount 0 must be flat");
    }

    // manual bands: peak gain at centre, half gain at +-width/2, FIR realises it
    {
        const std::vector<ManualBand> bands { { 1000.0f, 6.0f, 1.0f } };
        const auto curve = manualCurveDb (bands);
        CHECK (std::abs (Signature::interpolate (curve, 1000.0) - 6.0) < 0.05, "band centre gain %f", Signature::interpolate (curve, 1000.0));
        CHECK (std::abs (Signature::interpolate (curve, 1000.0 * std::sqrt (2.0)) - 3.0) < 0.1, "band half-width gain");
        CHECK (std::abs (Signature::interpolate (curve, 100.0)) < 0.01, "band far away is flat");

        MatchSettings s;
        const auto fir = designFir (curve, s);
        // magnitude of the FIR at 1 kHz (linear phase: remove the N/2 delay by taking |DFT|)
        double re = 0, im = 0;
        for (size_t n = 0; n < fir.size(); ++n)
        {
            const double w = 2 * M_PI * 1000.0 / s.sampleRate * (double) n;
            re += fir[n] * std::cos (w);
            im -= fir[n] * std::sin (w);
        }
        const double db = 20 * std::log10 (std::hypot (re, im));
        CHECK (std::abs (db - 6.0) < 0.5, "FIR gain at band centre %.2f dB", db);
        CHECK (manualCurveDb ({}) [10] == 0.0f, "no bands -> flat");
    }

    // silence is ignored by the analyser
    {
        SpectrumAccumulator acc (8192);
        acc.reset (44100);
        std::vector<float> silence (44100, 0.f);
        acc.push (silence.data(), (int) silence.size());
        CHECK (! acc.signature().valid, "silence must not produce a signature");
    }

    std::printf (failures ? "\n%d FAILURES\n" : "\nall tests passed\n", failures);
    return failures ? 1 : 0;
}
