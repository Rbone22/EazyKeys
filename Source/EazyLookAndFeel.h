#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace EazyColours
{
    const juce::Colour background { 0xff141216 };
    const juce::Colour mainPanel  { 0xff26131f };
    const juce::Colour pink       { 0xffff4f7e };
    const juce::Colour magenta    { 0xffb03a78 };
    const juce::Colour blue       { 0xff1a86b0 };
    const juce::Colour navy       { 0xff2c4d93 };
    const juce::Colour red        { 0xffa8303a };
    const juce::Colour orange     { 0xffd8661f };
    const juce::Colour amber      { 0xffe0a010 };
    const juce::Colour green      { 0xff21936a };
    const juce::Colour olive      { 0xff7f9622 };
    const juce::Colour teal       { 0xff1f9696 };
    const juce::Colour textDim    { 0xff8a7f88 };
}

/** Estética: perillas brillantes de color sobre paneles oscuros tintados. */
class EazyLookAndFeel : public juce::LookAndFeel_V4
{
public:
    EazyLookAndFeel();

    /** Dibuja una perilla de color con sombra, brillo diagonal e indicador blanco. */
    static void drawKnob (juce::Graphics&, juce::Rectangle<float> bounds, juce::Colour colour, float angle);

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPosProportional,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
};
