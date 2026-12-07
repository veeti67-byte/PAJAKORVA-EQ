#include "PluginEditor.h"
#include "Assets.h"

using namespace juce;

//==============================================================================
// Logo
//==============================================================================
void LogoComponent::paint (Graphics& g)
{
    const float t = (float) Time::getMillisecondCounterHiRes() * 0.001f;
    auto b = getLocalBounds().toFloat();
    const auto full = b;
    auto textArea = b.removeFromTop (b.getHeight() * 0.74f).reduced (2.0f, 1.0f);

    GlyphArrangement ga;
    ga.addLineOfText (Font ("Impact", 40.0f, Font::plain), "PAJAKORVA EQ", 0.0f, 40.0f);
    Path p;
    ga.createPath (p);
    p.applyTransform (p.getTransformToScaleToFit (textArea.reduced (4.0f, 2.0f), true, Justification::centredLeft));
    const float textRight = p.getBounds().getRight();

    Graphics::ScopedSaveState ss (g);
    const auto c = textArea.getCentre();
    g.addTransform (AffineTransform::rotation (-0.035f + 0.015f * std::sin (t * 2.0f), c.x, c.y));

    g.setColour (Colour (0xff000000).withAlpha (0.8f));
    g.fillPath (p, AffineTransform::translation (3.0f, 3.0f));
    g.setGradientFill (ColourGradient (Colour (0xff9dff3a), textArea.getX(), textArea.getY(),
                                       Colour (0xffff3cac), textArea.getRight(), textArea.getBottom(), false));
    g.fillPath (p);
    g.setColour (Colour (0xff120d20));
    g.strokePath (p, PathStrokeType (1.6f));

    // Pajakorva Boyz badge, to the right of the title
    if (const auto& logo = Assets::logo(); logo.isValid())
    {
        const float lh = full.getHeight();
        const float lw = lh * (float) logo.getWidth() / (float) logo.getHeight();
        const float lx = jmin (textRight + 14.0f, full.getRight() - lw);
        const Point<float> lc (lx + lw * 0.5f, full.getCentreY());

        Graphics::ScopedSaveState badge (g);
        g.addTransform (AffineTransform::rotation (0.07f - 0.03f * std::sin (t * 2.0f), lc.x, lc.y));   // tilts the other way from the title
        g.drawImage (logo, Rectangle<float> (lx, full.getY(), lw, lh));
    }

    g.setColour (Colours::white.withAlpha (0.55f));
    g.setFont (Font (11.0f, Font::italic));
    g.drawText ("the parametric ear destroyer", b.reduced (6.0f, 0.0f), Justification::centredLeft, false);
}

//==============================================================================
// Meter
//==============================================================================
void LevelMeter::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const float gap = 4.0f;
    const float w = (r.getWidth() - gap) * 0.5f;

    auto bar = [&] (Rectangle<float> area, float db)
    {
        g.setColour (Colour (0xff0f0a1c));
        g.fillRoundedRectangle (area, 3.0f);
        const float t = jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);       // -60 .. +6 dB
        auto fill = area.withTop (area.getBottom() - area.getHeight() * t);
        ColourGradient grad (Colour (0xffff3c4a), 0.0f, area.getY(), Colour (0xff9dff3a), 0.0f, area.getBottom(), false);
        grad.addColour (0.18, Colour (0xffffe14a));
        g.setGradientFill (grad);
        g.fillRoundedRectangle (fill, 3.0f);
        g.setColour (Colour (0xff3a2c5c));
        g.drawRoundedRectangle (area, 3.0f, 1.0f);
    };
    bar (r.removeFromLeft (w), dbL);
    r.removeFromLeft (gap);
    bar (r, dbR);
}

//==============================================================================
// Settings popup
//==============================================================================
class SettingsPanel : public Component
{
public:
    explicit SettingsPanel (PajakorvaAudioProcessor& p)
    {
        setLookAndFeel (&lnf);   // the call-out lives on the desktop, so it needs its own look
        auto setup = [this] (ToggleButton& b, const String& text) { b.setButtonText (text); addAndMakeVisible (b); };
        setup (spectrum, "SPECTRUM ANALYZER");
        setup (post, "ANALYZE POST-EQ");
        setup (memes, "MEME CHARACTERS");

        chaos.setSliderStyle (Slider::LinearHorizontal);
        chaos.setTextBoxStyle (Slider::TextBoxRight, false, 48, 20);
        addAndMakeVisible (chaos);
        rangeBox.addItemList ({ "+/- 6 dB", "+/- 12 dB", "+/- 18 dB", "+/- 24 dB" }, 1);
        addAndMakeVisible (rangeBox);

        for (auto* l : { &chaosLabel, &rangeLabel })
        {
            l->setFont (Font (13.0f, Font::bold));
            addAndMakeVisible (l);
        }
        chaosLabel.setText ("CHAOS LEVEL", dontSendNotification);
        rangeLabel.setText ("GRAPH RANGE", dontSendNotification);

        auto& a = p.apvts;
        spectrumAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (a, PEQ::ID::analyzer, spectrum);
        postAtt     = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (a, PEQ::ID::analyzerPost, post);
        memesAtt    = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (a, PEQ::ID::memes, memes);
        chaosAtt    = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (a, PEQ::ID::chaos, chaos);
        rangeAtt    = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (a, PEQ::ID::range, rangeBox);
        setSize (280, 250);
    }

    ~SettingsPanel() override { setLookAndFeel (nullptr); }

    void paint (Graphics& g) override
    {
        g.fillAll (Colour (0xff1a1230));
        g.setColour (Colour (0xffff3c9a));
        g.drawRect (getLocalBounds(), 2);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (14);
        for (auto* b : { &spectrum, &post, &memes })
        {
            b->setBounds (r.removeFromTop (30));
            r.removeFromTop (6);
        }
        chaosLabel.setBounds (r.removeFromTop (18));
        chaos.setBounds (r.removeFromTop (28));
        r.removeFromTop (6);
        rangeLabel.setBounds (r.removeFromTop (18));
        rangeBox.setBounds (r.removeFromTop (28));
    }

private:
    PajakorvaLookAndFeel lnf;
    ToggleButton spectrum, post, memes;
    Slider chaos;
    ComboBox rangeBox;
    Label chaosLabel, rangeLabel;
    std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> spectrumAtt, postAtt, memesAtt;
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> chaosAtt;
    std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> rangeAtt;
};

//==============================================================================
// Editor
//==============================================================================
PajakorvaEditor::PajakorvaEditor (PajakorvaAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), graph (p)
{
    setLookAndFeel (&lnf);
    proc.editorOpen.store (true);

    addAndMakeVisible (logo);
    addAndMakeVisible (graph);

    // ---- top bar ----
    const auto names = PajakorvaAudioProcessor::getPresetNames();
    for (int i = 0; i < names.size(); ++i)
        presetBox.addItem (names[i], i + 1);
    presetBox.setSelectedId (1, dontSendNotification);
    presetBox.onChange = [this] { proc.loadPreset (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (1); };
    abBtn.onClick = [this] { proc.toggleAB(); abBtn.setButtonText (proc.getActiveSlot() == 0 ? "A" : "B"); };
    undoBtn.onClick = [this] { proc.undoManager.undo(); };
    redoBtn.onClick = [this] { proc.undoManager.redo(); };
    settingsBtn.onClick = [this] { showSettings(); };
    bypassBtn.setColour (ToggleButton::tickColourId, Colour (0xffff3c4a));
    activeBtn.setColour (ToggleButton::tickColourId, Colour (0xff9dff3a));
    for (auto* c : std::initializer_list<Component*> { &prevBtn, &nextBtn, &abBtn, &undoBtn, &redoBtn, &settingsBtn, &bypassBtn })
        addAndMakeVisible (c);
    bypassAtt = std::make_unique<ButtonAtt> (proc.apvts, PEQ::ID::bypass, bypassBtn);

    // ---- bottom panel ----
    for (int i = 0; i < PEQ::numBands; ++i)
    {
        auto& b = bandBtns[(size_t) i];
        b.setButtonText (String (i + 1));
        b.setClickingTogglesState (true);
        b.setRadioGroupId (777);
        b.setColour (TextButton::buttonColourId, PEQ::bandColour (i).withAlpha (0.28f));
        b.setColour (TextButton::buttonOnColourId, PEQ::bandColour (i));
        b.setColour (TextButton::textColourOffId, Colours::white);
        b.setColour (TextButton::textColourOnId, Colours::black);
        b.onClick = [this, i] { if (bandBtns[(size_t) i].getToggleState()) graph.setSelectedBand (i); };
        addAndMakeVisible (b);
    }

    for (auto* s : { &freqKnob, &gainKnob, &qKnob, &inKnob, &outKnob })
    {
        s->setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle (Slider::TextBoxBelow, false, 92, 20);
        s->setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
        s->setPopupDisplayEnabled (false, false, nullptr);
        addAndMakeVisible (s);
    }
    inKnob.setColour (Slider::rotarySliderFillColourId, Colour (0xff4cc9f0));
    outKnob.setColour (Slider::rotarySliderFillColourId, Colour (0xffff5ef0));
    inAtt  = std::make_unique<SliderAtt> (proc.apvts, PEQ::ID::inGain, inKnob);
    outAtt = std::make_unique<SliderAtt> (proc.apvts, PEQ::ID::outGain, outKnob);

    typeBox.addItemList (PEQ::typeNames(), 1);
    addAndMakeVisible (typeBox);
    addAndMakeVisible (activeBtn);
    addAndMakeVisible (meter);

    graph.onSelectionChanged = [this] (int b)
    {
        bandBtns[(size_t) b].setToggleState (true, dontSendNotification);
        bindBand (b);
    };
    bandBtns[(size_t) graph.getSelectedBand()].setToggleState (true, dontSendNotification);
    bindBand (graph.getSelectedBand());

    setResizable (true, true);
    setResizeLimits (900, 620, 1800, 1100);
    setSize (1120, 740);
    startTimerHz (30);
}

PajakorvaEditor::~PajakorvaEditor()
{
    stopTimer();
    proc.editorOpen.store (false);
    setLookAndFeel (nullptr);
}

void PajakorvaEditor::bindBand (int b)
{
    selectedBand = b;
    freqAtt.reset(); gainAtt.reset(); qAtt.reset(); typeAtt.reset(); activeAtt.reset();

    auto& a = proc.apvts;
    freqAtt   = std::make_unique<SliderAtt> (a, PEQ::bandId (b, "freq"), freqKnob);
    gainAtt   = std::make_unique<SliderAtt> (a, PEQ::bandId (b, "gain"), gainKnob);
    qAtt      = std::make_unique<SliderAtt> (a, PEQ::bandId (b, "q"), qKnob);
    typeAtt   = std::make_unique<ComboAtt>  (a, PEQ::bandId (b, "type"), typeBox);
    activeAtt = std::make_unique<ButtonAtt> (a, PEQ::bandId (b, "on"), activeBtn);

    for (auto* s : { &freqKnob, &gainKnob, &qKnob })
        s->setColour (Slider::rotarySliderFillColourId, PEQ::bandColour (b));
    repaint();
}

void PajakorvaEditor::showSettings()
{
    CallOutBox::launchAsynchronously (std::make_unique<SettingsPanel> (proc),
                                      settingsBtn.getScreenBounds(), nullptr);
}

void PajakorvaEditor::stepPreset (int delta)
{
    const int n = presetBox.getNumItems();
    int id = presetBox.getSelectedId() + delta;
    if (id < 1) id = n;
    if (id > n) id = 1;
    presetBox.setSelectedId (id, sendNotificationAsync);
}

void PajakorvaEditor::timerCallback()
{
    logo.repaint();
    undoBtn.setEnabled (proc.undoManager.canUndo());
    redoBtn.setEnabled (proc.undoManager.canRedo());

    for (int i = 0; i < PEQ::numBands; ++i)
        bandBtns[(size_t) i].setAlpha (proc.bandParams[(size_t) i].rawOn->load() > 0.5f ? 1.0f : 0.45f);

    const int type = (int) std::lround (proc.bandParams[(size_t) selectedBand].rawType->load());
    gainKnob.setEnabled (PEQ::typeUsesGain (type));

    auto toDb = [] (float g) { return g > 0.00001f ? Decibels::gainToDecibels (g) : -100.0f; };
    dbL = jmax (toDb (proc.peakL.exchange (0.0f)), dbL - 2.0f);
    dbR = jmax (toDb (proc.peakR.exchange (0.0f)), dbR - 2.0f);
    meter.setLevelsDb (dbL, dbR);
}

//==============================================================================
void PajakorvaEditor::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (Colour (0xff1b1230), 0.0f, 0.0f, Colour (0xff0b0816), 0.0f, (float) getHeight(), false));
    g.fillAll();

    // top bar strip
    g.setColour (Colour (0xff150f26));
    g.fillRoundedRectangle (Rectangle<float> (10.0f, 8.0f, (float) getWidth() - 20.0f, 54.0f), 10.0f);

    // bottom panel
    g.setColour (Colour (0xff150f26));
    g.fillRoundedRectangle (bottomArea.toFloat(), 10.0f);
    g.setColour (Colour (0xff3a2c5c));
    g.drawRoundedRectangle (bottomArea.toFloat(), 10.0f, 1.5f);

    auto label = [&] (Rectangle<int> r, const String& t, Colour c = Colour (0xffb9a8e8))
    {
        g.setColour (c);
        g.setFont (Font (12.5f, Font::bold));
        g.drawText (t, r, Justification::centred, false);
    };
    label (inLabel, "INPUT");
    label (outLabel, "OUTPUT");
    label (freqLabel, "FREQUENCY");
    label (gainLabel, "GAIN");
    label (qLabel, "Q / WIDTH");

    if (selectedBand >= 0)
    {
        const int type = (int) std::lround (proc.bandParams[(size_t) selectedBand].rawType->load());
        g.setColour (PEQ::bandColour (selectedBand));
        g.setFont (Font ("Impact", 20.0f, Font::plain));
        g.drawText ("BAND " + String (selectedBand + 1) + "  /  " + PEQ::typeNames()[type].toUpperCase(),
                    bandTitle, Justification::centredLeft, false);
    }
}

void PajakorvaEditor::resized()
{
    auto r = getLocalBounds().reduced (10);

    // ---- top bar ----
    auto top = r.removeFromTop (54).reduced (6, 8);
    logo.setBounds (top.removeFromLeft (jmin (340, top.getWidth() / 3)).withTrimmedTop (-6).withHeight (top.getHeight() + 12));
    settingsBtn.setBounds (top.removeFromRight (100));  top.removeFromRight (6);
    bypassBtn.setBounds   (top.removeFromRight (86));   top.removeFromRight (6);
    redoBtn.setBounds     (top.removeFromRight (58));   top.removeFromRight (4);
    undoBtn.setBounds     (top.removeFromRight (58));   top.removeFromRight (6);
    abBtn.setBounds       (top.removeFromRight (40));   top.removeFromRight (14);
    nextBtn.setBounds     (top.removeFromRight (30));
    presetBox.setBounds   (top.removeFromRight (200).reduced (3, 0));
    prevBtn.setBounds     (top.removeFromRight (30));

    // ---- bottom panel ----
    bottomArea = r.removeFromBottom (176);
    r.removeFromBottom (8);
    graph.setBounds (r.withTrimmedTop (6));

    auto p = bottomArea.reduced (14, 8);

    auto inA = p.removeFromLeft (120);
    inLabel = inA.removeFromTop (18);
    inKnob.setBounds (inA);

    auto outA = p.removeFromRight (190);
    outLabel = outA.removeFromTop (18);
    meter.setBounds (outA.removeFromRight (44).reduced (4, 6));
    outKnob.setBounds (outA);

    p.reduce (10, 0);
    auto selRow = p.removeFromTop (32);
    for (int i = 0; i < PEQ::numBands; ++i)
        bandBtns[(size_t) i].setBounds (selRow.removeFromLeft (38).reduced (2));
    bandTitle = selRow.reduced (12, 0);

    p.removeFromTop (6);
    auto left = p.removeFromLeft (190);
    typeBox.setBounds (left.removeFromTop (30).reduced (0, 0));
    left.removeFromTop (10);
    activeBtn.setBounds (left.removeFromTop (30));

    const int kw = p.getWidth() / 3;
    auto place = [&] (Slider& s, Rectangle<int>& labelRect)
    {
        auto a = p.removeFromLeft (kw);
        labelRect = a.removeFromTop (16);
        s.setBounds (a);
    };
    place (freqKnob, freqLabel);
    place (gainKnob, gainLabel);
    place (qKnob, qLabel);
}
