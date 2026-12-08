// Mide el consumo de Eazy Keys: análisis de audio (DSP) y dibujo de la interfaz (herramienta de desarrollo).
#include <cstdio>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "EazyLookAndFeel.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000.0; const int bs = 512; const double seconds = 60.0;
    EazyKeysProcessor proc;
    proc.prepareToPlay (sr, bs);

    juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi;
    const int blocks = (int) (seconds * sr / bs);
    std::vector<float> audio ((size_t) (seconds * sr));
    for (size_t n = 0; n < audio.size(); ++n)
    {
        const double t = n / sr, beat = 60.0 / 128.0, tb = std::fmod (t, beat);
        float s = 0; for (double f : { 98.0, 196.0, 246.94, 293.66 }) s += 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * f * t);
        s += 0.8f * (float) (std::sin (juce::MathConstants<double>::twoPi * 55.0 * tb) * std::exp (-tb * 25.0));
        audio[n] = s;
    }
    const auto t0 = juce::Time::getHighResolutionTicks();
    for (int b = 0; b < blocks; ++b)
    {
        for (int ch = 0; ch < 2; ++ch) buf.copyFrom (ch, 0, audio.data() + (size_t) b * bs, bs);
        proc.processBlock (buf, midi);
    }
    const double dsp = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
    std::printf ("DSP: %.3f s for %.0f s of audio = %.2f %% of one core\n", dsp, seconds, 100.0 * dsp / seconds);

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    setTheme (argc > 1 ? juce::String (argv[1]).getIntValue() : 1);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (1500);
    for (float scale : { 1.0f, 2.0f })
    {
        const int frames = argc > 2 ? juce::String (argv[2]).getIntValue() : 120;
        if (argc > 3 && scale > 1.0f) break;
        const auto p0 = juce::Time::getHighResolutionTicks();
        for (int i = 0; i < frames; ++i)
            ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
        const double each = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - p0) / frames;
        std::printf ("UI scale %.0fx: %.2f ms per frame -> at 30 fps = %.1f %% of one core\n", scale, each * 1000.0, each * 30.0 * 100.0);
    }
    return 0;
}
