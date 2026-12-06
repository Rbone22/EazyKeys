#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "KeyDetector.h"

class EazyKeysProcessor : public juce::AudioProcessor
{
public:
    EazyKeysProcessor();
    ~EazyKeysProcessor() override = default;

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

    KeyDetector::Result getResult() const noexcept { return detector.getResult(); }
    float getInputLevelDb() const noexcept { return inputLevelDb.load(); }

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    KeyDetector detector;
    std::atomic<bool> resetRequested { false };
    std::atomic<float> inputLevelDb { -100.0f };

    std::atomic<float>* detectParam = nullptr;
    std::atomic<float>* memoryParam = nullptr;
    std::atomic<float>* thresholdParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EazyKeysProcessor)
};
