#pragma once
#include <algorithm>
#include <cmath>

// Pure C++ filter maths. No JUCE dependency, no allocations.
// The audio thread and the GUI curve both use makeCoeffs(), so the
// drawn curve is exactly the filter that is running.

namespace PEQ
{
enum FilterType { LowCut = 0, LowShelf, Bell, Notch, HighShelf, HighCut, NumFilterTypes };

constexpr int   numBands = 8;
constexpr float minFreq  = 20.0f;
constexpr float maxFreq  = 20000.0f;

struct Coeffs { double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0; };

inline bool typeUsesGain (int t) { return t == LowShelf || t == Bell || t == HighShelf; }

// RBJ audio-EQ-cookbook coefficients, normalised so a0 == 1.
inline Coeffs makeCoeffs (int type, double freq, double gainDb, double q, double fs)
{
    const double pi = 3.14159265358979323846;
    freq = std::clamp (freq, 5.0, fs * 0.49);
    q    = std::max (q, 0.05);
    if (! typeUsesGain (type)) gainDb = 0.0;

    const double w0    = 2.0 * pi * freq / fs;
    const double cw    = std::cos (w0);
    const double sw    = std::sin (w0);
    const double alpha = sw / (2.0 * q);
    const double A     = std::pow (10.0, gainDb / 40.0);

    double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;

    switch (type)
    {
        case LowCut: // 2nd-order high-pass
            b0 = (1.0 + cw) * 0.5;  b1 = -(1.0 + cw);  b2 = b0;
            a0 = 1.0 + alpha;       a1 = -2.0 * cw;    a2 = 1.0 - alpha;
            break;
        case HighCut: // 2nd-order low-pass
            b0 = (1.0 - cw) * 0.5;  b1 = 1.0 - cw;     b2 = b0;
            a0 = 1.0 + alpha;       a1 = -2.0 * cw;    a2 = 1.0 - alpha;
            break;
        case Notch:
            b0 = 1.0;               b1 = -2.0 * cw;    b2 = 1.0;
            a0 = 1.0 + alpha;       a1 = -2.0 * cw;    a2 = 1.0 - alpha;
            break;
        case LowShelf:
        {
            const double sq = 2.0 * std::sqrt (A) * alpha;
            b0 =        A * ((A + 1) - (A - 1) * cw + sq);
            b1 =  2.0 * A * ((A - 1) - (A + 1) * cw);
            b2 =        A * ((A + 1) - (A - 1) * cw - sq);
            a0 =             (A + 1) + (A - 1) * cw + sq;
            a1 = -2.0 *     ((A - 1) + (A + 1) * cw);
            a2 =             (A + 1) + (A - 1) * cw - sq;
            break;
        }
        case HighShelf:
        {
            const double sq = 2.0 * std::sqrt (A) * alpha;
            b0 =        A * ((A + 1) + (A - 1) * cw + sq);
            b1 = -2.0 * A * ((A - 1) + (A + 1) * cw);
            b2 =        A * ((A + 1) + (A - 1) * cw - sq);
            a0 =             (A + 1) - (A - 1) * cw + sq;
            a1 =  2.0 *     ((A - 1) - (A + 1) * cw);
            a2 =             (A + 1) - (A - 1) * cw - sq;
            break;
        }
        case Bell:
        default:
            b0 = 1.0 + alpha * A;   b1 = -2.0 * cw;    b2 = 1.0 - alpha * A;
            a0 = 1.0 + alpha / A;   a1 = -2.0 * cw;    a2 = 1.0 - alpha / A;
            break;
    }

    Coeffs c;
    c.b0 = b0 / a0;  c.b1 = b1 / a0;  c.b2 = b2 / a0;
    c.a1 = a1 / a0;  c.a2 = a2 / a0;
    return c;
}

inline double magnitudeSquared (const Coeffs& c, double f, double fs)
{
    const double pi = 3.14159265358979323846;
    const double w  = 2.0 * pi * f / fs;
    const double c1 = std::cos (w), c2 = std::cos (2.0 * w);
    const double num = c.b0 * c.b0 + c.b1 * c.b1 + c.b2 * c.b2
                     + 2.0 * (c.b0 * c.b1 + c.b1 * c.b2) * c1 + 2.0 * c.b0 * c.b2 * c2;
    const double den = 1.0 + c.a1 * c.a1 + c.a2 * c.a2
                     + 2.0 * (c.a1 + c.a1 * c.a2) * c1 + 2.0 * c.a2 * c2;
    return num / std::max (den, 1.0e-30);
}

inline double magnitudeDb (const Coeffs& c, double f, double fs)
{
    return 10.0 * std::log10 (std::max (magnitudeSquared (c, f, fs), 1.0e-20));
}

// Transposed direct form II, double precision, up to 2 channels.
struct Biquad
{
    Coeffs c;
    double z1[2] { 0.0, 0.0 };
    double z2[2] { 0.0, 0.0 };

    void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0.0; }

    inline float process (int ch, float x) noexcept
    {
        const double xi = (double) x;
        const double y  = c.b0 * xi + z1[ch];
        z1[ch] = c.b1 * xi - c.a1 * y + z2[ch];
        z2[ch] = c.b2 * xi - c.a2 * y;
        return (float) y;
    }
};
} // namespace PEQ
