#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "SeleneLookAndFeel.h"
#include <functional>
#include <memory>

class SeleneAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer
{
public:
    explicit SeleneAudioProcessorEditor(SeleneAudioProcessor&);
    ~SeleneAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateBypassButtonAppearance();

    class RotaryControl : public juce::Component
    {
    public:
        RotaryControl(const juce::String& titleText,
                      bool isHero,
                      bool isVioletAccent,
                      std::function<juce::String(double)> formatter);

        juce::Slider& getSlider() noexcept { return slider; }
        void resized() override;
        void paint(juce::Graphics& g) override;
        void mouseEnter(const juce::MouseEvent&) override { hovering = true; repaint(); }
        void mouseExit(const juce::MouseEvent&) override  { hovering = false; repaint(); }

    private:
        juce::String title;
        bool hero = false;
        bool violet = false;
        bool hovering = false;
        bool dragging = false;
        std::function<juce::String(double)> formatValue;
        juce::Slider slider;
    };

    class MoonPhaseMedallion : public juce::Component
    {
    public:
        void setTelemetry(float bloom, float energy, float duckGain, bool frozen) noexcept;
        void paint(juce::Graphics& g) override;

    private:
        float displayedBloom = 1.0f;
        float displayedEnergy = 0.0f;
        float displayedDuck = 1.0f;
        bool isFrozen = false;
        float pulsePhase = 0.0f;
    };

    SeleneAudioProcessor& audioProcessor;
    SeleneUI::SeleneLookAndFeel lookAndFeel;

    // Header controls
    juce::ComboBox presetBox;
    juce::ToggleButton freezeButton;
    juce::ToggleButton bypassButton;

    // CAVERN section
    RotaryControl decayKnob;
    RotaryControl dampKnob;
    RotaryControl preDelayKnob;
    RotaryControl lowCutKnob;

    // LUNAR MOD section
    RotaryControl swayKnob;
    juce::ComboBox eclipseModeBox;
    RotaryControl eclipseAmountKnob;

    // Centerpiece
    MoonPhaseMedallion moonMedallion;

    // TIDE & SPACE section
    RotaryControl tideKnob;
    RotaryControl tideInputKnob;
    juce::ToggleButton sidechainButton;
    RotaryControl varnishKnob;
    RotaryControl mixKnob;
    RotaryControl outputKnob;

    // APVTS attachments
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    std::unique_ptr<SliderAttachment> decayAtt;
    std::unique_ptr<SliderAttachment> dampAtt;
    std::unique_ptr<SliderAttachment> preDelayAtt;
    std::unique_ptr<SliderAttachment> lowCutAtt;
    std::unique_ptr<SliderAttachment> swayAtt;
    std::unique_ptr<ComboAttachment>  eclipseModeAtt;
    std::unique_ptr<SliderAttachment> eclipseAmountAtt;
    std::unique_ptr<SliderAttachment> tideAtt;
    std::unique_ptr<SliderAttachment> tideInputAtt;
    std::unique_ptr<ButtonAttachment> sidechainAtt;
    std::unique_ptr<SliderAttachment> varnishAtt;
    std::unique_ptr<ButtonAttachment> freezeAtt;
    std::unique_ptr<SliderAttachment> mixAtt;
    std::unique_ptr<SliderAttachment> outputAtt;
    std::unique_ptr<ButtonAttachment> bypassAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SeleneAudioProcessorEditor)
};
