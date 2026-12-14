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

/** Botón "DRAG MIDI": al arrastrarlo suelta el .mid de los acordes en el DAW (FL Studio, Ableton...). */
class MidiDragButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<juce::File()> makeFile;
    void setActive (bool a) { if (a != active) { active = a; repaint(); } }

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { hover = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override  { dragStarted = false; }
    void mouseDrag (const juce::MouseEvent&) override;

private:
    bool active = false, hover = false, dragStarted = false;
};

/** Contenido de la interfaz a tamaño base (720x600); el editor lo escala. */
class EazyKeysPanel : public juce::Component,
                      public juce::FileDragAndDropTarget,
                      private juce::Timer
{
public:
    explicit EazyKeysPanel (EazyKeysProcessor&);
    ~EazyKeysPanel() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragging = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override              { dragging = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

    static constexpr int baseWidth = 720, baseHeight = 600;

private:
    void timerCallback() override;
    void updateLinkButton();

    void drawBody (juce::Graphics&);
    void drawScreen (juce::Graphics&, juce::Rectangle<float>);
    void drawKeyHalf (juce::Graphics&, juce::Rectangle<float>);
    void drawTempoHalf (juce::Graphics&, juce::Rectangle<float>);
    void drawAnalysisCard (juce::Graphics&, juce::Rectangle<float>);
    void drawTempoCard (juce::Graphics&, juce::Rectangle<float>);
    void drawSidePanel (juce::Graphics&, juce::Rectangle<float>);
    void drawSourceBar (juce::Graphics&, juce::Rectangle<float>);
    void openFileChooser();
    void drawWheelCard (juce::Graphics&, juce::Rectangle<float>);
    void drawPianoCard (juce::Graphics&, juce::Rectangle<float>);
    void drawChordsCard (juce::Graphics&, juce::Rectangle<float>);
    void drawGuitarCard (juce::Graphics&, juce::Rectangle<float>);
    void drawMelodyCard (juce::Graphics&, juce::Rectangle<float>);
    void drawEmptyHint (juce::Graphics&, juce::Rectangle<float> card, juce::Rectangle<float> area, const juce::String& what);
    void drawCardTitle (juce::Graphics&, juce::Rectangle<float>, const juce::String&);
    juce::StringArray progressionNames (int maxNames) const;
    void exportMidi();
    static void drawText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Colour, const juce::Font&,
                          juce::Justification = juce::Justification::centred);

    EazyKeysProcessor& processor;
    EazyLookAndFeel lnf;

    juce::Slider memoryKnob, thresholdKnob;
    juce::ToggleButton listenButton;
    ThemeSelector themeSelector;
    juce::TextButton openButton { "OPEN" }, liveButton { "LIVE" }, linkButton { "LINK A" };
    std::unique_ptr<juce::FileChooser> chooser;
    bool dragging = false;

    // Acordes del sample (vista CHORDS de la tarjeta del piano)
    juce::TextButton scaleTab { "SCALE" }, midiTab { "MIDI" }, guitarTab { "GUITAR" }, melodyTab { "MELODY" }, exportButton { "EXPORT" };
    MidiDragButton dragMidi;
    int viewMode = 0;   // 0 = piano de la escala, 1 = acordes MIDI, 2 = acordes de guitarra, 3 = melodía de arriba
    void setViewMode (int);
    juce::String lastChordsId;
    std::vector<ChordDetector::Chord> chords;
    std::vector<MelodyDetector::Note> melody;
    float chordsBpm = 120.0f;

    juce::TextButton resetButton { "RESET" }, halfButton { juce::CharPointer_UTF8 ("\xc3\xb7" "2") }, doubleButton { juce::CharPointer_UTF8 ("\xc3\x97" "2") };

    juce::AudioProcessorValueTreeState::SliderAttachment memoryAttachment, thresholdAttachment;
    juce::AudioProcessorValueTreeState::ButtonAttachment listenAttachment;

    KeyDetector::Result key;
    TempoDetector::Result tempo;
    float inputDb = -100.0f;
    double hostBpm = 0.0;
    float tuningShown = 0.0f;
    int frame = 0;

    // Animaciones de la rueda y el piano (0..1, se acercan suavemente a su objetivo)
    std::array<float, 12> scaleLevel {}, tonicLevel {}, heardLevel {};
    std::array<float, 24> wheelLevel {};
    float validLevel = 0.0f;   // 0..11 mayores (anillo exterior), 12..23 menores

    // Zonas (coordenadas base)
    const juce::Rectangle<float> body     { 0.0f, 0.0f, 720.0f, 600.0f };
    const juce::Rectangle<float> side     { 544.0f, 0.0f, 176.0f, 600.0f };
    const juce::Rectangle<float> screen   { 38.0f, 28.0f, 482.0f, 170.0f };
    const juce::Rectangle<float> sourceBar{ 38.0f, 214.0f, 482.0f, 30.0f };
    const juce::Rectangle<float> analysisC{ 210.0f, 258.0f, 178.0f, 156.0f };
    const juce::Rectangle<float> tempoC   { 400.0f, 258.0f, 120.0f, 156.0f };
    const juce::Rectangle<float> wheelC   { 38.0f, 258.0f, 160.0f, 156.0f };
    const juce::Rectangle<float> pianoC   { 38.0f, 428.0f, 482.0f, 156.0f };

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
    EazyTrial::Overlay trialOverlay;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EazyKeysEditor)
};
