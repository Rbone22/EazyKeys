#include "EazyLookAndFeel.h"

using namespace juce;

EazyLookAndFeel::EazyLookAndFeel()
{
    setColour (TooltipWindow::backgroundColourId, Colour (0xff2a2a30));
    setColour (TooltipWindow::textColourId, Colours::white);
    setColour (TooltipWindow::outlineColourId, Colours::transparentBlack);
}

Font EazyLookAndFeel::font (float size, bool bold, float kerning)
{
    Font f (FontOptions (size, bold ? Font::bold : Font::plain));
    if (std::abs (kerning) > 1.0e-6f)
        f.setExtraKerningFactor (kerning);
    return f;
}

void EazyLookAndFeel::drawCard (Graphics& g, Rectangle<float> r, const String& title)
{
    Path p;
    p.addRoundedRectangle (r, 10.0f);
    DropShadow (Colours::black.withAlpha (0.16f), 16, { 0, 5 }).drawForPath (g, p);

    g.setGradientFill (ColourGradient (Colour (0xfff6f6f8), r.getX(), r.getY(), Colour (0xffe3e3e7), r.getX(), r.getBottom(), false));
    g.fillPath (p);
    g.setColour (Colours::white.withAlpha (0.9f));
    g.strokePath (p, PathStrokeType (1.0f));

    if (title.isNotEmpty())
    {
        g.setColour (EazyColours::textDark);
        g.setFont (font (11.5f, true, 0.18f));
        g.drawText (title, r.withHeight (30.0f), Justification::centred, false);
    }
}

void EazyLookAndFeel::drawValueBox (Graphics& g, Rectangle<float> r, const String& text, Colour textColour)
{
    g.setColour (Colours::white.withAlpha (0.8f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), 4.0f);
    g.setGradientFill (ColourGradient (Colour (0xff26262c), r.getX(), r.getY(), EazyColours::valueBox, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (textColour);
    g.setFont (font (r.getHeight() * 0.62f, false, 0.02f));
    g.drawText (text, r, Justification::centred, false);
}

void EazyLookAndFeel::drawPill (Graphics& g, Rectangle<float> r, const String& text, bool active, Colour activeColour)
{
    const float rad = r.getHeight() * 0.5f;
    if (active)
    {
        g.setColour (activeColour.withAlpha (0.25f));
        g.fillRoundedRectangle (r.expanded (2.0f), rad + 2.0f);
        g.setColour (EazyColours::valueBox);
        g.fillRoundedRectangle (r, rad);
        g.setColour (activeColour);
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        g.setColour (Colours::white);
    }
    else
    {
        g.setColour (Colours::black.withAlpha (0.10f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.5f), rad);
        g.setGradientFill (ColourGradient (Colours::white, r.getX(), r.getY(), Colour (0xffdedee3), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (Colours::black.withAlpha (0.12f));
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        g.setColour (EazyColours::textMid);
    }
    g.setFont (font (10.5f, true, 0.1f));
    g.drawText (text, r, Justification::centred, false);
}

void EazyLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height, float pos,
                                        float startAngle, float endAngle, Slider& slider)
{
    const auto accent = slider.findColour (Slider::rotarySliderFillColourId);
    auto bounds = Rectangle<int> (x, y, width, height).toFloat();
    const float size = jmin (bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();
    const float arcR = size * 0.5f - 2.0f;
    const float bodyR = arcR - 6.0f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    // Pista y arco de valor
    Path track, value;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
    g.setColour (Colour (0xffc9c9cf));
    g.strokePath (track, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (accent);
    g.strokePath (value, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));

    // Cuerpo oscuro con sombra
    auto body = Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre);
    Path bodyPath;
    bodyPath.addEllipse (body);
    DropShadow (Colours::black.withAlpha (0.45f), 10, { 0, 4 }).drawForPath (g, bodyPath);

    g.setGradientFill (ColourGradient (Colour (0xff4a4a52), body.getX(), body.getY(),
                                       Colour (0xff0e0e11), body.getRight(), body.getBottom(), false));
    g.fillEllipse (body);

    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.10f), centre.x, body.getY(),
                                       Colours::transparentWhite, centre.x, centre.y, false));
    g.fillEllipse (body.reduced (bodyR * 0.12f));

    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawEllipse (body, 1.0f);

    // Indicador
    const auto p1 = centre.getPointOnCircumference (bodyR * 0.45f, angle);
    const auto p2 = centre.getPointOnCircumference (bodyR * 0.82f, angle);
    g.setColour (accent);
    g.drawLine ({ p1, p2 }, 2.5f);
}

void EazyLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    // Botón de encendido cuadrado con brillo
    auto r = b.getLocalBounds().toFloat().reduced (6.0f);
    const bool on = b.getToggleState();

    if (on)
    {
        g.setColour (EazyColours::pink.withAlpha (0.35f));
        g.fillRoundedRectangle (r.expanded (5.0f), 10.0f);
    }

    Path p;
    p.addRoundedRectangle (r, 7.0f);
    DropShadow (Colours::black.withAlpha (0.5f), 8, { 0, 3 }).drawForPath (g, p);

    const auto base = on ? EazyColours::pink : Colour (0xfff2f2f4);
    g.setGradientFill (ColourGradient (base.brighter (0.25f), r.getX(), r.getY(), base.darker (0.25f), r.getX(), r.getBottom(), false));
    g.fillPath (p);
    g.setColour (highlighted ? Colours::white : Colours::white.withAlpha (0.6f));
    g.strokePath (p, PathStrokeType (1.0f));

    // Icono de encendido
    const auto c = r.getCentre();
    const float ir = r.getWidth() * 0.22f;
    Path icon;
    icon.addCentredArc (c.x, c.y + 1.0f, ir, ir, 0.0f, 0.65f, MathConstants<float>::twoPi - 0.65f, true);
    icon.startNewSubPath (c.x, c.y - ir - 2.0f);
    icon.lineTo (c.x, c.y);
    g.setColour (on ? Colours::white : EazyColours::textDark);
    g.strokePath (icon, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
}

void EazyLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const float rad = r.getHeight() * 0.5f;
    const bool dark = (bool) b.getProperties().getWithDefault ("dark", false);

    if (dark)
    {
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.5f), rad);
        auto c = down ? EazyColours::pink.darker (0.2f) : Colour (highlighted ? 0xff6a6a72 : 0xff5c5c63);
        g.setColour (c);
        g.fillRoundedRectangle (r, rad);
        return;
    }

    g.setColour (Colours::black.withAlpha (0.12f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.5f), rad);
    if (down)
        g.setColour (EazyColours::valueBox);
    else
        g.setGradientFill (ColourGradient (Colours::white, r.getX(), r.getY(),
                                           highlighted ? Colour (0xffe8e8ec) : Colour (0xffdedee3), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, rad);
    g.setColour (Colours::black.withAlpha (0.12f));
    g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
}

void EazyLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool down)
{
    const bool dark = (bool) b.getProperties().getWithDefault ("dark", false);
    g.setColour (dark || down ? Colours::white : EazyColours::textDark);
    g.setFont (font (11.0f, true, 0.12f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred, false);
}
