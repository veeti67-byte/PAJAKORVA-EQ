#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include "PluginProcessor.h"
#include "SpectrumAnalyzer.h"
#include "MemeCharacters.h"

// Large frequency graph: meme world -> grid -> spectrum -> EQ curve -> nodes.
class EQGraph : public juce::Component, private juce::Timer
{
public:
    explicit EQGraph (PajakorvaAudioProcessor& p);
    ~EQGraph() override { stopTimer(); }

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    void setSelectedBand (int b);
    int  getSelectedBand() const { return selected; }
    std::function<void (int)> onSelectionChanged;

private:
    static constexpr int curvePoints = 400;

    struct BandState { bool on; int type; float freq, gain, q; };
    BandState readBand (int b) const;

    // coordinate mapping
    float freqToX (float f) const { return plot.getX() + plot.getWidth() * PEQ::freqToPos (f); }
    float xToFreq (float x) const { return PEQ::posToFreq ((x - plot.getX()) / plot.getWidth()); }
    float gainToY (float g) const { return plot.getCentreY() - g / rangeDb * plot.getHeight() * 0.5f; }
    float yToGain (float y) const { return (plot.getCentreY() - y) / (plot.getHeight() * 0.5f) * rangeDb; }
    juce::Point<float> nodePos (int b) const;
    int hitTest (juce::Point<float> p) const;

    void timerCallback() override;
    void computeCurves();
    void updateMemeInputs();
    void buildCurvePath (juce::Path& p, const std::array<float, curvePoints>& db) const;

    void drawGrid (juce::Graphics&);
    void drawSpectrum (juce::Graphics&);
    void drawCurves (juce::Graphics&);
    void drawNodes (juce::Graphics&);
    void drawTooltip (juce::Graphics&);

    void showBandMenu (int b);
    void showEmptyMenu (juce::Point<float> pos);
    void handleBandMenu (int b, int result, bool wasOn);
    void addBandAt (juce::Point<float> pos, int type);

    PajakorvaAudioProcessor& proc;
    SpectrumAnalyzer analyzer;
    MemeWorld meme;
    MemeInputs memeIn;

    juce::Rectangle<float> plot;
    float rangeDb = 12.0f;
    int selected = 2, hovered = -1, dragging = -1;
    bool dragUsesGain = false;
    juce::Point<float> dragStartMouse, dragStartNode;

    std::array<float, curvePoints> curveFreq, curveDb, selCurve, hovCurve;
    bool hovValid = false;
    juce::Path combinedPath, selPath, hovPath;

    std::array<float, PEQ::numBands> lastFreq {}, lastGain {}, lastQ {};
    float disturbance = 0.0f;
    juce::uint32 lastTick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EQGraph)
};
