#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace EazyColours
{
    const juce::Colour bodyTop    { 0xffeeeef1 };
    const juce::Colour bodyBottom { 0xffd6d6db };
    const juce::Colour card       { 0xfff0f0f3 };
    const juce::Colour textDark   { 0xff3b3b42 };
    const juce::Colour textMid    { 0xff8b8b94 };
    const juce::Colour pink       { 0xffff4f7e };
    const juce::Colour cyan       { 0xff3cc8ff };
    const juce::Colour orange     { 0xffff8a3d };
    const juce::Colour sideTop    { 0xff505056 };
    const juce::Colour sideBottom { 0xff36363b };
    const juce::Colour screen     { 0xff16161b };
    const juce::Colour valueBox   { 0xff121216 };
}

/** Estética clara: tarjetas suaves con sombra, pantalla oscura con brillos de color, perillas oscuras con arco. */
class EazyLookAndFeel : public juce::LookAndFeel_V4
{
public:
    EazyLookAndFeel();

    static juce::Font font (float size, bool bold = false, float kerning = 0.0f);

    static void drawCard (juce::Graphics&, juce::Rectangle<float>, const juce::String& title);
    static void drawValueBox (juce::Graphics&, juce::Rectangle<float>, const juce::String& text, juce::Colour textColour = juce::Colours::white);
    static void drawPill (juce::Graphics&, juce::Rectangle<float>, const juce::String& text, bool active, juce::Colour activeColour);

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPosProportional,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
};
