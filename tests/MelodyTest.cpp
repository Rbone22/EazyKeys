// Prueba de la melodía de arriba: genera acordes (piano, pad, guitarra) con una melodía encima
// (notas de paso, repetidas, octavas de notas del acorde, batería, reverb, afinación desviada),
// la analiza con MelodyDetector y mide los aciertos nota a nota (nota exacta, ataque a menos de 60 ms).
#include <cstdio>
#include <random>
#include <juce_audio_formats/juce_audio_formats.h>
#include "MelodyDetector.h"

namespace
{
    constexpr double sr = 48000.0;
    constexpr double twoPi = juce::MathConstants<double>::twoPi;
    struct N { double t0, t1; int pitch; };

    double hz (double midi, double cents) { return 440.0 * std::pow (2.0, (midi - 69.0 + cents / 100.0) / 12.0); }

    enum Timbre { piano, pad, guitar, pluck };

    void addTone (std::vector<float>& x, double t0, double t1, double f, float amp, Timbre tb, std::mt19937& rng)
    {
        const int a = (int) (t0 * sr), n = (int) ((t1 - t0) * sr);
        if (tb == guitar)   // Karplus-Strong
        {
            const int period = juce::jmax (2, (int) std::lround (sr / f));
            std::uniform_real_distribution<float> uni (-1.0f, 1.0f);
            std::vector<float> buf ((size_t) period);
            // excitación de una cuerda pulsada: forma triangular con el vértice en la púa (1/5 de la cuerda),
            // un poco de ruido; armónicos ~ sin(m*pi/5)/m^2 (como una cuerda real, no al azar)
            const int pick = juce::jmax (1, period / 5);
            for (int i = 0; i < period; ++i)
                buf[(size_t) i] = (i < pick ? (float) i / pick : (float) (period - i) / (period - pick)) - 0.5f + 0.05f * uni (rng);
            float mean = 0; for (auto v : buf) mean += v; mean /= (float) period;
            for (auto& v : buf) v = 2.0f * (v - mean);
            float last = 0;
            for (int i = 0; i < n + (int) (0.03 * sr) && a + i < (int) x.size(); ++i)
            {
                const size_t k = (size_t) (i % period);
                const float y = buf[k];
                buf[k] = 0.996f * 0.5f * (y + last);
                last = y;
                const double rel = i < n ? 1.0 : std::exp (-(i - n) / (0.008 * sr));
                x[(size_t) (a + i)] += (float) (amp * 0.8 * y * rel);
            }
            return;
        }
        for (int i = 0; i < n + (int) (0.03 * sr) && a + i < (int) x.size(); ++i)
        {
            const double t = i / sr;
            const double rel = i < n ? 1.0 : std::exp (-(i - n) / (0.008 * sr));
            double v = 0, env;
            if (tb == piano)
            {
                env = std::exp (-t * 1.8) * std::min (1.0, t / 0.004);
                for (int h = 1; h <= 10; ++h) v += std::sin (twoPi * f * h * t * (1.0 + 0.0004 * h * h)) * std::pow (h, -1.3) * std::exp (-t * h * 0.5);
            }
            else if (tb == pad)
            {
                env = std::min (1.0, t / 0.08);
                for (int h = 1; h <= 12; ++h) v += std::sin (twoPi * f * h * t + h) / h * (h > 6 ? 0.5 : 1.0);
            }
            else   // pluck (sinte)
            {
                env = std::exp (-t * 4.0) * std::min (1.0, t / 0.003);
                for (int h = 1; h <= 8; ++h) v += std::sin (twoPi * f * h * t) * std::pow (h, -1.0) * std::exp (-t * h * 1.5);
            }
            x[(size_t) (a + i)] += (float) (amp * env * v * rel);
        }
    }

    struct Case
    {
        const char* name;
        double bpm;
        Timbre chordTimbre, melTimbre;
        float melGain;          // volumen de la melodía respecto a cada nota del acorde
        bool drums, reverb;
        double cents;
        int style;              // 0 corcheas variadas, 1 notas repetidas, 2 octavas de notas del acorde, 3 negras y blancas, 4 entre acordes
        int bars = 8;
    };

    std::vector<float> render (const Case& c, std::vector<N>& truth)
    {
        std::mt19937 rng (7);
        const double beat = 60.0 / c.bpm;
        const double total = c.bars * 4 * beat + 0.5;
        std::vector<float> x ((size_t) (total * sr), 0.0f);
        // Progresión C - Am - F - G (triadas cerca de C4, bajo una octava abajo)
        const int prog[4][4] = { { 48, 60, 64, 67 }, { 45, 60, 64, 69 }, { 41, 60, 65, 69 }, { 43, 59, 62, 67 } };
        const int guitarProg[4][6] = { { 48, 52, 55, 60, 64, 67 }, { 45, 52, 57, 60, 64, 64 }, { 41, 48, 53, 57, 60, 65 }, { 43, 47, 50, 55, 59, 67 } };
        const int scale[] = { 0, 2, 4, 5, 7, 9, 11 };
        std::uniform_int_distribution<int> step (-2, 2);
        int deg = 9;   // índice en la escala (a partir de C3): 9 -> E5? se recalcula abajo
        auto degToMidi = [&] (int d) { return 48 + 12 * (d / 7) + scale[d % 7]; };
        deg = 14 + 2;  // E5

        for (int bar = 0; bar < c.bars; ++bar)
        {
            const double b0 = bar * 4 * beat;
            const int* ch = prog[bar % 4];
            if (c.chordTimbre == guitar)
                for (int k = 0; k < 6; ++k)   // rasgueo: dos golpes por compás
                    for (int s = 0; s < 2; ++s)
                        addTone (x, b0 + s * 2 * beat + k * 0.012, b0 + (s + 1) * 2 * beat, hz (guitarProg[bar % 4][k], c.cents), 0.22f, guitar, rng);
            else
            {
                const double len = c.style == 4 ? 1.5 * beat : 4 * beat;
                for (int k = 0; k < 4; ++k)
                    addTone (x, b0, b0 + len, hz (ch[k], c.cents), k == 0 ? 0.35f : 0.16f, c.chordTimbre, rng);
            }

            // Melodía
            std::vector<std::pair<double, double>> rhythm;   // (inicio, duración) en pulsos
            if (c.style == 3) rhythm = { { 0, 1 }, { 1, 1 }, { 2, 2 } };
            else if (c.style == 4) rhythm = { { 1.5, 0.5 }, { 2, 0.5 }, { 2.5, 0.5 }, { 3, 0.5 }, { 3.5, 0.5 } };
            else rhythm = { { 0, 0.5 }, { 0.5, 0.5 }, { 1, 1 }, { 2, 0.5 }, { 2.5, 0.5 }, { 3, 0.5 }, { 3.5, 0.5 } };
            if (c.style == 4)   // antes de las notas de paso suena solo el acorde: su nota más aguda es la voz de arriba
                truth.push_back ({ b0, b0 + 1.5 * beat, ch[3] });
            int lastPitch = -1;
            for (size_t r = 0; r < rhythm.size(); ++r)
            {
                int p;
                if (c.style == 1 && r % 2 == 1 && lastPitch > 0) p = lastPitch;            // nota repetida
                else if (c.style == 2 && r % 3 == 0) p = ch[1 + (int) (r / 3) % 3] + 12;    // octava de una nota del acorde
                else { deg = juce::jlimit (14, 22, deg + step (rng)); p = degToMidi (deg); }
                if (c.style == 2 && (p < 72 || p > 88)) { deg = juce::jlimit (14, 22, deg + 1); p = degToMidi (deg); }
                if (p <= 69 && c.chordTimbre != guitar) p += 12;   // siempre por encima del acorde
                const double t0 = b0 + rhythm[r].first * beat, t1 = t0 + rhythm[r].second * beat * 0.95;
                addTone (x, t0, t1, hz (p, c.cents), 0.16f * c.melGain, c.melTimbre, rng);
                truth.push_back ({ t0, t1, p });
                lastPitch = p;
            }
        }

        if (c.drums)
        {
            std::uniform_real_distribution<float> uni (-1.0f, 1.0f);
            for (double t = 0; t < total - 0.3; t += beat * 0.5)
            {
                const int bi = (int) std::lround (t / (beat * 0.5));
                const int n0 = (int) (t * sr);
                for (int i = 0; i < (int) (0.25 * sr) && n0 + i < (int) x.size(); ++i)
                {
                    const double tt = i / sr;
                    float s = 0.06f * uni (rng) * (float) std::exp (-tt * 60.0);
                    if (bi % 4 == 0) s += (float) (0.9 * std::sin (twoPi * (50.0 + 80.0 * std::exp (-tt * 30.0)) * tt) * std::exp (-tt * 9.0));
                    if (bi % 4 == 2) s += 0.3f * uni (rng) * (float) std::exp (-tt * 18.0);
                    x[(size_t) (n0 + i)] += s;
                }
            }
        }
        if (c.reverb)   // reverb sencilla: 4 combs en paralelo
        {
            std::vector<float> wet (x.size(), 0.0f);
            const int d[] = { 1557, 1617, 1491, 1422 };
            for (int dl : d)
            {
                std::vector<float> y (x.size(), 0.0f);
                for (size_t i = 0; i < x.size(); ++i) y[i] = x[i] + (i >= (size_t) dl ? 0.82f * y[i - (size_t) dl] : 0.0f);
                for (size_t i = 0; i < x.size(); ++i) wet[i] += y[i] * 0.07f;
            }
            for (size_t i = 0; i < x.size(); ++i) x[i] += wet[i];
        }
        float mx = 0; for (auto v : x) mx = std::max (mx, std::abs (v));
        for (auto& v : x) v *= 0.8f / mx;
        return x;
    }
}

int main (int argc, char** argv)
{
    const bool verbose = argc > 1;
    const std::vector<Case> cases = {
        { "Piano: acordes + melodia (corcheas)",        120, piano, piano, 1.3f, false, false, 0, 0 },
        { "Piano: melodia al mismo volumen",            100, piano, piano, 1.0f, false, false, 0, 0 },
        { "Piano: notas repetidas",                     110, piano, piano, 1.3f, false, false, 0, 1 },
        { "Piano: octavas de notas del acorde",         120, piano, piano, 1.3f, false, false, 0, 2 },
        { "Piano: notas entre acordes",                 140, piano, piano, 1.2f, false, false, 0, 4 },
        { "Pad + pluck + bateria (trap 140)",           140, pad,   pluck, 1.5f, true,  false, 0, 0 },
        { "Guitarra rasgueada + guitarra melodia",       95, guitar, guitar, 1.6f, false, false, 0, 3 },
        { "Guitarra + melodia en corcheas",             100, guitar, guitar, 1.8f, false, false, 0, 0 },
        { "Piano con reverb",                            90, piano, piano, 1.3f, false, true,  0, 0 },
        { "Piano +30 cents + bateria",                  128, piano, piano, 1.3f, true,  false, 30, 0 },
    };

    int totalTp = 0, totalRef = 0, totalEst = 0;
    double totalMs = 0, totalSec = 0;
    for (auto& c : cases)
    {
        std::vector<N> truth;
        auto audio = render (c, truth);
        const auto tStart = juce::Time::getMillisecondCounterHiRes();
        MelodyDetector md;
        md.prepare (sr);
        const float* ch[1] = { audio.data() };
        for (size_t p = 0; p < audio.size(); p += 512)
        {
            const float* chp[1] = { ch[0] + p };
            md.process (chp, 1, (int) std::min<size_t> (512, audio.size() - p));
        }
        const auto notes = md.finish ((float) c.bpm, (float) c.cents);
        totalMs += juce::Time::getMillisecondCounterHiRes() - tStart;
        totalSec += audio.size() / sr;
        const double beat = 60.0 / c.bpm;

        std::vector<bool> used (notes.size(), false);
        int tp = 0;
        for (auto& t : truth)
            for (size_t i = 0; i < notes.size(); ++i)
                if (! used[i] && notes[i].pitch == t.pitch && std::abs (notes[i].startBeat * beat - t.t0) < 0.06)
                { used[i] = true; ++tp; break; }
        const double prec = notes.empty() ? 0 : (double) tp / notes.size(), rec = (double) tp / truth.size();
        const double f1 = prec + rec > 0 ? 2 * prec * rec / (prec + rec) : 0;
        std::printf ("%-42s notas %3d/%3d  precision %5.1f%%  recall %5.1f%%  F1 %5.1f%%\n", c.name, (int) notes.size(), (int) truth.size(), 100 * prec, 100 * rec, 100 * f1);
        if (verbose)
        {
            for (size_t i = 0; i < std::min<size_t> (truth.size(), 24); ++i) std::printf ("   ref %6.3f %3d\n", truth[i].t0, truth[i].pitch);
            for (size_t i = 0; i < std::min<size_t> (notes.size(), 24); ++i) std::printf ("   est %6.3f %3d %s\n", notes[i].startBeat * beat, notes[i].pitch, used[i] ? "" : "  <-- X");
        }
        totalTp += tp; totalRef += (int) truth.size(); totalEst += (int) notes.size();

        // El MIDI se escribe y se vuelve a leer
        juce::MemoryOutputStream mo;
        MelodyDetector::toMidiFile (notes, (float) c.bpm).writeTo (mo);
        juce::MemoryInputStream mi (mo.getData(), mo.getDataSize(), false);
        juce::MidiFile mf;
        if (! mf.readFrom (mi) || mf.getNumTracks() != 1) { std::printf ("MIDI FAIL\n"); return 1; }
        if (MelodyDetector::deserialise (MelodyDetector::serialise (notes)).size() != notes.size()) { std::printf ("SERIALISE FAIL\n"); return 1; }
    }
    const double prec = (double) totalTp / juce::jmax (1, totalEst), rec = (double) totalTp / totalRef;
    const double f1 = 2 * prec * rec / juce::jmax (1e-9, prec + rec);
    std::printf ("\nVelocidad: %.1f s de audio en %.2f s (%.0fx tiempo real)\n", totalSec, totalMs / 1000, totalSec / (totalMs / 1000));
    std::printf ("TOTAL precision %.1f%%  recall %.1f%%  F1 %.1f%%\n", 100 * prec, 100 * rec, 100 * f1);
    std::printf (f1 >= 0.85 ? "ALL PASSED\n" : "FAILED (F1 < 85%%)\n");
    return f1 >= 0.85 ? 0 : 1;
}
