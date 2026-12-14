#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include "KeyDetector.h"
#include "TempoDetector.h"
#include "ChordDetector.h"
#include "MelodyDetector.h"

/**
    Analiza un archivo de audio completo en un hilo de fondo (tonalidad, afinación y BPM)
    usando los mismos detectores que el análisis en vivo.
*/
class FileAnalyser : private juce::Thread
{
public:
    enum class State { idle, running, done, failed };

    FileAnalyser() : juce::Thread ("EazyKeys file analyser") {}
    ~FileAnalyser() override { stopThread (4000); }

    void analyse (const juce::File& file);
    void clear();

    /** Restaura un resultado guardado en el proyecto. */
    void restore (const juce::String& name, double seconds,
                  const KeyDetector::Result& key, const TempoDetector::Result& tempo,
                  const std::vector<ChordDetector::Chord>& chords = {},
                  const std::vector<MelodyDetector::Note>& melody = {});

    State getState() const noexcept           { return state.load(); }
    float getProgress() const noexcept        { return progress.load(); }

    juce::String getFileName() const;
    double getDurationSeconds() const;
    KeyDetector::Result getKey() const;
    TempoDetector::Result getTempo() const;
    std::vector<ChordDetector::Chord> getChords() const;   // posiciones en pulsos al BPM detectado
    std::vector<MelodyDetector::Note> getMelody() const;   // melodía de arriba, mismas posiciones
    juce::File getFile() const;

    static bool isSupportedFile (const juce::String& path);

private:
    void run() override;

    juce::File pendingFile;
    std::atomic<State> state { State::idle };
    std::atomic<float> progress { 0.0f };

    mutable juce::CriticalSection lock;
    juce::String fileName;
    double durationSeconds = 0.0;
    KeyDetector::Result keyResult;
    TempoDetector::Result tempoResult;
    std::vector<ChordDetector::Chord> chordResult;
    std::vector<MelodyDetector::Note> melodyResult;
    juce::File analysedFile;
};
