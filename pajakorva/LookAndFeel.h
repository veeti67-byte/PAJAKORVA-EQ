#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Assets.h"

class PajakorvaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PajakorvaLookAndFeel()
    {
        using namespace juce;
        setColour (ResizableWindow::backgroundColourId, Colour (0xff120d20));

        setColour (Slider::rotarySliderFillColourId, Colour (0xff9dff3a));
        setColour (Slider::textBoxTextColourId, Colours::white);
        setColour (Slider::textBoxBackgroundColourId, Colour (0xff0f0a1c));
        setColour (Slider::textBoxOutlineColourId, Colour (0xff3a2c5c));
        setColour (Slider::thumbColourId, Colour (0xffff3c9a));
        setColour (Slider::trackColourId, Colour (0xffff3c9a));
        setColour (Slider::backgroundColourId, Colour (0xff2a1f45));
        setColour (Label::textColourId, Colours::white);

        setColour (ComboBox::backgroundColourId, Colour (0xff2a1f45));
        setColour (ComboBox::outlineColourId, Colour (0xff5a4a85));
        setColour (ComboBox::textColourId, Colours::white);
        setColour (ComboBox::arrowColourId, Colour (0xffff3c9a));

        setColour (PopupMenu::backgroundColourId, Colour (0xff1a1230));
        setColour (PopupMenu::textColourId, Colours::white);
        setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xffff3c9a));
        setColour (PopupMenu::highlightedTextColourId, Colours::black);
        setColour (PopupMenu::headerTextColourId, Colour (0xff9dff3a));

        setColour (TextButton::buttonColourId, Colour (0xff2a1f45));
        setColour (TextButton::buttonOnColourId, Colour (0xff9dff3a));
        setColour (TextButton::textColourOffId, Colours::white);
        setColour (TextButton::textColourOnId, Colours::black);
        setColour (ToggleButton::tickColourId, Colour (0xffff3c9a));
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        using namespace juce;
        const auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
        const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const float cx = b.getCentreX(), cy = b.getCentreY();
        const float angle = startAngle + pos * (endAngle - startAngle);
        const bool en = s.isEnabled();
        const Colour col = s.findColour (Slider::rotarySliderFillColourId).withMultipliedAlpha (en ? 1.0f : 0.3f);

        Path track;
        track.addCentredArc (cx, cy, r - 4.0f, r - 4.0f, 0.0f, startAngle, endAngle, true);
        g.setColour (Colour (0xff2a1f45));
        g.strokePath (track, PathStrokeType (6.0f, PathStrokeType::curved, PathStrokeType::rounded));

        Path val;
        val.addCentredArc (cx, cy, r - 4.0f, r - 4.0f, 0.0f, startAngle, angle, true);
        g.setColour (col.withAlpha (0.25f));
        g.strokePath (val, PathStrokeType (11.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (col);
        g.strokePath (val, PathStrokeType (6.0f, PathStrokeType::curved, PathStrokeType::rounded));

        // The pig is the knob: it turns with the value and its head points at it.
        const float fr = r - 14.0f;
        const auto& pig = Assets::pig();
        if (pig.isValid())
        {
            const float sc = (fr * 2.25f) / (float) jmax (pig.getWidth(), pig.getHeight());
            const float pw = (float) pig.getWidth() * sc, ph = (float) pig.getHeight() * sc;
            Graphics::ScopedSaveState ss (g);
            g.addTransform (AffineTransform::rotation (angle, cx, cy));
            g.setOpacity (en ? 1.0f : 0.4f);
            g.drawImage (pig, Rectangle<float> (cx - pw * 0.5f, cy - ph * 0.5f, pw, ph));
        }
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& bg,
                               bool over, bool down) override
    {
        using namespace juce;
        auto b = button.getLocalBounds().toFloat().reduced (1.0f);
        Colour c = bg.withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.5f);
        if (down) c = c.brighter (0.2f); else if (over) c = c.brighter (0.1f);
        g.setColour (c);
        g.fillRoundedRectangle (b, 7.0f);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.drawRoundedRectangle (b, 7.0f, 1.5f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return juce::Font (juce::jmin (15.0f, (float) buttonHeight * 0.5f), juce::Font::bold);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        using namespace juce;
        const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState();
        Colour c = on ? b.findColour (ToggleButton::tickColourId) : Colour (0xff2a1f45);
        if (over) c = c.brighter (0.1f);
        g.setColour (c.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (on ? Colours::white.withAlpha (0.8f) : Colour (0xff5a4a85));
        g.drawRoundedRectangle (r, 7.0f, 1.5f);
        g.setColour (on && c.getPerceivedBrightness() > 0.55f ? Colours::black : Colours::white);
        g.setFont (Font (jmin (15.0f, r.getHeight() * 0.55f), Font::bold));
        g.drawText (b.getButtonText(), r, Justification::centred, false);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (15.0f, juce::Font::bold); }
};
