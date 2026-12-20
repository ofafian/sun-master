// SPDX-License-Identifier: AGPL-3.0-or-later
#include "MatchFilter.h"
#include "FFT.h"
#include <algorithm>

namespace sunmaster
{
using Curve = std::array<float, Signature::numPoints>;

int defaultFirLength (double sr) { return sr <= 50000.0 ? 4096 : sr <= 100000.0 ? 8192 : 16384; }

int filterLatency (const MatchSettings& s) { return s.linearPhase ? s.firLength / 2 : 0; }

static void boxSmooth (Curve& c, int width)
{
    if (width < 2) return;
    Curve out {};
    const int half = width / 2, n = Signature::numPoints;
    for (int i = 0; i < n; ++i)
    {
        double sum = 0; int cnt = 0;
        for (int j = std::max (0, i - half); j <= std::min (n - 1, i + half); ++j) { sum += c[(size_t) j]; ++cnt; }
        out[(size_t) i] = (float) (sum / cnt);
    }
    c = out;
}

Curve computeCorrectionDb (const Signature& ref, const Signature& src, const MatchSettings& s)
{
    Curve d {};
    if (! ref.valid || ! src.valid) return d;

    const int n = Signature::numPoints;

    // range mask: 1 inside [low, high], raised-cosine fade over 1/3 octave outside
    Curve mask {};
    const double fade = 1.0 / 3.0, pi = std::acos (-1.0);
    for (int i = 0; i < n; ++i)
    {
        const double f = Signature::freqAt (i);
        double dist = 0.0;
        if (f < s.lowLimitHz)       dist = std::log2 (s.lowLimitHz / f);
        else if (f > s.highLimitHz) dist = std::log2 (f / s.highLimitHz);
        mask[(size_t) i] = dist >= fade ? 0.0f : (float) (0.5 + 0.5 * std::cos (pi * dist / fade));
    }

    // difference, with its mean removed over the matched range so overall level is untouched
    double mean = 0, wsum = 0;
    for (int i = 0; i < n; ++i)
    {
        d[(size_t) i] = ref.dB[(size_t) i] - src.dB[(size_t) i];
        mean += d[(size_t) i] * mask[(size_t) i];
        wsum += mask[(size_t) i];
    }
    mean = wsum > 0 ? mean / wsum : 0.0;
    for (auto& v : d) v -= (float) mean;

    const int w = std::max (1, (int) std::lround (s.smoothingOct / Signature::octaveStep()));
    boxSmooth (d, w);
    boxSmooth (d, w);

    for (int i = 0; i < n; ++i)
    {
        float v = d[(size_t) i] * s.amount;
        v = std::clamp (v, -s.maxCutDb, s.maxBoostDb);
        d[(size_t) i] = v;
    }
    boxSmooth (d, 5); // round off the corners the limiter created
    for (int i = 0; i < n; ++i) d[(size_t) i] *= mask[(size_t) i];
    return d;
}

std::array<float, Signature::numPoints> manualCurveDb (const std::vector<ManualBand>& bands)
{
    Curve out {};
    for (const auto& b : bands)
    {
        if (b.freqHz <= 0.0f || b.widthOct <= 0.0f) continue;
        for (int i = 0; i < Signature::numPoints; ++i)
        {
            const double x = std::log2 (Signature::freqAt (i) / b.freqHz) / b.widthOct;
            out[(size_t) i] += (float) (b.gainDb * std::exp (-4.0 * std::log (2.0) * x * x)); // 50 % at +-width/2
        }
    }
    return out;
}

std::vector<float> designFir (const Curve& corrDb, const MatchSettings& s)
{
    const int N = s.firLength;
    const double pi = std::acos (-1.0);
    std::vector<float> fir ((size_t) N, 0.0f);

    if (s.linearPhase)
    {
        FFT fft (N);
        std::vector<Complex> h ((size_t) N);
        for (int k = 0; k <= N / 2; ++k)
        {
            const double g = std::pow (10.0, Signature::interpolate (corrDb, k * s.sampleRate / N) / 20.0);
            h[(size_t) k] = g;
            if (k > 0 && k < N / 2) h[(size_t) (N - k)] = g;
        }
        fft.inverse (h.data()); // zero-phase impulse response, centred on index 0
        for (int i = 0; i < N; ++i)
        {
            const double win = 0.42 - 0.5 * std::cos (2 * pi * i / (N - 1)) + 0.08 * std::cos (4 * pi * i / (N - 1));
            fir[(size_t) i] = (float) (h[(size_t) ((i - N / 2 + N) % N)].real() * win);
        }
    }
    else
    {
        // minimum phase via the real cepstrum, at 4x oversampled FFT size to limit aliasing
        const int M = 4 * N;
        FFT fft (M);
        std::vector<Complex> c ((size_t) M);
        for (int k = 0; k <= M / 2; ++k)
        {
            const double lg = Signature::interpolate (corrDb, k * s.sampleRate / M) / 20.0 * std::log (10.0);
            c[(size_t) k] = lg;
            if (k > 0 && k < M / 2) c[(size_t) (M - k)] = lg;
        }
        fft.inverse (c.data());
        for (int i = 1; i < M / 2; ++i) c[(size_t) i] *= 2.0;
        for (int i = M / 2 + 1; i < M; ++i) c[(size_t) i] = 0.0;
        fft.forward (c.data());
        for (auto& v : c) v = std::exp (v);
        fft.inverse (c.data());
        const int fadeStart = N * 3 / 4;
        for (int i = 0; i < N; ++i)
        {
            double win = 1.0;
            if (i >= fadeStart) win = 0.5 + 0.5 * std::cos (pi * (i - fadeStart) / (N - fadeStart));
            fir[(size_t) i] = (float) (c[(size_t) i].real() * win);
        }
    }
    return fir;
}
} // namespace sunmaster
