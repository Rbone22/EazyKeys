#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "EazyLookAndFeel.h"

/** Contenido de la interfaz a tamaño base (640x432); el editor lo escala. */
class EazyKeysPanel : public juce::Component, private juce::Timer
{
public:
    explicit EazyKeysPanel (EazyKeysProcessor&);
    ~EazyKeysPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseWidth = 640, baseHeight = 432;

private:
    void timerCallback() override;

    void drawSubPanel (juce::Graphics&, juce::Rectangle<float>, juce::Colour tint);
    void drawKeyDial (juce::Graphics&);
    void drawChroma (juce::Graphics&, juce::Rectangle<float>);
    void drawScaleLeds (juce::Graphics&, juce::Rectangle<float>);
    void drawGauges (juce::Graphics&, juce::Rectangle<float>);
    void drawInputMeter (juce::Graphics&, juce::Rectangle<float>);
    void drawBranding (juce::Graphics&);
    void drawMiniKeyboard (juce::Graphics&, juce::Rectangle<float>);
    void drawCaption (juce::Graphics&, const juce::String&, float cx, float y, juce::Colour, float size = 12.0f, bool bold = false);

    juce::Rectangle<float> rel (float x, float y, float w, float h) const;

    EazyKeysProcessor& processor;
    EazyLookAndFeel lnf;

    juce::Slider memoryKnob, thresholdKnob;
    juce::ToggleButton listenSwitch;
    juce::TextButton resetButton { "RESET" };

    juce::AudioProcessorValueTreeState::SliderAttachment memoryAttachment, thresholdAttachment;
    juce::AudioProcessorValueTreeState::ButtonAttachment listenAttachment;

    KeyDetector::Result result;
    float inputDb = -100.0f;
    float dialAngle = 0.0f;       // ángulo mostrado (animado)
    float confidenceShown = 0.0f;
    float tuningShown = 0.0f;
    int pulse = 0;

    const juce::Rectangle<float> mainPanel { 16.0f, 16.0f, 444.0f, 400.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EazyKeysPanel)
};

class EazyKeysEditor : public juce::AudioProcessorEditor
{
public:
    explicit EazyKeysEditor (EazyKeysProcessor&);
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (EazyColours::background); }

private:
    EazyKeysPanel panel;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EazyKeysEditor)
};
