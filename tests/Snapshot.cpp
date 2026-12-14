#include <cstdio>
// Genera una captura PNG de la interfaz (herramienta de desarrollo).
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "EazyLookAndFeel.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
   #if EAZY_TRIAL
    // Prueba de la versión trial: TRIAL_AGE_DAYS=N simula que la prueba empezó hace N días
    if (auto* age = std::getenv ("TRIAL_AGE_DAYS"))
    {
        const auto start = juce::Time::currentTimeMillis() - (juce::int64) (std::atof (age) * 86400000.0);
        for (auto& f : EazyTrial::detail::files ("eazykeys"))
            EazyTrial::detail::write (f, "eazykeys", start, start);
    }
   #endif
    EazyKeysProcessor proc;
    proc.prepareToPlay (48000.0, 512);

    // Alimenta 10 s de un acorde de La menor
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    const double freqs[] = { 110.0, 220.0, 261.63, 329.63, 440.0 };
    long n = 0;
    for (int block = 0; block < 48000 * 14 / 512; ++block)
    {
        for (int i = 0; i < 512; ++i, ++n)
        {
            float s = 0;
            for (auto f : freqs) s += 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * f * 1.003 * n / 48000.0);
            const double beatLen = 48000.0 * 60.0 / 128.0;
            const double tb = std::fmod ((double) n, beatLen) / 48000.0;
            s += 0.8f * (float) (std::sin (juce::MathConstants<double>::twoPi * 55.0 * tb) * std::exp (-tb * 25.0));
            buf.setSample (0, i, s); buf.setSample (1, i, s);
        }
        proc.processBlock (buf, midi);
    }

    if (argc > 3 && juce::String (argv[3]) == "file")
    {
        const double sr = 44100.0, bpm = 95.0;
        const int len = (int) (sr * 12.0);
        juce::AudioBuffer<float> wav (2, len);
        wav.clear();
        const double notes[] = { 82.41, 164.81, 196.0, 246.94, 329.63 }; // E menor
        for (int i = 0; i < len; ++i)
        {
            float v = 0;
            for (auto f : notes) v += 0.08f * (float) std::sin (juce::MathConstants<double>::twoPi * f * i / sr);
            const double beatLen = sr * 60.0 / bpm, tb = std::fmod ((double) i, beatLen) / sr;
            v += 0.8f * (float) (std::sin (juce::MathConstants<double>::twoPi * 55.0 * tb) * std::exp (-tb * 25.0));
            wav.setSample (0, i, v); wav.setSample (1, i, v);
        }
        auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("My Beat (E minor 95).wav");
        // SNAP_FILE=<wav>: analiza ese archivo en vez del beat de ejemplo
        if (auto* custom = std::getenv ("SNAP_FILE"))
            f = juce::File (juce::String (custom));
        else
        {
            f.deleteFile();
            juce::WavAudioFormat fmt;
            std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0));
            w->writeFromAudioSampleBuffer (wav, 0, len);
        }
        proc.analyseFile (f);
        while (proc.getFileAnalyser().getState() == FileAnalyser::State::running)
            juce::Thread::sleep (50);
        const auto k = proc.getResult();
        const auto t = proc.getTempoResult();
        if (auto* midiOut = std::getenv ("SNAP_MIDI"))   // guarda también el MIDI de los acordes
            std::printf ("MIDI: %s\n", proc.writeChordsMidi (juce::File (juce::String (midiOut))).getFullPathName().toRawUTF8());
        if (auto* melOut = std::getenv ("SNAP_MELODY_MIDI"))   // y el de la melodía
            std::printf ("MELODY MIDI: %s\n", proc.writeMelodyMidi (juce::File (juce::String (melOut))).getFullPathName().toRawUTF8());
        std::printf ("FILE: %s %s  %.2f BPM\n", KeyDetector::keyName (k.tonic, k.minor).toRawUTF8(),
                     KeyDetector::camelot (k.tonic, k.minor).toRawUTF8(), t.bpm);
    }

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    if (argc > 2) setTheme (juce::String (argv[2]).getIntValue());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (1500);
    // SNAP_VIEW=SCALE|MIDI|GUITAR|MELODY: pulsa esa pestaña de la tarjeta del piano
    if (auto* view = std::getenv ("SNAP_VIEW"))
    {
        std::function<void (juce::Component&)> find = [&] (juce::Component& c)
        {
            for (auto* ch : c.getChildren())
            {
                if (auto* b = dynamic_cast<juce::TextButton*> (ch); b != nullptr && b->getButtonText() == juce::String (view))
                    b->triggerClick();
                find (*ch);
            }
        };
        find (*ed);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (600);
    }
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::File out (argc > 1 ? argv[1] : "snapshot.png");
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    return 0;
}
