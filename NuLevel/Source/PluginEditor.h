#pragma once

#include "PluginProcessor.h"

//==============================================================================
/** NuLevel editor — code-drawn to the approved v1 face (Leo design, Nia
    PASS, Sonny approved): black brushed metal + polished gold, GAIN TRACE
    window as the hero (silver waveform full width, dashed gold TARGET
    line, thick glowing gold ride curve drawn live from the gain the
    audio engine is applying), tall self-moving gold fader at the window's
    right edge with the RIDE +dB readout, RIDE ON pill, bottom row
    IN meter / TARGET LEVEL / RANGE with MIN+MAX mini-knobs / RIDE SPEED /
    OUTPUT / OUT meter with peak readout, house BYPASS pill top right.
    Bypassed: whole face dark grey, glow and meter lights out, only the
    BYPASS pill lit gold. OUT meter scale numbers and knob pointer lines
    are drawn clean in code (build-stage notes from the spec).
*/
class NuLevelEditor : public juce::AudioProcessorEditor,
                      private juce::Timer
{
public:
    explicit NuLevelEditor (NuLevelProcessor& p);
    ~NuLevelEditor() override = default;

    void paint (juce::Graphics& g) override;
    void resized() override;

    float getRideDbForTest() const { return lastRideDb; }
    int getTimerCallCountForTest() const { return timerCallCount; }
    int timerCallCount = 0;

private:
    void timerCallback() override;
    void drawTraceWindow (juce::Graphics& g, juce::Rectangle<float> area);
    void drawFader (juce::Graphics& g, juce::Rectangle<float> area);
    void drawMeter (juce::Graphics& g, juce::Rectangle<float> area,
                    bool isIn, float pkL, float pkR);
    void drawScrew (juce::Graphics& g, float cx, float cy, bool lit);

    NuLevelProcessor& processor;

    juce::TextButton bypassButton { "BYPASS" };
    juce::TextButton rideOnButton { "RIDE ON" };

    juce::Slider targetSlider, rangeSlider, minSlider, maxSlider,
                 speedSlider, outputSlider;
    juce::Label targetChip, rangeChip, speedChip, outputChip;
    juce::Label targetLabel { {}, "TARGET LEVEL" }, rangeLabel { {}, "RANGE" },
                minLabel { {}, "MIN" }, maxLabel { {}, "MAX" },
                speedLabel { {}, "RIDE SPEED" }, outputLabel { {}, "OUTPUT" };
    juce::Label rideReadout;
    juce::Label outPeakLabel;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SliderAttachment> targetAtt, rangeAtt, minAtt, maxAtt, speedAtt, outputAtt;
    std::unique_ptr<ButtonAttachment> bypassAtt, rideOnAtt;

    float lastRideDb = 0.0f;
    float meterDecayIn[2] = { 0.0f, 0.0f }, meterDecayOut[2] = { 0.0f, 0.0f };
    bool lastBypassSeen = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NuLevelEditor)
};
