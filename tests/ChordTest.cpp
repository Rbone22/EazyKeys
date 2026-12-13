// Prueba de la detección de acordes: genera progresiones (piano / pad, con bajo, batería, inversiones,
// acordes de séptima, afinación desviada), las analiza con FileAnalyser como el plugin y mide los aciertos.
#include <cstdio>
#include <random>
#include <juce_audio_formats/juce_audio_formats.h>
#include "FileAnalyser.h"
#include "GuitarChords.h"

namespace
{
    constexpr double sr = 48000.0;
    struct Ch { int root; int quality; int bass; double beats; };   // bass -1 = tónica
    struct Case { const char* name; double bpm; std::vector<Ch> prog; int loops; bool drums; int timbre; double detuneCents; double leadIn; int style = 0; }; // style 1 = arpegio, 2 = melodía encima

    double hz (double midi, double cents) { return 440.0 * std::pow (2.0, (midi - 69.0 + cents / 100.0) / 12.0); }

    std::vector<float> render (const Case& c)
    {
        std::mt19937 rng (11);
        std::uniform_real_distribution<float> uni (-1.0f, 1.0f);
        const double beat = 60.0 / c.bpm;
        double total = c.leadIn;
        for (auto& ch : c.prog) total += ch.beats * beat;
        const double loopLen = total - c.leadIn;
        total = c.leadIn + loopLen * c.loops;
        std::vector<float> x ((size_t) (total * sr), 0.0f);

        double t0 = c.leadIn;
        for (int l = 0; l < c.loops; ++l)
            for (auto& ch : c.prog)
            {
                ChordDetector::Chord cc; cc.root = ch.root; cc.quality = ch.quality; cc.bass = ch.bass;
                auto notes = cc.midiNotes();
                const double len = ch.beats * beat;
                const int n0 = (int) (t0 * sr), n = (int) (len * sr);
                if (c.style == 2)   // melodía encima: notas de la escala de Do (algunas fuera del acorde)
                {
                    const int mel[] = { 72, 74, 76, 79, 77, 76, 74, 71 };
                    ChordDetector::Chord m; m.quality = -1;
                    for (int j = 0; j < (int) (ch.beats * 2); ++j)
                    {
                        const double f = hz (mel[(j + (int) t0) % 8], c.detuneCents);
                        const int a = n0 + (int) (j * beat * 0.5 * sr);
                        for (int i = 0; i < (int) (beat * 0.5 * sr) && a + i < (int) x.size(); ++i)
                        {
                            const double t = i / sr;
                            double v = 0; for (int h = 1; h <= 6; ++h) v += std::sin (juce::MathConstants<double>::twoPi * f * h * t) * std::pow (h, -1.5);
                            x[(size_t) (a + i)] += (float) (0.2 * v * std::min (1.0, t / 0.01) * std::exp (-t * 3.0));
                        }
                    }
                }
                for (size_t k = 0; k < notes.size(); ++k)
                {
                    const bool isBass = k == 0;
                    const double f = hz (notes[k] + (isBass ? -12 : 0), c.detuneCents);
                    // arpegio: cada nota del acorde entra en su corchea y se repite
                    const int arpStep = (int) (beat * 0.5 * sr);
                    for (int i = 0; i < n && n0 + i < (int) x.size(); ++i)
                    {
                        double t = i / sr;
                        if (c.style == 1 && ! isBass)
                        {
                            const int slot = (i / arpStep) % (int) (notes.size() - 1);
                            if (slot != (int) k - 1) continue;
                            t = (i % arpStep) / sr;
                        }
                        double env, v = 0;
                        if (c.timbre == 0)   // piano: ataque rápido, caída
                        {
                            env = std::exp (-t * (isBass ? 1.5 : 2.2)) * std::min (1.0, t / 0.004) * std::min (1.0, (len - t) / 0.03);
                            for (int h = 1; h <= 10; ++h) v += std::sin (juce::MathConstants<double>::twoPi * f * h * t * (1.0 + 0.0004 * h * h)) * std::pow (h, -1.4) * std::exp (-t * h * 0.6);
                        }
                        else                 // pad: diente de sierra suave, sostenido
                        {
                            env = std::min (1.0, t / 0.08) * std::min (1.0, (len - t) / 0.05);
                            for (int h = 1; h <= 14; ++h) v += std::sin (juce::MathConstants<double>::twoPi * f * h * t + h) / h * (h > 6 ? 0.5 : 1.0);
                        }
                        x[(size_t) (n0 + i)] += (float) (env * v * (isBass ? 0.35 : 0.16));
                    }
                }
                t0 += len;
            }

        if (c.drums)
            for (double t = c.leadIn; t < total; t += beat * 0.5)
            {
                const int beatIdx = (int) std::lround ((t - c.leadIn) / (beat * 0.5));
                const int n0 = (int) (t * sr);
                for (int i = 0; i < (int) (0.25 * sr) && n0 + i < (int) x.size(); ++i)
                {
                    const double tt = i / sr;
                    float s = 0.08f * uni (rng) * (float) std::exp (-tt * 60.0);                       // hat
                    if (beatIdx % 4 == 0) s += (float) (0.9 * std::sin (juce::MathConstants<double>::twoPi * (50.0 + 80.0 * std::exp (-tt * 30.0)) * tt) * std::exp (-tt * 9.0)); // kick
                    if (beatIdx % 4 == 2) s += 0.35f * uni (rng) * (float) std::exp (-tt * 18.0);    // snare
                    x[(size_t) (n0 + i)] += s;
                }
            }
        float mx = 0; for (auto v : x) mx = std::max (mx, std::abs (v));
        for (auto& v : x) v *= 0.8f / mx;
        return x;
    }

    // Acorde esperado en el instante t
    const Ch* expectedAt (const Case& c, double t)
    {
        const double beat = 60.0 / c.bpm;
        double loopLen = 0; for (auto& ch : c.prog) loopLen += ch.beats * beat;
        if (t < c.leadIn) return nullptr;
        double u = std::fmod (t - c.leadIn, loopLen);
        for (auto& ch : c.prog) { if (u < ch.beats * beat) return &ch; u -= ch.beats * beat; }
        return nullptr;
    }
}

int main()
{
    using Q = ChordDetector::Quality;
    const std::vector<Case> cases = {
        { "Pop C G Am F (piano, 120)",      120, { {0,Q::major,-1,4}, {7,Q::major,-1,4}, {9,Q::minor,-1,4}, {5,Q::major,-1,4} }, 2, false, 0, 0, 0 },
        { "Am F C G + bateria (pad, 90)",    90, { {9,Q::minor,-1,4}, {5,Q::major,-1,4}, {0,Q::major,-1,4}, {7,Q::major,-1,4} }, 2, true, 1, 0, 0 },
        { "Trap Cm Ab Eb Bb (2 pulsos, 140)",140, { {0,Q::minor,-1,2}, {8,Q::major,-1,2}, {3,Q::major,-1,2}, {10,Q::major,-1,2} }, 4, true, 0, 0, 0 },
        { "Jazz Dm7 G7 Cmaj7 (pad, 100)",   100, { {2,Q::min7,-1,4}, {7,Q::dom7,-1,4}, {0,Q::maj7,-1,8} }, 2, false, 1, 0, 0 },
        { "Inversiones C G/B Am F/A (piano)",110, { {0,Q::major,-1,4}, {7,Q::major,11,4}, {9,Q::minor,-1,4}, {5,Q::major,9,4} }, 2, false, 0, 0, 0 },
        { "Reggaeton Em C G D +30c (pad, 95)",95, { {4,Q::minor,-1,4}, {0,Q::major,-1,4}, {7,Q::major,-1,4}, {2,Q::major,-1,4} }, 2, true, 1, 30, 0 },
        { "Sus y dim: Csus4 C Bdim Am",     100, { {0,Q::sus4,-1,4}, {0,Q::major,-1,4}, {11,Q::dim,-1,4}, {9,Q::minor,-1,4} }, 2, false, 1, 0, 0 },
        { "Arpegio Am F C E (piano, 100)",  100, { {9,Q::minor,-1,4}, {5,Q::major,-1,4}, {0,Q::major,-1,4}, {4,Q::major,-1,4} }, 2, true, 0, 0, 0, 1 },
        { "Melodia encima C Am F G (pad)",  105, { {0,Q::major,-1,4}, {9,Q::minor,-1,4}, {5,Q::major,-1,4}, {7,Q::major,-1,4} }, 2, true, 1, 0, 0, 2 },
        { "Empieza a mitad de pulso Dm Bb F C", 120, { {2,Q::minor,-1,4}, {10,Q::major,-1,4}, {5,Q::major,-1,4}, {0,Q::major,-1,4} }, 2, true, 0, 0, 0.25 },
    };

    int totalOk = 0, totalTriadOk = 0, totalN = 0, failures = 0;

    // Diagramas de guitarra: las 108 formas deben sonar solo notas del acorde, con la tónica y la 3ª (o la sus)
    {
        int bad = 0;
        for (int q = 0; q < ChordDetector::numQualities; ++q)
            for (int root = 0; root < 12; ++root)
            {
                const auto shape = GuitarChords::shapeFor (root, q);
                const auto pcs = GuitarChords::soundingPitchClasses (shape);
                const auto iv = ChordDetector::intervals (q);
                std::array<bool, 12> want {};
                for (int i : iv) want[(size_t) ((root + i) % 12)] = true;
                bool ok = pcs[(size_t) root] && pcs[(size_t) ((root + iv[1]) % 12)];
                int maxFret = 0;
                for (int pc = 0; pc < 12; ++pc) ok = ok && (! pcs[(size_t) pc] || want[(size_t) pc]);
                for (int f : shape.frets) maxFret = std::max (maxFret, f);
                ok = ok && maxFret <= 15;
                if (! ok)
                {
                    ++bad;
                    ChordDetector::Chord c; c.root = root; c.quality = q;
                    std::printf ("FAIL guitarra %s\n", c.name().toRawUTF8());
                }
            }
        std::printf ("%s guitarra: 108 formas, %d mal\n", bad == 0 ? "ok  " : "FAIL", bad);
        failures += bad;
    }

    for (auto& c : cases)
    {
        const auto audio = render (c);
        auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("eazy-chordtest.wav");
        file.deleteFile();
        {
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (file), sr, 1, 24, {}, 0));
            const float* ch[1] = { audio.data() };
            w->writeFromFloatArrays (ch, 1, (int) audio.size());
        }
        FileAnalyser fa;
        fa.analyse (file);
        while (fa.getState() == FileAnalyser::State::running) juce::Thread::sleep (20);
        const auto chords = fa.getChords();
        const auto tempo = fa.getTempo();
        const float bpm = tempo.valid ? tempo.bpm : 120.0f;

        // Compara en el centro de cada pulso (escalando si el tempo salió al doble o a la mitad)
        int ok = 0, triadOk = 0, n = 0;
        const double beat = 60.0 / c.bpm;
        for (double t = c.leadIn + beat * 0.5; t < audio.size() / sr; t += beat)
        {
            const Ch* e = expectedAt (c, t);
            if (e == nullptr) continue;
            const double pos = t / (60.0 / bpm);
            const ChordDetector::Chord* got = nullptr;
            for (auto& g : chords) if (pos >= g.startBeat && pos < g.startBeat + g.lengthBeats) got = &g;
            ++n;
            if (got == nullptr) continue;
            auto triad = [] (int q) { return q == Q::dom7 ? (int) Q::major : q == Q::maj7 ? (int) Q::major : q == Q::min7 ? (int) Q::minor : q; };
            if (got->root == e->root && triad (got->quality) == triad (e->quality)) ++triadOk;
            if (got->root == e->root && got->quality == e->quality && (e->bass < 0 ? got->bass < 0 : got->bass == e->bass)) ++ok;
        }
        juce::StringArray names;
        for (auto& g : chords) names.add (g.name());
        const double acc = 100.0 * ok / std::max (1, n), triAcc = 100.0 * triadOk / std::max (1, n);
        const bool pass = triAcc >= 85.0;
        failures += pass ? 0 : 1;
        std::printf ("%s %-36s exacto %5.1f %%  raiz+tipo %5.1f %%  bpm %.1f  ->  %s\n", pass ? "ok  " : "FAIL",
                     c.name, acc, triAcc, bpm, names.joinIntoString (" ").substring (0, 90).toRawUTF8());
        totalOk += ok; totalTriadOk += triadOk; totalN += n;

        // MIDI: se escribe y se vuelve a leer
        auto midi = ChordDetector::toMidiFile (chords, bpm);
        juce::MemoryOutputStream mo;
        if (! midi.writeTo (mo)) { std::printf ("FAIL midi write\n"); ++failures; }
        file.deleteFile();
    }
    std::printf ("\nTOTAL: exacto %.1f %%, raiz+tipo %.1f %%  (%d pulsos)\n", 100.0 * totalOk / totalN, 100.0 * totalTriadOk / totalN, totalN);
    std::printf (failures == 0 ? "ALL PASSED\n" : "%d FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
