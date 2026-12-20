// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <cmath>

namespace sunmaster
{
/** Spectral "signature": average level in dB on a fixed log-frequency grid.
    It is independent of sample rate and FFT size, so a reference file at 44.1 kHz
    and a project running at 96 kHz can be compared directly. */
struct Signature
{
    static constexpr int   numPoints = 256;
    static constexpr float minHz     = 20.0f;
    static constexpr float maxHz     = 20000.0f;

    std::array<float, numPoints> dB {};
    bool valid = false;

    static double freqAt (int i)
    {
        return (double) minHz * std::pow ((double) maxHz / minHz, (double) i / (numPoints - 1));
    }

    /** Grid spacing in octaves. */
    static double octaveStep() { return std::log2 ((double) maxHz / minHz) / (numPoints - 1); }

    /** Level (dB) at an arbitrary frequency, interpolated in log-frequency.
        Below minHz it ramps linearly to 0 dB at DC; above maxHz it holds the last value. */
    static double interpolate (const std::array<float, numPoints>& v, double hz)
    {
        if (hz <= 0.0) return 0.0;
        if (hz < minHz) return v[0] * (hz / minHz);
        if (hz >= maxHz) return v[numPoints - 1];
        const double pos = std::log2 (hz / minHz) / octaveStep();
        const int i = (int) pos;
        const double t = pos - i;
        return v[(size_t) i] * (1.0 - t) + v[(size_t) (i + 1)] * t;
    }
};
} // namespace sunmaster
