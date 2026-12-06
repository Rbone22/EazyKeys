// Genera una captura PNG de la interfaz (herramienta de desarrollo).
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "EazyLookAndFeel.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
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

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    if (argc > 2) setTheme (juce::String (argv[2]).getIntValue());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (1500);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::File out (argc > 1 ? argv[1] : "snapshot.png");
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    return 0;
}
