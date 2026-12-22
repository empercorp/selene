#pragma once

#include <JuceHeader.h>
#include "SeleneDSP.h"
#include "Presets.h"
#include <atomic>

class SeleneAudioProcessor : public juce::AudioProcessor
{
public:
    SeleneAudioProcessor();
    ~SeleneAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return static_cast<int>(Selene::kFactoryPresets.size()); }
    int getCurrentProgram() override { return currentProgramIndex.load(); }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int /*index*/, const juce::String& /*newName*/) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    void applyPreset(int index);

    float getTideBloom() const noexcept { return dsp.getTideBloom(); }
    float getWetEnergy() const noexcept { return dsp.getWetEnergy(); }
    float getDuckGain() const noexcept { return dsp.getDuckGain(); }
    bool isFreezeActive() const noexcept { return dsp.isFreezeActive(); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    Selene::Params readParamsFromAPVTS() const noexcept;

    juce::AudioProcessorValueTreeState apvts;
    Selene::SeleneDSP dsp;

    std::atomic<float>* decayParam = nullptr;
    std::atomic<float>* dampParam = nullptr;
    std::atomic<float>* preDelayParam = nullptr;
    std::atomic<float>* lowCutParam = nullptr;
    std::atomic<float>* swayParam = nullptr;
    std::atomic<float>* eclipseModeParam = nullptr;
    std::atomic<float>* eclipseAmountParam = nullptr;
    std::atomic<float>* tideParam = nullptr;
    std::atomic<float>* tideInputParam = nullptr;
    std::atomic<float>* tideSidechainParam = nullptr;
    std::atomic<float>* varnishParam = nullptr;
    std::atomic<float>* freezeParam = nullptr;
    std::atomic<float>* mixParam = nullptr;
    std::atomic<float>* outputParam = nullptr;
    std::atomic<float>* bypassParam = nullptr;

    std::atomic<int> currentProgramIndex { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SeleneAudioProcessor)
};
