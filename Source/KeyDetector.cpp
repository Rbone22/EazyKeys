#include "KeyDetector.h"
#include <cmath>

namespace
{
    // Perfiles de Krumhansl-Kessler (1982)
    constexpr double majorProfile[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    constexpr double minorProfile[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

    constexpr double minFreq = 55.0;     // A1
    constexpr double maxFreq = 4200.0;   // ~C8
    constexpr double twoPi = juce::MathConstants<double>::twoPi;

    double pearson (const double* a, const double* b)
    {
        double ma = 0, mb = 0;
        for (int i = 0; i < 12; ++i) { ma += a[i]; mb += b[i]; }
        ma /= 12.0; mb /= 12.0;

        double num = 0, da = 0, db = 0;
        for (int i = 0; i < 12; ++i)
        {
            const double x = a[i] - ma, y = b[i] - mb;
            num += x * y; da += x * x; db += y * y;
        }
        return (da > 0 && db > 0) ? num / std::sqrt (da * db) : 0.0;
    }
}

KeyDetector::KeyDetector()
{
    for (auto& c : outChroma) c.store (0.0f);
    prepare (44100.0);
}

void KeyDetector::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0 ? newSampleRate : 44100.0;

    // ~5 Hz de resolución independientemente de la frecuencia de muestreo
    fftOrder = sampleRate <= 50000.0 ? 13 : (sampleRate <= 100000.0 ? 14 : 15);
    fftSize = 1 << fftOrder;
    hopSize = fftSize / 4;

    fft = std::make_unique<juce::dsp::FFT> (fftOrder);
    ring.assign ((size_t) fftSize, 0.0f);
    fftData.assign ((size_t) fftSize * 2, 0.0f);
    window.resize ((size_t) fftSize);
    juce::dsp::WindowingFunction<float>::fillWindowingTables (window.data(), (size_t) fftSize,
                                                               juce::dsp::WindowingFunction<float>::hann, false);
    writePos = samplesSinceHop = samplesFilled = 0;
}

void KeyDetector::reset()
{
    accChroma.fill (0.0);
    accWeight = 0.0;
    tuneCos = tuneSin = 0.0;
    currentKey = -1;
    std::fill (ring.begin(), ring.end(), 0.0f);
    writePos = samplesSinceHop = samplesFilled = 0;

    outValid = false;
    outConfidence = 0.0f;
    outTuning = 0.0f;
    outProgress = 0.0f;
    for (auto& c : outChroma) c.store (0.0f);
}

void KeyDetector::restoreResult (int tonic, bool minor, float confidence, float tuningCents)
{
    if (tonic < 0 || tonic > 11)
        return;

    outTonic = tonic;
    outMinor = minor;
    outConfidence = confidence;
    outTuning = tuningCents;
    outProgress = 1.0f;
    outValid = true;
}

void KeyDetector::process (const float* const* channels, int numChannels, int numSamples)
{
    if (numChannels <= 0 || fft == nullptr)
        return;

    const float gain = 1.0f / (float) numChannels;

    for (int i = 0; i < numSamples; ++i)
    {
        float s = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            s += channels[ch][i];

        ring[(size_t) writePos] = s * gain;
        writePos = (writePos + 1) & (fftSize - 1);

        if (samplesFilled < fftSize)
            ++samplesFilled;

        if (++samplesSinceHop >= hopSize)
        {
            samplesSinceHop = 0;
            if (samplesFilled >= fftSize)
                analyseFrame();
        }
    }
}

void KeyDetector::analyseFrame()
{
    // 1) Copia lineal de la ventana + nivel RMS
    double energy = 0.0;
    for (int i = 0; i < fftSize; ++i)
    {
        const float x = ring[(size_t) ((writePos + i) & (fftSize - 1))];
        energy += (double) x * x;
        fftData[(size_t) i] = x * window[(size_t) i];
    }
    std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);

    const double rmsDb = 10.0 * std::log10 (energy / fftSize + 1e-20);
    if (rmsDb < thresholdDb)
        return; // silencio: no aporta información

    fft->performFrequencyOnlyForwardTransform (fftData.data(), true);

    const double binHz = sampleRate / fftSize;
    const int kMin = juce::jmax (2, (int) std::floor (minFreq / binHz));
    const int kMax = juce::jmin (fftSize / 2 - 2, (int) std::ceil (maxFreq / binHz));

    float maxMag = 0.0f;
    for (int k = kMin; k <= kMax; ++k)
        maxMag = juce::jmax (maxMag, fftData[(size_t) k]);

    if (maxMag <= 0.0f)
        return;

    const float floorMag = maxMag * 0.01f; // picos a menos de -40 dB del máximo se ignoran

    // Referencia de afinación actual (para asignar clases de altura)
    const double tuningSemis = (std::abs (tuneCos) + std::abs (tuneSin)) > 1e-12 ? std::atan2 (tuneSin, tuneCos) / twoPi : 0.0;

    std::array<double, 12> frameChroma {};
    double frameTuneCos = 0.0, frameTuneSin = 0.0;

    for (int k = kMin; k <= kMax; ++k)
    {
        const float m = fftData[(size_t) k];
        if (m < floorMag || m <= fftData[(size_t) k - 1] || m < fftData[(size_t) k + 1])
            continue;

        // Interpolación parabólica sobre magnitud logarítmica
        const double a = std::log (fftData[(size_t) k - 1] + 1e-12);
        const double b = std::log (m + 1e-12);
        const double c = std::log (fftData[(size_t) k + 1] + 1e-12);
        const double denom = a - 2.0 * b + c;
        const double delta = std::abs (denom) > 1e-12 ? juce::jlimit (-0.5, 0.5, 0.5 * (a - c) / denom) : 0.0;
        const double freq = (k + delta) * binHz;

        if (freq < minFreq || freq > maxFreq)
            continue;

        const double midi = 69.0 + 12.0 * std::log2 (freq / 440.0);
        const double weight = std::sqrt ((double) m / maxMag); // compresión: reduce dominio de los graves

        // Afinación: fase circular de la desviación respecto al temperamento igual (A=440)
        const double dev = midi - std::round (midi);
        // (peso lineal: dominan los parciales fuertes, normalmente fundamentales, cuyos armónicos
        //  superiores no siguen el temperamento igual)
        const double tuneWeight = (double) m / maxMag;
        frameTuneCos += tuneWeight * std::cos (twoPi * dev);
        frameTuneSin += tuneWeight * std::sin (twoPi * dev);

        // Clase de altura corregida por la afinación detectada
        const double corrected = midi - tuningSemis;
        const double nearest = std::round (corrected);
        const double d = corrected - nearest;
        const int pc = (((int) nearest % 12) + 12) % 12;
        const double w = weight * 0.5 * (1.0 + std::cos (twoPi * d)); // 1 en el centro, 0 a ±50 cents
        frameChroma[(size_t) pc] += w;
    }

    double sum = 0.0;
    for (auto v : frameChroma) sum += v;
    if (sum <= 0.0)
        return;

    // 2) Acumulación con memoria exponencial
    const double hopSec = hopSize / sampleRate;
    const double decay = memorySeconds >= 120.0f ? 1.0 : std::exp (-hopSec / juce::jmax (1.0f, memorySeconds));

    for (size_t i = 0; i < 12; ++i)
        accChroma[i] = accChroma[i] * decay + frameChroma[i] / sum;

    accWeight = accWeight * decay + 1.0;
    tuneCos = tuneCos * decay + frameTuneCos / sum;
    tuneSin = tuneSin * decay + frameTuneSin / sum;

    // 3) Correlación con las 24 tonalidades
    const auto scores = correlate (accChroma);

    int best = 0;
    for (int i = 1; i < numKeys; ++i)
        if (scores[(size_t) i] > scores[(size_t) best]) best = i;

    // Histéresis: evita saltos entre tonalidades casi empatadas
    if (currentKey >= 0 && best != currentKey && scores[(size_t) best] - scores[(size_t) currentKey] < 0.015f)
        best = currentKey;
    currentKey = best;

    float second = -1.0f;
    for (int i = 0; i < numKeys; ++i)
        if (i != best) second = juce::jmax (second, scores[(size_t) i]);

    const float margin = scores[(size_t) best] - second;
    const float fit = juce::jlimit (0.0f, 1.0f, scores[(size_t) best]);
    const float confidence = juce::jlimit (0.0f, 1.0f, std::sqrt (fit) * juce::jlimit (0.0f, 1.0f, margin / 0.12f + 0.25f));

    // ~2 s de material para dar el primer resultado
    const double framesNeeded = 2.0 / hopSec;
    const float progress = (float) juce::jlimit (0.0, 1.0, accWeight / framesNeeded);

    double cmax = 0.0;
    for (auto v : accChroma) cmax = juce::jmax (cmax, v);
    for (size_t i = 0; i < 12; ++i)
        outChroma[i].store (cmax > 0 ? (float) (accChroma[i] / cmax) : 0.0f);

    outProgress = progress;
    outTuning = (float) (std::atan2 (tuneSin, tuneCos) / twoPi * 100.0);

    if (progress >= 1.0f)
    {
        outTonic = best % 12;
        outMinor = best >= 12;
        outConfidence = confidence;
        outValid = true;
    }
}

std::array<float, KeyDetector::numKeys> KeyDetector::correlate (const std::array<double, 12>& chroma)
{
    std::array<float, numKeys> scores {};
    double rotated[12];

    for (int tonic = 0; tonic < 12; ++tonic)
    {
        for (int i = 0; i < 12; ++i)
            rotated[i] = chroma[(size_t) ((tonic + i) % 12)];

        scores[(size_t) tonic]      = (float) pearson (rotated, majorProfile);
        scores[(size_t) tonic + 12] = (float) pearson (rotated, minorProfile);
    }
    return scores;
}

KeyDetector::Result KeyDetector::getResult() const noexcept
{
    Result r;
    r.valid = outValid.load();
    r.tonic = outTonic.load();
    r.minor = outMinor.load();
    r.confidence = outConfidence.load();
    r.tuningCents = outTuning.load();
    r.progress = outProgress.load();
    for (size_t i = 0; i < 12; ++i)
        r.chroma[i] = outChroma[i].load();
    return r;
}

juce::String KeyDetector::noteName (int pc, bool preferFlats)
{
    static const char* sharps[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char* flats[]  = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    pc = ((pc % 12) + 12) % 12;
    return preferFlats ? flats[pc] : sharps[pc];
}

bool KeyDetector::keyPrefersFlats (int tonic, bool minor)
{
    // Tonalidades escritas con bemoles: F, Bb, Eb, Ab, Db (mayores) / D, G, C, F, Bb, Eb (menores)
    static const bool majorFlats[12] = { false, true, false, true, false, true, false, false, true, false, true, false };
    static const bool minorFlats[12] = { true,  false, true, true, false, true, false, true, false, false, true, false };
    tonic = ((tonic % 12) + 12) % 12;
    return minor ? minorFlats[tonic] : majorFlats[tonic];
}

juce::String KeyDetector::keyName (int tonic, bool minor)
{
    return noteName (tonic, keyPrefersFlats (tonic, minor)) + (minor ? " Minor" : " Major");
}

std::array<int, 7> KeyDetector::scaleNotes (int tonic, bool minor)
{
    static const int majorSteps[7] = { 0, 2, 4, 5, 7, 9, 11 };
    static const int minorSteps[7] = { 0, 2, 3, 5, 7, 8, 10 };
    std::array<int, 7> notes {};
    for (int i = 0; i < 7; ++i)
        notes[(size_t) i] = (tonic + (minor ? minorSteps[i] : majorSteps[i])) % 12;
    return notes;
}

int KeyDetector::camelotNumber (int tonic, bool minor)
{
    // Mayores: C = 8B, G = 9B, D = 10B... (círculo de quintas). Menores: igual que su relativa mayor.
    const int major = minor ? (tonic + 3) % 12 : ((tonic % 12) + 12) % 12;
    return ((major * 7) % 12 + 7) % 12 + 1;
}

juce::String KeyDetector::camelot (int tonic, bool minor)
{
    return juce::String (camelotNumber (tonic, minor)) + (minor ? "A" : "B");
}

juce::String KeyDetector::camelotMatches (int tonic, bool minor)
{
    const int n = camelotNumber (tonic, minor);
    const juce::String letter = minor ? "A" : "B", other = minor ? "B" : "A";
    const int prev = n == 1 ? 12 : n - 1, next = n == 12 ? 1 : n + 1;
    return juce::String (prev) + letter + "  " + juce::String (next) + letter + "  " + juce::String (n) + other;
}
