#include "TempoDetector.h"
#include <cmath>

TempoDetector::TempoDetector()
{
    numCandidates = (int) std::lround ((maxBpm - minBpm) / bpmStep) + 1;
    scores.assign ((size_t) numCandidates, 0.0);
    prepare (44100.0);
}

void TempoDetector::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0 ? newSampleRate : 44100.0;

    // ~23 ms de ventana y ~172 fotogramas por segundo para cualquier frecuencia de muestreo
    fftOrder = sampleRate <= 50000.0 ? 10 : (sampleRate <= 100000.0 ? 11 : 12);
    fftSize = 1 << fftOrder;
    hopSize = fftSize / 4;
    frameRate = sampleRate / hopSize;

    fft = std::make_unique<juce::dsp::FFT> (fftOrder);
    ring.assign ((size_t) fftSize, 0.0f);
    fftData.assign ((size_t) fftSize * 2, 0.0f);
    prevLog.assign ((size_t) fftSize / 2 + 1, 0.0f);
    window.resize ((size_t) fftSize);
    juce::dsp::WindowingFunction<float>::fillWindowingTables (window.data(), (size_t) fftSize,
                                                               juce::dsp::WindowingFunction<float>::hann, false);

    halfWin = juce::jmax (2, (int) (0.06 * frameRate));
    rawWin.assign ((size_t) (2 * halfWin + 1), 0.0f);
    maxLag = (int) std::ceil (8.0 * frameRate);
    history.assign ((size_t) maxLag + 1, 0.0f);
    acf.assign ((size_t) maxLag + 1, 0.0);
    acfNorm.assign ((size_t) maxLag + 1, 0.0);

    reset();
}

void TempoDetector::reset()
{
    std::fill (ring.begin(), ring.end(), 0.0f);
    std::fill (prevLog.begin(), prevLog.end(), 0.0f);
    std::fill (rawWin.begin(), rawWin.end(), 0.0f);
    std::fill (history.begin(), history.end(), 0.0f);
    std::fill (acf.begin(), acf.end(), 0.0);
    writePos = samplesSinceHop = samplesFilled = 0;
    rawPos = rawCount = histPos = 0;
    runningMean = 0.0;
    framesSinceEstimate = activeFrames = 0;
    currentIndex = -1;

    outValid = false;
    outBpm = 0.0f;
    outConfidence = 0.0f;
    outProgress = 0.0f;
}

void TempoDetector::restoreResult (float bpm, float confidence)
{
    if (bpm < minBpm || bpm > maxBpm)
        return;
    outBpm = bpm;
    outConfidence = confidence;
    outProgress = 1.0f;
    outValid = true;
}

void TempoDetector::process (const float* const* channels, int numChannels, int numSamples)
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

void TempoDetector::analyseFrame()
{
    double energy = 0.0;
    for (int i = 0; i < fftSize; ++i)
    {
        const float x = ring[(size_t) ((writePos + i) & (fftSize - 1))];
        energy += (double) x * x;
        fftData[(size_t) i] = x * window[(size_t) i];
    }
    std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);

    const bool active = 10.0 * std::log10 (energy / fftSize + 1e-20) >= thresholdDb;

    fft->performFrequencyOnlyForwardTransform (fftData.data(), true);

    const double binHz = sampleRate / fftSize;
    const int kMin = juce::jmax (1, (int) (30.0 / binHz));
    const int kMax = juce::jmin (fftSize / 2, (int) (12000.0 / binHz));
    const float scale = 1000.0f / (float) fftSize;

    float flux = 0.0f;
    for (int k = kMin; k <= kMax; ++k)
    {
        const float lm = std::log1p (scale * fftData[(size_t) k]);
        const float d = lm - prevLog[(size_t) k];
        if (d > 0.0f) flux += d;
        prevLog[(size_t) k] = lm;
    }

    // Media móvil centrada (retraso de halfWin fotogramas) y rectificación
    const int winLen = (int) rawWin.size();
    rawWin[(size_t) rawPos] = active ? flux : 0.0f;
    rawPos = (rawPos + 1) % winLen;
    rawCount = juce::jmin (rawCount + 1, winLen);
    if (rawCount < winLen)
        return;

    double m = 0.0;
    for (auto v : rawWin) m += v;
    m /= winLen;
    const float centre = rawWin[(size_t) ((rawPos + halfWin) % winLen)];
    const double v = juce::jmax (0.0, (double) centre - m);

    // Media de largo plazo (~2 s) para centrar la señal en cero
    const double a = std::exp (-1.0 / (2.0 * frameRate));
    runningMean = runningMean * a + v * (1.0 - a);
    const float x = (float) (v - runningMean);

    history[(size_t) histPos] = x;

    if (active)
    {
        ++activeFrames;

        // Autocorrelación incremental con memoria exponencial
        const double decay = memorySeconds >= 120.0f ? 1.0 : std::exp (-1.0 / (frameRate * juce::jmax (1.0f, memorySeconds)));
        const int histLen = maxLag + 1;
        int idx = histPos;
        for (int lag = 0; lag <= maxLag; ++lag)
        {
            acf[(size_t) lag] = acf[(size_t) lag] * decay + (double) x * history[(size_t) idx];
            if (--idx < 0) idx = histLen - 1;
        }
    }

    histPos = (histPos + 1) % (maxLag + 1);

    // Estimación dos veces por segundo
    if (++framesSinceEstimate >= (int) (frameRate * 0.5))
    {
        framesSinceEstimate = 0;
        estimateTempo();
    }
}

void TempoDetector::estimateTempo()
{
    // Necesita al menos 6 s de audio con señal
    const int minFrames = (int) (6.0 * frameRate);
    if (! outValid)
        outProgress = juce::jlimit (0.0f, 0.99f, (float) activeFrames / (float) minFrames);
    if (activeFrames < minFrames || acf[0] <= 1e-12)
        return;

    for (int lag = 0; lag <= maxLag; ++lag)
        acfNorm[(size_t) lag] = acf[(size_t) lag] / acf[0];

    auto acfAt = [this] (double lag) -> double
    {
        const int i = (int) lag;
        if (i < 1 || i + 1 > maxLag) return 0.0;
        const double f = lag - i;
        return acfNorm[(size_t) i] * (1.0 - f) + acfNorm[(size_t) i + 1] * f;
    };

    // Peine de periodos: media de la autocorrelación en T, 2T, ... 8T
    for (int c = 0; c < numCandidates; ++c)
    {
        const double bpm = minBpm + c * bpmStep;
        const double period = 60.0 * frameRate / bpm;
        double s = 0.0;
        int count = 0;
        for (int k = 1; k <= 8 && period * k < maxLag - 1; ++k, ++count)
            s += acfAt (period * k);
        // + subdivisión a medio pulso (corcheas): distingue el pulso real de 2/3 o del doble
        scores[(size_t) c] = (count > 0 ? s / count : 0.0) + 0.4 * acfAt (period * 0.5);
    }

    // Prior log-gaussiano centrado en 120 BPM (resuelve doble/mitad cuando hay empate)
    auto weighted = [this] (int c)
    {
        const double bpm = minBpm + c * bpmStep;
        const double o = std::log2 (bpm / 120.0) / 1.2;
        return scores[(size_t) c] * std::exp (-0.5 * o * o);
    };

    int best = 0;
    double bestVal = -1e9, total = 0.0;
    for (int c = 0; c < numCandidates; ++c)
    {
        const double w = weighted (c);
        total += juce::jmax (0.0, w);
        if (w > bestVal) { bestVal = w; best = c; }
    }
    const double meanVal = total / numCandidates;

    // Histéresis: conserva el tempo anterior si sigue casi empatado
    if (currentIndex >= 0 && std::abs (best - currentIndex) > 20)
    {
        int local = currentIndex;
        for (int c = juce::jmax (0, currentIndex - 20); c <= juce::jmin (numCandidates - 1, currentIndex + 20); ++c)
            if (weighted (c) > weighted (local)) local = c;
        if (weighted (local) > bestVal * 0.95)
        {
            best = local;
            bestVal = weighted (best);
        }
    }
    currentIndex = best;

    if (bestVal <= 0.0)
        return;

    double offset = 0.0;
    if (best > 0 && best < numCandidates - 1)
    {
        const double a = weighted (best - 1), b = bestVal, c = weighted (best + 1);
        const double den = a - 2.0 * b + c;
        if (std::abs (den) > 1e-12)
            offset = juce::jlimit (-0.5, 0.5, 0.5 * (a - c) / den);
    }

    outBpm = (float) (minBpm + (best + offset) * bpmStep);
    // Confianza: altura del pico respecto a la media de todos los candidatos
    outConfidence = (float) juce::jlimit (0.0, 1.0, (bestVal / (meanVal + 1e-9) - 1.0) / 3.0);
    outProgress = 1.0f;
    outValid = true;
}

TempoDetector::Result TempoDetector::getResult() const noexcept
{
    Result r;
    r.valid = outValid.load();
    r.bpm = outBpm.load();
    r.confidence = outConfidence.load();
    r.progress = outProgress.load();
    return r;
}
