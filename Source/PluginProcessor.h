#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "KeyDetector.h"
#include "TempoDetector.h"
#include "FileAnalyser.h"
#include "EazyLink.h"
#include "EazyTrial.h"

class EazyKeysProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    EazyKeysProcessor();
    ~EazyKeysProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** Borra el análisis acumulado (lo ejecuta el hilo de audio en el siguiente bloque). */
    void requestReset() noexcept { resetRequested = true; }

    /** Resultado que se muestra: el del archivo analizado o el del audio en vivo. */
    KeyDetector::Result getResult() const;
    TempoDetector::Result getTempoResult() const;

    // Análisis de archivos (arrastrar y soltar / abrir)
    void analyseFile (const juce::File& file);
    void showLiveInput();
    bool isShowingFile() const noexcept { return showFile.load(); }
    const FileAnalyser& getFileAnalyser() const noexcept { return fileAnalyser; }

    /** Acordes del archivo al tempo mostrado (con la corrección ÷2 / ×2 aplicada). */
    std::vector<ChordDetector::Chord> getFileChords (float& bpmOut) const;
    /** Escribe la progresión en un .mid (en la carpeta temporal si dest no es válido) y lo devuelve. */
    juce::File writeChordsMidi (const juce::File& dest = {}) const;
    /** Melodía de arriba del archivo (notas sueltas, mismo origen que los acordes). */
    std::vector<MelodyDetector::Note> getFileMelody (float& bpmOut) const;
    juce::File writeMelodyMidi (const juce::File& dest = {}) const;

    /** Tempo del DAW (o <= 0 si el host no lo informa). */
    double getHostBpm() const noexcept { return hostBpm.load(); }

    /** Corrección manual del tempo detectado (x0.5 / x2). */
    float getTempoMultiplier() const noexcept { return (showFile ? fileTempoMultiplier : tempoMultiplier).load(); }
    void multiplyTempo (float factor) noexcept
    {
        auto& m = showFile ? fileTempoMultiplier : tempoMultiplier;
        m = juce::jlimit (0.25f, 4.0f, m.load() * factor);
    }
    float getInputLevelDb() const noexcept { return inputLevelDb.load(); }

    /** Canal de EazyLink (0 = off, 1..4 = A..D) por el que se envía la tonalidad a Eazy Tune. */
    int getLinkChannel() const noexcept { return (int) linkParam->load(); }
    void cycleLinkChannel();

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    static juce::File tempMidiFile (const juce::String& baseName);
    static juce::File writeMidi (const juce::MidiFile&, const juce::File& out);
    void timerCallback() override;

    KeyDetector detector;
    EazyLink::Connection link;
    bool trialLocked = false;
    TempoDetector tempo;
    std::atomic<double> hostBpm { 0.0 };
    std::atomic<float> tempoMultiplier { 1.0f }, fileTempoMultiplier { 1.0f };
    FileAnalyser fileAnalyser;
    std::atomic<bool> showFile { false };
    std::atomic<bool> resetRequested { false };
    std::atomic<float> inputLevelDb { -100.0f };

    std::atomic<float>* detectParam = nullptr;
    std::atomic<float>* memoryParam = nullptr;
    std::atomic<float>* thresholdParam = nullptr;
    std::atomic<float>* linkParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EazyKeysProcessor)
};
