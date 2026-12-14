#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <array>

/**
    Melodía de arriba (voz superior) de un sample: las notas que suenan por encima de los acordes,
    incluidas las de paso, como notas MIDI sueltas para combinar con el MIDI de acordes.

    Flujo:
      audio -> FFT (ventana de ~85 ms con relleno de ceros) -> picos espectrales
            -> candidatas a nota: picos que no son armónicos de una nota más grave
            -> por fotograma: la candidata más aguda con fuerza suficiente
      finish():
            -> continuidad (no salta a armónicos sueltos) -> notas -> notas repetidas (ataques)
            -> posiciones en pulsos, con el mismo origen que los acordes de ChordDetector

    Solo para análisis offline (reserva memoria): se usa desde el hilo de FileAnalyser.
*/
class MelodyDetector
{
public:
    struct Note
    {
        double startBeat = 0.0, lengthBeats = 0.0;   // pulsos (negras) desde el inicio del archivo
        int pitch = 60;                               // nota MIDI
        int velocity = 96;
    };

    void prepare (double sampleRate);
    void process (const float* const* channels, int numChannels, int numSamples);

    /** Analiza todo lo recibido. bpm <= 0 usa 120. tuningCents: afinación detectada (A4 = 440 Hz +-). */
    std::vector<Note> finish (float bpm, float tuningCents);

    /** Archivo MIDI con la melodía (tempo incluido, 960 ticks por negra, cuantizado a semicorcheas). */
    static juce::MidiFile toMidiFile (const std::vector<Note>&, float bpm);

    static juce::String serialise (const std::vector<Note>&);
    static std::vector<Note> deserialise (const juce::String&);

private:
    void analyseFrame();

    struct Cand { float midi; float sal; float db; bool explained; };

    double sampleRate = 44100.0;
    int winSize = 4096, fftOrder = 13, hopSize = 256, onsetSize = 1024;
    std::unique_ptr<juce::dsp::FFT> fft, onsetFft;
    std::vector<float> ring, window, onsetWindow, fftData, onsetData, prevOnsetMag;
    int writePos = 0, samplesSinceHop = 0;
    juce::int64 totalSamples = 0;

    // Estimación de varias notas a la vez (suma de armónicos sobre el espectro blanqueado)
    std::vector<std::vector<std::pair<int, float>>> bands;       // bandas críticas: (bin, peso)
    std::vector<std::pair<int, float>> whiteGain;                 // por bin: banda e interpolación
    std::vector<double> candHz;                                   // tonos candidatos
    std::vector<int> candStart, harmBin;                          // armónicos de cada candidato
    std::vector<float> harmGain, Y, YR, Ymax, salAll;

    static constexpr int firstLevelPitch = 36, numLevelPitches = 73;   // C2 .. C8
    std::vector<int> levelLo, levelHi;
    std::vector<std::array<uint8_t, numLevelPitches>> levels;   // nivel por nota y fotograma (0,5 dB)
    std::vector<std::vector<Cand>> frames;   // candidatas por fotograma (de aguda a grave)
    std::vector<float> flux;                 // novedad espectral (ataques)
};
