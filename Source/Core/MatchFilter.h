// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "Signature.h"
#include <vector>

namespace sunmaster
{
struct MatchSettings
{
    double sampleRate   = 44100.0;
    int    firLength    = 4096;      // power of two
    float  amount       = 1.0f;      // 0..1 how much of the difference is corrected
    float  smoothingOct = 1.0f / 3;  // smoothing of the correction curve
    float  maxBoostDb   = 12.0f;
    float  maxCutDb     = 12.0f;
    float  lowLimitHz   = 30.0f;     // matching is faded out below / above these
    float  highLimitHz  = 18000.0f;  // (MP3 references are often low-passed at 16 kHz)
    bool   linearPhase  = true;
};

/** A user-placed EQ bell, added on top of the automatic match. */
struct ManualBand
{
    float freqHz   = 1000.0f;
    float gainDb   = 0.0f;
    float widthOct = 1.0f; // full width at half maximum, in octaves
};
constexpr int   maxManualBands = 8;
constexpr float maxManualGainDb = 12.0f;

/** Sum of the bands as a smooth curve (Gaussian in log-frequency) on the Signature grid. */
std::array<float, Signature::numPoints> manualCurveDb (const std::vector<ManualBand>&);

/** FIR length appropriate for a sample rate (keeps ~10 Hz resolution). */
int defaultFirLength (double sampleRate);

/** Latency in samples introduced by the FIR designed with these settings. */
int filterLatency (const MatchSettings&);

/** Correction curve in dB on the Signature grid: (reference - source), level-normalised,
    smoothed, scaled by `amount`, limited and range-masked. All zeros if either input is invalid. */
std::array<float, Signature::numPoints> computeCorrectionDb (const Signature& reference,
                                                            const Signature& source,
                                                            const MatchSettings&);

/** Designs the FIR (linear- or minimum-phase) realising a correction curve. */
std::vector<float> designFir (const std::array<float, Signature::numPoints>& correctionDb,
                              const MatchSettings&);
} // namespace sunmaster
