// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <cassert>
#include <cmath>
#include <complex>
#include <utility>
#include <vector>

namespace sunmaster
{
using Complex = std::complex<double>;

/** Minimal in-place radix-2 FFT (power-of-two sizes). No external dependencies. */
class FFT
{
public:
    explicit FFT (int size) : n (size), rev ((size_t) size), tw ((size_t) size / 2)
    {
        assert (size >= 2 && (size & (size - 1)) == 0);
        int bits = 0;
        while ((1 << bits) < size) ++bits;
        for (int i = 0; i < size; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b)
                if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            rev[(size_t) i] = r;
        }
        const double pi = std::acos (-1.0);
        for (int k = 0; k < size / 2; ++k)
            tw[(size_t) k] = std::polar (1.0, -2.0 * pi * k / size);
    }

    int size() const { return n; }

    void forward (Complex* d) const { run (d, false); }
    /** Inverse transform, scaled by 1/N. */
    void inverse (Complex* d) const { run (d, true); }

private:
    void run (Complex* d, bool inv) const
    {
        for (int i = 0; i < n; ++i)
            if (i < rev[(size_t) i]) std::swap (d[i], d[rev[(size_t) i]]);

        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    Complex w = tw[(size_t) (j * step)];
                    if (inv) w = std::conj (w);
                    const Complex u = d[i + j], v = d[i + j + half] * w;
                    d[i + j] = u + v;
                    d[i + j + half] = u - v;
                }
        }
        if (inv)
            for (int i = 0; i < n; ++i) d[i] /= (double) n;
    }

    int n;
    std::vector<int> rev;
    std::vector<Complex> tw;
};
} // namespace sunmaster
