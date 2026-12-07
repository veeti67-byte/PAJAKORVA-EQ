#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include "PluginProcessor.h"

// Runs on the GUI thread only. Pulls samples from the processor's lock-free FIFO,
// does a windowed FFT, maps the bins onto a log-frequency axis and smooths in time.
class SpectrumAnalyzer
{
public:
    static constexpr int fftOrder  = 12;
    static constexpr int fftSize   = 1 << fftOrder;
    static constexpr int numPoints = 320;

    SpectrumAnalyzer()
        : fft (fftOrder),
          window ((size_t) fftSize, juce::dsp::WindowingFunction<float>::hann, false)
    {
        history.fill (0.0f);
        fftData.fill (0.0f);
        binPower.fill (0.0f);
        smoothed.fill (-120.0f);
        for (int i = 0; i < numPoints; ++i)
            tilt[(size_t) i] = 4.5f * std::log2 (pointFreq (i) / 1000.0f);   // +4.5 dB/oct, Pro-Q style slope
    }

    static float pointFreq (int i)
    {
        return PEQ::posToFreq ((float) i / (float) (numPoints - 1));
    }

    void update (PajakorvaAudioProcessor& proc)
    {
        const float sr = (float) proc.currentSampleRate.load();

        float scratch[2048];
        const int n = proc.readAnalyzerSamples (scratch, 2048);

        if (n > 0)
        {
            shiftIn (scratch, n);
            gotData = true;
        }
        else if (gotData)
        {
            // audio stopped: let the display fall away instead of freezing
            static const float zeros[1024] = {};
            shiftIn (zeros, 1024);
        }
        else
            return;

        std::copy (history.begin(), history.end(), fftData.begin());
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
        window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (fftData.data());

        const float norm = 4.0f / (float) fftSize;      // Hann window, full-scale sine -> 0 dB
        for (int i = 0; i < fftSize / 2; ++i)
        {
            const float a = fftData[(size_t) i] * norm;
            binPower[(size_t) i] = a * a;
        }

        const float binHz = sr / (float) fftSize;
        const float halfStep = std::pow (maxFreqRatio, 0.5f / (float) (numPoints - 1));

        for (int k = 0; k < numPoints; ++k)
        {
            const float fc = pointFreq (k);
            const float bLo = (fc / halfStep) / binHz, bHi = (fc * halfStep) / binHz;
            float db;

            if (bHi - bLo < 1.0f)
            {
                const float pos = juce::jlimit (1.0f, (float) (fftSize / 2 - 2), fc / binHz);
                const int i0 = (int) pos;
                const float fr = pos - (float) i0;
                const float p = binPower[(size_t) i0] * (1.0f - fr) + binPower[(size_t) i0 + 1] * fr;
                db = 10.0f * std::log10 (std::max (p, 1.0e-12f));
            }
            else
            {
                const int i0 = std::max (1, (int) std::ceil (bLo));
                const int i1 = std::min (fftSize / 2 - 1, (int) std::floor (bHi));
                float sum = 0.0f;
                for (int i = i0; i <= i1; ++i) sum += binPower[(size_t) i];
                const float avg = sum / (float) std::max (1, i1 - i0 + 1);
                db = 10.0f * std::log10 (std::max (avg, 1.0e-12f));
            }

            float& s = smoothed[(size_t) k];
            db = std::max (db, -120.0f);
            s += (db - s) * (db > s ? 0.55f : 0.14f);       // fast attack, slower release
        }
    }

    // smoothed level with the +4.5 dB/oct display tilt applied
    float getTiltedDb (int i) const { return smoothed[(size_t) i] + tilt[(size_t) i]; }

    // 0..1 loudness of a frequency region (used to drive the characters)
    float regionEnergy (float fLo, float fHi) const
    {
        const int i0 = juce::jlimit (0, numPoints - 1, juce::roundToInt (PEQ::freqToPos (fLo) * (float) (numPoints - 1)));
        const int i1 = juce::jlimit (i0, numPoints - 1, juce::roundToInt (PEQ::freqToPos (fHi) * (float) (numPoints - 1)));
        float sum = 0.0f;
        for (int i = i0; i <= i1; ++i) sum += getTiltedDb (i);
        const float avg = sum / (float) (i1 - i0 + 1);
        return juce::jlimit (0.0f, 1.0f, (avg + 85.0f) / 45.0f);
    }

private:
    static constexpr float maxFreqRatio = 1000.0f; // 20 Hz .. 20 kHz

    void shiftIn (const float* src, int count)
    {
        if (count >= fftSize)
            std::copy (src + count - fftSize, src + count, history.begin());
        else
        {
            std::move (history.begin() + count, history.end(), history.begin());
            std::copy (src, src + count, history.end() - count);
        }
    }

    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;
    std::array<float, fftSize> history;
    std::array<float, fftSize * 2> fftData;
    std::array<float, fftSize / 2> binPower;
    std::array<float, numPoints> smoothed, tilt;
    bool gotData = false;
};
