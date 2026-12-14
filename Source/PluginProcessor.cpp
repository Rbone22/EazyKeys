#include "PluginProcessor.h"
#include "PluginEditor.h"

EazyKeysProcessor::EazyKeysProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "EazyKeys", createLayout())
{
    detectParam    = apvts.getRawParameterValue ("listen");
    memoryParam    = apvts.getRawParameterValue ("memory");
    thresholdParam = apvts.getRawParameterValue ("threshold");
    linkParam      = apvts.getRawParameterValue ("link");
    trialLocked = EazyTrial::isLocked ("eazykeys"); // versión de prueba: se lee una vez, fuera del hilo de audio
    startTimer (250);
}

EazyKeysProcessor::~EazyKeysProcessor()
{
    stopTimer();
}

void EazyKeysProcessor::timerCallback()
{
    const int channel = getLinkChannel();
    if (channel < 1 || trialLocked)
        return;

    const auto k = getResult();
    const auto t = getTempoResult();
    EazyLink::Data d;
    d.valid = k.valid;
    d.tonic = k.tonic;
    d.minor = k.minor;
    d.confidence = k.confidence;
    d.tuningCents = k.tuningCents;
    d.bpm = t.valid ? t.bpm * getTempoMultiplier() : (float) juce::jmax (0.0, getHostBpm());
    d.timeMs = juce::Time::currentTimeMillis();
    link.write (channel, d);
}

void EazyKeysProcessor::cycleLinkChannel()
{
    if (auto* p = apvts.getParameter ("link"))
    {
        const int next = (getLinkChannel() + 1) % (EazyLink::numChannels + 1);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) next));
        p->endChangeGesture();
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout EazyKeysProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "listen", 1 }, "Listen", true));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "memory", 1 }, "Memory",
        NormalisableRange<float> (5.0f, 120.0f, 1.0f, 0.5f), 45.0f,
        AudioParameterFloatAttributes()
            .withLabel ("s")
            .withStringFromValueFunction ([] (float v, int) { return v >= 120.0f ? String (CharPointer_UTF8 ("\xe2\x88\x9e")) : String ((int) v) + " s"; })));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "threshold", 1 }, "Threshold",
        NormalisableRange<float> (-80.0f, -20.0f, 0.5f), -55.0f,
        AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "link", 1 }, "Link",
                                                        StringArray { "Off", "A", "B", "C", "D" }, 1));
    return layout;
}

bool EazyKeysProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void EazyKeysProcessor::prepareToPlay (double sampleRate, int)
{
    // Cambiar la frecuencia de muestreo reinicia el buffer de análisis, pero conserva el resultado
    const auto previous = detector.getResult();
    detector.prepare (sampleRate);
    if (previous.valid)
        detector.restoreResult (previous.tonic, previous.minor, previous.confidence, previous.tuningCents);

    const auto previousTempo = tempo.getResult();
    tempo.prepare (sampleRate);
    if (previousTempo.valid)
        tempo.restoreResult (previousTempo.bpm, previousTempo.confidence);
}

void EazyKeysProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    // En el programa (sin DAW) solo analizamos: la salida va en silencio para evitar
    // que el micrófono se escuche por los altavoces y se acople.
    struct SilenceOutput
    {
        juce::AudioBuffer<float>& b; bool on;
        ~SilenceOutput() { if (on) b.clear(); }
    } silenceOutput { buffer, wrapperType == wrapperType_Standalone };

    const int numIn = getTotalNumInputChannels();
    for (int ch = numIn; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (resetRequested.exchange (false))
    {
        detector.reset();
        tempo.reset();
        tempoMultiplier = 1.0f;
    }

    if (auto* ph = getPlayHead())
        if (auto position = ph->getPosition())
            if (auto bpm = position->getBpm())
                hostBpm = *bpm;

    // Medidor de entrada (el audio pasa sin modificar)
    float peak = 0.0f;
    for (int ch = 0; ch < numIn; ++ch)
        peak = juce::jmax (peak, buffer.getMagnitude (ch, 0, buffer.getNumSamples()));
    const float db = juce::Decibels::gainToDecibels (peak, -100.0f);
    inputLevelDb = juce::jmax (db, inputLevelDb.load() - 1.5f);

    if (detectParam->load() < 0.5f || numIn == 0 || trialLocked)
        return;

    detector.setMemorySeconds (memoryParam->load());
    detector.setThresholdDb (thresholdParam->load());
    detector.process (buffer.getArrayOfReadPointers(), numIn, buffer.getNumSamples());

    tempo.setMemorySeconds (memoryParam->load());
    tempo.setThresholdDb (thresholdParam->load());
    tempo.process (buffer.getArrayOfReadPointers(), numIn, buffer.getNumSamples());
}

void EazyKeysProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    const auto r = detector.getResult();
    state.setProperty ("hasKey", r.valid, nullptr);
    state.setProperty ("tonic", r.tonic, nullptr);
    state.setProperty ("minor", r.minor, nullptr);
    state.setProperty ("confidence", r.confidence, nullptr);
    state.setProperty ("tuning", r.tuningCents, nullptr);

    const auto t = tempo.getResult();
    state.setProperty ("hasBpm", t.valid, nullptr);
    state.setProperty ("bpm", t.bpm, nullptr);
    state.setProperty ("bpmConfidence", t.confidence, nullptr);
    state.setProperty ("bpmMultiplier", tempoMultiplier.load(), nullptr);

    // Resultado del archivo analizado (si se está mostrando)
    const bool fileShown = showFile && fileAnalyser.getState() == FileAnalyser::State::done;
    state.setProperty ("showFile", fileShown, nullptr);
    if (fileShown)
    {
        const auto fk = fileAnalyser.getKey();
        const auto ft = fileAnalyser.getTempo();
        state.setProperty ("fileName", fileAnalyser.getFileName(), nullptr);
        state.setProperty ("fileSeconds", fileAnalyser.getDurationSeconds(), nullptr);
        state.setProperty ("fileHasKey", fk.valid, nullptr);
        state.setProperty ("fileTonic", fk.tonic, nullptr);
        state.setProperty ("fileMinor", fk.minor, nullptr);
        state.setProperty ("fileKeyConfidence", fk.confidence, nullptr);
        state.setProperty ("fileTuning", fk.tuningCents, nullptr);
        state.setProperty ("fileHasBpm", ft.valid, nullptr);
        state.setProperty ("fileBpm", ft.bpm, nullptr);
        state.setProperty ("fileBpmConfidence", ft.confidence, nullptr);
        state.setProperty ("fileBpmMultiplier", fileTempoMultiplier.load(), nullptr);
        state.setProperty ("fileChords", ChordDetector::serialise (fileAnalyser.getChords()), nullptr);
        state.setProperty ("fileMelody", MelodyDetector::serialise (fileAnalyser.getMelody()), nullptr);
    }

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void EazyKeysProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto state = juce::ValueTree::fromXml (*xml);
    apvts.replaceState (state);

    if ((bool) state.getProperty ("hasKey", false))
        detector.restoreResult ((int) state.getProperty ("tonic", 0),
                                (bool) state.getProperty ("minor", false),
                                (float) state.getProperty ("confidence", 0.0f),
                                (float) state.getProperty ("tuning", 0.0f));

    if ((bool) state.getProperty ("hasBpm", false))
        tempo.restoreResult ((float) state.getProperty ("bpm", 0.0f), (float) state.getProperty ("bpmConfidence", 0.0f));

    tempoMultiplier = juce::jlimit (0.25f, 4.0f, (float) state.getProperty ("bpmMultiplier", 1.0f));

    if ((bool) state.getProperty ("showFile", false))
    {
        KeyDetector::Result fk;
        fk.valid = (bool) state.getProperty ("fileHasKey", false);
        fk.tonic = (int) state.getProperty ("fileTonic", 0);
        fk.minor = (bool) state.getProperty ("fileMinor", false);
        fk.confidence = (float) state.getProperty ("fileKeyConfidence", 0.0f);
        fk.tuningCents = (float) state.getProperty ("fileTuning", 0.0f);
        fk.progress = 1.0f;

        TempoDetector::Result ft;
        ft.valid = (bool) state.getProperty ("fileHasBpm", false);
        ft.bpm = (float) state.getProperty ("fileBpm", 0.0f);
        ft.confidence = (float) state.getProperty ("fileBpmConfidence", 0.0f);
        ft.progress = 1.0f;

        fileAnalyser.restore (state.getProperty ("fileName", "").toString(), (double) state.getProperty ("fileSeconds", 0.0), fk, ft,
                              ChordDetector::deserialise (state.getProperty ("fileChords", "").toString()),
                              MelodyDetector::deserialise (state.getProperty ("fileMelody", "").toString()));
        fileTempoMultiplier = juce::jlimit (0.25f, 4.0f, (float) state.getProperty ("fileBpmMultiplier", 1.0f));
        showFile = true;
    }
}

KeyDetector::Result EazyKeysProcessor::getResult() const
{
    if (showFile)
    {
        KeyDetector::Result r = fileAnalyser.getKey();
        if (fileAnalyser.getState() == FileAnalyser::State::running)
            r.progress = fileAnalyser.getProgress();
        return r;
    }
    return detector.getResult();
}

TempoDetector::Result EazyKeysProcessor::getTempoResult() const
{
    if (showFile)
    {
        TempoDetector::Result r = fileAnalyser.getTempo();
        if (fileAnalyser.getState() == FileAnalyser::State::running)
            r.progress = fileAnalyser.getProgress();
        return r;
    }
    return tempo.getResult();
}

void EazyKeysProcessor::analyseFile (const juce::File& file)
{
    if (trialLocked)
        return;
    fileTempoMultiplier = 1.0f;
    fileAnalyser.analyse (file);
    showFile = true;
}

void EazyKeysProcessor::showLiveInput()
{
    showFile = false;
    fileAnalyser.clear();
}

juce::AudioProcessorEditor* EazyKeysProcessor::createEditor()
{
    return new EazyKeysEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EazyKeysProcessor();
}

std::vector<ChordDetector::Chord> EazyKeysProcessor::getFileChords (float& bpmOut) const
{
    const auto t = fileAnalyser.getTempo();
    const float m = fileTempoMultiplier.load();
    bpmOut = (t.valid ? t.bpm : 120.0f) * m;
    auto chords = fileAnalyser.getChords();
    for (auto& c : chords) { c.startBeat *= m; c.lengthBeats *= m; }
    return chords;
}

juce::File EazyKeysProcessor::writeChordsMidi (const juce::File& dest) const
{
    float bpm = 120.0f;
    const auto chords = getFileChords (bpm);
    if (chords.empty())
        return {};

    juce::File out = dest;
    if (out == juce::File())
    {
        // Nombre útil al soltarlo en el DAW: "<sample> - Chords Am F C G 95bpm.mid"
        juce::StringArray names;
        const auto k = fileAnalyser.getKey();
        const bool flats = k.valid && KeyDetector::keyPrefersFlats (k.tonic, k.minor);
        for (auto& c : chords) { if (names.size() >= 6) break; if (names.isEmpty() || names[names.size() - 1] != c.name (flats)) names.add (c.name (flats)); }
        auto base = juce::File::createLegalFileName (fileAnalyser.getFile().getFileNameWithoutExtension()
                                                     + " - Chords " + names.joinIntoString (" ").replace ("/", "-")
                                                     + " " + juce::String (juce::roundToInt (bpm)) + "bpm");
        out = tempMidiFile (base);
    }
    return writeMidi (ChordDetector::toMidiFile (chords, bpm), out);
}

std::vector<MelodyDetector::Note> EazyKeysProcessor::getFileMelody (float& bpmOut) const
{
    const auto t = fileAnalyser.getTempo();
    const float m = fileTempoMultiplier.load();
    bpmOut = (t.valid ? t.bpm : 120.0f) * m;
    auto notes = fileAnalyser.getMelody();
    for (auto& n : notes) { n.startBeat *= m; n.lengthBeats *= m; }
    return notes;
}

juce::File EazyKeysProcessor::writeMelodyMidi (const juce::File& dest) const
{
    float bpm = 120.0f;
    const auto notes = getFileMelody (bpm);
    if (notes.empty())
        return {};
    // "<sample> - Melody 140bpm.mid"
    const juce::File out = dest != juce::File() ? dest
        : tempMidiFile (juce::File::createLegalFileName (fileAnalyser.getFile().getFileNameWithoutExtension()
                                                         + " - Melody " + juce::String (juce::roundToInt (bpm)) + "bpm"));
    return writeMidi (MelodyDetector::toMidiFile (notes, bpm), out);
}

juce::File EazyKeysProcessor::tempMidiFile (const juce::String& baseName)
{
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Eazy Keys MIDI");
    dir.createDirectory();
    return dir.getChildFile (baseName.substring (0, 120) + ".mid");
}

juce::File EazyKeysProcessor::writeMidi (const juce::MidiFile& midi, const juce::File& out)
{
    out.deleteFile();
    juce::FileOutputStream os (out);
    if (! os.openedOk() || ! midi.writeTo (os))
        return {};
    return out;
}
