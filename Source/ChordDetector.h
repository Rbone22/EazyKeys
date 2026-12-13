#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

/**
    Detector de acordes para archivos (samples, loops, canciones).

    Flujo:
      audio -> FFT (ventana de 8192) -> picos espectrales
            -> croma fino (10 cents) de agudos y de bajos por fotograma
      finish():
            -> croma de 12 clases corregido por la afinación detectada
            -> rejilla de pulsos con el BPM (fase ajustada a los cambios de armonía)
            -> puntuación de 108 acordes (12 tónicas x 9 tipos) + "sin acorde" en cada pulso
            -> Viterbi (penaliza cambiar de acorde) -> segmentos -> bajo (inversiones C/E)

    Solo para análisis offline (reserva memoria): se usa desde el hilo de FileAnalyser.
*/
class ChordDetector
{
public:
    enum Quality { major, minor, dim, aug, sus2, sus4, dom7, maj7, min7, numQualities };

    struct Chord
    {
        double startBeat = 0.0, lengthBeats = 0.0;   // posición en pulsos (negras) desde el inicio
        int root = 0;                                 // 0 = C ... 11 = B
        int quality = major;
        int bass = -1;                                // nota del bajo si no es la tónica (inversión), -1 si no
        float confidence = 0.0f;

        juce::String name (bool flats = false) const;
        /** Notas MIDI del acorde: bajo + acorde en posición cerrada alrededor de C4. */
        std::vector<int> midiNotes() const;
    };

    void prepare (double sampleRate);
    void process (const float* const* channels, int numChannels, int numSamples);

    /** Analiza todo lo recibido. bpm <= 0 usa 120. */
    std::vector<Chord> finish (float bpm, float tuningCents, int keyTonic, bool keyMinor, bool keyValid);

    /** Notas de cada acorde con conducción de voces: cada acorde usa la inversión más cercana al anterior
        (como lo tocaría un pianista), con el bajo aparte. */
    static std::vector<std::vector<int>> voicings (const std::vector<Chord>&);

    static const char* qualitySuffix (int quality);
    static std::vector<int> intervals (int quality);

    /** Archivo MIDI con la progresión (tempo incluido, 960 ticks por negra). */
    static juce::MidiFile toMidiFile (const std::vector<Chord>&, float bpm);

    /** Texto compacto para guardar en el proyecto y su lectura. */
    static juce::String serialise (const std::vector<Chord>&);
    static std::vector<Chord> deserialise (const juce::String&);

private:
    void analyseFrame();

    static constexpr int fineBins = 120;            // 10 cents por bin
    double sampleRate = 44100.0;
    int fftOrder = 13, fftSize = 8192, hopSize = 1024;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> ring, window, fftData;
    int writePos = 0, samplesSinceHop = 0, samplesFilled = 0;
    juce::int64 totalSamples = 0;

    // Por fotograma: croma fino de agudos y de bajos, energía (dB)
    std::vector<std::array<float, fineBins>> treble, bassC;
    std::vector<float> frameDb;
};
