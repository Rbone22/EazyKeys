#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "EazyLookAndFeel.h"

/** Cuatro puntos de color para elegir el tema. */
class ThemeSelector : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void()> onChange;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    int indexAt (juce::Point<float>) const;
    juce::Rectangle<float> dot (int index) const;
    int hover = -1;
};

/** Contenido de la interfaz a tamaño base (720x400); el editor lo escala. */
class EazyKeysPanel : public juce::Component, private juce::Timer
{
public:
    explicit EazyKeysPanel (EazyKeysProcessor&);
    ~EazyKeysPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseWidth = 720, baseHeight = 400;

private:
    void timerCallback() override;

    void drawBody (juce::Graphics&);
    void drawScreen (juce::Graphics&, juce::Rectangle<float>);
    void drawKeyHalf (juce::Graphics&, juce::Rectangle<float>);
    void drawTempoHalf (juce::Graphics&, juce::Rectangle<float>);
    void drawScaleCard (juce::Graphics&, juce::Rectangle<float>);
    void drawAnalysisCard (juce::Graphics&, juce::Rectangle<float>);
    void drawTempoCard (juce::Graphics&, juce::Rectangle<float>);
    void drawSidePanel (juce::Graphics&, juce::Rectangle<float>);
    void drawMiniKeyboard (juce::Graphics&, juce::Rectangle<float>);
    static void drawText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Colour, const juce::Font&,
                          juce::Justification = juce::Justification::centred);

    EazyKeysProcessor& processor;
    EazyLookAndFeel lnf;

    juce::Slider memoryKnob, thresholdKnob;
    juce::ToggleButton listenButton;
    ThemeSelector themeSelector;
    juce::TextButton resetButton { "RESET" }, halfButton { juce::CharPointer_UTF8 ("\xc3\xb7" "2") }, doubleButton { juce::CharPointer_UTF8 ("\xc3\x97" "2") };

    juce::AudioProcessorValueTreeState::SliderAttachment memoryAttachment, thresholdAttachment;
    juce::AudioProcessorValueTreeState::ButtonAttachment listenAttachment;

    KeyDetector::Result key;
    TempoDetector::Result tempo;
    float inputDb = -100.0f;
    double hostBpm = 0.0;
    float tuningShown = 0.0f;
    int frame = 0;

    // Zonas (coordenadas base)
    const juce::Rectangle<float> body     { 0.0f, 0.0f, 720.0f, 400.0f };
    const juce::Rectangle<float> side     { 544.0f, 0.0f, 176.0f, 400.0f };
    const juce::Rectangle<float> screen   { 38.0f, 28.0f, 482.0f, 170.0f };
    const juce::Rectangle<float> scaleC   { 38.0f, 216.0f, 160.0f, 156.0f };
    const juce::Rectangle<float> analysisC{ 210.0f, 216.0f, 178.0f, 156.0f };
    const juce::Rectangle<float> tempoC   { 400.0f, 216.0f, 120.0f, 156.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EazyKeysPanel)
};

class EazyKeysEditor : public juce::AudioProcessorEditor
{
public:
    explicit EazyKeysEditor (EazyKeysProcessor&);
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff2a2a2e)); }

private:
    EazyKeysPanel panel;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EazyKeysEditor)
};
