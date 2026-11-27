#pragma once
#include "PluginProcessor.h"

namespace theme
{
const juce::Colour background { 0xff15171b };
const juce::Colour panel      { 0xff1d2025 };
const juce::Colour track      { 0xff2c3038 };
const juce::Colour text       { 0xffe8eaed };
const juce::Colour muted      { 0xff868c96 };
const juce::Colour accent     { 0xff4fd1b0 };   // single accent colour
const juce::Colour warn       { 0xffe0a458 };
} // namespace theme

//==============================================================================
// Minimal flat look: thin arc, dark knob body, small pointer.
class CleanLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CleanLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool isDown, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
};

//==============================================================================
class ClubMasterAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ClubMasterAudioProcessorEditor (ClubMasterAudioProcessor&);
    ~ClubMasterAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void setupKnob (Knob&, const juce::String& name, const char* paramId, const juce::String& suffix,
                    int decimals, const juce::String& tooltip);
    void timerCallback() override;
    void drawBar (juce::Graphics&, juce::Rectangle<float> r, float value01, juce::Colour c, bool fromTop) const;

    ClubMasterAudioProcessor& processor;
    CleanLookAndFeel laf;

    Knob loudness, punch, warmth, width;               // main
    Knob bass, air, lowcut, release, ceiling, output;  // fine tune

    juce::ComboBox presetBox;
    juce::ToggleButton bypassButton { "Bypass" }, bassMonoButton { "Bass Mono" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt, bassMonoAtt;
    juce::TooltipWindow tooltipWindow { this, 600 };

    juce::Rectangle<int> meterArea, mainArea, fineArea;
    float dispOut = -60.0f, dispLimGr = 0.0f, dispCompGr = 0.0f, dispLufs = -70.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClubMasterAudioProcessorEditor)
};
