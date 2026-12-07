#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

//==============================================================================
// Parameter layout
//==============================================================================
AudioProcessorValueTreeState::ParameterLayout PajakorvaAudioProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    for (int b = 0; b < PEQ::numBands; ++b)
    {
        const String n = "Band " + String (b + 1) + " ";

        NormalisableRange<float> fr (PEQ::minFreq, PEQ::maxFreq, 0.01f);
        fr.setSkewForCentre (1000.0f);
        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { PEQ::bandId (b, "freq"), 1 }, n + "Frequency", fr, PEQ::bandDefaults[b].freq, "Hz",
            AudioProcessorParameter::genericParameter,
            [] (float v, int) { return PEQ::freqToText (v); },
            [] (const String& s) { return PEQ::textToFreq (s); }));

        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { PEQ::bandId (b, "gain"), 1 }, n + "Gain", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, "dB",
            AudioProcessorParameter::genericParameter,
            [] (float v, int) { return PEQ::gainToText (v); },
            [] (const String& s) { return s.retainCharacters ("0123456789.-").getFloatValue(); }));

        NormalisableRange<float> qr (0.1f, 18.0f, 0.01f);
        qr.setSkewForCentre (1.0f);
        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { PEQ::bandId (b, "q"), 1 }, n + "Q", qr, 0.707f, "",
            AudioProcessorParameter::genericParameter,
            [] (float v, int) { return String (v, 2); },
            [] (const String& s) { return s.getFloatValue(); }));

        layout.add (std::make_unique<AudioParameterChoice> (
            ParameterID { PEQ::bandId (b, "type"), 1 }, n + "Type", PEQ::typeNames(), PEQ::bandDefaults[b].type));

        layout.add (std::make_unique<AudioParameterBool> (
            ParameterID { PEQ::bandId (b, "on"), 1 }, n + "Enabled", true));
    }

    auto gainText = [] (float v, int) { return PEQ::gainToText (v); };
    auto gainFromText = [] (const String& s) { return s.retainCharacters ("0123456789.-").getFloatValue(); };

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { PEQ::ID::inGain, 1 }, "Input Gain",
        NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, "dB", AudioProcessorParameter::genericParameter, gainText, gainFromText));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { PEQ::ID::outGain, 1 }, "Output Gain",
        NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, "dB", AudioProcessorParameter::genericParameter, gainText, gainFromText));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { PEQ::ID::bypass, 1 }, "Bypass", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { PEQ::ID::analyzer, 1 }, "Spectrum Analyzer", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { PEQ::ID::analyzerPost, 1 }, "Analyzer Post-EQ", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { PEQ::ID::memes, 1 }, "Meme Characters", true));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { PEQ::ID::chaos, 1 }, "Chaos Level",
        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.7f));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { PEQ::ID::range, 1 }, "Graph Range",
        StringArray { "6 dB", "12 dB", "18 dB", "24 dB" }, 1));

    return layout;
}

//==============================================================================
PajakorvaAudioProcessor::PajakorvaAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "PARAMS", createLayout())
{
    for (int b = 0; b < PEQ::numBands; ++b)
    {
        auto& bp = bandParams[(size_t) b];
        bp.freq = apvts.getParameter (PEQ::bandId (b, "freq"));
        bp.gain = apvts.getParameter (PEQ::bandId (b, "gain"));
        bp.q    = apvts.getParameter (PEQ::bandId (b, "q"));
        bp.type = apvts.getParameter (PEQ::bandId (b, "type"));
        bp.on   = apvts.getParameter (PEQ::bandId (b, "on"));
        bp.rawFreq = apvts.getRawParameterValue (PEQ::bandId (b, "freq"));
        bp.rawGain = apvts.getRawParameterValue (PEQ::bandId (b, "gain"));
        bp.rawQ    = apvts.getRawParameterValue (PEQ::bandId (b, "q"));
        bp.rawType = apvts.getRawParameterValue (PEQ::bandId (b, "type"));
        bp.rawOn   = apvts.getRawParameterValue (PEQ::bandId (b, "on"));
    }
    rawInGain       = apvts.getRawParameterValue (PEQ::ID::inGain);
    rawOutGain      = apvts.getRawParameterValue (PEQ::ID::outGain);
    rawBypass       = apvts.getRawParameterValue (PEQ::ID::bypass);
    rawAnalyzer     = apvts.getRawParameterValue (PEQ::ID::analyzer);
    rawAnalyzerPost = apvts.getRawParameterValue (PEQ::ID::analyzerPost);
    rawMemes        = apvts.getRawParameterValue (PEQ::ID::memes);
    rawChaos        = apvts.getRawParameterValue (PEQ::ID::chaos);
    rawRange        = apvts.getRawParameterValue (PEQ::ID::range);
}

AudioProcessorParameter* PajakorvaAudioProcessor::getBypassParameter() const
{
    return apvts.getParameter (PEQ::ID::bypass);
}

bool PajakorvaAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

//==============================================================================
// Audio
//==============================================================================
void PajakorvaAudioProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    currentSampleRate.store (sr);

    inGainSm.reset (sr, 0.02);
    outGainSm.reset (sr, 0.02);
    bypassSm.reset (sr, 0.01);
    inGainSm.setCurrentAndTargetValue (Decibels::decibelsToGain (rawInGain->load()));
    outGainSm.setCurrentAndTargetValue (Decibels::decibelsToGain (rawOutGain->load()));
    bypassSm.setCurrentAndTargetValue (rawBypass->load() > 0.5f ? 1.0f : 0.0f);

    for (int b = 0; b < PEQ::numBands; ++b)
    {
        auto& bs = bands[(size_t) b];
        const auto& bp = bandParams[(size_t) b];
        bs.freqSm.reset (sr, 0.03);  bs.qSm.reset (sr, 0.03);
        bs.gainSm.reset (sr, 0.03);  bs.enSm.reset (sr, 0.015);
        bs.freqSm.setCurrentAndTargetValue (bp.rawFreq->load());
        bs.qSm.setCurrentAndTargetValue    (bp.rawQ->load());
        bs.gainSm.setCurrentAndTargetValue (bp.rawGain->load());
        bs.enSm.setCurrentAndTargetValue   (bp.rawOn->load() > 0.5f ? 1.0f : 0.0f);
        bs.type   = (int) std::lround (bp.rawType->load());
        bs.dirty  = true;
        bs.active = false;
        bs.filter.reset();
    }
}

void PajakorvaAudioProcessor::pushToAnalyzer (const float* l, const float* r, int n)
{
    float mono[chunkSize];
    for (int i = 0; i < n; ++i)
        mono[i] = r != nullptr ? 0.5f * (l[i] + r[i]) : l[i];

    int s1, sz1, s2, sz2;
    analyzerFifo.prepareToWrite (n, s1, sz1, s2, sz2);
    if (sz1 + sz2 < n)
        return; // GUI is not keeping up: drop, never block

    std::copy (mono, mono + sz1, analyzerData.begin() + s1);
    if (sz2 > 0)
        std::copy (mono + sz1, mono + sz1 + sz2, analyzerData.begin() + s2);
    analyzerFifo.finishedWrite (sz1 + sz2);
}

int PajakorvaAudioProcessor::readAnalyzerSamples (float* dest, int maxNum)
{
    const int n = jmin (maxNum, analyzerFifo.getNumReady());
    if (n <= 0)
        return 0;
    int s1, sz1, s2, sz2;
    analyzerFifo.prepareToRead (n, s1, sz1, s2, sz2);
    std::copy (analyzerData.begin() + s1, analyzerData.begin() + s1 + sz1, dest);
    if (sz2 > 0)
        std::copy (analyzerData.begin() + s2, analyzerData.begin() + s2 + sz2, dest + sz1);
    analyzerFifo.finishedRead (sz1 + sz2);
    return sz1 + sz2;
}

void PajakorvaAudioProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    const int totalIn  = getTotalNumInputChannels();
    const int totalOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int ch = totalIn; ch < totalOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    const int numCh = jmin (totalIn, totalOut, 2);
    if (numCh <= 0 || numSamples <= 0)
        return;

    // -- read parameter targets once per block (lock-free atomics only) --
    inGainSm.setTargetValue  (Decibels::decibelsToGain (rawInGain->load()));
    outGainSm.setTargetValue (Decibels::decibelsToGain (rawOutGain->load()));
    bypassSm.setTargetValue  (rawBypass->load() > 0.5f ? 1.0f : 0.0f);

    for (int b = 0; b < PEQ::numBands; ++b)
    {
        auto& bs = bands[(size_t) b];
        const auto& bp = bandParams[(size_t) b];
        const int t = (int) std::lround (bp.rawType->load());
        if (t != bs.type) { bs.type = t; bs.dirty = true; }
        bs.freqSm.setTargetValue (bp.rawFreq->load());
        bs.gainSm.setTargetValue (bp.rawGain->load());
        bs.qSm.setTargetValue    (bp.rawQ->load());
        bs.enSm.setTargetValue   (bp.rawOn->load() > 0.5f ? 1.0f : 0.0f);
    }

    const bool analyzerPost = rawAnalyzerPost->load() > 0.5f;
    const bool pushAnalyzer = editorOpen.load();

    float* ch0 = buffer.getWritePointer (0);
    float* ch1 = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int start = 0; start < numSamples; start += chunkSize)
    {
        const int n = jmin (chunkSize, numSamples - start);
        processChunk (ch0 + start, ch1 != nullptr ? ch1 + start : nullptr, numCh, n, analyzerPost, pushAnalyzer);
    }

    const float pl = buffer.getMagnitude (0, 0, numSamples);
    const float pr = numCh > 1 ? buffer.getMagnitude (1, 0, numSamples) : pl;
    peakL.store (jmax (peakL.load(), pl));
    peakR.store (jmax (peakR.load(), pr));
}

void PajakorvaAudioProcessor::processChunk (float* d0, float* d1, int numCh, int n, bool analyzerPost, bool pushAnalyzer)
{
    float* d[2] = { d0, d1 };

    // dry copy for the click-free global bypass crossfade
    float dry[2][chunkSize];
    for (int c = 0; c < numCh; ++c)
        std::copy (d[c], d[c] + n, dry[c]);

    auto applyRamp = [&] (float g0, float g1)
    {
        for (int c = 0; c < numCh; ++c)
        {
            if (g0 == g1)
            {
                if (g0 != 1.0f)
                    for (int i = 0; i < n; ++i) d[c][i] *= g0;
            }
            else
            {
                const float inc = (g1 - g0) / (float) n;
                float g = g0;
                for (int i = 0; i < n; ++i) { g += inc; d[c][i] *= g; }
            }
        }
    };

    // 1. input gain
    { const float g0 = inGainSm.getCurrentValue(); applyRamp (g0, inGainSm.skip (n)); }

    if (pushAnalyzer && ! analyzerPost)
        pushToAnalyzer (d[0], d[1], n);

    // 2. eight bands
    for (int b = 0; b < PEQ::numBands; ++b)
    {
        auto& bs = bands[(size_t) b];

        const bool smoothingNow = bs.freqSm.isSmoothing() || bs.gainSm.isSmoothing() || bs.qSm.isSmoothing();
        const float f  = bs.freqSm.skip (n);
        const float g  = bs.gainSm.skip (n);
        const float q  = bs.qSm.skip (n);
        const float m0 = bs.enSm.getCurrentValue();
        const float m1 = bs.enSm.skip (n);

        if (m0 <= 0.0f && m1 <= 0.0f)
        {
            if (bs.active) { bs.filter.reset(); bs.active = false; }
            continue;
        }
        if (! bs.active) { bs.filter.reset(); bs.active = true; bs.dirty = true; }

        if (smoothingNow || bs.dirty)
        {
            bs.filter.c = PEQ::makeCoeffs (bs.type, f, g, q, sampleRate);
            bs.dirty = false;
        }

        const bool blend = (m0 < 1.0f || m1 < 1.0f);
        for (int c = 0; c < numCh; ++c)
        {
            float* x = d[c];
            if (! blend)
                for (int i = 0; i < n; ++i)
                    x[i] = bs.filter.process (c, x[i]);
            else
                for (int i = 0; i < n; ++i)
                {
                    const float in = x[i];
                    const float y = bs.filter.process (c, in);
                    const float m = m0 + (m1 - m0) * (float) (i + 1) / (float) n;
                    x[i] = in + m * (y - in);
                }
        }
    }

    if (pushAnalyzer && analyzerPost)
        pushToAnalyzer (d[0], d[1], n);

    // 3. output gain
    { const float g0 = outGainSm.getCurrentValue(); applyRamp (g0, outGainSm.skip (n)); }

    // 4. global bypass crossfade
    {
        const float b0 = bypassSm.getCurrentValue();
        const float b1 = bypassSm.skip (n);
        if (b0 > 0.0f || b1 > 0.0f)
            for (int c = 0; c < numCh; ++c)
                for (int i = 0; i < n; ++i)
                {
                    const float bb = b0 + (b1 - b0) * (float) (i + 1) / (float) n;
                    d[c][i] += bb * (dry[c][i] - d[c][i]);
                }
    }
}

//==============================================================================
// Presets
//==============================================================================
namespace
{
struct PresetBand { int band, type; float freq, gain, q; bool on; };
struct Preset { const char* name; std::vector<PresetBand> bands; float inGain; };

const std::vector<Preset>& presets()
{
    using namespace PEQ;
    static const std::vector<Preset> p = {
        { "Init (Flat)", {}, 0.0f },
        { "Bass Goblin", { { 0, LowShelf, 85.0f, 9.0f, 0.7f, true }, { 1, Bell, 260.0f, -3.0f, 1.2f, true } }, 0.0f },
        { "Vocal Air Fryer", { { 0, LowCut, 90.0f, 0.0f, 0.71f, true }, { 2, Bell, 300.0f, -3.0f, 1.0f, true },
                               { 5, Bell, 3500.0f, 3.0f, 1.0f, true }, { 7, HighShelf, 10000.0f, 4.5f, 0.7f, true } }, 0.0f },
        { "Telephone From 2003", { { 0, LowCut, 400.0f, 0.0f, 0.9f, true }, { 7, HighCut, 3400.0f, 0.0f, 0.9f, true },
                                   { 4, Bell, 1500.0f, 6.0f, 1.0f, true } }, 0.0f },
        { "Mud Be Gone", { { 0, LowCut, 30.0f, 0.0f, 0.71f, true }, { 1, Bell, 220.0f, -5.0f, 0.9f, true },
                           { 2, Bell, 450.0f, -3.0f, 1.5f, true } }, 0.0f },
        { "Ear Tickler", { { 5, Bell, 3000.0f, 5.0f, 0.8f, true }, { 7, HighShelf, 8000.0f, 10.0f, 0.7f, true } }, -3.0f },
        { "Smiley Face", { { 0, LowShelf, 100.0f, 6.0f, 0.7f, true }, { 3, Bell, 500.0f, -4.0f, 0.8f, true },
                           { 7, HighShelf, 7000.0f, 6.0f, 0.7f, true } }, 0.0f },
        { "Sleepy Highs", { { 7, HighShelf, 6000.0f, -12.0f, 0.7f, true }, { 6, HighCut, 14000.0f, 0.0f, 0.71f, true } }, 0.0f },
        { "LOUDNESS DISASTER", { { 0, LowShelf, 60.0f, 18.0f, 0.7f, true }, { 3, Bell, 1000.0f, 12.0f, 0.5f, true },
                                 { 7, HighShelf, 9000.0f, 18.0f, 0.7f, true } }, -12.0f },
    };
    return p;
}

void oneShot (RangedAudioParameter* p, float plain)
{
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (plain));
    p->endChangeGesture();
}
void toDefault (RangedAudioParameter* p)
{
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->getDefaultValue());
    p->endChangeGesture();
}
} // namespace

StringArray PajakorvaAudioProcessor::getPresetNames()
{
    StringArray s;
    for (auto& p : presets()) s.add (p.name);
    return s;
}

void PajakorvaAudioProcessor::loadPreset (int index)
{
    if (! isPositiveAndBelow (index, (int) presets().size()))
        return;

    const auto& pr = presets()[(size_t) index];
    undoManager.beginNewTransaction();

    for (auto& bp : bandParams)
        for (auto* p : { bp.freq, bp.gain, bp.q, bp.type, bp.on })
            toDefault (p);

    for (auto& pb : pr.bands)
    {
        auto& bp = bandParams[(size_t) pb.band];
        oneShot (bp.type, (float) pb.type);
        oneShot (bp.freq, pb.freq);
        oneShot (bp.gain, pb.gain);
        oneShot (bp.q, pb.q);
        oneShot (bp.on, pb.on ? 1.0f : 0.0f);
    }
    oneShot (apvts.getParameter (PEQ::ID::inGain), pr.inGain);
}

void PajakorvaAudioProcessor::toggleAB()
{
    abSlots[activeSlot] = apvts.copyState();
    activeSlot = 1 - activeSlot;
    if (abSlots[activeSlot].isValid())
        apvts.replaceState (abSlots[activeSlot].createCopy());
    undoManager.clearUndoHistory();
}

//==============================================================================
// State
//==============================================================================
void PajakorvaAudioProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void PajakorvaAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (ValueTree::fromXml (*xml));
            undoManager.clearUndoHistory();
        }
}

AudioProcessorEditor* PajakorvaAudioProcessor::createEditor()
{
    return new PajakorvaEditor (*this);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PajakorvaAudioProcessor();
}
