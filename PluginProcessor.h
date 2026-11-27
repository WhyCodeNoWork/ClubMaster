#pragma once
#include <JuceHeader.h>
#include "MasterDSP.h"

class ClubMasterAudioProcessor : public juce::AudioProcessor
{
public:
    ClubMasterAudioProcessor();
    ~ClubMasterAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ClubMaster"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void applyPreset (int index);

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // Meter values (dB), written by the audio thread, read by the editor
    std::atomic<float> meterOut { -100.0f }, meterLimiterGr { 0.0f }, meterCompGr { 0.0f }, meterLufs { -70.0f };

private:
    float raw (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    cm::MasterEngine engine;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClubMasterAudioProcessor)
};
