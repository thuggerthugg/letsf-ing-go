#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class StickkyChopAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      public juce::Timer
{
public:
    explicit StickkyChopAudioProcessorEditor (StickkyChopAudioProcessor&);
    ~StickkyChopAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    StickkyChopAudioProcessor& audioProcessor;

    juce::Rectangle<int> stutterTabBounds, riserTabBounds;
    juce::Rectangle<int> bpmBoxBounds, syncToggleBounds;
    juce::Rectangle<int> wfFrameBounds, inputLaneBounds, outputLaneBounds;
    juce::Rectangle<int> modeBtnBounds[3];
    juce::Rectangle<int> captureBtnBounds, playBtnBounds, stopBtnBounds, dragDawBtnBounds;
    juce::Rectangle<int> repeatsBoxBounds, rateBoxBounds;
    juce::Rectangle<int> fadeInKnobBounds, panKnobBounds, amountSliderBounds;

    struct FxCardRects
    {
        juce::Rectangle<int> card, toggle, knob1, knob2;
    };
    FxCardRects phoneRect, chorusRect, thirdFxRect;

    enum class DragTarget
    {
        None, Bpm, Selection, FadeIn, Pan, Amount,
        PhoneTone, PhoneMix, ChorusDepth, ChorusMix, ThirdP1, ThirdP2
    };
    DragTarget dragTarget = DragTarget::None;
    float dragStartY = 0.0f;
    float dragStartVal = 0.0f;
    double selAnchor = 0.25;

    void setParamNorm (const juce::String& id, float norm01);
    float getParamNorm (const juce::String& id) const;
    void toggleBoolParam (const juce::String& id);

    void drawKnob (juce::Graphics&, juce::Rectangle<int>, const juce::String& label,
                   const juce::String& valueText, float norm01, juce::Colour accent, bool bipolar = false);
    void drawTogglePill (juce::Graphics&, juce::Rectangle<int>, bool on, juce::Colour accent);
    void drawWaveformLane (juce::Graphics&, juce::Rectangle<int>, bool isOutput, juce::Colour accent);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StickkyChopAudioProcessorEditor)
};