#pragma once

#include <juce_core/juce_core.h>
#include <atomic>
#include <cstring>

/**
    Enlace entre plugins de Eazy Audio (Eazy Keys -> Eazy Tune).

    Usa un pequeño archivo mapeado en memoria compartido por todos los procesos del usuario,
    así funciona aunque el DAW cargue cada plugin en un proceso distinto (p. ej. FL Studio
    con "bridged"). Hay 4 canales (A-D) para poder tener varios Eazy Keys a la vez.

    Escritura con "seqlock": el contador es impar mientras se escribe.
    ¡Este archivo debe ser idéntico en los repositorios de Eazy Keys y Eazy Tune!
*/
namespace EazyLink
{
    constexpr int numChannels = 4;            // A, B, C, D
    constexpr juce::uint32 magic = 0x455a4c4b; // "EZLK"
    constexpr juce::uint32 version = 1;

    struct Data
    {
        bool  valid = false;      // hay una tonalidad detectada
        int   tonic = 0;          // 0 = C ... 11 = B
        bool  minor = false;
        float confidence = 0.0f;
        float tuningCents = 0.0f; // referencia A4 = 440 * 2^(cents/1200)
        float bpm = 0.0f;         // 0 = sin tempo
        juce::int64 timeMs = 0;   // última escritura (para saber si el emisor sigue abierto)
    };

    struct alignas (8) Slot
    {
        std::atomic<juce::uint32> sequence;
        juce::int32 valid, tonic, minor, reserved;
        float confidence, tuningCents, bpm, reserved2;
        juce::int64 timeMs;
        char padding[16];
    };

    struct Shared
    {
        juce::uint32 magic, version;
        juce::uint32 reserved[6];
        Slot slots[numChannels];
    };

    inline juce::File linkFile()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        dir = dir.getChildFile ("Application Support");
       #endif
        return dir.getChildFile ("Eazy Audio").getChildFile ("EazyLink.bin");
    }

    inline juce::String channelName (int channel)   // 1..4 -> "A".."D", 0 -> "OFF"
    {
        return channel <= 0 ? juce::String ("OFF") : juce::String::charToString ((juce::juce_wchar) ('A' + channel - 1));
    }

    class Connection
    {
    public:
        Connection() { open(); }

        bool isOpen() const noexcept { return shared != nullptr; }

        /** channel: 1..4 */
        void write (int channel, const Data& d)
        {
            if (! open() || channel < 1 || channel > numChannels)
                return;

            auto& s = shared->slots[channel - 1];
            s.sequence.fetch_add (1, std::memory_order_acq_rel);   // impar: escribiendo
            std::atomic_thread_fence (std::memory_order_release);
            s.valid = d.valid ? 1 : 0;
            s.tonic = d.tonic;
            s.minor = d.minor ? 1 : 0;
            s.confidence = d.confidence;
            s.tuningCents = d.tuningCents;
            s.bpm = d.bpm;
            s.timeMs = juce::Time::currentTimeMillis();
            std::atomic_thread_fence (std::memory_order_release);
            s.sequence.fetch_add (1, std::memory_order_acq_rel);   // par: listo
        }

        /** Devuelve false si no hay datos o no se pudieron leer de forma coherente. */
        bool read (int channel, Data& out)
        {
            if (! open() || channel < 1 || channel > numChannels)
                return false;

            auto& s = shared->slots[channel - 1];
            for (int attempt = 0; attempt < 8; ++attempt)
            {
                const auto s1 = s.sequence.load (std::memory_order_acquire);
                if ((s1 & 1u) != 0)
                    continue;

                Data d;
                d.valid = s.valid != 0;
                d.tonic = juce::jlimit (0, 11, (int) s.tonic);
                d.minor = s.minor != 0;
                d.confidence = s.confidence;
                d.tuningCents = juce::jlimit (-50.0f, 50.0f, s.tuningCents);
                d.bpm = s.bpm;
                d.timeMs = s.timeMs;

                std::atomic_thread_fence (std::memory_order_acquire);
                if (s.sequence.load (std::memory_order_acquire) == s1)
                {
                    out = d;
                    return d.timeMs > 0;
                }
            }
            return false;
        }

    private:
        bool open()
        {
            if (shared != nullptr)
                return true;

            // No reintentar en cada llamada si falla (p. ej. sandbox)
            const auto now = juce::Time::getMillisecondCounter();
            if (lastAttempt != 0 && now - lastAttempt < 2000)
                return false;
            lastAttempt = now;

            auto file = linkFile();
            file.getParentDirectory().createDirectory();
            if (file.getSize() < (juce::int64) sizeof (Shared))
            {
                juce::MemoryBlock zeros (sizeof (Shared), true);
                file.replaceWithData (zeros.getData(), zeros.getSize());
            }

            map = std::make_unique<juce::MemoryMappedFile> (file, juce::Range<juce::int64> (0, (juce::int64) sizeof (Shared)),
                                                            juce::MemoryMappedFile::readWrite, false);
            if (map->getData() == nullptr || map->getSize() < sizeof (Shared))
            {
                map.reset();
                return false;
            }

            shared = static_cast<Shared*> (map->getData());
            if (shared->magic != magic)
            {
                shared->magic = magic;
                shared->version = version;
            }
            return true;
        }

        std::unique_ptr<juce::MemoryMappedFile> map;
        Shared* shared = nullptr;
        juce::uint32 lastAttempt = 0;
    };
}
