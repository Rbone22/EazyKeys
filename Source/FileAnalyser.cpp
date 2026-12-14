#include "FileAnalyser.h"

bool FileAnalyser::isSupportedFile (const juce::String& path)
{
    const auto ext = juce::File (path).getFileExtension().toLowerCase();
    for (auto* e : { ".wav", ".wave", ".aif", ".aiff", ".flac", ".mp3", ".ogg", ".m4a", ".aac", ".caf" })
        if (ext == e)
            return true;
    return false;
}

void FileAnalyser::analyse (const juce::File& file)
{
    stopThread (4000);
    pendingFile = file;
    {
        const juce::ScopedLock sl (lock);
        fileName = file.getFileName();
        durationSeconds = 0.0;
        keyResult = {};
        tempoResult = {};
        chordResult.clear();
        melodyResult.clear();
        analysedFile = file;
    }
    progress = 0.0f;
    state = State::running;
    startThread (juce::Thread::Priority::low);
}

void FileAnalyser::clear()
{
    stopThread (4000);
    state = State::idle;
    progress = 0.0f;
}

void FileAnalyser::restore (const juce::String& name, double seconds,
                            const KeyDetector::Result& key, const TempoDetector::Result& tempo,
                            const std::vector<ChordDetector::Chord>& chords,
                            const std::vector<MelodyDetector::Note>& melody)
{
    stopThread (4000);
    const juce::ScopedLock sl (lock);
    fileName = name;
    durationSeconds = seconds;
    keyResult = key;
    tempoResult = tempo;
    chordResult = chords;
    melodyResult = melody;
    progress = 1.0f;
    state = State::done;
}

juce::String FileAnalyser::getFileName() const            { const juce::ScopedLock sl (lock); return fileName; }
double FileAnalyser::getDurationSeconds() const           { const juce::ScopedLock sl (lock); return durationSeconds; }
KeyDetector::Result FileAnalyser::getKey() const          { const juce::ScopedLock sl (lock); return keyResult; }
TempoDetector::Result FileAnalyser::getTempo() const      { const juce::ScopedLock sl (lock); return tempoResult; }
std::vector<ChordDetector::Chord> FileAnalyser::getChords() const { const juce::ScopedLock sl (lock); return chordResult; }
std::vector<MelodyDetector::Note> FileAnalyser::getMelody() const { const juce::ScopedLock sl (lock); return melodyResult; }
juce::File FileAnalyser::getFile() const                  { const juce::ScopedLock sl (lock); return analysedFile; }

void FileAnalyser::run()
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (pendingFile));
    if (reader == nullptr || reader->sampleRate <= 0 || reader->lengthInSamples <= 0)
    {
        state = State::failed;
        return;
    }

    const double sr = reader->sampleRate;
    const int numChannels = (int) juce::jlimit (1u, 2u, reader->numChannels);
    const juce::int64 fileLength = juce::jmin (reader->lengthInSamples, (juce::int64) (sr * 900.0)); // máx. 15 min

    {
        const juce::ScopedLock sl (lock);
        durationSeconds = (double) reader->lengthInSamples / sr;
    }

    // Los loops cortos se repiten hasta tener ~24 s de material (el tempo necesita varios compases)
    const juce::int64 target = juce::jmax (fileLength, (juce::int64) (sr * 24.0));

    auto key = std::make_unique<KeyDetector>();
    auto tempo = std::make_unique<TempoDetector>();
    key->prepare (sr);
    tempo->prepare (sr);
    auto chords = std::make_unique<ChordDetector>();
    chords->prepare (sr);
    auto melody = std::make_unique<MelodyDetector>();
    melody->prepare (sr);
    key->setMemorySeconds (120.0f);   // infinito: todo el archivo cuenta igual
    tempo->setMemorySeconds (120.0f);
    key->setThresholdDb (-60.0f);
    tempo->setThresholdDb (-60.0f);

    constexpr int chunk = 16384;
    juce::AudioBuffer<float> buffer (numChannels, chunk);
    juce::int64 processed = 0, filePos = 0;

    while (processed < target)
    {
        if (threadShouldExit())
            return;

        const int n = (int) juce::jmin ((juce::int64) chunk, fileLength - filePos, target - processed);
        reader->read (&buffer, 0, n, filePos, true, numChannels > 1);

        key->process (buffer.getArrayOfReadPointers(), numChannels, n);
        tempo->process (buffer.getArrayOfReadPointers(), numChannels, n);
        if (processed < fileLength)   // acordes y melodía: solo la primera pasada (sin repetir el loop)
        {
            chords->process (buffer.getArrayOfReadPointers(), numChannels, n);
            melody->process (buffer.getArrayOfReadPointers(), numChannels, n);
        }

        processed += n;
        filePos += n;
        if (filePos >= fileLength)
            filePos = 0; // vuelve al principio (loop)

        progress = (float) processed / (float) target;
    }

    {
        const juce::ScopedLock sl (lock);
        keyResult = key->getResult();
        tempoResult = tempo->getResult();
    }
    {
        auto list = chords->finish (tempoResult.valid ? tempoResult.bpm : 120.0f, keyResult.tuningCents,
                                    keyResult.tonic, keyResult.minor, keyResult.valid);
        auto notes = melody->finish (tempoResult.valid ? tempoResult.bpm : 120.0f, keyResult.tuningCents);
        const juce::ScopedLock sl (lock);
        chordResult = std::move (list);
        melodyResult = std::move (notes);
    }
    progress = 1.0f;
    state = State::done;
}
