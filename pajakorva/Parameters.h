#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Biquad.h"

namespace PEQ
{
inline const juce::StringArray& typeNames()
{
    static const juce::StringArray n { "Low Cut", "Low Shelf", "Bell", "Notch", "High Shelf", "High Cut" };
    return n;
}

// per band ids: b1_freq, b1_gain, b1_q, b1_type, b1_on
inline juce::String bandId (int band, const juce::String& suffix)
{
    return "b" + juce::String (band + 1) + "_" + suffix;
}

struct BandDefault { int type; float freq; };
inline constexpr BandDefault bandDefaults[numBands] = {
    { LowShelf,  80.0f }, { Bell,  180.0f }, { Bell,  400.0f }, { Bell,   900.0f },
    { Bell,    2000.0f }, { Bell, 4500.0f }, { Bell, 9000.0f }, { HighShelf, 14000.0f }
};

inline juce::Colour bandColour (int i)
{
    static const juce::uint32 c[numBands] = {
        0xffff4d6d, 0xffff9f1c, 0xffffe14a, 0xff7bf000,
        0xff00f5d4, 0xff4cc9f0, 0xff9b6bff, 0xffff5ef0 };
    return juce::Colour (c[juce::jlimit (0, numBands - 1, i)]);
}

namespace ID
{
    inline const char* inGain       = "in_gain";
    inline const char* outGain      = "out_gain";
    inline const char* bypass       = "bypass";
    inline const char* analyzer     = "analyzer";
    inline const char* analyzerPost = "analyzer_post";
    inline const char* memes        = "memes";
    inline const char* chaos        = "chaos";
    inline const char* range        = "range";
}

inline float graphRangeDb (int choiceIndex)
{
    static const float r[] = { 6.0f, 12.0f, 18.0f, 24.0f };
    return r[juce::jlimit (0, 3, choiceIndex)];
}

// 20 Hz .. 20 kHz  <->  0 .. 1 (logarithmic)
inline float freqToPos (float f)
{
    return std::log (juce::jlimit (minFreq, maxFreq, f) / minFreq) / std::log (maxFreq / minFreq);
}
inline float posToFreq (float p)
{
    return minFreq * std::pow (maxFreq / minFreq, juce::jlimit (0.0f, 1.0f, p));
}

inline juce::String freqToText (float f)
{
    if (f >= 10000.0f) return juce::String (f / 1000.0f, 1) + " kHz";
    if (f >= 1000.0f)  return juce::String (f / 1000.0f, 2) + " kHz";
    if (f >= 100.0f)   return juce::String (juce::roundToInt (f)) + " Hz";
    return juce::String (f, 1) + " Hz";
}

inline float textToFreq (const juce::String& s)
{
    auto t = s.trim().toLowerCase();
    float v = t.retainCharacters ("0123456789.").getFloatValue();
    if (t.contains ("k")) v *= 1000.0f;
    return v;
}

inline juce::String gainToText (float g)
{
    return (g > 0.005f ? "+" : "") + juce::String (g, 1) + " dB";
}
} // namespace PEQ
