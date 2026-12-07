#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "LookAndFeel.h"
#include "EQGraph.h"

//==============================================================================
class LogoComponent : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;
};

class LevelMeter : public juce::Component
{
public:
    void setLevelsDb (float l, float r) { dbL = l; dbR = r; repaint(); }
    void paint (juce::Graphics& g) override;
private:
    float dbL = -100.0f, dbR = -100.0f;
};

//==============================================================================
class PajakorvaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PajakorvaEditor (PajakorvaAudioProcessor&);
    ~PajakorvaEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt   = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt    = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt   = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void timerCallback() override;
    void bindBand (int b);
    void showSettings();
    void stepPreset (int delta);

    PajakorvaAudioProcessor& proc;
    PajakorvaLookAndFeel lnf;                // declared first: destroyed last

    LogoComponent logo;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, abBtn { "A" }, undoBtn { "UNDO" }, redoBtn { "REDO" },
                     settingsBtn { "SETTINGS" };
    juce::ToggleButton bypassBtn { "BYPASS" };

    EQGraph graph;

    std::array<juce::TextButton, PEQ::numBands> bandBtns;
    juce::Slider freqKnob, gainKnob, qKnob, inKnob, outKnob;
    juce::ComboBox typeBox;
    juce::ToggleButton activeBtn { "ACTIVE" };
    LevelMeter meter;

    juce::Rectangle<int> bottomArea, inLabel, outLabel, freqLabel, gainLabel, qLabel, bandTitle;
    int selectedBand = -1;
    float dbL = -100.0f, dbR = -100.0f;

    // attachments last: destroyed before the widgets they point to
    std::unique_ptr<SliderAtt> freqAtt, gainAtt, qAtt, inAtt, outAtt;
    std::unique_ptr<ComboAtt> typeAtt;
    std::unique_ptr<ButtonAtt> activeAtt, bypassAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PajakorvaEditor)
};
