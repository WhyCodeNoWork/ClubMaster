#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
using FloatParam = juce::AudioParameterFloat;

std::unique_ptr<FloatParam> makeFloat (const char* id, const char* name, float lo, float hi, float def,
                                       const char* unit, float step = 0.1f)
{
    return std::make_unique<FloatParam> (juce::ParameterID { id, 1 }, name,
                                         juce::NormalisableRange<float> (lo, hi, step), def,
                                         juce::AudioParameterFloatAttributes().withLabel (unit));
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout ClubMasterAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (makeFloat ("loudness", "Loudness", 0.0f, 100.0f, 40.0f, "%"));
    layout.add (makeFloat ("punch",    "Punch",    0.0f, 100.0f, 35.0f, "%"));
    layout.add (makeFloat ("warmth",   "Warmth",   0.0f, 100.0f, 25.0f, "%"));
    layout.add (makeFloat ("width",    "Width",    0.0f, 150.0f, 100.0f, "%"));
    layout.add (makeFloat ("bass",     "Bass",    -6.0f,   6.0f,   0.0f, "dB"));
    layout.add (makeFloat ("air",      "Air",     -6.0f,   6.0f,   0.0f, "dB"));
    layout.add (makeFloat ("lowcut",   "Low Cut",  0.0f,  60.0f,  25.0f, "Hz", 1.0f));
    layout.add (makeFloat ("release",  "Release", 20.0f, 300.0f,  80.0f, "ms", 1.0f));
    layout.add (makeFloat ("ceiling",  "Ceiling", -3.0f,  -0.1f,  -1.0f, "dB"));
    layout.add (makeFloat ("output",   "Output", -12.0f,   6.0f,   0.0f, "dB"));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bassmono", 1 }, "Bass Mono", true));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));
    return layout;
}

ClubMasterAudioProcessor::ClubMasterAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

bool ClubMasterAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo();
}

void ClubMasterAudioProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    setLatencySamples (engine.latencySamples());
}

void ClubMasterAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0)
        return;

    cm::Params p;
    p.loudness  = raw ("loudness") * 0.01f;
    p.punch     = raw ("punch") * 0.01f;
    p.warmth    = raw ("warmth") * 0.01f;
    p.width     = raw ("width") * 0.01f;
    p.bassDb    = raw ("bass");
    p.airDb     = raw ("air");
    p.lowCutHz  = raw ("lowcut");
    p.releaseMs = raw ("release");
    p.ceilingDb = raw ("ceiling");
    p.outputDb  = raw ("output");
    p.bassMono  = raw ("bassmono") > 0.5f;
    p.bypass    = raw ("bypass") > 0.5f;
    engine.setParams (p);

    engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), n);

    const auto m = engine.fetchMeters();
    meterOut.store (m.outPeakDb);
    meterLimiterGr.store (m.limiterGrDb);
    meterCompGr.store (m.compGrDb);
    meterLufs.store (m.lufsShort);
}

int ClubMasterAudioProcessor::getNumPrograms() { return (int) cm::presets().size(); }

const juce::String ClubMasterAudioProcessor::getProgramName (int index)
{
    if (index < 0 || index >= getNumPrograms()) return {};
    return cm::presets()[(size_t) index].name;
}

void ClubMasterAudioProcessor::setCurrentProgram (int index) { applyPreset (index); }

void ClubMasterAudioProcessor::applyPreset (int index)
{
    if (index < 0 || index >= getNumPrograms()) return;
    currentProgram = index;
    const auto& p = cm::presets()[(size_t) index];

    auto set = [this] (const char* id, float value)
    {
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    };
    set ("loudness", p.loudness);
    set ("punch",    p.punch);
    set ("warmth",   p.warmth);
    set ("width",    p.width);
    set ("bass",     p.bassDb);
    set ("air",      p.airDb);
    set ("lowcut",   p.lowCutHz);
    set ("release",  p.releaseMs);
    set ("ceiling",  -1.0f);
    set ("output",   0.0f);
    set ("bassmono", 1.0f);
}

void ClubMasterAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ClubMasterAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* ClubMasterAudioProcessor::createEditor()
{
    return new ClubMasterAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ClubMasterAudioProcessor();
}
