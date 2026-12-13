#pragma once
// Diagramas de acordes de guitarra (afinación estándar E A D G B E) para la vista GUITAR.
// Se usa el acorde abierto conocido si existe; si no, la forma con cejilla de Mi (tónica en la 6ª cuerda)
// o de La (tónica en la 5ª), la que quede más cerca del mástil.
#include <array>
#include <map>
#include "ChordDetector.h"

namespace GuitarChords
{
    // Cuerdas de la 6ª (grave) a la 1ª (aguda): nota MIDI al aire
    constexpr int openStrings[6] = { 40, 45, 50, 55, 59, 64 };

    struct Shape
    {
        std::array<int, 6> frets {};   // -1 = no se toca, 0 = al aire, n = traste
        int barre = 0;                 // traste de la cejilla (0 = sin cejilla)
        int barreFrom = 0, barreTo = 0;// cuerdas que cubre la cejilla (índices 0..5)
    };

    namespace detail
    {
        using Q = ChordDetector::Quality;
        // Formas relativas a la tónica. -1 = cuerda muda.
        inline const std::array<int, 6>& eShape (int q)
        {
            static const std::array<int, 6> s[ChordDetector::numQualities] = {
                { 0, 2, 2, 1, 0, 0 },   // mayor
                { 0, 2, 2, 0, 0, 0 },   // menor
                { 0, 1, 2, 0, -1, -1 }, // dim
                { 0, 3, 2, 1, 1, 0 },   // aug
                { 0, 2, 4, 4, 0, 0 },   // sus2
                { 0, 2, 2, 2, 0, 0 },   // sus4
                { 0, 2, 0, 1, 0, 0 },   // 7
                { 0, -1, 1, 1, 0, -1 }, // maj7
                { 0, 2, 0, 0, 0, 0 },   // m7
            };
            return s[q];
        }
        inline const std::array<int, 6>& aShape (int q)
        {
            static const std::array<int, 6> s[ChordDetector::numQualities] = {
                { -1, 0, 2, 2, 2, 0 },
                { -1, 0, 2, 2, 1, 0 },
                { -1, 0, 1, 2, 1, -1 },
                { -1, 0, 3, 2, 2, 1 },
                { -1, 0, 2, 2, 0, 0 },
                { -1, 0, 2, 2, 3, 0 },
                { -1, 0, 2, 0, 2, 0 },
                { -1, 0, 2, 1, 2, 0 },
                { -1, 0, 2, 0, 1, 0 },
            };
            return s[q];
        }
        // Acordes abiertos habituales que no salen de las formas de Mi y La al aire
        inline const std::map<int, std::array<int, 6>>& openChords()
        {
            static const std::map<int, std::array<int, 6>> m = {
                { 0  + 12 * Q::major, { -1, 3, 2, 0, 1, 0 } },    // C
                { 0  + 12 * Q::dom7,  { -1, 3, 2, 3, 1, 0 } },    // C7
                { 0  + 12 * Q::maj7,  { -1, 3, 2, 0, 0, 0 } },    // Cmaj7
                { 0  + 12 * Q::sus2,  { -1, 3, 0, 0, 1, 3 } },    // Csus2
                { 2  + 12 * Q::major, { -1, -1, 0, 2, 3, 2 } },   // D
                { 2  + 12 * Q::minor, { -1, -1, 0, 2, 3, 1 } },   // Dm
                { 2  + 12 * Q::dom7,  { -1, -1, 0, 2, 1, 2 } },   // D7
                { 2  + 12 * Q::maj7,  { -1, -1, 0, 2, 2, 2 } },   // Dmaj7
                { 2  + 12 * Q::min7,  { -1, -1, 0, 2, 1, 1 } },   // Dm7
                { 2  + 12 * Q::sus2,  { -1, -1, 0, 2, 3, 0 } },   // Dsus2
                { 2  + 12 * Q::sus4,  { -1, -1, 0, 2, 3, 3 } },   // Dsus4
                { 7  + 12 * Q::major, { 3, 2, 0, 0, 0, 3 } },     // G
                { 7  + 12 * Q::dom7,  { 3, 2, 0, 0, 0, 1 } },     // G7
                { 5  + 12 * Q::maj7,  { -1, -1, 3, 2, 1, 0 } },   // Fmaj7
                { 11 + 12 * Q::dom7,  { -1, 2, 1, 2, 0, 2 } },    // B7
            };
            return m;
        }

        inline Shape fromRelative (const std::array<int, 6>& rel, int fret)
        {
            Shape s;
            int lowest = 99, first = -1, last = -1;
            for (int i = 0; i < 6; ++i)
            {
                s.frets[(size_t) i] = rel[(size_t) i] < 0 ? -1 : rel[(size_t) i] + fret;
                if (rel[(size_t) i] == 0) { if (first < 0) first = i; last = i; }
                if (rel[(size_t) i] >= 0) lowest = std::min (lowest, rel[(size_t) i]);
            }
            if (fret > 0 && lowest == 0 && last > first)   // cejilla en las cuerdas que en la forma van al aire
            {
                s.barre = fret;
                s.barreFrom = first;
                s.barreTo = last;
            }
            return s;
        }
    }

    inline Shape shapeFor (int root, int quality)
    {
        quality = std::max (0, std::min (ChordDetector::numQualities - 1, quality));
        const auto& open = detail::openChords();
        if (auto it = open.find (root + 12 * quality); it != open.end())
            return detail::fromRelative (it->second, 0);

        const int eFret = (root - 4 + 12) % 12;   // tónica en la 6ª cuerda
        const int aFret = (root - 9 + 12) % 12;   // tónica en la 5ª cuerda
        if (eFret == 0) return detail::fromRelative (detail::eShape (quality), 0);
        if (aFret == 0) return detail::fromRelative (detail::aShape (quality), 0);
        // la más cercana al mástil; empate -> forma de Mi
        return eFret <= aFret ? detail::fromRelative (detail::eShape (quality), eFret)
                              : detail::fromRelative (detail::aShape (quality), aFret);
    }

    /** Clases de altura que suenan con la forma (para comprobarla). */
    inline std::array<bool, 12> soundingPitchClasses (const Shape& s)
    {
        std::array<bool, 12> pcs {};
        for (int i = 0; i < 6; ++i)
            if (s.frets[(size_t) i] >= 0) pcs[(size_t) ((openStrings[i] + s.frets[(size_t) i]) % 12)] = true;
        return pcs;
    }
}
