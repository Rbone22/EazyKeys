// Genera los fotogramas de una demo "arrastra tu canción" (herramienta de desarrollo).
// Uso: DropDemo <carpeta> <tema> <archivo a soltar> <wav 48k para el audio en vivo> <inicio wav s>
//               <fps> <s hasta pasar por encima> <s hasta soltar> <s totales>
#include <cstdio>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "EazyLookAndFeel.h"

int main (int argc, char** argv)
{
    if (argc < 10)
    {
        std::printf ("faltan argumentos\n");
        return 1;
    }

    juce::ScopedJuceInitialiser_GUI init;
    const juce::File dir { juce::String (argv[1]) };
    const int themeIndex = juce::String (argv[2]).getIntValue();
    const juce::File dropFile (juce::String::fromUTF8 (argv[3]));
    const juce::File liveWav (juce::String::fromUTF8 (argv[4]));
    const double liveStart = juce::String (argv[5]).getDoubleValue();
    const int fps = juce::String (argv[6]).getIntValue();
    const double hoverAt = juce::String (argv[7]).getDoubleValue();
    const double dropAt = juce::String (argv[8]).getDoubleValue();
    const double total = juce::String (argv[9]).getDoubleValue();
    dir.createDirectory();

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (liveWav));
    if (reader == nullptr)
    {
        std::printf ("no se pudo leer %s\n", argv[4]);
        return 1;
    }
    const double sr = reader->sampleRate;

    EazyKeysProcessor proc;
    proc.prepareToPlay (sr, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    setTheme (themeIndex);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);

    EazyKeysPanel* panel = nullptr;
    for (auto* c : ed->getChildren())
        if (auto* p = dynamic_cast<EazyKeysPanel*> (c))
            panel = p;
    if (panel == nullptr)
    {
        std::printf ("no se encontró el panel\n");
        return 1;
    }

    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    long n = 0;               // muestras procesadas
    long played = 0;          // muestras de la canción ya enviadas
    bool hovered = false, dropped = false;
    const int frames = (int) (total * fps);
    const juce::StringArray files (dropFile.getFullPathName());

    for (int f = 0; f < frames; ++f)
    {
        const double t = (double) f / fps;
        const auto frameStart = juce::Time::getMillisecondCounterHiRes();

        if (! hovered && t >= hoverAt)
        {
            hovered = true;
            panel->fileDragEnter (files, 300, 300);
        }
        if (! dropped && t >= dropAt)
        {
            dropped = true;
            panel->filesDropped (files, 300, 300);
        }

        const long target = (long) ((f + 1) * sr / fps);
        while (n < target)
        {
            const int len = (int) std::min<long> (512, target - n);
            buf.setSize (2, len, false, false, true);
            buf.clear();
            if (dropped)
            {
                reader->read (&buf, 0, len, (juce::int64) (liveStart * sr) + played, true, true);
                played += len;
            }
            proc.processBlock (buf, midi);
            n += len;
        }

        // Tiempo real: el análisis del archivo corre en otro hilo
        const double spent = juce::Time::getMillisecondCounterHiRes() - frameStart;
        juce::MessageManager::getInstance()->runDispatchLoopUntil (juce::jmax (5, (int) (1000.0 / fps - spent)));

        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto out = dir.getChildFile (juce::String::formatted ("f%04d.png", f));
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
    }

    const auto k = proc.getResult();
    const auto tr = proc.getTempoResult();
    std::printf ("RESULT: %s %s  %.2f BPM\n", KeyDetector::keyName (k.tonic, k.minor).toRawUTF8(),
                 KeyDetector::camelot (k.tonic, k.minor).toRawUTF8(), tr.bpm);
    return 0;
}
