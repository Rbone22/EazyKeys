// Genera los fotogramas de un video promocional de la interfaz (herramienta de desarrollo).
// Uso: Promo <carpeta> [tema] [segundos] [fps] [tónica 0-11] [major|minor]
#include <cstdio>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "EazyLookAndFeel.h"

namespace
{
    constexpr double sr = 48000.0, bpm = 128.0;

    // Progresión de 4 acordes (dos compases cada uno). Por defecto La menor: Am - Dm - E - Am
    double chords[4][4] = {
        { 110.00, 220.00, 261.63, 329.63 },
        { 146.83, 293.66, 349.23, 440.00 },
        { 164.81, 329.63, 415.30, 493.88 },
        { 110.00, 220.00, 261.63, 329.63 },
    };

    double hz (int midi) { return 440.0 * std::pow (2.0, (midi - 69) / 12.0); }

    // I - IV - V - I (mayor) o i - iv - V - i (menor) sobre la tónica dada
    void setKey (int tonic, bool minor)
    {
        const int third = minor ? 3 : 4;
        const int roots[4] = { 0, 5, 7, 0 };
        for (int c = 0; c < 4; ++c)
        {
            const int r = 45 + ((tonic - 9 + 12) % 12) + roots[c];          // bajo alrededor de A2
            const int t = c == 2 ? 4 : third;                                // el V siempre mayor
            chords[c][0] = hz (r);
            chords[c][1] = hz (r + 12);
            chords[c][2] = hz (r + 12 + t);
            chords[c][3] = hz (r + 12 + 7);
        }
    }

    float sampleAt (long n)
    {
        const double t = n / sr;
        const double beatLen = 60.0 / bpm;
        const int chord = (int) (t / (beatLen * 8.0)) % 4;
        float s = 0;
        for (auto f : chords[chord])
            for (int h = 1; h <= 3; ++h)
                s += (0.09f / h) * (float) std::sin (juce::MathConstants<double>::twoPi * f * h * t);

        const double tb = std::fmod (t, beatLen);
        s += 0.8f * (float) (std::sin (juce::MathConstants<double>::twoPi * 55.0 * tb) * std::exp (-tb * 25.0));
        const double th = std::fmod (t + beatLen * 0.5, beatLen);
        s += 0.05f * (float) ((juce::Random::getSystemRandom().nextFloat() * 2.0 - 1.0) * std::exp (-th * 60.0));
        return s * 0.8f;
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File dir (juce::String (argc > 1 ? argv[1] : "frames"));
    const int themeIndex = argc > 2 ? juce::String (argv[2]).getIntValue() : 1;
    const double seconds = argc > 3 ? juce::String (argv[3]).getDoubleValue() : 12.0;
    const int fps = argc > 4 ? juce::String (argv[4]).getIntValue() : 30;
    if (argc > 6)
        setKey (juce::String (argv[5]).getIntValue(), juce::String (argv[6]) == "minor");
    dir.createDirectory();

    EazyKeysProcessor proc;
    proc.prepareToPlay (sr, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    setTheme (themeIndex);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);

    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    long n = 0;
    const int frames = (int) (seconds * fps);
    const double silence = 0.6; // empieza vacío y "escucha"
    std::vector<float> beat;     // audio del video (PROMO_WAV=archivo.wav para guardarlo)

    for (int f = 0; f < frames; ++f)
    {
        const long target = (long) ((f + 1) * sr / fps);
        while (n < target)
        {
            const int len = (int) std::min<long> (512, target - n);
            buf.setSize (2, len, false, false, true);
            for (int i = 0; i < len; ++i)
            {
                const long k = n + i;
                const float v = k < silence * sr ? 0.0f : sampleAt (k - (long) (silence * sr));
                buf.setSample (0, i, v);
                buf.setSample (1, i, v);
            }
            for (int i = 0; i < len; ++i) beat.push_back (buf.getSample (0, i));
            proc.processBlock (buf, midi);
            n += len;
        }

        juce::MessageManager::getInstance()->runDispatchLoopUntil (1000 / fps);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto out = dir.getChildFile (juce::String::formatted ("f%04d.png", f));
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
    }
    if (auto* wavPath = std::getenv ("PROMO_WAV"))
    {
        juce::File wf { juce::String (wavPath) };
        wf.deleteFile();
        juce::WavAudioFormat wav;
        if (auto os = wf.createOutputStream())
            if (std::unique_ptr<juce::AudioFormatWriter> w { wav.createWriterFor (os.release(), sr, 1, 24, {}, 0) })
            {
                const float* chans[1] = { beat.data() };
                w->writeFromFloatArrays (chans, 1, (int) beat.size());
            }
    }
    std::printf ("wrote %d frames\n", frames);
    return 0;
}
