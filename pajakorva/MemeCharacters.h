#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_graphics/juce_graphics.h>

// Everything the characters need to react to. Filled by the EQ graph at ~30 Hz.
struct MemeInputs
{
    float bassEnergy = 0.0f, midEnergy = 0.0f, highEnergy = 0.0f;   // 0..1, from the live spectrum
    float bassDb = 0.0f, midDb = 0.0f, highDb = 0.0f;               // EQ curve gain in each region
    float maxBoostDb = 0.0f;                                         // largest boost anywhere on the curve
    float chaosSetting = 0.7f;                                       // user "chaos" amount 0..1
    float disturbance = 0.0f;                                        // 0..1, how much the EQ is being moved
    bool  hasLook = false;                                           // pupils follow the mouse
    juce::Point<float> look;
};

// Three characters, all drawn from the same embedded head image (Assets.h):
//   1st (bass)  - the head inflates sideways with low-frequency energy / boost
//   2nd (mids)  - stretches, wobbles when the EQ is moved
//   3rd (highs) - swells with high-frequency energy, droops asleep when they are cut
// Extreme boosts make them shake, turn red, sweat and yell captions.
class MemeWorld
{
public:
    void update (const MemeInputs& in, float dt);
    void draw (juce::Graphics& g, juce::Rectangle<float> plot, float alpha);

private:
    struct Spring
    {
        float x = 0.3f, v = 0.0f;
        void step (float target, float dt, float k = 170.0f, float c = 11.0f)
        {
            const float a = k * (target - x) - c * v;
            v += a * dt;
            x += v * dt;
        }
    };

    void drawBorbo (juce::Graphics&, juce::Point<float> c, float s, float alpha);
    void drawStretcho (juce::Graphics&, juce::Point<float> c, float s, float alpha);
    void drawGogga (juce::Graphics&, juce::Point<float> c, float s, float alpha);
    void drawCaptions (juce::Graphics&, juce::Rectangle<float> plot, float unit);

    Spring puff, stretch, eyes;
    float bassE = 0.0f, midE = 0.0f, highE = 0.0f;
    float chaos = 0.0f, disturb = 0.0f, time = 0.0f;
    bool hasLook = false;
    juce::Point<float> look;      // absolute position in graph coordinates

    int captionIdx = 0;
    float captionTimer = 0.0f;
    juce::Point<float> captionPos { 0.5f, 0.3f };
    float captionAngle = 0.0f;
    juce::Random rng;
};
