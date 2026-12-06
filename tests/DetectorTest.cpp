// Prueba offline: sintetiza progresiones en distintas tonalidades/afinaciones y comprueba la detección.
#include "KeyDetector.h"
#include <cstdio>
#include <random>

static void addNote (std::vector<float>& buf, double sr, int start, int len, double midi, double refA, float amp)
{
    const double f0 = refA * std::pow (2.0, (midi - 69.0) / 12.0);
    for (int h = 1; h <= 8; ++h)
    {
        const double f = f0 * h;
        if (f > sr * 0.45) break;
        const float a = amp / (float) h;
        for (int i = 0; i < len && start + i < (int) buf.size(); ++i)
        {
            const float env = std::min (1.0f, (float) i / 400.0f) * std::exp (-2.0f * (float) i / (float) sr);
            buf[(size_t) (start + i)] += a * env * (float) std::sin (juce::MathConstants<double>::twoPi * f * i / sr);
        }
    }
}

static KeyDetector::Result run (int tonic, bool minor, double cents, double sr, unsigned seed)
{
    std::mt19937 rng (seed);
    const double refA = 440.0 * std::pow (2.0, cents / 1200.0);
    const int beat = (int) (sr * 0.5);
    std::vector<float> buf ((size_t) (beat * 32), 0.0f);

    // Progresión: mayor I-vi-IV-V, menor i-VI-iv-V(armónica) ; grados en semitonos
    const int major[4][3] = { {0,4,7}, {9,12,16}, {5,9,12}, {7,11,14} };
    const int minorP[4][3] = { {0,3,7}, {8,12,15}, {5,8,12}, {7,11,14} };
    const int scaleMaj[7] = { 0,2,4,5,7,9,11 }, scaleMin[7] = { 0,2,3,5,7,8,10 };

    for (int bar = 0; bar < 8; ++bar)
    {
        const auto& chord = minor ? minorP[bar % 4] : major[bar % 4];
        const int start = bar * beat * 4;
        addNote (buf, sr, start, beat * 4, 48 + tonic + chord[0] - 12, refA, 0.25f);
        for (int n = 0; n < 3; ++n)
            addNote (buf, sr, start, beat * 4, 48 + tonic + chord[n], refA, 0.15f);
        for (int b = 0; b < 4; ++b) // melodía
        {
            const int deg = (minor ? scaleMin : scaleMaj)[rng() % 7];
            addNote (buf, sr, start + b * beat, beat, 72 + tonic + deg, refA, 0.12f);
        }
    }

    KeyDetector d;
    d.prepare (sr);
    d.setMemorySeconds (60.0f);
    d.setThresholdDb (-60.0f);
    for (size_t pos = 0; pos < buf.size(); pos += 512)
    {
        const float* ch[1] = { buf.data() + pos };
        d.process (ch, 1, (int) std::min<size_t> (512, buf.size() - pos));
    }
    return d.getResult();
}

static bool camelotOk()
{
    // Tabla de referencia de la rueda Camelot
    struct { int tonic; bool minor; const char* code; } ref[] = {
        { 9, true, "8A" }, { 0, false, "8B" }, { 4, true, "9A" }, { 7, false, "9B" }, { 11, false, "1B" },
        { 8, true, "1A" }, { 5, false, "7B" }, { 2, true, "7A" }, { 0, true, "5A" }, { 1, true, "12A" }, { 3, false, "5B" } };
    bool ok = true;
    for (auto& r : ref)
        if (KeyDetector::camelot (r.tonic, r.minor) != r.code)
        {
            std::printf ("Camelot FAIL %s -> %s (expected %s)\n", KeyDetector::keyName (r.tonic, r.minor).toRawUTF8(),
                         KeyDetector::camelot (r.tonic, r.minor).toRawUTF8(), r.code);
            ok = false;
        }
    std::printf ("Camelot: %s\n", ok ? "ok" : "FAIL");
    return ok;
}

int main()
{
    const bool camelot = camelotOk();
    int ok = 0, total = 0, tuneOk = 0;
    const double rates[] = { 44100.0, 48000.0, 96000.0 };
    const double tunings[] = { 0.0, -15.0, 20.0 };
    for (int tonic = 0; tonic < 12; ++tonic)
        for (int m = 0; m < 2; ++m)
            for (int t = 0; t < 3; ++t)
            {
                const double sr = rates[(tonic + t) % 3];
                auto r = run (tonic, m == 1, tunings[t], sr, (unsigned) (tonic * 7 + m * 3 + t));
                const bool good = r.valid && r.tonic == tonic && r.minor == (m == 1);
                const bool tgood = std::abs (r.tuningCents - tunings[t]) < 5.0;
                ok += good; tuneOk += tgood; ++total;
                if (! good || ! tgood)
                    std::printf ("FAIL expected %-10s %+4.0fc @%6.0f -> %-10s conf %.2f tune %+5.1fc\n",
                                 KeyDetector::keyName (tonic, m == 1).toRawUTF8(), tunings[t], sr,
                                 KeyDetector::keyName (r.tonic, r.minor).toRawUTF8(), r.confidence, r.tuningCents);
                else if (tonic % 4 == 0)
                    std::printf ("ok   %-10s %+4.0fc @%6.0f conf %.2f tune %+5.1fc\n",
                                 KeyDetector::keyName (tonic, m == 1).toRawUTF8(), tunings[t], sr, r.confidence, r.tuningCents);
            }
    std::printf ("\nKey: %d/%d   Tuning: %d/%d\n", ok, total, tuneOk, total);
    return (camelot && ok * 100 >= total * 95 && tuneOk == total) ? 0 : 1;
}
