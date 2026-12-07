#include "EQGraph.h"

using namespace juce;

namespace
{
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
String freqLabel (float f)
{
    return f >= 1000.0f ? String (roundToInt (f / 1000.0f)) + " kHz" : String (roundToInt (f)) + " Hz";
}
} // namespace

//==============================================================================
EQGraph::EQGraph (PajakorvaAudioProcessor& p) : proc (p)
{
    setWantsKeyboardFocus (true);
    setOpaque (false);

    for (int i = 0; i < curvePoints; ++i)
        curveFreq[(size_t) i] = PEQ::posToFreq ((float) i / (float) (curvePoints - 1));
    curveDb.fill (0.0f);
    selCurve.fill (0.0f);
    hovCurve.fill (0.0f);

    for (int b = 0; b < PEQ::numBands; ++b)
    {
        const auto s = readBand (b);
        lastFreq[(size_t) b] = s.freq;
        lastGain[(size_t) b] = s.gain;
        lastQ[(size_t) b] = s.q;
    }

    lastTick = Time::getMillisecondCounter();
    startTimerHz (30);
}

EQGraph::BandState EQGraph::readBand (int b) const
{
    const auto& p = proc.bandParams[(size_t) b];
    return { p.rawOn->load() > 0.5f, (int) std::lround (p.rawType->load()),
             p.rawFreq->load(), p.rawGain->load(), p.rawQ->load() };
}

void EQGraph::resized()
{
    plot = getLocalBounds().toFloat().withTrimmedLeft (46.0f).withTrimmedRight (46.0f)
                                     .withTrimmedTop (12.0f).withTrimmedBottom (28.0f);
}

void EQGraph::setSelectedBand (int b)
{
    b = jlimit (0, PEQ::numBands - 1, b);
    if (b == selected)
        return;
    selected = b;
    if (onSelectionChanged) onSelectionChanged (b);
}

Point<float> EQGraph::nodePos (int b) const
{
    const auto s = readBand (b);
    const float y = PEQ::typeUsesGain (s.type) ? gainToY (s.gain) : gainToY (0.0f);
    return { freqToX (s.freq), jlimit (plot.getY(), plot.getBottom(), y) };
}

int EQGraph::hitTest (Point<float> p) const
{
    int best = -1;
    float bestD = 15.0f;
    for (int b = 0; b < PEQ::numBands; ++b)
    {
        const float d = nodePos (b).getDistanceFrom (p);
        if (d < bestD || (d == bestD && b == selected)) { bestD = d; best = b; }
    }
    return best;
}

//==============================================================================
// Timer: analyzer + curves + character inputs
//==============================================================================
void EQGraph::timerCallback()
{
    if (! isShowing())
        return;

    rangeDb = PEQ::graphRangeDb ((int) std::lround (proc.rawRange->load()));
    analyzer.update (proc);
    computeCurves();
    updateMemeInputs();

    const auto now = Time::getMillisecondCounter();
    const float dt = jlimit (0.005f, 0.1f, (float) (now - lastTick) * 0.001f);
    lastTick = now;

    if (proc.rawMemes->load() > 0.5f)
        meme.update (memeIn, dt);

    repaint();
}

void EQGraph::computeCurves()
{
    const double fs = jmax (8000.0, proc.currentSampleRate.load());
    curveDb.fill (0.0f);
    hovValid = hovered >= 0 && hovered != selected;

    for (int b = 0; b < PEQ::numBands; ++b)
    {
        const auto s = readBand (b);
        if (! s.on)
            continue;

        const auto c = PEQ::makeCoeffs (s.type, s.freq, s.gain, s.q, fs);
        const bool isSel = (b == selected), isHov = hovValid && (b == hovered);
        for (int i = 0; i < curvePoints; ++i)
        {
            const float d = (float) PEQ::magnitudeDb (c, curveFreq[(size_t) i], fs);
            curveDb[(size_t) i] += d;
            if (isSel) selCurve[(size_t) i] = d;
            if (isHov) hovCurve[(size_t) i] = d;
        }
    }

    const auto sel = readBand (selected);
    if (! sel.on)
        selCurve.fill (0.0f);
    if (hovValid && ! readBand (hovered).on)
        hovCurve.fill (0.0f);

    buildCurvePath (combinedPath, curveDb);
    buildCurvePath (selPath, selCurve);
    if (hovValid) buildCurvePath (hovPath, hovCurve);
}

void EQGraph::buildCurvePath (Path& p, const std::array<float, curvePoints>& db) const
{
    p.clear();
    for (int i = 0; i < curvePoints; ++i)
    {
        const float x = plot.getX() + plot.getWidth() * (float) i / (float) (curvePoints - 1);
        const float y = jlimit (plot.getY() - 4.0f, plot.getBottom() + 4.0f, gainToY (db[(size_t) i]));
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
}

void EQGraph::updateMemeInputs()
{
    memeIn.bassEnergy = analyzer.regionEnergy (20.0f, 250.0f);
    memeIn.midEnergy  = analyzer.regionEnergy (250.0f, 4000.0f);
    memeIn.highEnergy = analyzer.regionEnergy (4000.0f, 20000.0f);

    auto idx = [] (float f) { return jlimit (0, curvePoints - 1, roundToInt (PEQ::freqToPos (f) * (float) (curvePoints - 1))); };
    auto regionDb = [&] (float lo, float hi)
    {
        const int i0 = idx (lo), i1 = idx (hi);
        float sum = 0.0f, mx = -1000.0f, mn = 1000.0f;
        for (int i = i0; i <= i1; ++i)
        {
            const float v = curveDb[(size_t) i];
            sum += v; mx = jmax (mx, v); mn = jmin (mn, v);
        }
        const float avg = sum / (float) (i1 - i0 + 1);
        return 0.5f * (avg + (std::abs (mx) >= std::abs (mn) ? mx : mn));
    };
    memeIn.bassDb = regionDb (20.0f, 250.0f);
    memeIn.midDb  = regionDb (250.0f, 4000.0f);
    memeIn.highDb = regionDb (4000.0f, 20000.0f);
    memeIn.maxBoostDb = jmax (0.0f, *std::max_element (curveDb.begin(), curveDb.end()));
    memeIn.chaosSetting = proc.rawChaos->load();

    // how much is the user fiddling with the EQ right now? (makes STRETCHO wobble)
    float activity = 0.0f;
    for (int b = 0; b < PEQ::numBands; ++b)
    {
        const auto s = readBand (b);
        const auto i = (size_t) b;
        if (s.on)
            activity += std::abs (s.gain - lastGain[i]) / 6.0f
                      + std::abs (std::log2 (s.freq / lastFreq[i])) * 2.0f
                      + std::abs (std::log2 (s.q / lastQ[i])) * 0.8f;
        lastFreq[i] = s.freq; lastGain[i] = s.gain; lastQ[i] = s.q;
    }
    disturbance = jlimit (0.0f, 1.0f, disturbance * 0.88f + activity * 0.6f);
    memeIn.disturbance = disturbance;

    memeIn.hasLook = isMouseOver (true);
    memeIn.look = getMouseXYRelative().toFloat();
}

//==============================================================================
// Painting
//==============================================================================
void EQGraph::paint (Graphics& g)
{
    const auto full = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0b0816));
    g.fillRoundedRectangle (full, 10.0f);

    g.setGradientFill (ColourGradient (Colour (0xff2a1850), 0.0f, plot.getY(),
                                       Colour (0xff0d0a1a), 0.0f, plot.getBottom(), false));
    g.fillRoundedRectangle (plot, 6.0f);

    if (proc.rawMemes->load() > 0.5f)
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (plot.toNearestInt());
        meme.draw (g, plot, 0.6f);
    }

    drawGrid (g);

    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (plot.toNearestInt());
        if (proc.rawAnalyzer->load() > 0.5f)
            drawSpectrum (g);
        drawCurves (g);
    }

    drawNodes (g);
    drawTooltip (g);

    g.setColour (Colour (0xff5a4a85));
    g.drawRoundedRectangle (plot, 6.0f, 1.5f);
}

void EQGraph::drawGrid (Graphics& g)
{
    // vertical (frequency) lines
    for (float decade : { 10.0f, 100.0f, 1000.0f, 10000.0f })
        for (int m = 1; m <= 9; ++m)
        {
            const float f = decade * (float) m;
            if (f < PEQ::minFreq || f > PEQ::maxFreq) continue;
            const float x = freqToX (f);
            g.setColour (Colours::white.withAlpha (m == 1 ? 0.16f : 0.06f));
            g.drawLine (x, plot.getY(), x, plot.getBottom(), 1.0f);
        }

    // horizontal (gain) lines + labels on both sides
    const float step = rangeDb <= 6.0f ? 2.0f : (rangeDb <= 12.0f ? 3.0f : 6.0f);
    g.setFont (Font (12.0f, Font::bold));
    for (float db = -rangeDb; db <= rangeDb + 0.01f; db += step)
    {
        const float y = gainToY (db);
        const bool zero = std::abs (db) < 0.01f;
        g.setColour (Colours::white.withAlpha (zero ? 0.4f : 0.09f));
        g.drawLine (plot.getX(), y, plot.getRight(), y, zero ? 1.6f : 1.0f);

        const String t = (db > 0.01f ? "+" : "") + String (roundToInt (db));
        g.setColour (zero ? Colour (0xff9dff3a) : Colours::white.withAlpha (0.75f));
        g.drawText (t, Rectangle<float> (0.0f, y - 8.0f, plot.getX() - 6.0f, 16.0f), Justification::centredRight, false);
        g.drawText (t, Rectangle<float> (plot.getRight() + 6.0f, y - 8.0f, 40.0f, 16.0f), Justification::centredLeft, false);
    }
    g.setColour (Colours::white.withAlpha (0.5f));
    g.setFont (Font (10.0f));
    g.drawText ("dB", Rectangle<float> (0.0f, 0.0f, plot.getX() - 6.0f, 12.0f), Justification::centredRight, false);

    // frequency labels
    g.setFont (Font (12.0f, Font::bold));
    for (float f : { 20.0f, 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f })
    {
        const float w = 58.0f;
        const float x = jlimit (0.0f, (float) getWidth() - w, freqToX (f) - w * 0.5f);
        g.setColour (Colours::white.withAlpha (0.75f));
        g.drawText (freqLabel (f), Rectangle<float> (x, plot.getBottom() + 5.0f, w, 16.0f), Justification::centred, false);
    }
}

void EQGraph::drawSpectrum (Graphics& g)
{
    const float topDb = -15.0f, botDb = -105.0f;
    Path line;
    for (int i = 0; i < SpectrumAnalyzer::numPoints; ++i)
    {
        const float x = plot.getX() + plot.getWidth() * (float) i / (float) (SpectrumAnalyzer::numPoints - 1);
        const float t = jlimit (0.0f, 1.0f, (analyzer.getTiltedDb (i) - botDb) / (topDb - botDb));
        const float y = plot.getBottom() - t * plot.getHeight();
        if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
    }

    Path fill (line);
    fill.lineTo (plot.getRight(), plot.getBottom());
    fill.lineTo (plot.getX(), plot.getBottom());
    fill.closeSubPath();

    g.setGradientFill (ColourGradient (Colour (0xffff3cac).withAlpha (0.5f), 0.0f, plot.getY(),
                                       Colour (0xff2bd2ff).withAlpha (0.05f), 0.0f, plot.getBottom(), false));
    g.fillPath (fill);
    g.setColour (Colour (0xffff7bd5).withAlpha (0.22f));
    g.strokePath (line, PathStrokeType (5.0f));
    g.setColour (Colour (0xffffc2f0).withAlpha (0.9f));
    g.strokePath (line, PathStrokeType (1.4f));
}

void EQGraph::drawCurves (Graphics& g)
{
    const float zeroY = gainToY (0.0f);

    // combined curve fill: green for boosts, pink for cuts
    {
        Path f (combinedPath);
        f.lineTo (plot.getRight(), zeroY);
        f.lineTo (plot.getX(), zeroY);
        f.closeSubPath();
        ColourGradient grad (Colour (0xff9dff3a).withAlpha (0.34f), 0.0f, plot.getY(),
                             Colour (0xffff3c9a).withAlpha (0.34f), 0.0f, plot.getBottom(), false);
        grad.addColour (0.5, Colours::transparentBlack);
        g.setGradientFill (grad);
        g.fillPath (f);
    }

    auto drawBand = [&] (const Path& p, int b, float fillAlpha)
    {
        Path f (p);
        f.lineTo (plot.getRight(), zeroY);
        f.lineTo (plot.getX(), zeroY);
        f.closeSubPath();
        g.setColour (PEQ::bandColour (b).withAlpha (fillAlpha));
        g.fillPath (f);
        g.setColour (PEQ::bandColour (b).withAlpha (0.95f));
        g.strokePath (p, PathStrokeType (1.6f));
    };
    if (hovValid) drawBand (hovPath, hovered, 0.12f);
    drawBand (selPath, selected, 0.22f);

    g.setColour (Colours::white.withAlpha (0.18f));
    g.strokePath (combinedPath, PathStrokeType (7.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Colours::white);
    g.strokePath (combinedPath, PathStrokeType (2.6f, PathStrokeType::curved, PathStrokeType::rounded));
}

void EQGraph::drawNodes (Graphics& g)
{
    std::array<int, PEQ::numBands> order;
    int n = 0;
    for (int b = 0; b < PEQ::numBands; ++b) if (b != selected && b != hovered) order[(size_t) n++] = b;
    if (hovered >= 0 && hovered != selected) order[(size_t) n++] = hovered;
    order[(size_t) n++] = selected;

    for (int k = 0; k < n; ++k)
    {
        const int b = order[(size_t) k];
        const auto s = readBand (b);
        const auto pos = nodePos (b);
        const auto col = PEQ::bandColour (b);
        const bool isSel = b == selected, isHov = b == hovered || b == dragging;
        const float r = isSel ? 11.0f : (isHov ? 10.0f : 8.5f);

        if (s.on)
        {
            g.setColour (col.withAlpha (isSel ? 0.4f : 0.22f));
            g.fillEllipse (Rectangle<float> ((r + 7.0f) * 2.0f, (r + 7.0f) * 2.0f).withCentre (pos));
        }
        const auto circle = Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (pos);
        g.setColour (s.on ? col : Colour (0xff2b2540));
        g.fillEllipse (circle);
        g.setColour (isSel ? Colours::white : Colours::black.withAlpha (0.85f));
        g.drawEllipse (circle, isSel ? 2.2f : 1.6f);
        g.setColour (s.on ? Colours::black : col);
        g.setFont (Font (r * 1.2f, Font::bold));
        g.drawText (String (b + 1), circle, Justification::centred, false);
    }
}

void EQGraph::drawTooltip (Graphics& g)
{
    const int b = dragging >= 0 ? dragging : hovered;
    if (b < 0)
        return;

    const auto s = readBand (b);
    const String l1 = "BAND " + String (b + 1) + "  -  " + PEQ::typeNames()[s.type] + (s.on ? "" : "  (off)");
    String l2 = PEQ::freqToText (s.freq);
    if (PEQ::typeUsesGain (s.type)) l2 << "    " << PEQ::gainToText (s.gain);
    l2 << "    Q " << String (s.q, 2);

    const Font f1 (12.5f, Font::bold), f2 (12.0f);
    const float w = jmax (f1.getStringWidthFloat (l1), f2.getStringWidthFloat (l2)) + 18.0f;
    const float h = 40.0f;
    const auto p = nodePos (b);
    float x = p.x + 18.0f, y = p.y - h - 14.0f;
    if (x + w > plot.getRight()) x = p.x - 18.0f - w;
    if (y < plot.getY()) y = p.y + 18.0f;
    const Rectangle<float> r (x, y, w, h);

    g.setColour (Colour (0xff120d20).withAlpha (0.92f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (PEQ::bandColour (b));
    g.drawRoundedRectangle (r, 6.0f, 1.5f);
    g.setColour (PEQ::bandColour (b));
    g.setFont (f1);
    g.drawText (l1, r.withTrimmedBottom (h * 0.5f).reduced (9.0f, 0.0f), Justification::centredLeft, false);
    g.setColour (Colours::white);
    g.setFont (f2);
    g.drawText (l2, r.withTrimmedTop (h * 0.5f).reduced (9.0f, 0.0f), Justification::centredLeft, false);
}

//==============================================================================
// Interaction
//==============================================================================
void EQGraph::mouseDown (const MouseEvent& e)
{
    grabKeyboardFocus();
    const int hit = hitTest (e.position);

    if (e.mods.isPopupMenu())
    {
        if (hit >= 0) { setSelectedBand (hit); showBandMenu (hit); }
        else          showEmptyMenu (e.position);
        return;
    }

    dragging = -1;
    if (hit < 0)
        return;

    setSelectedBand (hit);
    proc.undoManager.beginNewTransaction();

    const auto s = readBand (hit);
    auto& bp = proc.bandParams[(size_t) hit];
    if (! s.on)
        oneShot (bp.on, 1.0f);              // grabbing a disabled node wakes it up

    dragging = hit;
    dragUsesGain = PEQ::typeUsesGain (s.type);
    dragStartMouse = e.position;
    dragStartNode = nodePos (hit);
    bp.freq->beginChangeGesture();
    if (dragUsesGain) bp.gain->beginChangeGesture();
}

void EQGraph::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0)
        return;

    auto& bp = proc.bandParams[(size_t) dragging];
    const float scale = e.mods.isShiftDown() ? 0.15f : 1.0f;     // Shift = fine adjust
    const auto p = dragStartNode + (e.position - dragStartMouse) * scale;

    const float f = jlimit (PEQ::minFreq, PEQ::maxFreq, xToFreq (p.x));
    bp.freq->setValueNotifyingHost (bp.freq->convertTo0to1 (f));
    if (dragUsesGain)
    {
        const float gdb = jlimit (-24.0f, 24.0f, yToGain (p.y));
        bp.gain->setValueNotifyingHost (bp.gain->convertTo0to1 (gdb));
    }
}

void EQGraph::mouseUp (const MouseEvent&)
{
    if (dragging >= 0)
    {
        auto& bp = proc.bandParams[(size_t) dragging];
        bp.freq->endChangeGesture();
        if (dragUsesGain) bp.gain->endChangeGesture();
    }
    dragging = -1;
}

void EQGraph::mouseMove (const MouseEvent& e)
{
    hovered = hitTest (e.position);
    setMouseCursor (hovered >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void EQGraph::mouseExit (const MouseEvent&)
{
    if (dragging < 0) hovered = -1;
}

void EQGraph::mouseDoubleClick (const MouseEvent& e)
{
    const int hit = hitTest (e.position);
    proc.undoManager.beginNewTransaction();
    if (hit >= 0)
        toDefault (proc.bandParams[(size_t) hit].gain);          // reset gain to 0 dB
    else if (plot.contains (e.position))
        addBandAt (e.position, PEQ::Bell);                        // double-click empty space: add a band
}

void EQGraph::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& wheel)
{
    if (wheel.deltaY == 0.0f)
        return;

    int b = hitTest (e.position);
    if (b < 0) b = hovered >= 0 ? hovered : selected;
    setSelectedBand (b);

    auto& bp = proc.bandParams[(size_t) b];
    const float q = jlimit (0.1f, 18.0f, bp.rawQ->load() * std::exp (wheel.deltaY * 2.5f));
    proc.undoManager.beginNewTransaction();
    oneShot (bp.q, q);
}

bool EQGraph::keyPressed (const KeyPress& k)
{
    if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey)
    {
        proc.undoManager.beginNewTransaction();
        oneShot (proc.bandParams[(size_t) selected].on, 0.0f);
        return true;
    }
    return false;
}

//==============================================================================
// Menus
//==============================================================================
void EQGraph::showBandMenu (int b)
{
    const auto s = readBand (b);
    PopupMenu menu, typeMenu;
    menu.addSectionHeader ("Band " + String (b + 1));
    menu.addItem (1, s.on ? "Disable band" : "Enable band");
    for (int t = 0; t < PEQ::NumFilterTypes; ++t)
        typeMenu.addItem (100 + t, PEQ::typeNames()[t], true, s.type == t);
    menu.addSubMenu ("Filter type", typeMenu);
    menu.addSeparator();
    menu.addItem (2, "Reset gain to 0 dB", PEQ::typeUsesGain (s.type));
    menu.addItem (3, "Reset Q");
    menu.addItem (4, "Reset whole band");

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this),
                        [safe = Component::SafePointer<EQGraph> (this), b, wasOn = s.on] (int result)
                        {
                            if (safe != nullptr && result != 0)
                                safe->handleBandMenu (b, result, wasOn);
                        });
}

void EQGraph::handleBandMenu (int b, int result, bool wasOn)
{
    auto& bp = proc.bandParams[(size_t) b];
    proc.undoManager.beginNewTransaction();

    if (result == 1)       oneShot (bp.on, wasOn ? 0.0f : 1.0f);
    else if (result == 2)  toDefault (bp.gain);
    else if (result == 3)  toDefault (bp.q);
    else if (result == 4)  { for (auto* p : { bp.freq, bp.gain, bp.q, bp.type, bp.on }) toDefault (p); }
    else if (result >= 100 && result < 100 + PEQ::NumFilterTypes)
        oneShot (bp.type, (float) (result - 100));
}

void EQGraph::showEmptyMenu (Point<float> pos)
{
    int freeBand = -1;
    for (int b = 0; b < PEQ::numBands && freeBand < 0; ++b)
        if (! readBand (b).on) freeBand = b;

    PopupMenu menu;
    menu.addSectionHeader (freeBand >= 0 ? "Add band " + String (freeBand + 1) + " here" : "All 8 bands in use");
    for (int t = 0; t < PEQ::NumFilterTypes; ++t)
        menu.addItem (100 + t, PEQ::typeNames()[t], freeBand >= 0);

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this),
                        [safe = Component::SafePointer<EQGraph> (this), pos] (int result)
                        {
                            if (safe != nullptr && result >= 100)
                                safe->addBandAt (pos, result - 100);
                        });
}

void EQGraph::addBandAt (Point<float> pos, int type)
{
    for (int b = 0; b < PEQ::numBands; ++b)
    {
        if (readBand (b).on)
            continue;

        auto& bp = proc.bandParams[(size_t) b];
        proc.undoManager.beginNewTransaction();
        toDefault (bp.q);
        oneShot (bp.type, (float) type);
        oneShot (bp.freq, jlimit (PEQ::minFreq, PEQ::maxFreq, xToFreq (pos.x)));
        oneShot (bp.gain, PEQ::typeUsesGain (type) ? jlimit (-24.0f, 24.0f, yToGain (pos.y)) : 0.0f);
        oneShot (bp.on, 1.0f);
        setSelectedBand (b);
        return;
    }
}
