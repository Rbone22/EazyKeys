// Prueba offline del detector de tempo con patrones de batería sintéticos (+ acordes).
#include "TempoDetector.h"
#include <cstdio>
#include <random>

static void addHit (std::vector<float>& buf, double sr, int start, int type, std::mt19937& rng)
{
    std::uniform_real_distribution<float> noise (-1.0f, 1.0f);
    const int len = (int) (sr * (type == 0 ? 0.25 : type == 1 ? 0.18 : 0.05));
    double phase = 0.0;
    for (int i = 0; i < len && start + i < (int) buf.size(); ++i)
    {
        const float t = (float) i / (float) sr;
        float s = 0.0f;
        if (type == 0) { phase += juce::MathConstants<double>::twoPi * (50.0 + 100.0 * std::exp (-t * 30.0)) / sr; s = 0.9f * (float) std::sin (phase) * std::exp (-t * 12.0f); }
        if (type == 1) s = 0.5f * noise (rng) * std::exp (-t * 20.0f) + 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 190.0 * t) * std::exp (-t * 25.0f);
        if (type == 2) s = 0.2f * noise (rng) * std::exp (-t * 90.0f);
        buf[(size_t) (start + i)] += s;
    }
}

static TempoDetector::Result run (double bpm, double sr, int style, unsigned seed)
{
    std::mt19937 rng (seed);
    const double seconds = 30.0;
    std::vector<float> buf ((size_t) (sr * seconds), 0.0f);
    const double beat = 60.0 / bpm;
    const int beats = (int) (seconds / beat);

    for (int b = 0; b < beats; ++b)
    {
        const int s0 = (int) (b * beat * sr);
        const int bar = b % 4;
        if (style == 0) { if (true) addHit (buf, sr, s0, 0, rng); if (bar % 2 == 1) addHit (buf, sr, s0, 1, rng); }          // four on the floor
        if (style == 1) { if (bar == 0 || (bar == 2 && b % 8 == 2)) addHit (buf, sr, s0, 0, rng); if (bar == 1 || bar == 3) addHit (buf, sr, s0, 1, rng);
                          addHit (buf, sr, s0 + (int) (beat * sr * 0.75), 0, rng); }                                          // hip-hop / trap
        if (style == 2) { if (bar == 0) addHit (buf, sr, s0, 0, rng); if (bar == 2) addHit (buf, sr, s0, 1, rng); }          // half-time
        for (int h = 0; h < 2; ++h) addHit (buf, sr, s0 + (int) (h * beat * sr * 0.5), 2, rng);                              // hi-hats en corcheas
    }

    // Pad armónico sostenido
    for (size_t i = 0; i < buf.size(); ++i)
        buf[i] += 0.05f * (float) (std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / sr) + std::sin (juce::MathConstants<double>::twoPi * 277.18 * i / sr));

    TempoDetector d;
    d.prepare (sr);
    d.setMemorySeconds (60.0f);
    d.setThresholdDb (-60.0f);
    for (size_t pos = 0; pos < buf.size(); pos += 480)
    {
        const float* ch[1] = { buf.data() + pos };
        d.process (ch, 1, (int) std::min<size_t> (480, buf.size() - pos));
    }
    return d.getResult();
}

int main()
{
    const double tempos[] = { 72.0, 85.0, 90.0, 95.5, 100.0, 110.0, 120.0, 124.0, 128.0, 135.0, 140.0, 150.0, 160.0, 174.0 };
    const double rates[] = { 44100.0, 48000.0, 96000.0 };
    const char* styles[] = { "4x4", "hiphop", "halftime" };
    int exact = 0, octave = 0, total = 0;
    for (int t = 0; t < 14; ++t)
        for (int st = 0; st < 3; ++st)
        {
            const double sr = rates[(t + st) % 3];
            const auto r = run (tempos[t], sr, st, (unsigned) (t * 10 + st));
            const double ratio = r.bpm / tempos[t];
            const bool ok = r.valid && std::abs (r.bpm - tempos[t]) <= 0.5;
            const bool okOct = r.valid && (ok || std::abs (ratio - 2.0) < 0.01 || std::abs (ratio - 0.5) < 0.01);
            exact += ok; octave += okOct; ++total;
            std::printf ("%s %6.1f %-8s @%6.0f -> %6.2f conf %.2f\n", ok ? "ok  " : okOct ? "oct " : "FAIL",
                         tempos[t], styles[st], sr, r.bpm, r.confidence);
        }
    std::printf ("\nExact (+-0.5 BPM): %d/%d   Octave-correct: %d/%d\n", exact, total, octave, total);
    return (octave == total && exact * 100 >= total * 80) ? 0 : 1;
}
