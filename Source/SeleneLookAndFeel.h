#pragma once

#include <JuceHeader.h>
#include <cmath>

namespace SeleneUI
{

struct Palette
{
    static inline const juce::Colour obsidianBg    { 0xff0c0d11 };
    static inline const juce::Colour panelDark     { 0xff13151b };
    static inline const juce::Colour panelInset    { 0xff090a0e };
    static inline const juce::Colour parchment     { 0xffebe5d8 };
    static inline const juce::Colour moonSilver    { 0xff8b8994 };
    static inline const juce::Colour hairline      { 0xff2e303c };
    static inline const juce::Colour goldDim       { 0xff9a7e4a };
    static inline const juce::Colour gold          { 0xffd4af6a };
    static inline const juce::Colour goldBright    { 0xfff0cf85 };
    static inline const juce::Colour lunarViolet   { 0xff9b7ed9 };
    static inline const juce::Colour lunarLav      { 0xffc3aef0 };
    static inline const juce::Colour knobCapDark   { 0xff161820 };
    static inline const juce::Colour knobCapLight  { 0xff272a36 };
};

inline void drawFourPointStar(juce::Graphics& g, float cx, float cy, float outerR, float innerR)
{
    juce::Path star;
    for (int i = 0; i < 8; ++i)
    {
        const float angle = static_cast<float>(i) * (juce::MathConstants<float>::pi * 0.25f) - juce::MathConstants<float>::halfPi;
        const float r = ((i & 1) == 0) ? outerR : innerR;
        const float px = cx + std::cos(angle) * r;
        const float py = cy + std::sin(angle) * r;
        if (i == 0)
            star.startNewSubPath(px, py);
        else
            star.lineTo(px, py);
    }
    star.closeSubPath();
    g.fillPath(star);
}

class SeleneLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SeleneLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, Palette::obsidianBg);
        setColour(juce::ComboBox::backgroundColourId, Palette::panelInset);
        setColour(juce::ComboBox::textColourId, Palette::parchment);
        setColour(juce::ComboBox::outlineColourId, Palette::hairline);
        setColour(juce::ComboBox::arrowColourId, Palette::gold);
        setColour(juce::PopupMenu::backgroundColourId, Palette::panelDark);
        setColour(juce::PopupMenu::textColourId, Palette::parchment);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, Palette::gold.withAlpha(0.22f));
        setColour(juce::PopupMenu::highlightedTextColourId, Palette::goldBright);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional,
                          float rotaryStartAngle,
                          float rotaryEndAngle,
                          juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                   static_cast<float>(width), static_cast<float>(height)).reduced(4.0f);
        const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
        const bool isHero = static_cast<bool>(slider.getProperties().getWithDefault("heroKnob", false));
        const bool isViolet = static_cast<bool>(slider.getProperties().getWithDefault("violetAccent", false));

        const auto activeColour = isViolet ? Palette::lunarLav : (isHero ? Palette::goldBright : Palette::gold);

        // Delicate celestial star-tick marks around the dial (11 positions)
        const int numTicks = 11;
        for (int i = 0; i < numTicks; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(numTicks - 1);
            const float a = rotaryStartAngle + t * (rotaryEndAngle - rotaryStartAngle) - juce::MathConstants<float>::halfPi;
            const bool active = (t <= sliderPosProportional + 0.01f);
            const bool isCardinal = (i == 0 || i == 5 || i == 10);

            if (isCardinal)
            {
                const float rStar = radius + 0.5f;
                g.setColour(active ? activeColour : Palette::hairline.brighter(0.25f));
                drawFourPointStar(g, cx + std::cos(a) * rStar, cy + std::sin(a) * rStar,
                                  isHero ? 3.2f : 2.6f, isHero ? 1.1f : 0.9f);
            }
            else
            {
                const float rOuter = radius + 1.2f;
                const float rInner = radius - 2.0f;
                g.setColour(active ? activeColour.withAlpha(0.88f) : Palette::hairline);
                g.drawLine(cx + std::cos(a) * rInner, cy + std::sin(a) * rInner,
                           cx + std::cos(a) * rOuter, cy + std::sin(a) * rOuter, 1.0f);
            }
        }

        const float knobR = radius * 0.76f;

        // Subtle obsidian drop shadow
        g.setColour(juce::Colours::black.withAlpha(0.62f));
        g.fillEllipse(cx - knobR + 1.2f, cy - knobR + 2.6f, knobR * 2.0f, knobR * 2.0f);

        // Active celestial arc ring
        const float arcR = knobR + 2.4f;
        juce::Path trackArc;
        trackArc.addCentredArc(cx, cy, arcR, arcR, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(Palette::hairline.withAlpha(0.65f));
        g.strokePath(trackArc, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (sliderPosProportional > 0.002f)
        {
            juce::Path valArc;
            valArc.addCentredArc(cx, cy, arcR, arcR, 0.0f, rotaryStartAngle, angle, true);
            g.setColour(activeColour.withAlpha(isHero ? 0.95f : 0.85f));
            g.strokePath(valArc, juce::PathStrokeType(isHero ? 2.1f : 1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Machined dark obsidian knob body
        juce::ColourGradient bodyGrad(Palette::knobCapLight, cx - knobR * 0.4f, cy - knobR * 0.55f,
                                      Palette::knobCapDark, cx + knobR * 0.45f, cy + knobR * 0.6f, true);
        g.setGradientFill(bodyGrad);
        g.fillEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f);

        // Fine antique gold rim
        g.setColour(isHero ? Palette::gold.withAlpha(0.55f) : Palette::hairline.brighter(0.25f));
        g.drawEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f, 1.0f);

        // Inner bevel ring
        const float innerR = knobR * 0.72f;
        g.setColour(Palette::panelInset.withAlpha(0.55f));
        g.drawEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f, 0.8f);

        // Gold pointer indicator
        const float ptrAngle = angle - juce::MathConstants<float>::halfPi;
        const float pStart = knobR * 0.28f;
        const float pEnd = knobR * 0.84f;
        g.setColour(activeColour);
        g.drawLine(cx + std::cos(ptrAngle) * pStart, cy + std::sin(ptrAngle) * pStart,
                   cx + std::cos(ptrAngle) * pEnd,   cy + std::sin(ptrAngle) * pEnd,
                   isHero ? 2.2f : 1.8f);
    }

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                          bool shouldDrawButtonAsHighlighted,
                          bool /*shouldDrawButtonAsDown*/) override
    {
        const auto bounds = button.getLocalBounds().toFloat().reduced(0.8f);
        const bool on = button.getToggleState();
        const bool isFreeze = static_cast<bool>(button.getProperties().getWithDefault("freezeButton", false));

        const auto accent = isFreeze ? Palette::lunarViolet : Palette::gold;
        const auto accentBright = isFreeze ? Palette::lunarLav : Palette::goldBright;

        if (on)
        {
            juce::ColourGradient grad(accent.withAlpha(0.32f), bounds.getX(), bounds.getY(),
                                      Palette::panelDark, bounds.getX(), bounds.getBottom(), false);
            g.setGradientFill(grad);
        }
        else
        {
            g.setColour(shouldDrawButtonAsHighlighted ? Palette::panelDark : Palette::panelInset);
        }
        g.fillRoundedRectangle(bounds, 3.0f);

        g.setColour(on ? accentBright.withAlpha(0.90f)
                       : (shouldDrawButtonAsHighlighted ? Palette::moonSilver : Palette::hairline));
        g.drawRoundedRectangle(bounds, 3.0f, 1.0f);

        // Celestial dot indicator on left
        const float ledR = 3.1f;
        const float ledX = bounds.getX() + 10.0f;
        const float ledY = bounds.getCentreY();
        if (on)
        {
            g.setColour(accent.withAlpha(0.40f));
            g.fillEllipse(ledX - ledR * 2.1f, ledY - ledR * 2.1f, ledR * 4.2f, ledR * 4.2f);
            g.setColour(accentBright);
        }
        else
        {
            g.setColour(Palette::hairline.brighter(0.15f));
        }
        g.fillEllipse(ledX - ledR, ledY - ledR, ledR * 2.0f, ledR * 2.0f);

        g.setColour(on ? Palette::parchment : Palette::moonSilver);
        g.setFont(juce::Font(juce::FontOptions(10.5f).withStyle("Bold")));
        g.drawText(button.getButtonText(),
                   bounds.withTrimmedLeft(18.0f).withTrimmedRight(5.0f),
                   juce::Justification::centred, false);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                      int /*buttonX*/, int /*buttonY*/, int /*buttonW*/, int /*buttonH*/,
                      juce::ComboBox& box) override
    {
        const auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
        g.setColour(Palette::panelInset);
        g.fillRoundedRectangle(bounds, 3.0f);

        g.setColour(box.hasKeyboardFocus(true) ? Palette::goldBright : Palette::hairline);
        g.drawRoundedRectangle(bounds, 3.0f, 1.0f);

        const float ax = static_cast<float>(width) - 13.0f;
        const float ay = static_cast<float>(height) * 0.5f - 1.5f;
        juce::Path arrow;
        arrow.addTriangle(ax, ay, ax + 6.0f, ay, ax + 3.0f, ay + 4.0f);
        g.setColour(Palette::gold);
        g.fillPath(arrow);
    }

    juce::Font getComboBoxFont(juce::ComboBox& /*box*/) override
    {
        return juce::Font(juce::FontOptions(11.0f).withStyle("Bold"));
    }

    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds(8, 1, box.getWidth() - 24, box.getHeight() - 2);
        label.setFont(getComboBoxFont(box));
    }
};

} // namespace SeleneUI
