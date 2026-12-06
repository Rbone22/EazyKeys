#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>

/**
    Detector de tonalidad (key + escala) y afinación de referencia.

    Flujo:
      audio -> ventana Hann -> FFT -> picos espectrales (interpolados)
            -> desviación de afinación (histograma circular)
            -> cromagrama de 12 clases (corregido por afinación)
            -> acumulación con memoria exponencial
            -> correlación con perfiles Krumhansl-Kessler (24 tonalidades)

    process() es seguro para el hilo de audio (sin reservas de memoria).
    Los resultados se publican en atómicos para que la interfaz los lea.
*/
class KeyDetector
{
public:
    KeyDetector();

    void prepare (double sampleRate);
    void reset();                                    // solo desde el hilo de audio
    void process (const float* const* channels, int numChannels, int numSamples);

    void setMemorySeconds (float seconds) noexcept   { memorySeconds = seconds; }
    void setThresholdDb (float db) noexcept          { thresholdDb = db; }

    struct Result
    {
        bool  valid = false;
        int   tonic = 0;          // 0 = C ... 11 = B
        bool  minor = false;
        float confidence = 0.0f;  // 0..1
        float tuningCents = 0.0f; // desviación respecto a A=440 (-50..50)
        float progress = 0.0f;    // 0..1 cantidad de material analizado
        std::array<float, 12> chroma {};
    };

    Result getResult() const noexcept;

    /** Restaura un resultado guardado (al cargar un proyecto). */
    void restoreResult (int tonic, bool minor, float confidence, float tuningCents);

    static juce::String noteName (int pitchClass, bool preferFlats = false);
    static juce::String keyName (int tonic, bool minor);
    static bool keyPrefersFlats (int tonic, bool minor);
    static std::array<int, 7> scaleNotes (int tonic, bool minor);

    /** Número de la rueda Camelot (1-12); la letra es A = menor, B = mayor. */
    static int camelotNumber (int tonic, bool minor);
    static juce::String camelot (int tonic, bool minor);
    /** Códigos compatibles para mezclar: n-1, n+1 (misma letra) y n (otra letra). */
    static juce::String camelotMatches (int tonic, bool minor);

    static constexpr int numKeys = 24;
    // Devuelve la correlación de un cromagrama con las 24 tonalidades (0-11 mayor, 12-23 menor).
    static std::array<float, numKeys> correlate (const std::array<double, 12>& chroma);

private:
    void analyseFrame();

    double sampleRate = 44100.0;
    int fftOrder = 13, fftSize = 8192, hopSize = 2048;

    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> ring, window, fftData;
    int writePos = 0, samplesSinceHop = 0, samplesFilled = 0;

    float memorySeconds = 30.0f;
    float thresholdDb = -50.0f;

    // Estado de análisis (solo hilo de audio)
    std::array<double, 12> accChroma {};
    double accWeight = 0.0;
    double tuneCos = 0.0, tuneSin = 0.0;
    int currentKey = -1;

    // Resultados publicados
    std::atomic<bool>  outValid { false };
    std::atomic<int>   outTonic { 0 };
    std::atomic<bool>  outMinor { false };
    std::atomic<float> outConfidence { 0.0f };
    std::atomic<float> outTuning { 0.0f };
    std::atomic<float> outProgress { 0.0f };
    std::array<std::atomic<float>, 12> outChroma;
};
