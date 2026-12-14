#include "EazyLookAndFeel.h"
#include <map>

using namespace juce;

namespace
{
    Theme makeThemes (int i)
    {
        Theme t;
        // Valores comunes (tema claro)
        t.bodyTop = Colour (0xffeeeef1); t.bodyBottom = Colour (0xffd6d6db);
        t.cardTop = Colour (0xfff6f6f8); t.cardBottom = Colour (0xffe3e3e7); t.cardEdge = Colours::white.withAlpha (0.9f);
        t.textDark = Colour (0xff3b3b42); t.textMid = Colour (0xff8b8b94);
        t.pink = Colour (0xffff4f7e); t.cyan = Colour (0xff3cc8ff); t.orange = Colour (0xffff8a3d);
        t.sideTop = Colour (0xff505056); t.sideBottom = Colour (0xff36363b); t.sideText = Colours::white;
        t.screen = Colour (0xff16161b); t.valueBox = Colour (0xff121216); t.valueBoxTop = Colour (0xff26262c);
        t.pillTop = Colours::white; t.pillBottom = Colour (0xffdedee3); t.track = Colour (0xffc9c9cf);
        t.knobTop = Colour (0xff4a4a52); t.knobBottom = Colour (0xff0e0e11);
        t.bezelTop = Colours::white; t.bezelBottom = Colour (0xffd2d2d8);
        t.keyWhite = Colours::white; t.keyScaleWhite = Colour (0xffffd3df); t.keyBlack = Colour (0xff26262c); t.keyScaleBlack = Colour (0xffb8466a);
        t.ledOff = Colour (0xffbdbdc4); t.listenOff = Colour (0xfff2f2f4);

        switch (i)
        {
            default:
            case 0: t.name = "Blush"; break;

            case 1:
                t.name = "Midnight";
                t.bodyTop = Colour (0xff2a2a30); t.bodyBottom = Colour (0xff1b1b20);
                t.cardTop = Colour (0xff33333a); t.cardBottom = Colour (0xff26262c); t.cardEdge = Colours::white.withAlpha (0.07f);
                t.textDark = Colour (0xffe9e9ef); t.textMid = Colour (0xff8e8e99);
                t.pink = Colour (0xffb76bff); t.cyan = Colour (0xff3df0c8); t.orange = Colour (0xff3d8bff);
                t.sideTop = Colour (0xff141417); t.sideBottom = Colour (0xff0c0c0e);
                t.screen = Colour (0xff0b0b0f); t.valueBox = Colour (0xff0c0c0f); t.valueBoxTop = Colour (0xff17171b);
                t.pillTop = Colour (0xff3c3c44); t.pillBottom = Colour (0xff2c2c33); t.track = Colour (0xff45454e);
                t.knobTop = Colour (0xff5a5a64); t.knobBottom = Colour (0xff17171b);
                t.bezelTop = Colour (0xff3a3a42); t.bezelBottom = Colour (0xff1e1e23);
                t.keyWhite = Colour (0xffd9d9e0); t.keyScaleWhite = Colour (0xffdcc4ff); t.keyBlack = Colour (0xff111114); t.keyScaleBlack = Colour (0xff7a45b0);
                t.ledOff = Colour (0xff4a4a52); t.listenOff = Colour (0xff3a3a42);
                break;

            case 2:
                t.name = "Aurora";
                t.bodyTop = Colour (0xfff7f7f9); t.bodyBottom = Colour (0xffe6e6ea);
                t.pink = Colour (0xffff5f6d); t.cyan = Colour (0xff4b7bff); t.orange = Colour (0xffffb340);
                t.sideTop = Colour (0xfffdfdfe); t.sideBottom = Colour (0xffe9e9ee); t.sideText = Colour (0xff2f2f36);
                t.keyScaleWhite = Colour (0xffffd6c9); t.keyScaleBlack = Colour (0xffe0505e);
                t.vividScreen = true;
                break;

            case 3:
                t.name = "Copper";
                t.bodyTop = Colour (0xffe4e4e4); t.bodyBottom = Colour (0xffcbcbcc);
                t.cardTop = Colour (0xffececec); t.cardBottom = Colour (0xffdadadb);
                t.pink = Colour (0xffff7a1a); t.cyan = Colour (0xff1fc2b4); t.orange = Colour (0xffff7a1a);
                t.sideTop = Colour (0xff626267); t.sideBottom = Colour (0xff47474c);
                t.keyScaleWhite = Colour (0xffffd9bd); t.keyScaleBlack = Colour (0xffc4611a);
                break;
        }
        return t;
    }

    int currentTheme = 0;
    constexpr int numThemes = 4;
}

const Theme& themeAt (int index)
{
    static Theme themes[numThemes] = { makeThemes (0), makeThemes (1), makeThemes (2), makeThemes (3) };
    return themes[jlimit (0, numThemes - 1, index)];
}

const Theme& theme()  { return themeAt (currentTheme); }
int getThemeIndex()   { return currentTheme; }
int getNumThemes()    { return numThemes; }

static std::unique_ptr<PropertiesFile> openSettings()
{
    PropertiesFile::Options o;
    o.applicationName = "EazyAudio";
    o.filenameSuffix = "settings";
    o.folderName = "Eazy Audio";
    o.osxLibrarySubFolder = "Application Support";
    return std::make_unique<PropertiesFile> (o);
}

void setTheme (int index, bool persist)
{
    currentTheme = jlimit (0, numThemes - 1, index);
    if (persist)
        if (auto settings = openSettings())
        {
            settings->setValue ("theme", currentTheme);
            settings->saveIfNeeded();
        }
}

void loadThemePreference()
{
    if (auto settings = openSettings())
        currentTheme = jlimit (0, numThemes - 1, settings->getIntValue ("theme", 0));
}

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

void drawCachedShadow (Graphics& g, const Path& path, const DropShadow& shadow)
{
    static std::map<String, Image> cache;

    const float scale = jmax (0.25f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const auto bounds = path.getBounds();
    const auto area = bounds.expanded ((float) shadow.radius + (float) jmax (std::abs (shadow.offset.x), std::abs (shadow.offset.y)) + 2.0f)
                            .getSmallestIntegerContainer();

    const String key = String (path.toString().hashCode64()) + "|" + bounds.toString() + "|" + String (shadow.radius) + "|"
                     + shadow.offset.toString() + "|" + shadow.colour.toString() + "|" + String (scale, 2);

    auto it = cache.find (key);
    if (it == cache.end())
    {
        if (cache.size() > 300)
            cache.clear();

        Image img (Image::ARGB, jmax (1, roundToInt ((float) area.getWidth() * scale)), jmax (1, roundToInt ((float) area.getHeight() * scale)), true);
        {
            Graphics ig (img);
            ig.addTransform (AffineTransform::translation ((float) -area.getX(), (float) -area.getY()).scaled (scale));
            shadow.drawForPath (ig, path);
        }
        it = cache.emplace (key, img).first;
    }

    // drawImage usa la opacidad del color actual: se fija a 1 para que la sombra salga completa
    Graphics::ScopedSaveState state (g);
    g.setOpacity (1.0f);
    g.drawImageTransformed (it->second, AffineTransform::scale (1.0f / scale).translated ((float) area.getX(), (float) area.getY()));
}

void EazyLookAndFeel::drawCard (Graphics& g, Rectangle<float> r, const String& title)
{
    Path p;
    p.addRoundedRectangle (r, 10.0f);
    drawCachedShadow (g, p, DropShadow (Colours::black.withAlpha (0.16f), 16, { 0, 5 }));

    g.setGradientFill (ColourGradient (theme().cardTop, r.getX(), r.getY(), theme().cardBottom, r.getX(), r.getBottom(), false));
    g.fillPath (p);
    g.setColour (theme().cardEdge);
    g.strokePath (p, PathStrokeType (1.0f));

    if (title.isNotEmpty())
    {
        g.setColour (theme().textDark);
        g.setFont (font (11.5f, true, 0.18f));
        g.drawText (title, r.withHeight (30.0f), Justification::centred, false);
    }
}

void EazyLookAndFeel::drawValueBox (Graphics& g, Rectangle<float> r, const String& text, Colour textColour)
{
    g.setColour (theme().cardEdge.withMultipliedAlpha (0.9f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), 4.0f);
    g.setGradientFill (ColourGradient (theme().valueBoxTop, r.getX(), r.getY(), theme().valueBox, r.getX(), r.getBottom(), false));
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
        g.setColour (theme().valueBox);
        g.fillRoundedRectangle (r, rad);
        g.setColour (activeColour);
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        g.setColour (Colours::white);
    }
    else
    {
        g.setColour (Colours::black.withAlpha (0.10f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.5f), rad);
        g.setGradientFill (ColourGradient (theme().pillTop, r.getX(), r.getY(), theme().pillBottom, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (Colours::black.withAlpha (0.12f));
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        g.setColour (theme().textMid);
    }
    g.setFont (font (10.5f, true, 0.1f));
    g.drawText (text, r, Justification::centred, false);
}

void EazyLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height, float pos,
                                        float startAngle, float endAngle, Slider& slider)
{
    const auto accent = (int) slider.getProperties().getWithDefault ("accent", 0) == 1 ? theme().cyan : theme().pink;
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
    g.setColour (theme().track);
    g.strokePath (track, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (accent);
    g.strokePath (value, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));

    // Cuerpo oscuro con sombra
    auto body = Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre);
    Path bodyPath;
    bodyPath.addEllipse (body);
    drawCachedShadow (g, bodyPath, DropShadow (Colours::black.withAlpha (0.45f), 10, { 0, 4 }));

    g.setGradientFill (ColourGradient (theme().knobTop, body.getX(), body.getY(),
                                       theme().knobBottom, body.getRight(), body.getBottom(), false));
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
        g.setColour (theme().pink.withAlpha (0.35f));
        g.fillRoundedRectangle (r.expanded (5.0f), 10.0f);
    }

    Path p;
    p.addRoundedRectangle (r, 7.0f);
    drawCachedShadow (g, p, DropShadow (Colours::black.withAlpha (0.5f), 8, { 0, 3 }));

    const auto base = on ? theme().pink : theme().listenOff;
    g.setGradientFill (ColourGradient (base.brighter (0.25f), r.getX(), r.getY(), base.darker (0.25f), r.getX(), r.getBottom(), false));
    g.fillPath (p);
    g.setColour (Colours::white.withAlpha (highlighted ? 0.8f : 0.4f));
    g.strokePath (p, PathStrokeType (1.0f));

    // Icono de encendido
    const auto c = r.getCentre();
    const float ir = r.getWidth() * 0.22f;
    Path icon;
    icon.addCentredArc (c.x, c.y + 1.0f, ir, ir, 0.0f, 0.65f, MathConstants<float>::twoPi - 0.65f, true);
    icon.startNewSubPath (c.x, c.y - ir - 2.0f);
    icon.lineTo (c.x, c.y);
    g.setColour (on ? Colours::white : Colour (0xff3b3b42));
    g.strokePath (icon, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
}

void EazyLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const float rad = r.getHeight() * 0.5f;
    const bool dark = (bool) b.getProperties().getWithDefault ("dark", false);

    if ((bool) b.getProperties().getWithDefault ("active", false))
    {
        // Píldora seleccionada: oscura con borde de acento
        g.setColour (theme().pink.withAlpha (b.isEnabled() ? 0.25f : 0.1f));
        g.fillRoundedRectangle (r.expanded (2.0f), rad + 2.0f);
        g.setColour (theme().valueBox);
        g.fillRoundedRectangle (r, rad);
        g.setColour (theme().pink.withAlpha (b.isEnabled() ? 1.0f : 0.5f));
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        return;
    }

    if (dark)
    {
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.5f), rad);
        auto c = down ? theme().pink.darker (0.2f) : Colour (highlighted ? 0xff6a6a72 : 0xff5c5c63);
        g.setColour (c);
        g.fillRoundedRectangle (r, rad);
        return;
    }

    g.setColour (Colours::black.withAlpha (0.12f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.5f), rad);
    if (down)
        g.setColour (theme().valueBox);
    else
        g.setGradientFill (ColourGradient (theme().pillTop, r.getX(), r.getY(),
                                           highlighted ? theme().pillBottom.brighter (0.05f) : theme().pillBottom, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, rad);
    g.setColour (Colours::black.withAlpha (0.12f));
    g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
}

void EazyLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool down)
{
    const bool dark = (bool) b.getProperties().getWithDefault ("dark", false);
    const bool active = (bool) b.getProperties().getWithDefault ("active", false);
    g.setColour ((dark || down || active ? Colours::white : theme().textDark).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.45f));
    auto f = font (11.0f, true, 0.12f);
    if (b.getProperties().contains ("fontSize"))   // grupo de pestañas: mismo tamaño en todas
    {
        g.setFont (font ((float) b.getProperties()["fontSize"], true, 0.08f));
        g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred, false);
        return;
    }
    const float avail = (float) b.getWidth() - 10.0f;
    const float tw = GlyphArrangement::getStringWidth (f, b.getButtonText());
    if (tw > avail && tw > 0.0f)
        f = font (jmax (7.5f, 11.0f * avail / tw), true, 0.06f);
    g.setFont (f);
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred, false);
}
