#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "Biquad.h"
#include "Parameters.h"

class PajakorvaAudioProcessor : public juce::AudioProcessor
{
public:
    PajakorvaAudioProcessor();
    ~PajakorvaAudioProcessor() override = default;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PAJAKORVA EQ"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // The host only sees one program; the preset browser is handled inside the plugin UI
    // (some hosts call setCurrentProgram() on load, which would wipe the restored state).
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;
    juce::AudioProcessorParameter* getBypassParameter() const override;

    //==============================================================================
    // Presets / A-B (message thread only)
    static juce::StringArray getPresetNames();
    void loadPreset (int index);
    void toggleAB();
    int  getActiveSlot() const { return activeSlot; }

    // Analyzer FIFO (audio thread writes, GUI thread reads)
    int readAnalyzerSamples (float* dest, int maxNum);

    //==============================================================================
    juce::UndoManager undoManager;                 // must be declared before apvts
    juce::AudioProcessorValueTreeState apvts;

    struct BandParams
    {
        juce::RangedAudioParameter *freq = nullptr, *gain = nullptr, *q = nullptr, *type = nullptr, *on = nullptr;
        std::atomic<float> *rawFreq = nullptr, *rawGain = nullptr, *rawQ = nullptr, *rawType = nullptr, *rawOn = nullptr;
    };
    std::array<BandParams, PEQ::numBands> bandParams;

    std::atomic<float> *rawInGain = nullptr, *rawOutGain = nullptr, *rawBypass = nullptr, *rawAnalyzer = nullptr,
                       *rawAnalyzerPost = nullptr, *rawMemes = nullptr, *rawChaos = nullptr, *rawRange = nullptr;

    std::atomic<bool>   editorOpen { false };
    std::atomic<double> currentSampleRate { 44100.0 };
    std::atomic<float>  peakL { 0.0f }, peakR { 0.0f };   // GUI resets with exchange(0)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    static constexpr int chunkSize = 32;
    void processChunk (float* d0, float* d1, int numCh, int n, bool analyzerPost, bool pushAnalyzer);
    void pushToAnalyzer (const float* l, const float* r, int n);

    struct BandDSP
    {
        PEQ::Biquad filter;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> freqSm, qSm;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainSm, enSm;
        int  type = PEQ::Bell;
        bool dirty = true, active = false;
    };
    std::array<BandDSP, PEQ::numBands> bands;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> inGainSm, outGainSm, bypassSm;
    double sampleRate = 44100.0;

    static constexpr int analyzerFifoSize = 1 << 15;
    juce::AbstractFifo analyzerFifo { analyzerFifoSize };
    std::array<float, analyzerFifoSize> analyzerData {};

    juce::ValueTree abSlots[2];
    int activeSlot = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PajakorvaAudioProcessor)
};
