// SPDX-License-Identifier: AGPL-3.0-or-later
#include "SpectrumAccumulator.h"
#include <algorithm>

namespace sunmaster
{
namespace { constexpr double silenceThreshold = 1.0e-7; } // mean-square, about -70 dBFS

SpectrumAccumulator::SpectrumAccumulator (int fftSize)
    : n (fftSize), fft (fftSize), window ((size_t) fftSize), power ((size_t) fftSize / 2 + 1, 0.0),
      frame ((size_t) fftSize), work ((size_t) fftSize)
{
    const double pi = std::acos (-1.0);
    windowEnergy = 0.0;
    for (int i = 0; i < n; ++i)
    {
        window[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * pi * i / n);
        windowEnergy += window[(size_t) i] * window[(size_t) i];
    }
}

void SpectrumAccumulator::reset (double sampleRate)
{
    sr = sampleRate;
    std::fill (power.begin(), power.end(), 0.0);
    filled = 0;
    frames = 0;
}

void SpectrumAccumulator::push (const float* mono, int num)
{
    for (int i = 0; i < num; ++i)
    {
        frame[(size_t) filled++] = mono[i];
        if (filled == n)
        {
            processFrame();
            // 50 % overlap: keep the second half
            std::copy (frame.begin() + n / 2, frame.end(), frame.begin());
            filled = n / 2;
        }
    }
}

void SpectrumAccumulator::processFrame()
{
    double ms = 0.0;
    for (int i = 0; i < n; ++i) ms += (double) frame[(size_t) i] * frame[(size_t) i];
    if (ms / n < silenceThreshold) return;

    for (int i = 0; i < n; ++i) work[(size_t) i] = frame[(size_t) i] * window[(size_t) i];
    fft.forward (work.data());
    for (int k = 0; k <= n / 2; ++k) power[(size_t) k] += std::norm (work[(size_t) k]) / windowEnergy;
    ++frames;
}

Signature SpectrumAccumulator::signature (float smoothingOctaves) const
{
    if (frames == 0) return {};
    std::vector<double> mean (power.size());
    for (size_t k = 0; k < power.size(); ++k) mean[k] = power[k] / frames;
    return powerToSignature (mean, sr, n, smoothingOctaves);
}

Signature powerToSignature (const std::vector<double>& meanPower, double sr, int n, float smoothingOctaves)
{
    Signature s;
    const int bins = n / 2 + 1;
    if ((int) meanPower.size() != bins) return s;
    const double binHz = sr / n, nyquist = sr / 2.0;

    std::vector<double> cum ((size_t) bins + 1, 0.0);
    for (int k = 0; k < bins; ++k) cum[(size_t) k + 1] = cum[(size_t) k] + meanPower[(size_t) k];

    const double halfW = std::max (0.0, (double) smoothingOctaves) * 0.5;
    for (int i = 0; i < Signature::numPoints; ++i)
    {
        const double f = std::min (Signature::freqAt (i), nyquist);
        const double lo = f * std::pow (2.0, -halfW), hi = f * std::pow (2.0, halfW);
        const int kLo = std::max (0, (int) std::ceil (lo / binHz));
        const int kHi = std::min (bins - 1, (int) std::floor (hi / binHz));
        double p;
        if (kHi >= kLo)
            p = (cum[(size_t) kHi + 1] - cum[(size_t) kLo]) / (kHi - kLo + 1);
        else // band narrower than one bin: interpolate between neighbours
        {
            const double pos = f / binHz;
            const int k0 = std::min ((int) pos, bins - 2);
            const double t = pos - k0;
            p = meanPower[(size_t) k0] * (1 - t) + meanPower[(size_t) k0 + 1] * t;
        }
        s.dB[(size_t) i] = (float) (10.0 * std::log10 (p + 1.0e-20));
    }
    s.valid = true;
    return s;
}
} // namespace sunmaster
