#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

SeleneAudioProcessor::SeleneAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "SELENE_STATE", createParameterLayout())
{
    decayParam         = apvts.getRawParameterValue("decay");
    dampParam          = apvts.getRawParameterValue("damp");
    preDelayParam      = apvts.getRawParameterValue("preDelay");
    swayParam          = apvts.getRawParameterValue("sway");
    eclipseModeParam   = apvts.getRawParameterValue("eclipseMode");
    eclipseAmountParam = apvts.getRawParameterValue("eclipseAmount");
    tideParam          = apvts.getRawParameterValue("tide");
    varnishParam       = apvts.getRawParameterValue("varnish");
    freezeParam        = apvts.getRawParameterValue("freeze");
    mixParam           = apvts.getRawParameterValue("mix");
    outputParam        = apvts.getRawParameterValue("output");
    bypassParam        = apvts.getRawParameterValue("bypass");
}

juce::AudioProcessorValueTreeState::ParameterLayout SeleneAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> layout;

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "decay", 1 }, "Decay",
        juce::NormalisableRange<float>(0.5f, 35.0f, 0.05f, 0.38f), 5.2f,
        juce::AudioParameterFloatAttributes().withLabel("s")));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "damp", 1 }, "Damp",
        juce::NormalisableRange<float>(1200.0f, 14000.0f, 10.0f, 0.42f), 4200.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "preDelay", 1 }, "Pre-Delay",
        juce::NormalisableRange<float>(0.0f, 150.0f, 0.5f, 0.65f), 24.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "sway", 1 }, "Sway",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 30.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "eclipseMode", 1 }, "Eclipse Mode",
        juce::StringArray { "OFF", "SUB -12", "JUST 5TH", "DEEP OCT" }, 0));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "eclipseAmount", 1 }, "Eclipse",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "tide", 1 }, "Tide",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 32.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "varnish", 1 }, "Varnish",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 26.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    layout.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "freeze", 1 }, "Lunar Freeze", false));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "mix", 1 }, "Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 42.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    layout.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "output", 1 }, "Output",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    layout.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "bypass", 1 }, "Bypass", false));

    return { layout.begin(), layout.end() };
}

Selene::Params SeleneAudioProcessor::readParamsFromAPVTS() const noexcept
{
    Selene::Params p;
    p.decaySec      = juce::jlimit(0.5f, 35.0f, decayParam->load());
    p.dampHz        = juce::jlimit(1200.0f, 14000.0f, dampParam->load());
    p.preDelayMs    = juce::jlimit(0.0f, 150.0f, preDelayParam->load());
    p.sway          = juce::jlimit(0.0f, 1.0f, swayParam->load() * 0.01f);
    p.eclipseMode   = static_cast<Selene::EclipseMode>(juce::jlimit(0, 3, static_cast<int>(std::lrint(eclipseModeParam->load()))));
    p.eclipseAmount = juce::jlimit(0.0f, 1.0f, eclipseAmountParam->load() * 0.01f);
    p.tide          = juce::jlimit(0.0f, 1.0f, tideParam->load() * 0.01f);
    p.varnish       = juce::jlimit(0.0f, 1.0f, varnishParam->load() * 0.01f);
    p.freeze        = (freezeParam->load() >= 0.5f);
    p.mix           = juce::jlimit(0.0f, 1.0f, mixParam->load() * 0.01f);
    p.outputDb      = juce::jlimit(-12.0f, 12.0f, outputParam->load());
    p.bypass        = (bypassParam->load() >= 0.5f);
    return p;
}

void SeleneAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    dsp.setParams(readParamsFromAPVTS());
    dsp.prepare(sampleRate, samplesPerBlock);
}

void SeleneAudioProcessor::releaseResources()
{
    dsp.reset();
}

bool SeleneAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto mainOut = layouts.getMainOutputChannelSet();
    const auto mainIn  = layouts.getMainInputChannelSet();
    if (mainOut != juce::AudioChannelSet::stereo() && mainOut != juce::AudioChannelSet::mono())
        return false;
    return mainIn == mainOut;
}

void SeleneAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    midiMessages.clear();

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    dsp.setParams(readParamsFromAPVTS());

    const int numChannels = buffer.getNumChannels();
    if (numChannels == 1)
    {
        float* mono = buffer.getWritePointer(0);
        juce::AudioBuffer<float> stereoScratch(2, numSamples);
        stereoScratch.copyFrom(0, 0, mono, numSamples);
        stereoScratch.copyFrom(1, 0, mono, numSamples);
        dsp.processBlock(stereoScratch.getWritePointer(0), stereoScratch.getWritePointer(1), numSamples);
        const float* l = stereoScratch.getReadPointer(0);
        const float* r = stereoScratch.getReadPointer(1);
        for (int i = 0; i < numSamples; ++i)
            mono[i] = 0.5f * (l[i] + r[i]);
    }
    else if (numChannels >= 2)
    {
        dsp.processBlock(buffer.getWritePointer(0), buffer.getWritePointer(1), numSamples);
        for (int ch = 2; ch < numChannels; ++ch)
            buffer.clear(ch, 0, numSamples);
    }
}

void SeleneAudioProcessor::applyPreset(int index)
{
    const int clamped = juce::jlimit(0, static_cast<int>(Selene::kFactoryPresets.size()) - 1, index);
    currentProgramIndex.store(clamped);
    const auto& preset = Selene::kFactoryPresets[static_cast<size_t>(clamped)];

    auto setParam = [this](const juce::String& id, float plainValue)
    {
        if (auto* param = apvts.getParameter(id))
            param->setValueNotifyingHost(param->convertTo0to1(plainValue));
    };

    setParam("decay",         preset.decaySec);
    setParam("damp",          preset.dampHz);
    setParam("preDelay",      preset.preDelayMs);
    setParam("sway",          preset.swayPct);
    setParam("eclipseMode",   static_cast<float>(preset.eclipseMode));
    setParam("eclipseAmount", preset.eclipsePct);
    setParam("tide",          preset.tidePct);
    setParam("varnish",       preset.varnishPct);
    setParam("freeze",        preset.freeze ? 1.0f : 0.0f);
    setParam("mix",           preset.mixPct);
    setParam("output",        preset.outputDb);
    setParam("bypass",        0.0f);
}

void SeleneAudioProcessor::setCurrentProgram(int index)
{
    applyPreset(index);
}

const juce::String SeleneAudioProcessor::getProgramName(int index)
{
    if (index >= 0 && index < static_cast<int>(Selene::kFactoryPresets.size()))
        return Selene::kFactoryPresets[static_cast<size_t>(index)].name;
    return {};
}

void SeleneAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("currentProgram", currentProgramIndex.load(), nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void SeleneAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml(*xmlState);
        if (tree.hasProperty("currentProgram"))
            currentProgramIndex.store(static_cast<int>(tree.getProperty("currentProgram")));
        apvts.replaceState(tree);
    }
}

juce::AudioProcessorEditor* SeleneAudioProcessor::createEditor()
{
    return new SeleneAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SeleneAudioProcessor();
}
