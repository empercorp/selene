#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

using namespace SeleneUI;

namespace
{

void drawSectionPanel(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
{
    const auto f = area.toFloat();
    g.setColour(Palette::panelDark);
    g.fillRoundedRectangle(f, 5.0f);

    g.setColour(Palette::hairline);
    g.drawRoundedRectangle(f.reduced(0.5f), 5.0f, 1.0f);

    // Subtle antique gold top hairline
    g.setColour(Palette::gold.withAlpha(0.42f));
    g.fillRect(f.getX() + 12.0f, f.getY() + 1.0f, f.getWidth() - 24.0f, 1.2f);

    g.setColour(Palette::goldBright.withAlpha(0.92f));
    g.setFont(juce::Font(juce::FontOptions(10.5f).withStyle("Bold")));
    g.drawText(title, area.getX() + 12, area.getY() + 8, area.getWidth() - 24, 16,
               juce::Justification::centredLeft, false);

    g.setColour(Palette::hairline.withAlpha(0.75f));
    g.drawHorizontalLine(area.getY() + 27, static_cast<float>(area.getX() + 10),
                         static_cast<float>(area.getRight() - 10));
}

} // namespace

//==============================================================================
// RotaryControl
//==============================================================================
SeleneAudioProcessorEditor::RotaryControl::RotaryControl(const juce::String& titleText,
                                                         bool isHero,
                                                         bool isVioletAccent,
                                                         std::function<juce::String(double)> formatter)
    : title(titleText), hero(isHero), violet(isVioletAccent), formatValue(std::move(formatter))
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider.setMouseDragSensitivity(145);
    slider.getProperties().set("heroKnob", hero);
    slider.getProperties().set("violetAccent", violet);
    slider.onDragStart   = [this]() { dragging = true; repaint(); };
    slider.onDragEnd     = [this]() { dragging = false; repaint(); };
    slider.onValueChange = [this]() { repaint(); };
    slider.addMouseListener(this, false);
    addAndMakeVisible(slider);
}

void SeleneAudioProcessorEditor::RotaryControl::resized()
{
    auto area = getLocalBounds();
    const int labelHeight = 24;
    const int knobAreaH = std::max(44, area.getHeight() - labelHeight);
    const int side = std::min(area.getWidth(), knobAreaH);
    slider.setBounds(area.withHeight(knobAreaH).withSizeKeepingCentre(side, side));
}

void SeleneAudioProcessorEditor::RotaryControl::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds();
    const auto labelArea = area.withTop(area.getBottom() - 23);
    const bool showVal = hovering || dragging;

    if (showVal)
    {
        const auto pill = labelArea.reduced(6, 2).toFloat();
        g.setColour(Palette::panelInset);
        g.fillRoundedRectangle(pill, 3.0f);
        g.setColour((violet ? Palette::lunarViolet : Palette::gold).withAlpha(0.85f));
        g.drawRoundedRectangle(pill, 3.0f, 1.0f);

        g.setColour(violet ? Palette::lunarLav : Palette::goldBright);
        g.setFont(juce::Font(juce::FontOptions(10.5f).withStyle("Bold")));
        g.drawText(formatValue(slider.getValue()), labelArea, juce::Justification::centred, false);
    }
    else
    {
        g.setColour(hero ? Palette::parchment : Palette::parchment.withAlpha(0.88f));
        g.setFont(juce::Font(juce::FontOptions(hero ? 11.2f : 10.2f).withStyle("Bold")));
        g.drawText(title, labelArea, juce::Justification::centred, false);
    }
}

//==============================================================================
// MoonPhaseMedallion
//==============================================================================
void SeleneAudioProcessorEditor::MoonPhaseMedallion::setTelemetry(float bloom, float energy,
                                                                  float duckGain, bool frozen) noexcept
{
    const float targetBloom = std::clamp(bloom, 0.0f, 1.0f);
    const float targetEnergy = std::clamp(energy, 0.0f, 1.0f);
    const float targetDuck = std::clamp(duckGain, 0.0f, 1.0f);

    displayedBloom  += 0.16f * (targetBloom - displayedBloom);
    displayedEnergy += 0.18f * (targetEnergy - displayedEnergy);
    displayedDuck   += 0.22f * (targetDuck - displayedDuck);
    isFrozen = frozen;

    pulsePhase += frozen ? 0.075f : 0.03f;
    if (pulsePhase >= juce::MathConstants<float>::twoPi)
        pulsePhase -= juce::MathConstants<float>::twoPi;

    repaint();
}

void SeleneAudioProcessorEditor::MoonPhaseMedallion::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds();
    const auto f = bounds.toFloat();

    // Obsidian celestial background panel
    g.setColour(Palette::panelDark);
    g.fillRoundedRectangle(f, 5.0f);
    g.setColour(isFrozen ? Palette::lunarViolet.withAlpha(0.65f) : Palette::hairline);
    g.drawRoundedRectangle(f.reduced(0.5f), 5.0f, 1.0f);

    // Top accent bar
    g.setColour(isFrozen ? Palette::lunarLav.withAlpha(0.75f) : Palette::gold.withAlpha(0.45f));
    g.fillRect(f.getX() + 14.0f, f.getY() + 1.0f, f.getWidth() - 28.0f, 1.2f);

    // Title
    g.setColour(isFrozen ? Palette::lunarLav : Palette::goldBright.withAlpha(0.92f));
    g.setFont(juce::Font(juce::FontOptions(10.5f).withStyle("Bold")));
    g.drawText(isFrozen ? "LUNAR FREEZE" : "MOON PHASE",
               bounds.getX() + 8, bounds.getY() + 8, bounds.getWidth() - 16, 16,
               juce::Justification::centred, false);

    g.setColour(Palette::hairline.withAlpha(0.7f));
    g.drawHorizontalLine(bounds.getY() + 27, f.getX() + 12.0f, f.getRight() - 12.0f);

    // Medallion center
    const float cx = f.getCentreX();
    const float cy = f.getY() + 168.0f;
    const float outerR = 68.0f;
    const float moonR = 44.0f;

    // Sparse 4-point antique gold stars in the dark field around the medallion
    struct StarPos { float dx; float dy; float sz; float alpha; };
    constexpr StarPos kStars[] = {
        { -64.0f, -92.0f, 3.2f, 0.72f },
        {  58.0f, -84.0f, 2.5f, 0.58f },
        { -72.0f,  52.0f, 2.2f, 0.45f },
        {  68.0f,  66.0f, 3.0f, 0.68f },
        { -44.0f,  98.0f, 2.4f, 0.52f },
        {  48.0f, -106.0f, 2.0f, 0.48f }
    };
    const auto starColour = isFrozen ? Palette::lunarLav : Palette::goldBright;
    for (const auto& s : kStars)
    {
        g.setColour(starColour.withAlpha(s.alpha));
        drawFourPointStar(g, cx + s.dx, cy + s.dy, s.sz, s.sz * 0.34f);
    }

    // Outer obsidian medallion well
    juce::ColourGradient wellGrad(Palette::panelDark.brighter(0.05f), cx, cy - outerR * 0.4f,
                                  Palette::panelInset, cx, cy + outerR, true);
    g.setGradientFill(wellGrad);
    g.fillEllipse(cx - outerR, cy - outerR, outerR * 2.0f, outerR * 2.0f);

    // Thin warm-gold (or violet in Freeze) celestial ring
    const auto ringCol = isFrozen ? Palette::lunarViolet : Palette::gold;
    g.setColour(ringCol.withAlpha(0.75f));
    g.drawEllipse(cx - outerR, cy - outerR, outerR * 2.0f, outerR * 2.0f, 1.25f);

    // Inner delicate orbital ring + 12 zodiac-like ticks
    const float orbitR = outerR - 8.0f;
    g.setColour(Palette::hairline.withAlpha(0.85f));
    g.drawEllipse(cx - orbitR, cy - orbitR, orbitR * 2.0f, orbitR * 2.0f, 0.8f);

    for (int i = 0; i < 12; ++i)
    {
        const float a = static_cast<float>(i) * (juce::MathConstants<float>::twoPi / 12.0f);
        const float r1 = orbitR - ((i % 3 == 0) ? 4.5f : 2.2f);
        const float r2 = orbitR + 2.0f;
        g.setColour((i % 3 == 0) ? ringCol.withAlpha(0.75f) : Palette::hairline);
        g.drawLine(cx + std::cos(a) * r1, cy + std::sin(a) * r1,
                   cx + std::cos(a) * r2, cy + std::sin(a) * r2, 1.0f);
    }

    // Soft atmospheric lunar halo glow
    const float breathe = 0.5f + 0.5f * std::sin(pulsePhase);
    const float haloStrength = isFrozen ? (0.34f + 0.14f * breathe)
                                        : (0.10f + 0.36f * displayedBloom);
    const float haloR = moonR * (1.28f + 0.18f * displayedBloom);
    const auto glowColour = isFrozen ? Palette::lunarViolet : Palette::gold;
    juce::ColourGradient haloGrad(glowColour.withAlpha(haloStrength), cx, cy,
                                  glowColour.withAlpha(0.0f), cx + haloR, cy, true);
    g.setGradientFill(haloGrad);
    g.fillEllipse(cx - haloR, cy - haloR, haloR * 2.0f, haloR * 2.0f);

    // Unlit obsidian lunar body
    g.setColour(juce::Colour(0xff101119));
    g.fillEllipse(cx - moonR, cy - moonR, moonR * 2.0f, moonR * 2.0f);
    g.setColour(Palette::hairline.withAlpha(0.65f));
    g.drawEllipse(cx - moonR, cy - moonR, moonR * 2.0f, moonR * 2.0f, 0.9f);

    // Waxing/Waning Illuminated Moon Phase (exact elliptical terminator)
    // Ranges from poetic golden crescent (0.20) up to full luminous Moon (1.0) with Tide Bloom
    const float illum = isFrozen
        ? std::clamp(0.72f + 0.18f * breathe, 0.0f, 1.0f)
        : std::clamp(0.20f + 0.80f * displayedBloom, 0.0f, 1.0f);
    const float k = 1.0f - 2.0f * illum; // +1 = new, 0 = half, -1 = full

    juce::Path moonPath;
    constexpr int kSteps = 44;
    for (int i = 0; i <= kSteps; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(kSteps);
        const float a = -juce::MathConstants<float>::halfPi + t * juce::MathConstants<float>::pi;
        const float px = cx + moonR * std::cos(a);
        const float py = cy + moonR * std::sin(a);
        if (i == 0)
            moonPath.startNewSubPath(px, py);
        else
            moonPath.lineTo(px, py);
    }
    for (int i = kSteps; i >= 0; --i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(kSteps);
        const float a = -juce::MathConstants<float>::halfPi + t * juce::MathConstants<float>::pi;
        const float px = cx + moonR * k * std::cos(a);
        const float py = cy + moonR * std::sin(a);
        moonPath.lineTo(px, py);
    }
    moonPath.closeSubPath();

    const auto moonBright = isFrozen ? Palette::lunarLav : Palette::parchment;
    const auto moonWarm   = isFrozen ? Palette::lunarViolet : Palette::gold;
    juce::ColourGradient moonGrad(moonBright, cx + moonR * 0.35f, cy - moonR * 0.25f,
                                  moonWarm,   cx - moonR * 0.55f, cy + moonR * 0.55f, true);
    g.setGradientFill(moonGrad);
    g.fillPath(moonPath);

    // Subtle surface rim sheen on illuminated limb
    g.setColour(moonBright.withAlpha(0.35f));
    g.strokePath(moonPath, juce::PathStrokeType(0.8f));

    // Bottom telemetry readout: Tide Ducking / Bloom bar
    const float barY = f.getBottom() - 62.0f;
    const float barX = f.getX() + 18.0f;
    const float barW = f.getWidth() - 36.0f;

    g.setColour(Palette::moonSilver);
    g.setFont(juce::Font(juce::FontOptions(9.2f).withStyle("Bold")));
    g.drawText("TIDE BLOOM", static_cast<int>(barX), static_cast<int>(barY - 15.0f),
               static_cast<int>(barW), 13, juce::Justification::centredLeft, false);

    const int bloomPct = static_cast<int>(std::round(displayedBloom * 100.0f));
    g.setColour(isFrozen ? Palette::lunarLav : Palette::goldBright);
    g.drawText(juce::String(bloomPct) + "%", static_cast<int>(barX), static_cast<int>(barY - 15.0f),
               static_cast<int>(barW), 13, juce::Justification::centredRight, false);

    const juce::Rectangle<float> track(barX, barY, barW, 5.0f);
    g.setColour(Palette::panelInset);
    g.fillRoundedRectangle(track, 2.5f);
    g.setColour(Palette::hairline);
    g.drawRoundedRectangle(track, 2.5f, 0.8f);

    const float fillW = std::max(0.0f, barW * displayedBloom);
    if (fillW > 1.0f)
    {
        g.setColour(isFrozen ? Palette::lunarLav : Palette::gold);
        g.fillRoundedRectangle(barX, barY, fillW, 5.0f, 2.5f);
    }

    // Ducking indicator bar
    const float duckAmt = std::clamp(1.0f - displayedDuck, 0.0f, 1.0f);
    const float duckY = barY + 24.0f;
    g.setColour(Palette::moonSilver);
    g.drawText("TRANSIENT DUCK", static_cast<int>(barX), static_cast<int>(duckY - 14.0f),
               static_cast<int>(barW), 13, juce::Justification::centredLeft, false);

    const juce::Rectangle<float> dTrack(barX, duckY, barW, 4.0f);
    g.setColour(Palette::panelInset);
    g.fillRoundedRectangle(dTrack, 2.0f);
    if (duckAmt > 0.01f)
    {
        g.setColour(Palette::lunarViolet.withAlpha(0.9f));
        g.fillRoundedRectangle(barX, duckY, barW * duckAmt, 4.0f, 2.0f);
    }

    // Subtle poetic footer tag
    g.setColour(Palette::moonSilver.withAlpha(0.75f));
    g.setFont(juce::Font(juce::FontOptions(8.8f)));
    g.drawText(isFrozen ? "SUSTAINING PAD" : "NOCTURNAL HALO",
               bounds.getX() + 8, bounds.getBottom() - 22, bounds.getWidth() - 16, 14,
               juce::Justification::centred, false);
}

//==============================================================================
// SeleneAudioProcessorEditor
//==============================================================================
SeleneAudioProcessorEditor::SeleneAudioProcessorEditor(SeleneAudioProcessor& p)
    : AudioProcessorEditor(&p),
      audioProcessor(p),
      decayKnob("DECAY", false, false,
                [](double v) { return juce::String(v, v >= 10.0 ? 1 : 2) + " s"; }),
      dampKnob("DAMP", false, false,
               [](double v) { return (v >= 1000.0) ? (juce::String(v / 1000.0, 2) + " kHz")
                                                   : (juce::String(static_cast<int>(std::round(v))) + " Hz"); }),
      preDelayKnob("PRE-DELAY", false, false,
                   [](double v) { return juce::String(static_cast<int>(std::round(v))) + " ms"; }),
      swayKnob("SWAY", true, false,
               [](double v) { return juce::String(static_cast<int>(std::round(v))) + "%"; }),
      eclipseAmountKnob("ECLIPSE", false, true,
                        [](double v) { return juce::String(static_cast<int>(std::round(v))) + "%"; }),
      tideKnob("TIDE", true, true,
               [](double v) { return juce::String(static_cast<int>(std::round(v))) + "%"; }),
      varnishKnob("VARNISH", false, false,
                  [](double v) { return juce::String(static_cast<int>(std::round(v))) + "%"; }),
      mixKnob("MIX", false, false,
              [](double v) { return juce::String(static_cast<int>(std::round(v))) + "%"; }),
      outputKnob("OUTPUT", false, false,
                 [](double v) { return (v > 0.05 ? "+" : "") + juce::String(v, 1) + " dB"; })
{
    setLookAndFeel(&lookAndFeel);
    setSize(860, 440);

    // Preset selector
    for (int i = 0; i < audioProcessor.getNumPrograms(); ++i)
        presetBox.addItem(audioProcessor.getProgramName(i), i + 1);
    presetBox.setSelectedId(audioProcessor.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]()
    {
        const int idx = presetBox.getSelectedItemIndex();
        if (idx >= 0)
            audioProcessor.applyPreset(idx);
    };
    addAndMakeVisible(presetBox);

    // Freeze latch button
    freezeButton.setButtonText("FREEZE");
    freezeButton.getProperties().set("freezeButton", true);
    addAndMakeVisible(freezeButton);

    // Bypass button
    bypassButton.setButtonText("ACTIVE");
    bypassButton.onClick = [this]() { updateBypassButtonAppearance(); };
    addAndMakeVisible(bypassButton);

    // Eclipse mode ComboBox
    eclipseModeBox.addItem("OFF", 1);
    eclipseModeBox.addItem("SUB -12", 2);
    eclipseModeBox.addItem("JUST 5TH", 3);
    eclipseModeBox.addItem("DEEP OCT", 4);
    addAndMakeVisible(eclipseModeBox);

    // Add all controls
    addAndMakeVisible(decayKnob);
    addAndMakeVisible(dampKnob);
    addAndMakeVisible(preDelayKnob);
    addAndMakeVisible(swayKnob);
    addAndMakeVisible(eclipseAmountKnob);
    addAndMakeVisible(moonMedallion);
    addAndMakeVisible(tideKnob);
    addAndMakeVisible(varnishKnob);
    addAndMakeVisible(mixKnob);
    addAndMakeVisible(outputKnob);

    // Attach to APVTS
    auto& apvts = audioProcessor.getAPVTS();
    decayAtt         = std::make_unique<SliderAttachment>(apvts, "decay", decayKnob.getSlider());
    dampAtt          = std::make_unique<SliderAttachment>(apvts, "damp", dampKnob.getSlider());
    preDelayAtt      = std::make_unique<SliderAttachment>(apvts, "preDelay", preDelayKnob.getSlider());
    swayAtt          = std::make_unique<SliderAttachment>(apvts, "sway", swayKnob.getSlider());
    eclipseModeAtt   = std::make_unique<ComboAttachment>(apvts, "eclipseMode", eclipseModeBox);
    eclipseAmountAtt = std::make_unique<SliderAttachment>(apvts, "eclipseAmount", eclipseAmountKnob.getSlider());
    tideAtt          = std::make_unique<SliderAttachment>(apvts, "tide", tideKnob.getSlider());
    varnishAtt       = std::make_unique<SliderAttachment>(apvts, "varnish", varnishKnob.getSlider());
    freezeAtt        = std::make_unique<ButtonAttachment>(apvts, "freeze", freezeButton);
    mixAtt           = std::make_unique<SliderAttachment>(apvts, "mix", mixKnob.getSlider());
    outputAtt        = std::make_unique<SliderAttachment>(apvts, "output", outputKnob.getSlider());
    bypassAtt        = std::make_unique<ButtonAttachment>(apvts, "bypass", bypassButton);

    updateBypassButtonAppearance();
    startTimerHz(30);
}

SeleneAudioProcessorEditor::~SeleneAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void SeleneAudioProcessorEditor::updateBypassButtonAppearance()
{
    bypassButton.setButtonText(bypassButton.getToggleState() ? "BYPASS" : "ACTIVE");
}

void SeleneAudioProcessorEditor::timerCallback()
{
    updateBypassButtonAppearance();
    moonMedallion.setTelemetry(audioProcessor.getTideBloom(),
                               audioProcessor.getWetEnergy(),
                               audioProcessor.getDuckGain(),
                               audioProcessor.isFreezeActive());
}

void SeleneAudioProcessorEditor::paint(juce::Graphics& g)
{
    // Deep midnight obsidian cracked-varnish background
    juce::ColourGradient bgGrad(Palette::obsidianBg.brighter(0.03f), 0.0f, 0.0f,
                                Palette::panelInset, 0.0f, static_cast<float>(getHeight()), false);
    g.setGradientFill(bgGrad);
    g.fillAll();

    // Header bar
    const auto headerArea = getLocalBounds().removeFromTop(54);
    g.setColour(Palette::panelDark);
    g.fillRect(headerArea);

    g.setColour(Palette::gold.withAlpha(0.35f));
    g.drawHorizontalLine(headerArea.getBottom() - 1, 0.0f, static_cast<float>(getWidth()));

    // Subtle tiny gold stars flanking the brand title
    g.setColour(Palette::goldBright.withAlpha(0.85f));
    drawFourPointStar(g, 20.0f, 27.0f, 4.2f, 1.4f);

    // SELENE. title + Emperess Corp subtitle
    g.setColour(Palette::parchment);
    g.setFont(juce::Font(juce::FontOptions(22.0f).withStyle("Bold")));
    g.drawText("SELENE.", 32, 10, 118, 28, juce::Justification::centredLeft, false);

    g.setColour(Palette::moonSilver);
    g.setFont(juce::Font(juce::FontOptions(10.0f).withStyle("Bold")));
    g.drawText("EMPERESS CORP  //  NOCTURNAL TIDAL REVERB", 146, 19, 290, 16,
               juce::Justification::centredLeft, false);

    // Section panels
    const int topY = 64;
    const int panelH = getHeight() - topY - 14;
    drawSectionPanel(g, { 14,  topY, 196, panelH }, "CAVERN");
    drawSectionPanel(g, { 220, topY, 196, panelH }, "LUNAR MOD");
    // Center Moon Phase Medallion draws its own panel at { 426, topY, 186, panelH }
    drawSectionPanel(g, { 622, topY, 224, panelH }, "TIDE & SPACE");

    // Subtle Eclipse Mode sub-label inside LUNAR MOD
    g.setColour(Palette::moonSilver);
    g.setFont(juce::Font(juce::FontOptions(9.5f).withStyle("Bold")));
    g.drawText("ECLIPSE HALO MODE", 234, topY + 194, 168, 14, juce::Justification::centred, false);
}

void SeleneAudioProcessorEditor::resized()
{
    // Header controls (right side)
    presetBox.setBounds(456, 14, 192, 26);
    freezeButton.setBounds(658, 14, 92, 26);
    bypassButton.setBounds(758, 14, 88, 26);

    const int topY = 64;
    const int panelH = getHeight() - topY - 14; // 362

    // 1. CAVERN panel { 14, 64, 196, 362 }
    decayKnob.setBounds(48, topY + 46, 128, 134);
    dampKnob.setBounds(22, topY + 206, 90, 118);
    preDelayKnob.setBounds(112, topY + 206, 90, 118);

    // 2. LUNAR MOD panel { 220, 64, 196, 362 }
    swayKnob.setBounds(252, topY + 40, 132, 144);
    eclipseModeBox.setBounds(244, topY + 210, 148, 26);
    eclipseAmountKnob.setBounds(270, topY + 244, 96, 108);

    // 3. Centerpiece Moon Phase Medallion { 426, 64, 186, 362 }
    moonMedallion.setBounds(426, topY, 186, panelH);

    // 4. TIDE & SPACE panel { 622, 64, 224, 362 }
    tideKnob.setBounds(630, topY + 44, 114, 136);
    varnishKnob.setBounds(744, topY + 56, 94, 120);
    mixKnob.setBounds(634, topY + 206, 98, 120);
    outputKnob.setBounds(736, topY + 206, 98, 120);
}
