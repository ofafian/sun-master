// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "FFT.h"
#include "Signature.h"
#include <vector>

namespace sunmaster
{
/** Converts a (mean) power spectrum of fftSize/2+1 bins into a Signature. */
Signature powerToSignature (const std::vector<double>& meanPower, double sampleRate, int fftSize, float smoothingOctaves);

/** Streams mono audio in, keeps a running average power spectrum (Hann window,
    50 % overlap) and turns it into a Signature. Silent frames are ignored so that
    gaps / fade-outs do not drag the average down. Not thread-safe. */
class SpectrumAccumulator
{
public:
    explicit SpectrumAccumulator (int fftSize = 8192);

    void reset (double sampleRate);
    void push (const float* mono, int numSamples);

    int    framesAccumulated() const { return frames; }
    double sampleRate() const        { return sr; }

    /** @param smoothingOctaves width of the fractional-octave averaging (e.g. 1/6). */
    Signature signature (float smoothingOctaves = 1.0f / 6.0f) const;

private:
    void processFrame();

    int n;
    FFT fft;
    std::vector<double> window, power;
    std::vector<float> frame;
    std::vector<Complex> work;
    double windowEnergy = 1.0, sr = 44100.0;
    int filled = 0, frames = 0;
};
} // namespace sunmaster
