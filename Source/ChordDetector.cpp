#include "ChordDetector.h"
#include "KeyDetector.h"

namespace
{
    constexpr double twoPi = juce::MathConstants<double>::twoPi;
    constexpr double maxSecondsAnalysed = 360.0;   // los acordes se sacan de los primeros 6 minutos

    // Tipos de acorde: intervalos y pequeña penalización a priori (los acordes "raros" necesitan más evidencia)
    struct QualityInfo { const char* suffix; std::vector<int> iv; float prior; };
    const QualityInfo& info (int q)
    {
        static const QualityInfo table[ChordDetector::numQualities] = {
            { "",     { 0, 4, 7 },      0.000f },
            { "m",    { 0, 3, 7 },      0.000f },
            { "dim",  { 0, 3, 6 },     -0.045f },
            { "aug",  { 0, 4, 8 },     -0.060f },
            { "sus2", { 0, 2, 7 },     -0.040f },
            { "sus4", { 0, 5, 7 },     -0.040f },
            { "7",    { 0, 4, 7, 10 }, -0.020f },
            { "maj7", { 0, 4, 7, 11 }, -0.020f },
            { "m7",   { 0, 3, 7, 10 }, -0.020f },
        };
        return table[juce::jlimit (0, ChordDetector::numQualities - 1, q)];
    }

    float cosine (const std::array<float, 12>& a, const std::array<float, 12>& b)
    {
        float ab = 0, aa = 0, bb = 0;
        for (int i = 0; i < 12; ++i) { ab += a[(size_t) i] * b[(size_t) i]; aa += a[(size_t) i] * a[(size_t) i]; bb += b[(size_t) i] * b[(size_t) i]; }
        return aa > 0 && bb > 0 ? ab / std::sqrt (aa * bb) : 0.0f;
    }
}

const char* ChordDetector::qualitySuffix (int quality)      { return info (quality).suffix; }
std::vector<int> ChordDetector::intervals (int quality)      { return info (quality).iv; }

juce::String ChordDetector::Chord::name (bool flats) const
{
    auto s = KeyDetector::noteName (root, flats) + qualitySuffix (quality);
    if (bass >= 0 && bass != root)
        s << "/" << KeyDetector::noteName (bass, flats);
    return s;
}

std::vector<int> ChordDetector::Chord::midiNotes() const
{
    std::vector<int> notes;
    const int b = bass >= 0 ? bass : root;
    notes.push_back (36 + ((b - 4 + 12) % 12) + 4);        // bajo entre E2 y D#3
    const int r = 55 + ((root - 7 + 12) % 12);              // tónica entre G3 y F#4
    for (int iv : intervals (quality))
        notes.push_back (r + iv);
    return notes;
}

std::vector<std::vector<int>> ChordDetector::voicings (const std::vector<Chord>& chords)
{
    std::vector<std::vector<int>> out;
    std::vector<int> prev;
    for (auto& c : chords)
    {
        auto base = c.midiNotes();                 // [bajo, tónica, ...] en posición fundamental
        const int bassNote = base[0];
        std::vector<int> upper (base.begin() + 1, base.end());
        std::vector<int> best = upper;
        if (! prev.empty())
        {
            float bestCost = 1e9f;
            // Todas las inversiones, en tres octavas, dentro de E3..C6
            for (int inv = 0; inv < (int) upper.size(); ++inv)
                for (int shift = -12; shift <= 12; shift += 12)
                {
                    std::vector<int> v;
                    for (size_t i = 0; i < upper.size(); ++i)
                    {
                        const size_t j = (i + (size_t) inv) % upper.size();
                        int n = upper[j] + shift + (j < (size_t) inv ? 12 : 0);
                        v.push_back (n);
                    }
                    std::sort (v.begin(), v.end());
                    if (v.front() < 52 || v.back() > 84) continue;
                    float cost = 0;
                    for (size_t i = 0; i < v.size(); ++i)
                        cost += (float) std::abs (v[i] - prev[juce::jmin (i, prev.size() - 1)]);
                    cost += 0.15f * (float) std::abs ((v.front() + v.back()) / 2 - 64);   // no alejarse del centro
                    if (cost < bestCost) { bestCost = cost; best = v; }
                }
        }
        prev = best;
        std::vector<int> all { bassNote };
        all.insert (all.end(), best.begin(), best.end());
        out.push_back (all);
    }
    return out;
}

void ChordDetector::prepare (double sr)
{
    sampleRate = sr;
    // Ventana de ~170 ms (8192 a 44,1/48 kHz; el doble a 88,2/96 kHz) para resolver bien los graves
    fftOrder = sr > 60000.0 ? 14 : 13;
    fftSize = 1 << fftOrder;
    hopSize = fftSize / 8;
    fft = std::make_unique<juce::dsp::FFT> (fftOrder);
    ring.assign ((size_t) fftSize, 0.0f);
    window.resize ((size_t) fftSize);
    for (int i = 0; i < fftSize; ++i)
        window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (twoPi * i / (fftSize - 1)));
    fftData.assign ((size_t) fftSize * 2, 0.0f);
    writePos = samplesSinceHop = samplesFilled = 0;
    totalSamples = 0;
    treble.clear(); bassC.clear(); frameDb.clear();
}

void ChordDetector::process (const float* const* channels, int numChannels, int numSamples)
{
    if (numChannels <= 0 || fft == nullptr)
        return;
    for (int i = 0; i < numSamples; ++i)
    {
        if (totalSamples >= (juce::int64) (maxSecondsAnalysed * sampleRate))
            return;
        float x = 0.0f;
        for (int c = 0; c < numChannels; ++c) x += channels[c][i];
        x /= (float) numChannels;
        ring[(size_t) writePos] = x;
        writePos = (writePos + 1) & (fftSize - 1);
        ++totalSamples;
        if (samplesFilled < fftSize) ++samplesFilled;
        if (++samplesSinceHop >= hopSize)
        {
            samplesSinceHop = 0;
            analyseFrame();
        }
    }
}

void ChordDetector::analyseFrame()
{
    std::array<float, fineBins> tr {}, bs {};
    double energy = 0.0;
    // Antes de llenar la ventana se cuenta como silencio (mantiene la rejilla de tiempo)
    for (int i = 0; i < fftSize; ++i)
    {
        const float x = ring[(size_t) ((writePos + i) & (fftSize - 1))];
        energy += (double) x * x;
        fftData[(size_t) i] = x * window[(size_t) i];
    }
    std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
    const float db = (float) (10.0 * std::log10 (energy / fftSize + 1e-20));
    frameDb.push_back (db);

    if (db > -75.0f)
    {
        fft->performFrequencyOnlyForwardTransform (fftData.data(), true);
        const double binHz = sampleRate / fftSize;
        const int kMin = juce::jmax (2, (int) (28.0 / binHz));
        const int kMax = juce::jmin (fftSize / 2 - 2, (int) (2100.0 / binHz));
        float maxMag = 0.0f;
        for (int k = kMin; k <= kMax; ++k) maxMag = juce::jmax (maxMag, fftData[(size_t) k]);
        const float floorMag = maxMag * 0.015f;

        for (int k = kMin; k <= kMax; ++k)
        {
            const float m = fftData[(size_t) k];
            if (m < floorMag || m <= fftData[(size_t) k - 1] || m < fftData[(size_t) k + 1])
                continue;
            const double a = std::log (fftData[(size_t) k - 1] + 1e-12), b = std::log (m + 1e-12), c = std::log (fftData[(size_t) k + 1] + 1e-12);
            const double den = a - 2.0 * b + c;
            const double delta = std::abs (den) > 1e-12 ? juce::jlimit (-0.5, 0.5, 0.5 * (a - c) / den) : 0.0;
            const double freq = (k + delta) * binHz;
            const double midi = 69.0 + 12.0 * std::log2 (freq / 440.0);
            const int fine = ((int) std::lround (midi * 10.0) % fineBins + fineBins) % fineBins;
            const float w = std::sqrt (m / maxMag);
            if (freq < 230.0)
                bs[(size_t) fine] += w;          // bajo
            if (freq > 120.0)
                tr[(size_t) fine] += w * (freq > 1200.0 ? 0.6f : 1.0f);   // acorde (los agudos pesan menos)
        }
    }
    treble.push_back (tr);
    bassC.push_back (bs);
}

std::vector<ChordDetector::Chord> ChordDetector::finish (float bpm, float tuningCents, int keyTonic, bool keyMinor, bool keyValid)
{
    std::vector<Chord> out;
    const int nFrames = (int) frameDb.size();
    if (nFrames < 4)
        return out;

    // 1) Croma de 12 clases corregido por la afinación
    std::array<std::array<float, 12>, fineBins> fold {};
    for (int b = 0; b < fineBins; ++b)
    {
        const double semis = b / 10.0 - tuningCents / 100.0;
        for (int pc = 0; pc < 12; ++pc)
        {
            double d = semis - pc;
            d -= 12.0 * std::round (d / 12.0);
            fold[(size_t) b][(size_t) pc] = std::abs (d) < 0.5 ? (float) (0.5 + 0.5 * std::cos (twoPi * d)) : 0.0f;
        }
    }
    auto toChroma = [&] (const std::array<float, fineBins>& f)
    {
        std::array<float, 12> c {};
        for (int b = 0; b < fineBins; ++b)
            if (f[(size_t) b] > 0)
                for (int pc = 0; pc < 12; ++pc) c[(size_t) pc] += f[(size_t) b] * fold[(size_t) b][(size_t) pc];
        return c;
    };
    std::vector<std::array<float, 12>> tc ((size_t) nFrames), bc ((size_t) nFrames);
    for (int i = 0; i < nFrames; ++i) { tc[(size_t) i] = toChroma (treble[(size_t) i]); bc[(size_t) i] = toChroma (bassC[(size_t) i]); }

    // Tiempo del centro de cada fotograma
    const double hopSec = hopSize / sampleRate;
    auto frameTime = [&] (int i) { return ((i + 1) * (double) hopSize - fftSize * 0.5) / sampleRate; };
    const double duration = (double) totalSamples / sampleRate;

    // 2) Rejilla de pulsos: la fase se ajusta a donde cambia la armonía
    if (! (bpm > 30.0f && bpm < 300.0f)) bpm = 120.0f;
    const double beatSec = 60.0 / bpm;
    const int halfBeat = juce::jmax (1, (int) (beatSec * 0.5 / hopSec));
    std::vector<float> novelty ((size_t) nFrames, 0.0f);
    for (int i = halfBeat; i + halfBeat < nFrames; ++i)
    {
        std::array<float, 12> a {}, b {};
        for (int j = 0; j < halfBeat; ++j)
            for (int pc = 0; pc < 12; ++pc) { a[(size_t) pc] += tc[(size_t) (i - 1 - j)][(size_t) pc]; b[(size_t) pc] += tc[(size_t) (i + j)][(size_t) pc]; }
        novelty[(size_t) i] = 1.0f - cosine (a, b);
    }
    auto phaseScore = [&] (double offset)
    {
        double s = 0;
        for (double t = offset; t < duration; t += beatSec)
        {
            const int i = (int) std::lround ((t + fftSize * 0.5 / sampleRate) / hopSec) - 1;
            if (i >= 0 && i < nFrames) s += novelty[(size_t) i];
        }
        return s;
    };
    double offset = 0.0, bestPhase = phaseScore (0.0);
    const double base = bestPhase;
    for (double o = hopSec; o < beatSec - hopSec * 0.5; o += hopSec)
        if (const double s = phaseScore (o); s > bestPhase) { bestPhase = s; offset = o; }
    if (bestPhase < base * 1.15 + 0.05)   // sin una mejora clara se asume que el sample empieza en el pulso
        offset = 0.0;

    // Pulsos: [inicio, fin) en segundos; si hay desfase, el primer trozo es un pulso parcial
    std::vector<std::pair<double, double>> beats;
    if (offset > 0.02) beats.push_back ({ 0.0, offset });
    for (double t = offset; t < duration - 0.02; t += beatSec)
        beats.push_back ({ t, juce::jmin (duration, t + beatSec) });
    const int nb = (int) beats.size();
    if (nb == 0)
        return out;

    // 3) Croma por pulso y energía
    float maxDb = -200.0f;
    for (auto d : frameDb) maxDb = juce::jmax (maxDb, d);
    std::vector<std::array<float, 12>> bt ((size_t) nb), bb ((size_t) nb);
    std::vector<bool> silent ((size_t) nb, true);
    for (int k = 0; k < nb; ++k)
    {
        double eSum = 0; int n = 0;
        for (int i = 0; i < nFrames; ++i)
        {
            const double t = frameTime (i);
            if (t < beats[(size_t) k].first || t >= beats[(size_t) k].second) continue;
            for (int pc = 0; pc < 12; ++pc) { bt[(size_t) k][(size_t) pc] += tc[(size_t) i][(size_t) pc]; bb[(size_t) k][(size_t) pc] += bc[(size_t) i][(size_t) pc]; }
            eSum += std::pow (10.0, frameDb[(size_t) i] / 10.0); ++n;
        }
        float tsum = 0; for (auto v : bt[(size_t) k]) tsum += v;
        const double db = n > 0 ? 10.0 * std::log10 (eSum / n + 1e-20) : -200.0;
        silent[(size_t) k] = n == 0 || tsum <= 1e-6f || db < maxDb - 40.0;
    }

    // 4) Puntuación de cada acorde en cada pulso
    const int nStates = 12 * numQualities;
    std::vector<std::array<float, 12>> templ ((size_t) nStates);
    for (int s = 0; s < nStates; ++s)
    {
        const int root = s % 12, q = s / 12;
        templ[(size_t) s] = {};
        // Plantilla con armónicos: cada nota del acorde también "suena" en su quinta (3er armónico),
        // su tercera mayor (5º) y su séptima menor (7º). Así Am no se confunde con Am7 ni Bdim con Bm7.
        for (int iv : intervals (q))
        {
            const float w = iv == 0 ? 1.15f : (iv == 10 || iv == 11 ? 0.8f : 1.0f);
            const int pc = (root + iv) % 12;
            constexpr int harmonicPc[] = { 0, 0, 7, 0, 4, 7, 10 };   // armónicos 1..7 en clases de altura
            float hw = 1.0f;
            for (int h : harmonicPc)
            {
                templ[(size_t) s][(size_t) ((pc + h) % 12)] += w * hw;
                hw *= 0.6f;
            }
        }
    }
    std::array<bool, 12> inKey {};
    if (keyValid)
        for (int n : KeyDetector::scaleNotes (keyTonic, keyMinor)) inKey[(size_t) n] = true;

    std::vector<std::vector<float>> em ((size_t) nb, std::vector<float> ((size_t) nStates, 0.0f));
    for (int k = 0; k < nb; ++k)
    {
        if (silent[(size_t) k]) continue;   // todos iguales: Viterbi mantiene el acorde anterior
        float bmax = 0; for (auto v : bb[(size_t) k]) bmax = juce::jmax (bmax, v);
        for (int s = 0; s < nStates; ++s)
        {
            const int root = s % 12, q = s / 12;
            float score = cosine (bt[(size_t) k], templ[(size_t) s]) + info (q).prior;
            if (bmax > 0)
            {
                // El bajo ayuda a decidir la tónica (Am frente a C, Em frente a G...)
                score += 0.10f * bb[(size_t) k][(size_t) root] / bmax;
                float bestTone = 0; for (int iv : intervals (q)) bestTone = juce::jmax (bestTone, bb[(size_t) k][(size_t) ((root + iv) % 12)]);
                score -= 0.06f * (1.0f - bestTone / bmax);   // bajo fuera del acorde
            }
            if (keyValid)
            {
                bool diatonic = true;
                for (int iv : intervals (q)) diatonic = diatonic && inKey[(size_t) ((root + iv) % 12)];
                score += diatonic ? 0.03f : 0.0f;
            }
            em[(size_t) k][(size_t) s] = score;
        }
    }

    // 5) Viterbi: cambiar de acorde cuesta, así no "parpadea" con notas de paso
    const float switchCost = 0.09f;
    std::vector<std::vector<int>> back ((size_t) nb, std::vector<int> ((size_t) nStates, 0));
    std::vector<float> acc (em[0]), next ((size_t) nStates);
    for (int k = 1; k < nb; ++k)
    {
        const int bestPrev = (int) (std::max_element (acc.begin(), acc.end()) - acc.begin());
        for (int s = 0; s < nStates; ++s)
        {
            const float stay = acc[(size_t) s], jump = acc[(size_t) bestPrev] - switchCost;
            if (stay >= jump) { next[(size_t) s] = stay + em[(size_t) k][(size_t) s]; back[(size_t) k][(size_t) s] = s; }
            else              { next[(size_t) s] = jump + em[(size_t) k][(size_t) s]; back[(size_t) k][(size_t) s] = bestPrev; }
        }
        std::swap (acc, next);
    }
    std::vector<int> path ((size_t) nb);
    path[(size_t) nb - 1] = (int) (std::max_element (acc.begin(), acc.end()) - acc.begin());
    for (int k = nb - 1; k > 0; --k) path[(size_t) k - 1] = back[(size_t) k][(size_t) path[(size_t) k]];

    // 6) Segmentos (los pulsos en silencio cortan el acorde)
    auto beatPos = [&] (double t) { return t / beatSec; };
    int k = 0;
    while (k < nb)
    {
        if (silent[(size_t) k]) { ++k; continue; }
        int e = k;
        while (e + 1 < nb && ! silent[(size_t) e + 1] && path[(size_t) e + 1] == path[(size_t) k]) ++e;

        Chord c;
        c.root = path[(size_t) k] % 12;
        c.quality = path[(size_t) k] / 12;
        c.startBeat = beatPos (beats[(size_t) k].first);
        c.lengthBeats = beatPos (beats[(size_t) e].second) - c.startBeat;

        std::array<float, 12> bsum {}, tsum {};
        float conf = 0;
        for (int j = k; j <= e; ++j)
        {
            for (int pc = 0; pc < 12; ++pc) { bsum[(size_t) pc] += bb[(size_t) j][(size_t) pc]; tsum[(size_t) pc] += bt[(size_t) j][(size_t) pc]; }
            conf += em[(size_t) j][(size_t) path[(size_t) k]];
        }
        c.confidence = juce::jlimit (0.0f, 1.0f, conf / (float) (e - k + 1));

        // Inversión: el bajo toca otra nota del acorde, claramente más fuerte que la tónica
        const int bassPc = (int) (std::max_element (bsum.begin(), bsum.end()) - bsum.begin());
        if (bsum[(size_t) bassPc] > 0 && bassPc != c.root && bsum[(size_t) bassPc] > 1.6f * bsum[(size_t) c.root])
            for (int iv : intervals (c.quality))
                if ((c.root + iv) % 12 == bassPc) c.bass = bassPc;

        out.push_back (c);
        k = e + 1;
    }
    return out;
}

juce::MidiFile ChordDetector::toMidiFile (const std::vector<Chord>& chords, float bpm)
{
    constexpr int ppq = 960;
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::textMetaEvent (3, "Eazy Keys Chords"), 0);
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::lround (60000000.0 / juce::jmax (1.0f, bpm))), 0);
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);

    auto q = [] (double beats) { return std::round (beats * 4.0) / 4.0; };   // a semicorcheas
    const auto voiced = voicings (chords);
    for (size_t i = 0; i < chords.size(); ++i)
    {
        const auto& c = chords[i];
        const double start = i == 0 ? juce::jmax (0.0, q (c.startBeat)) : q (c.startBeat);
        double end = q (c.startBeat + c.lengthBeats);
        if (i + 1 < chords.size()) end = juce::jmin (end, q (chords[i + 1].startBeat));
        if (end <= start) continue;
        for (int n : voiced[i])
        {
            seq.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 96), start * ppq);
            seq.addEvent (juce::MidiMessage::noteOff (1, n), end * ppq - 1);
        }
    }
    seq.updateMatchedPairs();
    juce::MidiFile file;
    file.setTicksPerQuarterNote (ppq);
    file.addTrack (seq);
    return file;
}

juce::String ChordDetector::serialise (const std::vector<Chord>& chords)
{
    juce::StringArray parts;
    for (auto& c : chords)
        parts.add (juce::String (c.root) + "," + juce::String (c.quality) + "," + juce::String (c.bass) + ","
                   + juce::String (c.startBeat, 4) + "," + juce::String (c.lengthBeats, 4) + "," + juce::String (c.confidence, 3));
    return parts.joinIntoString (";");
}

std::vector<ChordDetector::Chord> ChordDetector::deserialise (const juce::String& text)
{
    std::vector<Chord> out;
    for (auto& p : juce::StringArray::fromTokens (text, ";", ""))
    {
        auto f = juce::StringArray::fromTokens (p, ",", "");
        if (f.size() < 6) continue;
        Chord c;
        c.root = juce::jlimit (0, 11, f[0].getIntValue());
        c.quality = juce::jlimit (0, numQualities - 1, f[1].getIntValue());
        c.bass = juce::jlimit (-1, 11, f[2].getIntValue());
        c.startBeat = f[3].getDoubleValue();
        c.lengthBeats = f[4].getDoubleValue();
        c.confidence = (float) f[5].getDoubleValue();
        out.push_back (c);
    }
    return out;
}
