#include "EazyLookAndFeel.h"

using namespace juce;

EazyLookAndFeel::EazyLookAndFeel()
{
    setColour (Slider::textBoxTextColourId, Colours::white);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (TooltipWindow::backgroundColourId, Colour (0xff201a20));
    setColour (TooltipWindow::textColourId, Colours::white);
}

void EazyLookAndFeel::drawKnob (Graphics& g, Rectangle<float> bounds, Colour colour, float angle)
{
    const auto size = jmin (bounds.getWidth(), bounds.getHeight());
    auto outer = bounds.withSizeKeepingCentre (size, size);
    const auto centre = outer.getCentre();

    // Sombra exterior
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillEllipse (outer.translated (0.0f, size * 0.035f));

    // Anillo negro
    g.setColour (Colour (0xff050505));
    g.fillEllipse (outer);

    // Cuerpo con degradado
    auto body = outer.reduced (size * 0.07f);
    ColourGradient grad (colour.brighter (0.45f), body.getX(), body.getY(),
                         colour.darker (0.55f), body.getRight(), body.getBottom(), false);
    g.setGradientFill (grad);
    g.fillEllipse (body);

    // Brillo diagonal (mitad inferior derecha más oscura)
    {
        Path half;
        half.addCentredArc (centre.x, centre.y, body.getWidth() * 0.5f, body.getHeight() * 0.5f, 0.0f,
                            MathConstants<float>::pi * 0.25f, MathConstants<float>::pi * 1.25f, true);
        half.closeSubPath();
        g.setColour (Colours::black.withAlpha (0.18f));
        g.fillPath (half);
    }

    // Reflejo superior
    g.setColour (Colours::white.withAlpha (0.10f));
    g.fillEllipse (body.reduced (body.getWidth() * 0.18f).translated (-body.getWidth() * 0.08f, -body.getHeight() * 0.12f)
                       .withHeight (body.getHeight() * 0.35f));

    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawEllipse (body, 1.0f);

    // Indicador
    const float r = body.getWidth() * 0.5f;
    const Point<float> p1 = centre.getPointOnCircumference (r * 0.55f, angle);
    const Point<float> p2 = centre.getPointOnCircumference (r * 0.88f, angle);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawLine ({ p1.translated (1, 1), p2.translated (1, 1) }, jmax (2.0f, size * 0.04f));
    g.setColour (Colours::white.withAlpha (0.92f));
    g.drawLine ({ p1, p2 }, jmax (2.0f, size * 0.04f));
}

void EazyLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height, float pos,
                                        float startAngle, float endAngle, Slider& slider)
{
    auto bounds = Rectangle<int> (x, y, width, height).toFloat().reduced (2.0f);
    const float angle = startAngle + pos * (endAngle - startAngle);
    drawKnob (g, bounds, slider.findColour (Slider::rotarySliderFillColourId), angle);
}

void EazyLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    // Interruptor horizontal rojo/negro
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (Colour (0xff0a0a0a));
    g.fillRoundedRectangle (r, 3.0f);

    const bool on = b.getToggleState();
    auto half = on ? r.removeFromLeft (r.getWidth() * 0.5f) : r.removeFromRight (r.getWidth() * 0.5f);
    const auto c = on ? EazyColours::pink : Colour (0xff3a3238);
    g.setColour (highlighted ? c.brighter (0.15f) : c);
    g.fillRoundedRectangle (half.reduced (2.0f), 2.0f);

    g.setColour (on ? Colours::white : Colours::black.withAlpha (0.5f));
    g.fillRect (on ? half.getRight() - 4.0f : half.getX() + 2.0f, half.getY() + 1.0f, 2.0f, half.getHeight() - 2.0f);
}

void EazyLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (Colour (0xff0a0a0a));
    g.fillRoundedRectangle (r, 3.0f);
    auto c = Colour (0xff3a2430);
    if (highlighted) c = c.brighter (0.25f);
    if (down) c = EazyColours::pink.darker (0.3f);
    g.setColour (c);
    g.fillRoundedRectangle (r.reduced (2.0f), 2.0f);
}

void EazyLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setColour (EazyColours::pink);
    g.setFont (FontOptions (12.0f, Font::bold));
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
}
