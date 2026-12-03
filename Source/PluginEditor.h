#pragma once

#include "PluginProcessor.h"
#include <array>
#include <memory>
#include <juce_gui_basics/juce_gui_basics.h>

class DearStyleLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    DearStyleLookAndFeel();

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider& slider) override;

    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle style, juce::Slider& slider) override;

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    void drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox& box) override;
};

class SpatialRadarPad final : public juce::Component,
                              private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit SpatialRadarPad (juce::AudioProcessorValueTreeState& state);
    ~SpatialRadarPad() override;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void updateFromMouse (const juce::MouseEvent& e);

    juce::AudioProcessorValueTreeState& apvts;
    std::atomic<float> azimuthDeg { 0.0f };
    std::atomic<float> distanceM { 3.0f };
    std::atomic<float> widthDeg { 60.0f };
    std::atomic<int> formatIndex { 5 };
    bool isDragging = false;
};

class Surround71GainAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                                 private juce::Timer
{
public:
    explicit Surround71GainAudioProcessorEditor (Surround71GainAudioProcessor& p);
    ~Surround71GainAudioProcessorEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateChannelLabelsForFormat (int fmtIndex);

    Surround71GainAudioProcessor& processor;
    DearStyleLookAndFeel customLookAndFeel;

    // Top Header Controls
    juce::ComboBox formatBox;
    juce::ToggleButton upliftToggle { "UPLIFT ENGINE" };
    juce::ToggleButton bypassToggle { "BYPASS" };

    // Position Section
    SpatialRadarPad radarPad;
    juce::Slider azimuthSlider;
    juce::Slider elevationSlider;
    juce::Slider distanceSlider;
    juce::Slider stereoWidthSlider;
    juce::Slider upliftSlider;
    juce::Slider masterGainSlider;

    juce::Label azimuthValLabel, elevationValLabel, distanceValLabel;
    juce::Label widthValLabel, upliftValLabel, masterValLabel;

    // Reverb Section
    juce::ToggleButton reverbToggle { "REVERB" };
    juce::ComboBox reverbPresetBox;
    juce::Slider reverbSizeSlider;
    juce::Slider reverbHpSlider;
    juce::Slider reverbLpSlider;
    juce::Slider reverbGainSlider;

    juce::Label reverbSizeValLabel, reverbHpValLabel, reverbLpValLabel, reverbGainValLabel;

    // Reflections Section
    juce::ToggleButton reflectionsToggle { "REFLECTIONS" };
    juce::Slider reflectionsGainSlider;
    juce::Label reflectionsValLabel;

    // Bottom Pro Mastering 3-Band EQ Section
    juce::ToggleButton eqToggle { "PRO MASTER EQ (64-BIT)" };
    juce::Slider eqLowFreqSlider, eqLowGainSlider;
    juce::Slider eqMidFreqSlider, eqMidGainSlider, eqMidQSlider;
    juce::Slider eqHighFreqSlider, eqHighGainSlider;

    juce::Label eqLowFreqLbl, eqLowGainLbl;
    juce::Label eqMidFreqLbl, eqMidGainLbl, eqMidQLbl;
    juce::Label eqHighFreqLbl, eqHighGainLbl;

    // 8 Discrete Output Channel Strips
    std::array<juce::Slider, Surround71GainAudioProcessor::kNumOutputChannels> channelSliders;
    std::array<juce::Label, Surround71GainAudioProcessor::kNumOutputChannels> channelNameLabels;
    std::array<juce::Label, Surround71GainAudioProcessor::kNumOutputChannels> channelDbLabels;
    std::array<float, Surround71GainAudioProcessor::kNumOutputChannels> smoothedMeters {};
    int cachedFormatIndex = -1;

    // APVTS Attachments
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    std::unique_ptr<ComboAttachment> formatAttach;
    std::unique_ptr<ButtonAttachment> upliftOnAttach;
    std::unique_ptr<ButtonAttachment> bypassAttach;

    std::unique_ptr<SliderAttachment> azimuthAttach;
    std::unique_ptr<SliderAttachment> elevationAttach;
    std::unique_ptr<SliderAttachment> distanceAttach;
    std::unique_ptr<SliderAttachment> widthAttach;
    std::unique_ptr<SliderAttachment> upliftAmtAttach;
    std::unique_ptr<SliderAttachment> masterGainAttach;

    std::unique_ptr<ButtonAttachment> reverbOnAttach;
    std::unique_ptr<ComboAttachment> reverbPresetAttach;
    std::unique_ptr<SliderAttachment> reverbSizeAttach;
    std::unique_ptr<SliderAttachment> reverbHpAttach;
    std::unique_ptr<SliderAttachment> reverbLpAttach;
    std::unique_ptr<SliderAttachment> reverbGainAttach;

    std::unique_ptr<ButtonAttachment> reflectionsOnAttach;
    std::unique_ptr<SliderAttachment> reflectionsGainAttach;

    std::unique_ptr<ButtonAttachment> eqOnAttach;
    std::unique_ptr<SliderAttachment> eqLowFreqAttach, eqLowGainAttach;
    std::unique_ptr<SliderAttachment> eqMidFreqAttach, eqMidGainAttach, eqMidQAttach;
    std::unique_ptr<SliderAttachment> eqHighFreqAttach, eqHighGainAttach;

    std::array<std::unique_ptr<SliderAttachment>, Surround71GainAudioProcessor::kNumOutputChannels> channelAttaches;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Surround71GainAudioProcessorEditor)
};
