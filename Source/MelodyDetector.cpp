#include "MelodyDetector.h"

namespace
{
    constexpr double twoPi = juce::MathConstants<double>::twoPi;
    constexpr double maxSecondsAnalysed = 360.0;   // como los acordes: primeros 6 minutos
    constexpr float minMelodyMidi = 50.0f;   // D3: más grave es bajo, no melodía

}

void MelodyDetector::prepare (double sr)
{
    sampleRate = sr;
    const bool hi = sr > 60000.0;
    winSize   = hi ? 8192 : 4096;      // ~85 ms: separa notas a un semitono por encima de ~150 Hz
    fftOrder  = hi ? 14 : 13;          // relleno de ceros x2: picos más precisos
    hopSize   = winSize / 8;           // ~11 ms
    onsetSize = winSize / 4;           // ventana corta (~21 ms) para los ataques
    fft = std::make_unique<juce::dsp::FFT> (fftOrder);
    const int onsetOrder = hi ? 11 : 10;
    onsetFft = std::make_unique<juce::dsp::FFT> (onsetOrder);

    ring.assign ((size_t) winSize, 0.0f);
    window.resize ((size_t) winSize);
    for (int i = 0; i < winSize; ++i) window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (twoPi * i / (winSize - 1)));
    onsetWindow.resize ((size_t) onsetSize);
    for (int i = 0; i < onsetSize; ++i) onsetWindow[(size_t) i] = (float) (0.5 - 0.5 * std::cos (twoPi * i / (onsetSize - 1)));
    fftData.assign ((size_t) (2 << fftOrder), 0.0f);
    onsetData.assign ((size_t) onsetSize * 2, 0.0f);
    prevOnsetMag.assign ((size_t) onsetSize / 2, 0.0f);
    // Tablas: blanqueo por bandas críticas y armónicos de cada tono candidato (20 cents, 40 Hz - 2,8 kHz)
    {
        const int n = 1 << fftOrder;
        const double binHz = sr / n;
        const int nb = juce::jmin (n / 2 - 2, (int) (4200.0 / binHz));
        std::vector<double> centers;
        for (int b = 0; b < 30; ++b) centers.push_back (229.0 * (std::pow (10.0, (b + 1) / 21.4) - 1.0));
        bands.assign (centers.size(), {});
        for (size_t b = 0; b < centers.size(); ++b)
        {
            const double lo = b > 0 ? centers[b - 1] : 0.0, hi = b + 1 < centers.size() ? centers[b + 1] : centers[b] * 1.3;
            for (int k = 1; k < nb; ++k)
            {
                const double f = k * binHz;
                if (f <= lo || f >= hi) continue;
                const float w = (float) (f < centers[b] ? (f - lo) / (centers[b] - lo) : (hi - f) / (hi - centers[b]));
                bands[b].push_back ({ k, w });
            }
        }
        whiteGain.assign ((size_t) nb, { 0, 0.0f });
        for (int k = 0; k < nb; ++k)
        {
            const double f = k * binHz;
            int b = 0;
            while (b + 1 < (int) centers.size() && centers[(size_t) b + 1] < f) ++b;
            float frac = 0.0f;
            if (f > centers[(size_t) b] && b + 1 < (int) centers.size())
                frac = (float) ((f - centers[(size_t) b]) / (centers[(size_t) b + 1] - centers[(size_t) b]));
            whiteGain[(size_t) k] = { b, juce::jlimit (0.0f, 1.0f, frac) };
        }
        levelLo.resize (numLevelPitches); levelHi.resize (numLevelPitches);
        for (int q = 0; q < numLevelPitches; ++q)
        {
            const double f = 440.0 * std::pow (2.0, (firstLevelPitch + q - 69) / 12.0);
            levelLo[(size_t) q] = juce::jlimit (1, nb - 1, (int) std::floor (f * std::pow (2.0, -0.35 / 12.0) / binHz));
            levelHi[(size_t) q] = juce::jlimit (1, nb - 1, (int) std::ceil (f * std::pow (2.0, 0.35 / 12.0) / binHz));
        }
        Y.assign ((size_t) nb, 0.0f);
        salAll.assign (2000, 0.0f); YR.assign ((size_t) nb, 0.0f); Ymax.assign ((size_t) nb, 0.0f);
        candHz.clear(); candStart.assign (1, 0); harmBin.clear(); harmGain.clear();
        for (double f0 = 40.0; f0 < 2800.0; f0 *= std::pow (2.0, 20.0 / 1200.0))
        {
            candHz.push_back (f0);
            for (int m = 1; m <= 20 && m * f0 < 4000.0; ++m)
            {
                harmBin.push_back ((int) std::lround (m * f0 / binHz));
                harmGain.push_back ((float) ((f0 + 27.0) / (m * f0 + 320.0)));
            }
            candStart.push_back ((int) harmBin.size());
        }
    }
    writePos = samplesSinceHop = 0;
    totalSamples = 0;
    frames.clear(); flux.clear(); levels.clear();
}

void MelodyDetector::process (const float* const* channels, int numChannels, int numSamples)
{
    if (numChannels <= 0 || fft == nullptr)
        return;
    for (int i = 0; i < numSamples; ++i)
    {
        if (totalSamples >= (juce::int64) (maxSecondsAnalysed * sampleRate))
            return;
        float x = 0.0f;
        for (int c = 0; c < numChannels; ++c) x += channels[c][i];
        ring[(size_t) writePos] = x / (float) numChannels;
        writePos = (writePos + 1) % winSize;
        ++totalSamples;
        if (++samplesSinceHop >= hopSize)
        {
            samplesSinceHop = 0;
            analyseFrame();
        }
    }
}

void MelodyDetector::analyseFrame()
{
    const int n = 1 << fftOrder;
    // Ventana larga (tono) y corta (ataques) centradas en el mismo instante
    double energy = 0.0;
    for (int i = 0; i < winSize; ++i)
    {
        const float x = ring[(size_t) ((writePos + i) % winSize)];
        energy += (double) x * x;
        fftData[(size_t) i] = x * window[(size_t) i];
    }
    std::fill (fftData.begin() + winSize, fftData.end(), 0.0f);
    const int o0 = (winSize - onsetSize) / 2;
    for (int i = 0; i < onsetSize; ++i)
        onsetData[(size_t) i] = ring[(size_t) ((writePos + o0 + i) % winSize)] * onsetWindow[(size_t) i];
    std::fill (onsetData.begin() + onsetSize, onsetData.end(), 0.0f);

    // Ataques: flujo espectral positivo (log) entre 150 Hz y 6 kHz
    onsetFft->performFrequencyOnlyForwardTransform (onsetData.data(), true);
    {
        const double binHz = sampleRate / onsetSize;
        double f = 0.0;
        for (int k = (int) (150.0 / binHz); k < juce::jmin (onsetSize / 2, (int) (6000.0 / binHz)); ++k)
        {
            const float m = std::log1p (100.0f * onsetData[(size_t) k]);
            f += juce::jmax (0.0f, m - prevOnsetMag[(size_t) k]);
            prevOnsetMag[(size_t) k] = m;
        }
        flux.push_back ((float) f);
    }

    std::vector<Cand> cands;
    std::array<uint8_t, numLevelPitches> lv {};
    const float frameDb = (float) (10.0 * std::log10 (energy / winSize + 1e-20));
    if (frameDb > -70.0f)
    {
        fft->performFrequencyOnlyForwardTransform (fftData.data(), true);
        const int nb = (int) whiteGain.size();
        const double binHz = sampleRate / n;
        // Blanqueo espectral (bandas críticas): los armónicos agudos cuentan casi como los graves
        std::vector<float> bandGain (bands.size());
        for (size_t b = 0; b < bands.size(); ++b)
        {
            double acc = 0, wsum = 0;
            for (auto& [k, w] : bands[b]) { acc += w * (double) fftData[(size_t) k] * fftData[(size_t) k]; wsum += w; }
            bandGain[b] = (float) std::pow (std::sqrt (acc / juce::jmax (1e-9, wsum)) + 1e-9, -0.67);
        }
        for (int k = 0; k < nb; ++k)
        {
            const auto& [b, frac] = whiteGain[(size_t) k];
            const float g = b + 1 < (int) bandGain.size() ? bandGain[(size_t) b] * (1.0f - frac) + bandGain[(size_t) b + 1] * frac
                                                          : bandGain.back();
            Y[(size_t) k] = fftData[(size_t) k] * g;
        }
        std::copy (Y.begin(), Y.end(), YR.begin());

        // Nivel de cada nota (fundamental) para saber si una nota empieza o solo sigue sonando
        for (int q = 0; q < numLevelPitches; ++q)
        {
            float m = 0;
            for (int k = levelLo[(size_t) q]; k <= levelHi[(size_t) q]; ++k) m = juce::jmax (m, fftData[(size_t) k]);
            const float db = 20.0f * std::log10 (m * 4.0f / (float) winSize + 1e-9f);
            lv[(size_t) q] = (uint8_t) juce::jlimit (0, 255, (int) std::lround ((db + 120.0f) * 2.0f));
        }

        // Estimación iterativa de varias notas: la más saliente, se resta del espectro, y otra vez
        std::vector<float> sals;
        double sumSal = 0, prevScore = 0;
        for (int iter = 0; iter < 6; ++iter)
        {
            for (int k = 0; k < nb; ++k)
            {
                float m = 0;
                for (int d = juce::jmax (0, k - 2); d <= juce::jmin (nb - 1, k + 2); ++d) m = juce::jmax (m, YR[(size_t) d]);
                Ymax[(size_t) k] = m;
            }
            int best = -1; float bestSal = 0;
            for (size_t c = 0; c < candHz.size(); ++c)
            {
                float s = 0;
                for (int h = candStart[c]; h < candStart[c + 1]; ++h) s += harmGain[(size_t) h] * Ymax[(size_t) harmBin[(size_t) h]];
                salAll[c] = s;
                if (s > bestSal) { bestSal = s; best = (int) c; }
            }
            if (best < 0) break;
            sumSal += bestSal;
            const double score = sumSal / std::pow ((double) iter + 1, 0.7);
            if (iter > 0 && (score < prevScore || bestSal < 0.12f * sals.front())) break;
            prevScore = score;
            sals.push_back (bestSal);

            // Parciales de la nota: posición real, amplitud suavizada (no se lleva parciales de otras notas)
            const int h0 = candStart[(size_t) best], h1 = candStart[(size_t) best + 1];
            std::vector<int> kk; std::vector<float> amp;
            for (int h = h0; h < h1; ++h)
            {
                int k = harmBin[(size_t) h];
                for (int d = juce::jmax (0, harmBin[(size_t) h] - 2); d <= juce::jmin (nb - 1, harmBin[(size_t) h] + 2); ++d)
                    if (YR[(size_t) d] > YR[(size_t) k]) k = d;
                kk.push_back (k); amp.push_back (YR[(size_t) k]);
            }
            double fw = 0, fsum = 0;
            for (size_t m = 0; m < kk.size(); ++m)
            {
                const int k = kk[m];
                float lim = amp[m];
                const float nbAvg = (m > 0 ? amp[m - 1] : amp[m]) * 0.5f + (m + 1 < amp.size() ? amp[m + 1] : amp[m]) * 0.5f;
                lim = juce::jmin (lim, juce::jmax (nbAvg, amp[m] * 0.5f));
                if (Y[(size_t) k] > 0)
                    for (int d = juce::jmax (1, k - 4); d <= juce::jmin (nb - 2, k + 4); ++d)
                        YR[(size_t) d] = juce::jmax (0.0f, YR[(size_t) d] - 0.9f * lim * Y[(size_t) d] / Y[(size_t) k]);
                if (m < 6 && k > 0 && k + 1 < nb && amp[m] > 0)   // tono fino con interpolación
                {
                    const double a = std::log (fftData[(size_t) k - 1] + 1e-12), b = std::log (fftData[(size_t) k] + 1e-12), c = std::log (fftData[(size_t) k + 1] + 1e-12);
                    const double den = a - 2.0 * b + c;
                    const double dd = std::abs (den) > 1e-12 ? juce::jlimit (-0.5, 0.5, 0.5 * (a - c) / den) : 0.0;
                    fw += amp[m] * (k + dd) * binHz / (double) (m + 1);
                    fsum += amp[m];
                }
            }
            const double f0 = fsum > 0 ? fw / fsum : candHz[(size_t) best];
            float peak = 0;
            for (size_t m = 0; m < kk.size() && m < 3; ++m) peak = juce::jmax (peak, fftData[(size_t) kk[m]]);
            cands.push_back ({ (float) (69.0 + 12.0 * std::log2 (f0 / 440.0)), bestSal,
                               20.0f * std::log10 (peak * 4.0f / (float) winSize + 1e-9f), false });
        }
        std::sort (cands.begin(), cands.end(), [] (const Cand& a, const Cand& b) { return a.midi > b.midi; });
    }
    frames.push_back (std::move (cands));
    levels.push_back (lv);
}

std::vector<MelodyDetector::Note> MelodyDetector::finish (float bpm, float tuningCents)
{
    std::vector<Note> out;
    const int nFrames = (int) frames.size();
    if (nFrames < 8)
        return out;
    if (! (bpm > 30.0f && bpm < 300.0f)) bpm = 120.0f;
    const double hopSec = hopSize / sampleRate;
    // Centro de la ventana del fotograma i
    auto frameTime = [&] (int i) { return ((i + 1) * (double) hopSize - winSize * 0.5) / sampleRate; };

    // Nivel de referencia: notas a más de 40 dB por debajo de lo más fuerte no cuentan
    std::vector<float> dbs;
    for (auto& f : frames) for (auto& c : f) dbs.push_back (c.db);
    if (dbs.empty())
        return out;
    std::sort (dbs.begin(), dbs.end());
    const float refDb = dbs[(size_t) ((dbs.size() - 1) * 98 / 100)];
    const float floorDb = refDb - 38.0f;

    // 1) Por fotograma: la nota más aguda con fuerza suficiente (las que siguen sonando tienen preferencia)
    std::vector<int> pitch ((size_t) nFrames, -1);
    std::vector<float> pitchDb ((size_t) nFrames, -200.0f);
    const float tune = tuningCents / 100.0f;
    int prev = -1;
    // Último ataque de cada nota (fotograma en que su nivel subió >= 6 dB)
    std::array<int, numLevelPitches> lastRise;
    lastRise.fill (-1000);
    const int riseWin = juce::jmax (2, (int) (0.05 / hopSec));
    auto levelIndex = [&] (float midi) { return juce::jlimit (0, numLevelPitches - 1, (int) std::lround (midi - tune) - firstLevelPitch); };
    for (int i = 0; i < nFrames; ++i)
    {
        for (int q = 0; q < numLevelPitches; ++q)
        {
            int mn = 255;
            for (int j = juce::jmax (0, i - riseWin); j < i; ++j) mn = juce::jmin (mn, (int) levels[(size_t) j][(size_t) q]);
            if (i > 0 && levels[(size_t) i][(size_t) q] - mn >= 12 && levels[(size_t) i][(size_t) q] >= levels[(size_t) i - 1][(size_t) q])
                if (i - lastRise[(size_t) q] > riseWin) lastRise[(size_t) q] = i;
        }
        const auto& cs = frames[(size_t) i];
        float maxSal = 0.0f;
        for (auto& c : cs) if (c.db > floorDb && c.midi >= minMelodyMidi) maxSal = juce::jmax (maxSal, c.sal);
        int chosen = -1; float chosenDb = -200.0f;
        // ¿c es la octava de una nota más grave mucho más fuerte? (armónico, no nota)
        auto harmonicOfLower = [&] (const Cand& c)
        {
            for (auto& l : cs)
                for (float iv : { 12.0f, 24.0f })
                    if (std::abs (c.midi - iv - l.midi) < 0.35f)
                        if (iv < 13.0f && l.sal >= 1.5f * c.sal) return true;
            return false;
        };
        for (auto& c : cs)   // de aguda a grave
            if (c.midi >= minMelodyMidi && c.db > floorDb && c.sal >= 0.2f * maxSal && ! harmonicOfLower (c))
            {
                chosen = (int) std::lround (c.midi - tune); chosenDb = c.db;
                break;
            }
        if (prev >= 0 && (chosen < prev))
            for (auto& c : cs)   // la nota anterior sigue sonando: se mantiene (relajado)
                if ((int) std::lround (c.midi - tune) == prev && c.db > floorDb - 6.0f && c.sal >= 0.1f * maxSal)
                { chosen = prev; chosenDb = c.db; break; }
        pitch[(size_t) i] = chosen;
        pitchDb[(size_t) i] = chosenDb;
        prev = chosen;
    }

    // 2) Filtro de mediana (quita saltos de 1-3 fotogramas)
    {
        const int r = 2;
        std::vector<int> filtered (pitch);
        for (int i = 0; i < nFrames; ++i)
        {
            std::vector<int> w;
            for (int j = juce::jmax (0, i - r); j <= juce::jmin (nFrames - 1, i + r); ++j) w.push_back (pitch[(size_t) j]);
            std::nth_element (w.begin(), w.begin() + (long) w.size() / 2, w.end());
            filtered[(size_t) i] = w[w.size() / 2];
        }
        pitch.swap (filtered);
    }

    // 3) Picos de ataque (flujo espectral por encima de su media local)
    std::vector<bool> onset ((size_t) nFrames, false);
    {
        const int w = juce::jmax (4, (int) (0.15 / hopSec));
        for (int i = 1; i + 1 < nFrames; ++i)
        {
            if (flux[(size_t) i] < flux[(size_t) i - 1] || flux[(size_t) i] < flux[(size_t) i + 1]) continue;
            double mean = 0; int cnt = 0;
            for (int j = juce::jmax (0, i - w); j <= juce::jmin (nFrames - 1, i + w); ++j) { mean += flux[(size_t) j]; ++cnt; }
            mean /= cnt;
            onset[(size_t) i] = flux[(size_t) i] > 1.6 * mean + 1.0;
        }
    }
    const int minFrames = juce::jmax (2, (int) std::ceil (0.06 / hopSec));
    const int searchBack = (int) (0.08 / hopSec), searchFwd = (int) (0.03 / hopSec);

    // 4) Notas: tramos de la misma nota; dentro de un tramo, un ataque con subida de nivel = nota repetida
    const double beatSec = 60.0 / bpm;
    auto addNote = [&] (int a, int b, int p, bool repeated)   // fotogramas [a, b); repeated: ataque ya comprobado
    {
        if (b - a < minFrames || p < 0) return;
        // el inicio se ajusta al ataque más cercano antes del tramo
        int start = a; float best = 0.0f;
        for (int j = juce::jmax (0, a - searchBack); j <= juce::jmin (nFrames - 1, a + searchFwd); ++j)
            if (onset[(size_t) j] && flux[(size_t) j] > best) { best = flux[(size_t) j]; start = j; }
        // Una nota de la melodía empieza: su nivel sube. Si solo sigue sonando (nota del acorde que queda
        // arriba cuando la melodía calla) no es una nota nueva.
        if (! repeated && p >= firstLevelPitch && p < firstLevelPitch + numLevelPitches)
        {
            const size_t q = (size_t) (p - firstLevelPitch);
            // nivel "tonal": la nota respecto a los semitonos vecinos (un golpe de batería sube todo por igual)
            auto lev = [&] (int j) { return levels[(size_t) j][q] * 0.5f; };
            auto tonal = [&] (int j)
            {
                const float lo = q > 0 ? levels[(size_t) j][q - 1] * 0.5f : 0.0f, hi = q + 1 < (size_t) numLevelPitches ? levels[(size_t) j][q + 1] * 0.5f : 0.0f;
                return lev (j) - 0.5f * (lo + hi);
            };
            float before = 1e9f, after = 0.0f, tBefore = -1e9f, tAfter = 0.0f;
            int jb = -1, ja = start;
            for (int j = juce::jmax (0, start - (int) (0.11 / hopSec)); j <= start - (int) std::ceil (0.045 / hopSec); ++j)
                if (lev (j) < before) { before = lev (j); jb = j; }
            for (int j = start; j <= juce::jmin (nFrames - 1, start + (int) (0.06 / hopSec)); ++j)
                if (lev (j) > after) { after = lev (j); ja = j; }
            if (jb >= 0) { tBefore = tonal (jb); tAfter = tonal (ja); }
            if (jb >= 0 && (after < before + 3.0f || (tAfter < tBefore - 3.0f && tAfter < 6.0f)))
                return;
        }
        float peakDb = -200.0f;
        for (int j = a; j < b; ++j) peakDb = juce::jmax (peakDb, pitchDb[(size_t) j]);
        Note nt;
        const double t0 = juce::jmax (0.0, frameTime (start)), t1 = frameTime (b - 1) + hopSec;
        nt.startBeat = t0 / beatSec;
        nt.lengthBeats = juce::jmax (0.05, (t1 - t0) / beatSec);
        nt.pitch = juce::jlimit (0, 127, p);
        nt.velocity = juce::jlimit (40, 120, (int) std::lround (110.0f + 2.0f * (peakDb - refDb)));
        if (! out.empty() && out.back().pitch == nt.pitch
            && nt.startBeat - (out.back().startBeat + out.back().lengthBeats) < 0.03 / beatSec && best <= 0.0f)
            out.back().lengthBeats = nt.startBeat + nt.lengthBeats - out.back().startBeat;   // hueco mínimo: misma nota
        else
            out.push_back (nt);
    };
    int i = 0;
    while (i < nFrames)
    {
        if (pitch[(size_t) i] < 0) { ++i; continue; }
        const int p = pitch[(size_t) i];
        int e = i;
        while (e + 1 < nFrames && pitch[(size_t) e + 1] == p) ++e;
        // notas repetidas dentro del tramo
        int a = i;
        for (int j = i + minFrames; j <= e - minFrames + 1; ++j)
        {
            if (! onset[(size_t) j]) continue;
            float before = 1e9f, after = -200.0f;
            // la ventana larga (~85 ms) ya oye la nota nueva ~40 ms antes del ataque: se compara con antes de eso
            for (int q = juce::jmax (a, j - (int) (0.1 / hopSec)); q <= j - (int) (0.045 / hopSec); ++q) before = juce::jmin (before, pitchDb[(size_t) q]);
            for (int q = j; q <= juce::jmin (e, j + (int) (0.06 / hopSec)); ++q) after = juce::jmax (after, pitchDb[(size_t) q]);
            if (after > before + 2.0f) { addNote (a, j, p, a != i); a = j; }
        }
        addNote (a, e + 1, p, a != i);
        i = e + 1;
    }

    // La voz de arriba cae un momento a una nota del acorde entre dos ataques de la misma nota: es la misma nota
    for (size_t k = 1; k + 1 < out.size(); ++k)
    {
        auto& a = out[k - 1]; const auto& m = out[k]; const auto& b = out[k + 1];
        if (a.pitch == b.pitch && m.pitch < a.pitch && m.lengthBeats * beatSec < 0.15
            && b.startBeat - (a.startBeat + a.lengthBeats) < 0.2 / beatSec && b.startBeat - a.startBeat < 0.5 / beatSec)
        {
            a.lengthBeats = b.startBeat + b.lengthBeats - a.startBeat;
            out.erase (out.begin() + (long) k, out.begin() + (long) k + 2);
            --k;
        }
    }
    return out;
}

juce::MidiFile MelodyDetector::toMidiFile (const std::vector<Note>& notes, float bpm)
{
    constexpr int ppq = 960;
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::textMetaEvent (3, "Eazy Keys Melody"), 0);
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::lround (60000000.0 / juce::jmax (1.0f, bpm))), 0);
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);

    auto q = [] (double beats) { return std::round (beats * 4.0) / 4.0; };   // a semicorcheas
    double lastStart = -1.0;
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const auto& nt = notes[i];
        const double start = q (nt.startBeat);
        if (start <= lastStart) continue;           // dos notas en la misma semicorchea: queda la primera
        double end = juce::jmax (start + 0.25, q (nt.startBeat + nt.lengthBeats));
        if (i + 1 < notes.size()) { const double ns = q (notes[i + 1].startBeat); if (ns > start) end = juce::jmin (end, ns); }
        seq.addEvent (juce::MidiMessage::noteOn (1, nt.pitch, (juce::uint8) nt.velocity), start * ppq);
        seq.addEvent (juce::MidiMessage::noteOff (1, nt.pitch), end * ppq - 1);
        lastStart = start;
    }
    seq.updateMatchedPairs();
    juce::MidiFile file;
    file.setTicksPerQuarterNote (ppq);
    file.addTrack (seq);
    return file;
}

juce::String MelodyDetector::serialise (const std::vector<Note>& notes)
{
    juce::StringArray parts;
    for (auto& n : notes)
        parts.add (juce::String (n.pitch) + "," + juce::String (n.velocity) + "," + juce::String (n.startBeat, 3) + "," + juce::String (n.lengthBeats, 3));
    return parts.joinIntoString (";");
}

std::vector<MelodyDetector::Note> MelodyDetector::deserialise (const juce::String& text)
{
    std::vector<Note> out;
    for (auto& part : juce::StringArray::fromTokens (text, ";", ""))
    {
        auto f = juce::StringArray::fromTokens (part, ",", "");
        if (f.size() < 4) continue;
        Note n;
        n.pitch = juce::jlimit (0, 127, f[0].getIntValue());
        n.velocity = juce::jlimit (1, 127, f[1].getIntValue());
        n.startBeat = f[2].getDoubleValue();
        n.lengthBeats = f[3].getDoubleValue();
        if (n.lengthBeats > 0) out.push_back (n);
    }
    return out;
}
