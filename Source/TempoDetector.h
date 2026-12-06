#pragma once

#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <vector>

/**
    Detector de tempo (BPM) a partir del audio.

    Flujo:
      audio -> STFT corta -> flujo espectral logarítmico (función de onsets, ~172 fps)
            -> autocorrelación incremental con memoria exponencial (hasta 8 s de retardo)
            -> peine de periodos (T..8T) evaluado cada 0.05 BPM entre 50 y 220
            -> prior de tempo (centrado en 120 BPM) -> BPM con interpolación sub-paso

    process() es seguro para el hilo de audio (sin reservas de memoria).
*/
class TempoDetector
{
public:
    TempoDetector();

    void prepare (double sampleRate);
    void reset();
    void process (const float* const* channels, int numChannels, int numSamples);

    void setMemorySeconds (float seconds) noexcept { memorySeconds = seconds; }
    void setThresholdDb (float db) noexcept        { thresholdDb = db; }

    struct Result
    {
        bool  valid = false;
        float bpm = 0.0f;
        float confidence = 0.0f;
        float progress = 0.0f;
    };

    Result getResult() const noexcept;
    void restoreResult (float bpm, float confidence);

    static constexpr float minBpm = 50.0f, maxBpm = 220.0f, bpmStep = 0.05f;

private:
    void analyseFrame();
    void estimateTempo();

    double sampleRate = 44100.0;
    int fftOrder = 10, fftSize = 1024, hopSize = 512;
    double frameRate = 86.0;

    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> ring, window, fftData, prevLog;
    int writePos = 0, samplesSinceHop = 0, samplesFilled = 0;

    // Función de onsets: ventana para la media móvil centrada + historial para la autocorrelación
    std::vector<float> rawWin, history;
    std::vector<double> acf, acfNorm;
    int rawPos = 0, rawCount = 0, histPos = 0, maxLag = 0, halfWin = 0;
    double runningMean = 0.0;
    int framesSinceEstimate = 0, activeFrames = 0;

    std::vector<double> scores;
    int numCandidates = 0;
    int currentIndex = -1;

    float memorySeconds = 30.0f;
    float thresholdDb = -50.0f;

    std::atomic<bool>  outValid { false };
    std::atomic<float> outBpm { 0.0f };
    std::atomic<float> outConfidence { 0.0f };
    std::atomic<float> outProgress { 0.0f };
};
