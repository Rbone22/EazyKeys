#pragma once
// Versión de prueba (trial) de 14 días, compartida por Eazy Keys y Eazy Tune.
// Solo se activa al compilar con EAZY_TRIAL=1; la versión de pago no incluye nada de esto.
// La fecha de inicio se guarda en dos sitios distintos (con una firma para que no se pueda editar a mano);
// se usa la más antigua, y si el reloj del ordenador se atrasa la prueba se considera terminada.
#include <juce_gui_basics/juce_gui_basics.h>

#ifndef EAZY_TRIAL
 #define EAZY_TRIAL 0
#endif
#ifndef EAZY_BUY_URL
 #define EAZY_BUY_URL "https://payhip.com"
#endif

namespace EazyTrial
{
    constexpr int trialDays = 14;
    constexpr bool isTrialBuild = EAZY_TRIAL != 0;

    struct Status
    {
        bool trial = false;     // compilación de prueba
        bool expired = false;   // ya pasaron los 14 días
        int daysLeft = trialDays;
    };

    namespace detail
    {
        inline juce::String sign (juce::int64 start, juce::int64 seen, const juce::String& product)
        {
            const auto text = juce::String (start) + "|" + juce::String (seen) + "|" + product + "|eazy-audio-2026";
            return juce::String::toHexString ((juce::int64) text.hashCode64()).substring (0, 12);
        }

        inline juce::Array<juce::File> files (const juce::String& product)
        {
            using F = juce::File;
            juce::Array<F> r;
            r.add (F::getSpecialLocation (F::userApplicationDataDirectory)
                       .getChildFile ("Eazy Audio").getChildFile ("." + product + ".cfg"));
           #if JUCE_WINDOWS
            r.add (F::getSpecialLocation (F::windowsLocalAppData)
                       .getChildFile ("EazyAudioCache").getChildFile (product + ".dat"));
           #else
            r.add (F::getSpecialLocation (F::userHomeDirectory).getChildFile (".eazyaudio_" + product));
           #endif
            return r;
        }

        // Devuelve false si el archivo existe pero fue modificado a mano
        inline bool read (const juce::File& f, const juce::String& product, juce::int64& start, juce::int64& seen)
        {
            start = seen = 0;
            if (! f.existsAsFile())
                return true;
            const auto parts = juce::StringArray::fromTokens (f.loadFileAsString().trim(), ":", "");
            if (parts.size() != 4 || parts[0] != "v1")
                return false;
            start = parts[1].getLargeIntValue();
            seen = parts[2].getLargeIntValue();
            return parts[3] == sign (start, seen, product);
        }

        inline void write (const juce::File& f, const juce::String& product, juce::int64 start, juce::int64 seen)
        {
            f.getParentDirectory().createDirectory();
            f.replaceWithText ("v1:" + juce::String (start) + ":" + juce::String (seen) + ":" + sign (start, seen, product));
        }

        inline Status compute (const juce::String& product)
        {
            Status s;
            s.trial = true;
            const auto now = juce::Time::currentTimeMillis();
            constexpr juce::int64 day = 24LL * 60 * 60 * 1000;

            juce::int64 start = 0, seen = 0;
            bool tampered = false;
            for (auto& f : files (product))
            {
                juce::int64 a, b;
                if (! read (f, product, a, b)) { tampered = true; continue; }
                if (a > 0) start = start == 0 ? a : juce::jmin (start, a);
                seen = juce::jmax (seen, b);
            }
            if (start == 0)
                start = now;
            seen = juce::jmax (seen, start);

            const bool clockBack = now < seen - day;
            if (! tampered && ! clockBack)
                seen = juce::jmax (seen, now);
            for (auto& f : files (product))
                write (f, product, start, seen);

            const int used = (int) ((juce::jmax (now, seen) - start) / day);
            s.daysLeft = juce::jlimit (0, trialDays, trialDays - used);
            s.expired = tampered || clockBack || s.daysLeft <= 0;
            return s;
        }
    }

    // Estado de la prueba (se calcula una vez por sesión del DAW y queda guardado)
    inline Status get (const char* product)
    {
        if constexpr (! isTrialBuild)
            return {};
        static const Status s = detail::compute (product);
        return s;
    }

    inline bool isLocked (const char* product) { return get (product).expired; }

    // Capa encima del plugin: durante la prueba muestra una etiqueta "TRIAL · N DAYS" (clic = comprar);
    // cuando termina tapa el plugin con un aviso y el botón de compra.
    class Overlay : public juce::Component
    {
    public:
        Overlay (const char* productId, juce::String productName, juce::Rectangle<float> badgeArea, juce::Colour accentColour)
            : status (get (productId)), name (std::move (productName)), badge (badgeArea), accent (accentColour)
        {
            setInterceptsMouseClicks (true, false);
            setVisible (status.trial);
        }

        void setAccent (juce::Colour c) { accent = c; repaint(); }

        bool hitTest (int x, int y) override
        {
            if (! status.trial) return false;
            return status.expired || badge.contains ((float) x, (float) y);
        }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! status.expired || buyButton.contains (e.position))
                juce::URL (EAZY_BUY_URL).launchInDefaultBrowser();
        }

        void paint (juce::Graphics& g) override
        {
            if (! status.trial) return;
            using namespace juce;
            if (! status.expired)
            {
                g.setColour (Colours::black.withAlpha (0.55f));
                g.fillRoundedRectangle (badge, badge.getHeight() * 0.5f);
                g.setColour (accent);
                g.drawRoundedRectangle (badge.reduced (0.5f), badge.getHeight() * 0.5f, 1.2f);
                g.setFont (FontOptions (11.0f, Font::bold));
                g.drawText ("TRIAL  " + String (status.daysLeft) + (status.daysLeft == 1 ? " DAY" : " DAYS") + "  ·  BUY",
                            badge, Justification::centred);
                return;
            }

            auto r = getLocalBounds().toFloat();
            g.setColour (Colour (0xf0121216));
            g.fillRect (r);
            auto card = r.withSizeKeepingCentre (jmin (420.0f, r.getWidth() - 40.0f), 250.0f);
            g.setColour (Colour (0xff1e1e24));
            g.fillRoundedRectangle (card, 18.0f);
            g.setColour (accent.withAlpha (0.8f));
            g.drawRoundedRectangle (card, 18.0f, 1.5f);

            auto t = card.reduced (26.0f, 22.0f);
            g.setColour (Colours::white);
            g.setFont (FontOptions (24.0f, Font::bold));
            g.drawText (name, t.removeFromTop (34.0f), Justification::centred);
            g.setColour (Colours::white.withAlpha (0.85f));
            g.setFont (FontOptions (15.0f));
            g.drawText ("Your 14-day trial has ended.", t.removeFromTop (24.0f), Justification::centred);
            g.drawText (String (CharPointer_UTF8 ("Tu prueba de 14 d\xc3\xad" "as termin\xc3\xb3.")), t.removeFromTop (22.0f), Justification::centred);
            g.setColour (Colours::white.withAlpha (0.55f));
            g.setFont (FontOptions (12.5f));
            g.drawText (String (CharPointer_UTF8 ("Get the full version to keep using it  \xc2\xb7  Consigue la versi\xc3\xb3n completa")),
                        t.removeFromTop (34.0f), Justification::centred);

            buyButton = t.removeFromTop (48.0f).withSizeKeepingCentre (220.0f, 44.0f);
            g.setColour (accent);
            g.fillRoundedRectangle (buyButton, 22.0f);
            g.setColour (accent.getPerceivedBrightness() > 0.6f ? Colours::black : Colours::white);
            g.setFont (FontOptions (16.0f, Font::bold));
            g.drawText ("BUY NOW  /  COMPRAR", buyButton, Justification::centred);
        }

    private:
        Status status;
        juce::String name;
        juce::Rectangle<float> badge, buyButton;
        juce::Colour accent;
    };
}
