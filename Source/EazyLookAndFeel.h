#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** Paleta de la interfaz. Hay varios temas; theme() devuelve el activo. */
struct Theme
{
    juce::String name;
    juce::Colour bodyTop, bodyBottom, cardTop, cardBottom, cardEdge, textDark, textMid;
    juce::Colour pink, cyan, orange;              // acento principal, acento secundario, final de la franja
    juce::Colour sideTop, sideBottom, sideText;
    juce::Colour screen, valueBox, valueBoxTop, pillTop, pillBottom, track, knobTop, knobBottom;
    juce::Colour bezelTop, bezelBottom, keyWhite, keyScaleWhite, keyBlack, keyScaleBlack, ledOff, listenOff;
    bool vividScreen = false;                      // pantalla con degradado de color en vez de oscura
};

const Theme& theme();
const Theme& themeAt (int index);
int getThemeIndex();
int getNumThemes();

/** Cambia el tema activo; con persist = true lo guarda como preferencia del usuario. */
void setTheme (int index, bool persist = false);

/** Carga el último tema elegido (archivo de preferencias del usuario). */
void loadThemePreference();

/** Igual que DropShadow::drawForPath, pero guarda el resultado en memoria: el difuminado se calcula
    una sola vez por forma y tamaño de pantalla, en vez de en cada fotograma. */
void drawCachedShadow (juce::Graphics&, const juce::Path&, const juce::DropShadow&);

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
