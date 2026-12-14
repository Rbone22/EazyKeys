#include "PluginEditor.h"
#include "GuitarChords.h"

#if JucePlugin_Build_Standalone
 #include <juce_audio_devices/juce_audio_devices.h>
 #include <juce_gui_extra/juce_gui_extra.h>
 #include <juce_audio_utils/juce_audio_utils.h>
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

using namespace juce;

namespace
{
    constexpr float tabWidth = 54.0f;   // pestañas SCALE / MIDI / GUITAR / MELODY

    // accent: 0 = acento principal del tema, 1 = acento secundario
    void setupKnob (Slider& s, int accent, const String& tip)
    {
        s.getProperties().set ("accent", accent);
        s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        s.setTooltip (tip);
    }

    std::array<bool, 12> scaleMask (const KeyDetector::Result& k)
    {
        std::array<bool, 12> m {};
        if (k.valid)
            for (auto n : KeyDetector::scaleNotes (k.tonic, k.minor))
                m[(size_t) n] = true;
        return m;
    }

    void radialGlow (Graphics& g, Point<float> c, float radius, Colour colour)
    {
        ColourGradient grad (colour, c.x, c.y, colour.withAlpha (0.0f), c.x + radius, c.y, true);
        g.setGradientFill (grad);
        g.fillEllipse (Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c));
    }
}

//==============================================================================
Rectangle<float> ThemeSelector::dot (int index) const
{
    const float size = 16.0f, gap = 10.0f;
    const float total = getNumThemes() * size + (getNumThemes() - 1) * gap;
    const float x0 = (getWidth() - total) * 0.5f;
    return { x0 + index * (size + gap), (getHeight() - size) * 0.5f, size, size };
}

int ThemeSelector::indexAt (Point<float> p) const
{
    for (int i = 0; i < getNumThemes(); ++i)
        if (dot (i).expanded (4.0f).contains (p))
            return i;
    return -1;
}

void ThemeSelector::paint (Graphics& g)
{
    for (int i = 0; i < getNumThemes(); ++i)
    {
        const auto& t = themeAt (i);
        auto d = dot (i);
        const bool selected = i == getThemeIndex();

        if (selected || i == hover)
        {
            g.setColour (theme().sideText.withAlpha (selected ? 0.9f : 0.4f));
            g.drawEllipse (d.expanded (3.5f), 1.5f);
        }

        // Mitad: color del cuerpo / mitad: acento
        Path left, right;
        left.addPieSegment (d, MathConstants<float>::pi, MathConstants<float>::twoPi, 0.0f);
        right.addPieSegment (d, 0.0f, MathConstants<float>::pi, 0.0f);
        g.setColour (t.bodyTop);
        g.fillPath (left);
        g.setColour (t.pink);
        g.fillPath (right);
        g.setColour (Colours::black.withAlpha (0.3f));
        g.drawEllipse (d, 0.8f);
    }
}

void ThemeSelector::mouseDown (const MouseEvent& e)
{
    const int i = indexAt (e.position);
    if (i >= 0 && i != getThemeIndex())
    {
        setTheme (i, true);
        if (onChange) onChange();
    }
}

void ThemeSelector::mouseMove (const MouseEvent& e)
{
    const int i = indexAt (e.position);
    if (i != hover)
    {
        hover = i;
        setTooltip (i >= 0 ? "Theme: " + themeAt (i).name : String());
        setMouseCursor (i >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
        repaint();
    }
}

void ThemeSelector::mouseExit (const MouseEvent&)
{
    hover = -1;
    repaint();
}

//==============================================================================
EazyKeysPanel::EazyKeysPanel (EazyKeysProcessor& p)
    : processor (p),
      memoryAttachment (p.apvts, "memory", memoryKnob),
      thresholdAttachment (p.apvts, "threshold", thresholdKnob),
      listenAttachment (p.apvts, "listen", listenButton)
{
    setLookAndFeel (&lnf);

    setupKnob (memoryKnob, 0,
               "MEMORY: seconds of audio taken into account. Short = follows changes, long / infinite = most stable result for the whole song.");
    setupKnob (thresholdKnob, 1,
               "THRESHOLD: signals below this level are ignored (silence, reverb tails, noise).");
    memoryKnob.onValueChange = [this] { repaint(); };
    thresholdKnob.onValueChange = [this] { repaint(); };

    listenButton.setTooltip ("LISTEN: analyse the incoming audio. Turn off to freeze the result.");
    resetButton.setTooltip ("Clear the analysis (key and tempo), go back to the live input and start again.");
    halfButton.setTooltip ("Half the detected tempo.");
    doubleButton.setTooltip ("Double the detected tempo.");
    resetButton.getProperties().set ("dark", true);

    resetButton.onClick  = [this] { processor.showLiveInput(); processor.requestReset(); };
    halfButton.onClick   = [this] { processor.multiplyTempo (0.5f); repaint(); };
    doubleButton.onClick = [this] { processor.multiplyTempo (2.0f); repaint(); };

    themeSelector.onChange = [this] { repaint(); };

    openButton.setTooltip ("Analyse an audio file (WAV, AIFF, FLAC, MP3, OGG). You can also drag & drop it onto the plugin.");
    liveButton.setTooltip ("Go back to analysing the live audio of this track.");
    openButton.onClick = [this] { openFileChooser(); };
    liveButton.onClick = [this] { processor.showLiveInput(); repaint(); };
    addAndMakeVisible (openButton);
    addChildComponent (liveButton);

    // Acordes -> MIDI
    scaleTab.setTooltip ("Scale piano: the notes and chords of the detected key.");
    midiTab.setTooltip ("The chords of the analysed sample, ready to drag as MIDI.");
    guitarTab.setTooltip ("The chords of the analysed sample as guitar chord diagrams.");
    melodyTab.setTooltip ("The top melody of the analysed sample (the notes above the chords), ready to drag as MIDI.");
    int tabIndex = 0;
    for (auto* t : { &scaleTab, &midiTab, &guitarTab, &melodyTab })
    {
        t->onClick = [this, tabIndex] { setViewMode (tabIndex); };
        addAndMakeVisible (*t);
        ++tabIndex;
    }
    setViewMode (0);
    exportButton.setTooltip ("Save the chords as a MIDI file (.mid).");
    exportButton.onClick = [this] { exportMidi(); };
    addChildComponent (exportButton);
    dragMidi.setTooltip ("Drag the chords as MIDI straight into FL Studio's piano roll, an Ableton track, a Logic Pro track or any DAW.");
    dragMidi.makeFile = [this] { return viewMode == 3 ? processor.writeMelodyMidi() : processor.writeChordsMidi(); };
    addChildComponent (dragMidi);
    linkButton.setTooltip ("LINK: sends the detected key, tuning and BPM to Eazy Tune on channel A, B, C or D. Click to change, OFF = don't send.");
    linkButton.onClick = [this] { processor.cycleLinkChannel(); updateLinkButton(); };
    addAndMakeVisible (linkButton);
    updateLinkButton();

    for (auto* c : std::initializer_list<Component*> { &memoryKnob, &thresholdKnob, &listenButton, &resetButton, &halfButton, &doubleButton, &themeSelector })
        addAndMakeVisible (c);

    key = processor.getResult();
    tempo = processor.getTempoResult();
    tuningShown = key.tuningCents;
    startTimerHz (30);
}

EazyKeysPanel::~EazyKeysPanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void EazyKeysPanel::resized()
{
    const float kY = analysisC.getY() + 40.0f;
    memoryKnob.setBounds (Rectangle<float> (64.0f, 64.0f).withCentre ({ analysisC.getX() + 46.0f, kY + 30.0f }).toNearestInt());
    thresholdKnob.setBounds (Rectangle<float> (64.0f, 64.0f).withCentre ({ analysisC.getRight() - 46.0f, kY + 30.0f }).toNearestInt());

    halfButton.setBounds   (Rectangle<float> (tempoC.getX() + 10.0f, tempoC.getY() + 40.0f, 48.0f, 26.0f).toNearestInt());
    doubleButton.setBounds (Rectangle<float> (tempoC.getRight() - 58.0f, tempoC.getY() + 40.0f, 48.0f, 26.0f).toNearestInt());

    listenButton.setBounds (Rectangle<float> (64.0f, 64.0f).withCentre ({ side.getCentreX(), 140.0f }).toNearestInt());
    themeSelector.setBounds (Rectangle<float> (side.getWidth() - 20.0f, 26.0f).withCentre ({ side.getCentreX(), 322.0f }).toNearestInt());
    resetButton.setBounds  (Rectangle<float> (80.0f, 26.0f).withCentre ({ side.getCentreX(), 364.0f }).toNearestInt());

    auto bar = sourceBar.reduced (4.0f);
    openButton.setBounds (bar.removeFromRight (66.0f).toNearestInt());
    bar.removeFromRight (6.0f);
    liveButton.setBounds (bar.removeFromRight (58.0f).toNearestInt());
    bar.removeFromRight (6.0f);
    linkButton.setBounds (bar.removeFromRight (70.0f).toNearestInt());

    {
        auto tabs = Rectangle<float> (pianoC.getRight() - 12.0f - 4.0f * tabWidth, pianoC.getY() + 7.0f, 4.0f * tabWidth, 20.0f);
        float size = 11.0f;
        for (auto* t : { &scaleTab, &midiTab, &guitarTab, &melodyTab })
        {
            t->setBounds (tabs.removeFromLeft (tabWidth).reduced (2.0f, 0.0f).toNearestInt());
            const float tw = GlyphArrangement::getStringWidth (EazyLookAndFeel::font (11.0f, true, 0.08f), t->getButtonText());
            size = jmin (size, 11.0f * ((float) t->getWidth() - 10.0f) / jmax (1.0f, tw));
        }
        for (auto* t : { &scaleTab, &midiTab, &guitarTab, &melodyTab })
            t->getProperties().set ("fontSize", jmax (7.5f, size));
    }
    dragMidi.setBounds (Rectangle<float> (pianoC.getX() + 12.0f, pianoC.getBottom() - 40.0f, 170.0f, 30.0f).toNearestInt());
    exportButton.setBounds (Rectangle<float> (pianoC.getX() + 190.0f, pianoC.getBottom() - 38.0f, 84.0f, 26.0f).toNearestInt());
}

void EazyKeysPanel::updateLinkButton()
{
    const int ch = processor.getLinkChannel();
    linkButton.setButtonText ("LINK " + EazyLink::channelName (ch));
    linkButton.getProperties().set ("active", ch > 0);
    linkButton.repaint();
}

void EazyKeysPanel::timerCallback()
{
    key = processor.getResult();
    tempo = processor.getTempoResult();
    inputDb = processor.getInputLevelDb();
    hostBpm = processor.getHostBpm();
    tuningShown += (key.tuningCents - tuningShown) * 0.15f;
    ++frame;

    {
        const auto mask = scaleMask (key);
        float maxChroma = 1.0e-6f;
        for (auto c : key.chroma) maxChroma = jmax (maxChroma, c);
        const bool hearing = key.progress > 0.0f && inputDb > -60.0f;

        for (size_t pc = 0; pc < 12; ++pc)
        {
            scaleLevel[pc] += ((mask[pc] ? 1.0f : 0.0f) - scaleLevel[pc]) * 0.15f;
            tonicLevel[pc] += ((key.valid && (int) pc == key.tonic ? 1.0f : 0.0f) - tonicLevel[pc]) * 0.15f;
            const float h = hearing ? jlimit (0.0f, 1.0f, key.chroma[pc] / maxChroma) : 0.0f;
            heardLevel[pc] += (h * h - heardLevel[pc]) * 0.3f;
        }

        std::array<float, 24> target {};
        if (key.valid)
        {
            const int major = key.minor ? (key.tonic + 3) % 12 : key.tonic;
            const int seg = (major * 7) % 12;                    // posición en el círculo (C arriba)
            const int ring = key.minor ? 12 : 0, other = key.minor ? 0 : 12;
            target[(size_t) (ring + seg)] = 1.0f;
            target[(size_t) (ring + (seg + 1) % 12)] = 0.4f;
            target[(size_t) (ring + (seg + 11) % 12)] = 0.4f;
            target[(size_t) (other + seg)] = 0.4f;
        }
        for (size_t i = 0; i < 24; ++i)
            wheelLevel[i] += (target[i] - wheelLevel[i]) * 0.12f;
        validLevel += ((key.valid ? 1.0f : 0.0f) - validLevel) * 0.15f;
    }
    {
        // Acordes del archivo: al terminar un análisis nuevo se muestra la vista CHORDS
        const auto& fa = processor.getFileAnalyser();
        const bool ready = processor.isShowingFile() && fa.getState() == FileAnalyser::State::done;
        const String id = ready ? fa.getFileName() + String (fa.getDurationSeconds()) + String (processor.getTempoMultiplier()) : String();
        if (id != lastChordsId)
        {
            const bool newFile = ready && ! lastChordsId.startsWith (fa.getFileName());
            lastChordsId = id;
            chords = ready ? processor.getFileChords (chordsBpm) : std::vector<ChordDetector::Chord>();
            melody = ready ? processor.getFileMelody (chordsBpm) : std::vector<MelodyDetector::Note>();
            if (newFile && ! chords.empty() && viewMode == 0) setViewMode (1);
        }
        const bool showChordUi = (viewMode == 1 && ! chords.empty()) || (viewMode == 3 && ! melody.empty());
        dragMidi.setVisible (showChordUi);
        dragMidi.setActive (showChordUi);
        exportButton.setVisible (showChordUi);
    }
    liveButton.setVisible (processor.isShowingFile());
    const auto linkBounds = sourceBar.reduced (4.0f).withTrimmedRight (liveButton.isVisible() ? 136.0f : 72.0f);
    linkButton.setBounds (linkBounds.withLeft (linkBounds.getRight() - 70.0f).toNearestInt());
    updateLinkButton();
    repaint();
}

void EazyKeysPanel::drawText (Graphics& g, const String& text, Rectangle<float> r, Colour c, const Font& f, Justification j)
{
    g.setColour (c);
    g.setFont (f);
    g.drawText (text, r, j, false);
}

//==============================================================================
void EazyKeysPanel::paint (Graphics& g)
{
    drawBody (g);
    drawScreen (g, screen);
    drawSourceBar (g, sourceBar);
    drawAnalysisCard (g, analysisC);
    drawTempoCard (g, tempoC);
    drawWheelCard (g, wheelC);
    if (viewMode == 1)      drawChordsCard (g, pianoC);
    else if (viewMode == 2) drawGuitarCard (g, pianoC);
    else if (viewMode == 3) drawMelodyCard (g, pianoC);
    else                    drawPianoCard (g, pianoC);
    drawSidePanel (g, side);
}

void EazyKeysPanel::drawBody (Graphics& g)
{
    g.fillAll (theme().bodyBottom);

    g.saveState();

    g.setGradientFill (ColourGradient (theme().bodyTop, 0.0f, body.getY(), theme().bodyBottom, 0.0f, body.getBottom(), false));
    g.fillRect (body);

    // Franja de acento a la izquierda
    g.setGradientFill (ColourGradient (theme().pink, 0.0f, body.getY(), theme().orange, 0.0f, body.getBottom(), false));
    g.fillRect (body.withWidth (9.0f));

    g.restoreState();
}

void EazyKeysPanel::drawScreen (Graphics& g, Rectangle<float> r)
{
    // Bisel
    Path bezel;
    bezel.addRoundedRectangle (r.expanded (6.0f), 16.0f);
    drawCachedShadow (g, bezel, DropShadow (Colours::black.withAlpha (0.18f), 14, { 0, 4 }));
    g.setGradientFill (ColourGradient (theme().bezelTop, r.getX(), r.getY() - 6.0f, theme().bezelBottom, r.getX(), r.getBottom() + 6.0f, false));
    g.fillPath (bezel);

    Path scr;
    scr.addRoundedRectangle (r, 11.0f);
    g.saveState();
    g.reduceClipRegion (scr);

    auto left = r.withWidth (r.getWidth() * 0.55f);
    auto right = r.withTrimmedLeft (left.getWidth());
    const float breathe = 0.85f + 0.15f * std::sin ((float) frame * 0.05f);

    if (theme().vividScreen)
    {
        ColourGradient grad (theme().orange, r.getX(), r.getY(), theme().cyan, r.getRight(), r.getY(), false);
        grad.addColour (0.45, theme().pink);
        g.setGradientFill (grad);
        g.fillRect (r);
        g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.0f), 0.0f, r.getY(), Colours::black.withAlpha (0.28f), 0.0f, r.getBottom(), false));
        g.fillRect (r);
    }
    else
    {
    g.setColour (theme().screen);
    g.fillRect (r);

    radialGlow (g, { left.getCentreX(), r.getBottom() + 30.0f }, 210.0f,
                theme().pink.withAlpha ((key.valid ? 0.55f : 0.25f) * breathe));
    radialGlow (g, { right.getCentreX(), r.getBottom() + 30.0f }, 170.0f,
                theme().cyan.withAlpha ((tempo.valid ? 0.5f : 0.22f) * breathe));
    }

    // Reflejo superior
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.07f), 0.0f, r.getY(), Colours::transparentWhite, 0.0f, r.getY() + 40.0f, false));
    g.fillRect (r.withHeight (40.0f));

    g.setColour (Colours::white.withAlpha (0.12f));
    g.drawVerticalLine ((int) left.getRight(), r.getY() + 18.0f, r.getBottom() - 18.0f);

    drawKeyHalf (g, left);
    drawTempoHalf (g, right);

    g.restoreState();

    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (r, 11.0f, 1.0f);
}

void EazyKeysPanel::drawKeyHalf (Graphics& g, Rectangle<float> r)
{
    auto area = r.reduced (20.0f, 14.0f);
    auto header = area.removeFromTop (16.0f);
    drawText (g, "KEY", header, Colours::white.withAlpha (0.55f), EazyLookAndFeel::font (10.5f, true, 0.25f), Justification::centredLeft);
    if (key.valid)
    {
        // Código Camelot (p. ej. 8A)
        const String code = KeyDetector::camelot (key.tonic, key.minor);
        const auto f = EazyLookAndFeel::font (11.0f, true, 0.05f);
        const float w = GlyphArrangement::getStringWidth (f, code) + 14.0f;
        const Rectangle<float> badge (header.getX() + 40.0f, header.getY() - 2.0f, w, header.getHeight() + 4.0f);
        g.setColour (Colours::white.withAlpha (0.16f));
        g.fillRoundedRectangle (badge, badge.getHeight() * 0.5f);
        g.setColour (Colours::white.withAlpha (0.5f));
        g.drawRoundedRectangle (badge, badge.getHeight() * 0.5f, 1.0f);
        drawText (g, code, badge, Colours::white, f);
    }
    if (key.valid)
        drawText (g, String (roundToInt (key.confidence * 100.0f)) + "% match", header, Colours::white.withAlpha (0.45f),
                  EazyLookAndFeel::font (10.0f), Justification::centredRight);

    auto main = area.removeFromTop (78.0f);
    if (key.valid)
    {
        const bool flats = KeyDetector::keyPrefersFlats (key.tonic, key.minor);
        const String tonic = KeyDetector::noteName (key.tonic, flats);
        const String mode = key.minor ? "minor" : "major";

        const auto big = EazyLookAndFeel::font (62.0f, true);
        const auto small = EazyLookAndFeel::font (28.0f);
        const float w1 = GlyphArrangement::getStringWidth (big, tonic);
        const float w2 = GlyphArrangement::getStringWidth (small, mode);
        const float total = w1 + 10.0f + w2;
        const float x0 = main.getCentreX() - total * 0.5f;

        drawText (g, tonic, { x0, main.getY(), w1 + 4.0f, main.getHeight() }, Colours::white, big, Justification::centredLeft);
        drawText (g, mode, { x0 + w1 + 10.0f, main.getY() + 14.0f, w2 + 4.0f, main.getHeight() - 14.0f },
                  Colours::white.withAlpha (0.8f), small, Justification::centredLeft);
    }
    else
    {
        String msg;
        if (processor.isShowingFile())
        {
            const auto st = processor.getFileAnalyser().getState();
            msg = st == FileAnalyser::State::running ? "analysing..." : st == FileAnalyser::State::failed ? "can't read file" : "no clear key";
        }
        else
            msg = listenButton.getToggleState() ? (key.progress > 0.0f ? "listening..." : "play some audio") : "off";
        drawText (g, msg, main, Colours::white.withAlpha (0.5f), EazyLookAndFeel::font (22.0f));
    }

    // Cromagrama: 12 columnas con la nota debajo
    area.removeFromTop (4.0f);
    auto bars = area;
    const auto mask = scaleMask (key);
    const bool flats = key.valid && KeyDetector::keyPrefersFlats (key.tonic, key.minor);
    const float slot = bars.getWidth() / 12.0f;

    for (int i = 0; i < 12; ++i)
    {
        auto col = Rectangle<float> (bars.getX() + slot * (float) i, bars.getY(), slot, bars.getHeight()).reduced (3.0f, 0.0f);
        auto label = col.removeFromBottom (12.0f);
        const float v = jlimit (0.0f, 1.0f, key.chroma[(size_t) i]);
        const bool tonic = key.valid && i == key.tonic;
        const auto hi = theme().vividScreen ? Colours::white : theme().pink;

        g.setColour (Colours::white.withAlpha (theme().vividScreen ? 0.15f : 0.06f));
        g.fillRoundedRectangle (col, 2.0f);
        g.setColour (tonic ? hi : mask[(size_t) i] ? Colours::white.withAlpha (theme().vividScreen ? 0.6f : 0.75f) : Colours::white.withAlpha (0.22f));
        g.fillRoundedRectangle (col.withTrimmedTop (col.getHeight() * (1.0f - v)), 2.0f);

        drawText (g, KeyDetector::noteName (i, flats), label,
                  tonic ? hi : Colours::white.withAlpha (mask[(size_t) i] ? 0.85f : 0.35f),
                  EazyLookAndFeel::font (8.5f, tonic));
    }
}

void EazyKeysPanel::drawTempoHalf (Graphics& g, Rectangle<float> r)
{
    auto area = r.reduced (20.0f, 14.0f);
    auto header = area.removeFromTop (16.0f);
    drawText (g, "TEMPO", header, Colours::white.withAlpha (0.55f), EazyLookAndFeel::font (10.5f, true, 0.25f), Justification::centredLeft);
    if (tempo.valid)
        drawText (g, String (roundToInt (tempo.confidence * 100.0f)) + "% match", header, Colours::white.withAlpha (0.45f),
                  EazyLookAndFeel::font (10.0f), Justification::centredRight);

    auto main = area.removeFromTop (78.0f);
    const float mult = processor.getTempoMultiplier();

    if (tempo.valid)
    {
        const String bpm = String (tempo.bpm * mult, 1);
        const auto big = EazyLookAndFeel::font (62.0f, true);
        const auto small = EazyLookAndFeel::font (18.0f);
        const float w1 = GlyphArrangement::getStringWidth (big, bpm);
        const float w2 = GlyphArrangement::getStringWidth (small, "BPM");
        const float x0 = main.getCentreX() - (w1 + 8.0f + w2) * 0.5f;
        drawText (g, bpm, { x0, main.getY(), w1 + 4.0f, main.getHeight() }, Colours::white, big, Justification::centredLeft);
        drawText (g, "BPM", { x0 + w1 + 8.0f, main.getY() + 22.0f, w2 + 4.0f, main.getHeight() - 22.0f },
                  Colours::white.withAlpha (0.8f), small, Justification::centredLeft);
    }
    else
    {
        String msg;
        if (processor.isShowingFile())
        {
            const auto st = processor.getFileAnalyser().getState();
            msg = st == FileAnalyser::State::running ? "analysing..." : st == FileAnalyser::State::failed ? "can't read file" : "no clear beat";
        }
        else
            msg = listenButton.getToggleState() ? (tempo.progress > 0.0f ? "counting..." : "play some audio") : "off";
        drawText (g, msg, main, Colours::white.withAlpha (0.5f), EazyLookAndFeel::font (22.0f));
    }

    // Línea inferior: progreso o información del DAW
    area.removeFromTop (8.0f);
    auto info = area.removeFromTop (16.0f);
    if (! tempo.valid)
    {
        auto bar = info.withSizeKeepingCentre (info.getWidth() * 0.8f, 4.0f);
        g.setColour (Colours::white.withAlpha (0.1f));
        g.fillRoundedRectangle (bar, 2.0f);
        g.setColour (theme().cyan);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * tempo.progress), 2.0f);
    }
    else
    {
        String text = "rounded  " + String (roundToInt (tempo.bpm * mult));
        if (std::abs (mult - 1.0f) > 0.01f)
            text += String (CharPointer_UTF8 ("   \xc2\xb7   ")) + String (mult > 1.0f ? CharPointer_UTF8 ("\xc3\x97") : CharPointer_UTF8 ("\xc3\xb7"))
                  + String (mult > 1.0f ? mult : 1.0f / mult, 0);
        drawText (g, text, info, Colours::white.withAlpha (0.55f), EazyLookAndFeel::font (11.0f));
    }
}

void EazyKeysPanel::drawAnalysisCard (Graphics& g, Rectangle<float> r)
{
    EazyLookAndFeel::drawCard (g, r, "ANALYSIS");

    const float labelY = r.getY() + 106.0f;
    const auto memC = memoryKnob.getBounds().toFloat().getCentreX();
    const auto thrC = thresholdKnob.getBounds().toFloat().getCentreX();

    drawText (g, "MEMORY",    { memC - 40.0f, labelY, 80.0f, 14.0f }, theme().textDark, EazyLookAndFeel::font (10.0f, true, 0.12f));
    drawText (g, "THRESHOLD", { thrC - 40.0f, labelY, 80.0f, 14.0f }, theme().textDark, EazyLookAndFeel::font (10.0f, true, 0.12f));

    EazyLookAndFeel::drawValueBox (g, { memC - 32.0f, labelY + 18.0f, 64.0f, 22.0f }, memoryKnob.getTextFromValue (memoryKnob.getValue()));
    EazyLookAndFeel::drawValueBox (g, { thrC - 32.0f, labelY + 18.0f, 64.0f, 22.0f }, thresholdKnob.getTextFromValue (thresholdKnob.getValue()));

    // LED de señal: se enciende cuando la entrada supera el umbral
    const bool signal = inputDb > (float) thresholdKnob.getValue();
    const Rectangle<float> led (r.getRight() - 22.0f, r.getY() + 11.0f, 8.0f, 8.0f);
    if (signal)
    {
        g.setColour (theme().cyan.withAlpha (0.35f));
        g.fillEllipse (led.expanded (3.0f));
    }
    g.setColour (signal ? theme().cyan : theme().ledOff);
    g.fillEllipse (led);
}

void EazyKeysPanel::drawTempoCard (Graphics& g, Rectangle<float> r)
{
    EazyLookAndFeel::drawCard (g, r, "TEMPO");

    drawText (g, "DAW", { r.getX(), r.getY() + 82.0f, r.getWidth(), 14.0f }, theme().textDark, EazyLookAndFeel::font (10.0f, true, 0.12f));
    EazyLookAndFeel::drawValueBox (g, { r.getCentreX() - 38.0f, r.getY() + 100.0f, 76.0f, 22.0f },
                                   hostBpm > 0.0 ? String (hostBpm, 1) : String ("--"));

    String diff = " ";
    if (hostBpm > 0.0 && tempo.valid)
    {
        const double d = tempo.bpm * processor.getTempoMultiplier() - hostBpm;
        diff = std::abs (d) < 0.5 ? String ("in sync") : ((d > 0 ? "+" : "") + String (d, 1) + " vs DAW");
    }
    drawText (g, diff, { r.getX(), r.getBottom() - 26.0f, r.getWidth(), 14.0f }, theme().textMid, EazyLookAndFeel::font (10.0f));
}

//==============================================================================
namespace
{
    // Grados de la escala: true = acorde menor, 2 = disminuido
    struct Degree { int semis; int quality; const char* roman; }; // quality: 0 mayor, 1 menor, 2 disminuido
    const Degree majorDegrees[7] = { { 0, 0, "I" }, { 2, 1, "ii" }, { 4, 1, "iii" }, { 5, 0, "IV" }, { 7, 0, "V" }, { 9, 1, "vi" }, { 11, 2, "vii" } };
    const Degree minorDegrees[7] = { { 0, 1, "i" }, { 2, 2, "ii" }, { 3, 0, "III" }, { 5, 1, "iv" }, { 7, 1, "v" }, { 8, 0, "VI" }, { 10, 0, "VII" } };
}

void EazyKeysPanel::drawWheelCard (Graphics& g, Rectangle<float> r)
{
    EazyLookAndFeel::drawCard (g, r, "KEY WHEEL");

    const Point<float> c (r.getCentreX(), r.getY() + 92.0f);
    const float rOut = 60.0f, rMid = 39.0f, rIn = 21.0f;
    const float step = MathConstants<float>::twoPi / 12.0f;

    // Fondo de los anillos
    drawCachedShadow (g, [&] { Path p; p.addEllipse (Rectangle<float> (rOut * 2.0f, rOut * 2.0f).withCentre (c)); return p; }(), DropShadow (Colours::black.withAlpha (0.25f), 8, { 0, 2 }));

    for (int ring = 0; ring < 2; ++ring)
    {
        const float outer = ring == 0 ? rOut : rMid, inner = ring == 0 ? rMid : rIn;
        for (int seg = 0; seg < 12; ++seg)
        {
            const float a0 = (float) seg * step - step * 0.5f;
            const float lvl = wheelLevel[(size_t) (ring * 12 + seg)];

            Path p;
            p.addPieSegment (Rectangle<float> (outer * 2.0f, outer * 2.0f).withCentre (c), a0 + 0.012f, a0 + step - 0.012f, inner / outer);
            const Colour base = theme().cardBottom.interpolatedWith (theme().textMid, ring == 0 ? 0.30f : 0.15f);
            g.setColour (base.interpolatedWith (theme().pink, lvl));
            g.fillPath (p);

            if (lvl > 0.9f)
            {
                g.setColour (theme().pink.brighter (0.4f).withAlpha (0.6f + 0.3f * std::sin ((float) frame * 0.12f)));
                g.strokePath (p, PathStrokeType (1.4f));
            }

            const int majorPc = (seg * 7) % 12;
            const int pc = ring == 0 ? majorPc : (majorPc + 9) % 12;
            String label = KeyDetector::noteName (pc, seg >= 7); // nombres habituales del círculo: F#, Db, Ab...
            if (ring == 1) label << "m";
            const float mid = a0 + step * 0.5f;
            const float rad = (outer + inner) * 0.5f;
            const Point<float> tp (c.x + rad * std::sin (mid), c.y - rad * std::cos (mid));
            const Colour tc = lvl > 0.35f ? Colours::white : theme().textDark.withAlpha (ring == 0 ? 0.9f : 0.75f);
            drawText (g, label, Rectangle<float> (24.0f, 12.0f).withCentre (tp), tc,
                      EazyLookAndFeel::font (ring == 0 ? 9.0f : 7.5f, lvl > 0.35f || ring == 0));
        }
    }

    // Centro: código Camelot
    auto hub = Rectangle<float> (rIn * 2.0f - 4.0f, rIn * 2.0f - 4.0f).withCentre (c);
    g.setColour (theme().valueBox);
    g.fillEllipse (hub);
    drawText (g, key.valid ? KeyDetector::camelot (key.tonic, key.minor) : String ("--"), hub, Colours::white, EazyLookAndFeel::font (11.0f, true));
}

void EazyKeysPanel::drawPianoCard (Graphics& g, Rectangle<float> r)
{
    String title = "SCALE PIANO";
    if (key.valid)
        title << "  " << String (CharPointer_UTF8 ("\xc2\xb7")) << "  " << KeyDetector::keyName (key.tonic, key.minor).toUpperCase();
    drawCardTitle (g, r, title);

    static const int whites[7] = { 0, 2, 4, 5, 7, 9, 11 };
    static const int blacks[5] = { 1, 3, 6, 8, 10 };
    static const float blackPos[5] = { 1.0f, 2.0f, 4.0f, 5.0f, 6.0f };
    const bool flats = key.valid && KeyDetector::keyPrefersFlats (key.tonic, key.minor);

    auto kb = Rectangle<float> (r.getX() + 12.0f, r.getY() + 34.0f, r.getWidth() - 24.0f, 72.0f);
    Path outline;
    outline.addRoundedRectangle (kb, 4.0f);
    drawCachedShadow (g, outline, DropShadow (Colours::black.withAlpha (0.2f), 6, { 0, 2 }));

    const float w = kb.getWidth() / 14.0f;
    auto keyColour = [&] (int pc, bool black)
    {
        const auto i = (size_t) pc;
        const Colour outWhite = theme().keyWhite.interpolatedWith (theme().textMid, 0.55f * validLevel);
        Colour c = black ? theme().keyBlack.interpolatedWith (theme().keyScaleBlack, scaleLevel[i])
                         : outWhite.interpolatedWith (theme().keyScaleWhite, scaleLevel[i]);
        return c.interpolatedWith (theme().pink, tonicLevel[i]);
    };
    // Nombre de la nota dentro de la tecla (solo las de la escala)
    auto noteLabel = [&] (Rectangle<float> k, int pc, bool black)
    {
        const float lvl = scaleLevel[(size_t) pc];
        if (! key.valid || lvl < 0.05f) return;
        const bool tonic = pc == key.tonic;
        const Colour c = (tonic || black) ? Colours::white : theme().keyBlack.withAlpha (0.75f);
        drawText (g, KeyDetector::noteName (pc, flats), k.removeFromBottom (black ? 11.0f : 13.0f), c.withMultipliedAlpha (lvl),
                  EazyLookAndFeel::font (black ? 6.5f : 8.0f, true));
    };
    auto heardDot = [&] (Rectangle<float> k, int pc)
    {
        const float h = heardLevel[(size_t) pc];
        if (h < 0.05f) return;
        const bool black = k.getHeight() < kb.getHeight() * 0.9f;
        auto d = Rectangle<float> (k.getWidth() * 0.5f, k.getWidth() * 0.5f)
                     .withCentre ({ k.getCentreX(), black ? k.getBottom() - k.getWidth() * 0.5f - 11.0f : kb.getY() + kb.getHeight() * 0.72f });
        radialGlow (g, d.getCentre(), d.getWidth() * 1.4f, theme().cyan.withAlpha (0.45f * h));
        g.setColour (theme().cyan.withAlpha (h));
        g.fillEllipse (d);
    };

    for (int oct = 0; oct < 2; ++oct)
        for (int i = 0; i < 7; ++i)
        {
            const int pc = whites[i];
            auto k = Rectangle<float> (kb.getX() + w * (float) (oct * 7 + i), kb.getY(), w, kb.getHeight()).reduced (0.6f, 0.0f);
            g.setColour (keyColour (pc, false));
            g.fillRoundedRectangle (k, 3.0f);
            g.setColour (Colours::black.withAlpha (0.12f));
            g.drawRoundedRectangle (k, 3.0f, 0.8f);
            heardDot (k, pc);
            noteLabel (k, pc, false);
        }
    for (int oct = 0; oct < 2; ++oct)
        for (int i = 0; i < 5; ++i)
        {
            const int pc = blacks[i];
            auto k = Rectangle<float> (w * 0.6f, kb.getHeight() * 0.6f).withPosition (kb.getX() + w * ((float) oct * 7.0f + blackPos[i]) - w * 0.3f, kb.getY());
            g.setColour (keyColour (pc, true));
            g.fillRoundedRectangle (k, 2.5f);
            heardDot (k, pc);
            noteLabel (k, pc, true);
        }

    // Acordes de la tonalidad
    auto row = Rectangle<float> (r.getX() + 12.0f, r.getBottom() - 42.0f, r.getWidth() - 24.0f, 30.0f);
    const float pw = row.getWidth() / 7.0f;
    for (int d = 0; d < 7; ++d)
    {
        auto pr = Rectangle<float> (row.getX() + pw * (float) d, row.getY(), pw, row.getHeight()).reduced (2.0f, 0.0f);
        String chord = "--", roman = "";
        bool tonic = false;
        if (key.valid)
        {
            const auto& deg = (key.minor ? minorDegrees : majorDegrees)[d];
            chord = KeyDetector::noteName ((key.tonic + deg.semis) % 12, flats) + (deg.quality == 1 ? "m" : deg.quality == 2 ? "dim" : "");
            roman = String (deg.roman) + (deg.quality == 2 ? String (CharPointer_UTF8 ("\xc2\xb0")) : String());
            tonic = d == 0;
        }
        EazyLookAndFeel::drawPill (g, pr.withHeight (18.0f), chord, tonic, theme().pink);
        drawText (g, roman, { pr.getX(), pr.getY() + 18.0f, pr.getWidth(), 12.0f }, theme().textMid, EazyLookAndFeel::font (8.0f, true));
    }
}

void EazyKeysPanel::drawSidePanel (Graphics& g, Rectangle<float> r)
{
    g.saveState();
    g.setGradientFill (ColourGradient (theme().sideTop, r.getX(), r.getY(), theme().sideBottom, r.getX(), r.getBottom(), false));
    g.fillRect (r);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRect (r.withWidth (1.5f));
    g.restoreState();

    // Título: EAZY (fino) + KEYS (negrita)
    const auto thin = EazyLookAndFeel::font (30.0f, false, 0.02f);
    const auto bold = EazyLookAndFeel::font (30.0f, true, 0.02f);
    const float w1 = GlyphArrangement::getStringWidth (thin, "EAZY");
    const float w2 = GlyphArrangement::getStringWidth (bold, "KEYS");
    const float x0 = r.getCentreX() - (w1 + w2) * 0.5f;
    drawText (g, "EAZY", { x0, 34.0f, w1 + 2.0f, 36.0f }, theme().sideText.withAlpha (0.92f), thin, Justification::centredLeft);
    drawText (g, "KEYS", { x0 + w1, 34.0f, w2 + 2.0f, 36.0f }, theme().sideText, bold, Justification::centredLeft);
    drawText (g, CharPointer_UTF8 ("KEY \xc2\xb7 SCALE \xc2\xb7 TEMPO"), { r.getX(), 70.0f, r.getWidth(), 14.0f },
              theme().pink, EazyLookAndFeel::font (9.0f, true, 0.2f));

    drawText (g, "LISTEN", { r.getX(), 176.0f, r.getWidth(), 14.0f }, theme().sideText.withAlpha (0.85f), EazyLookAndFeel::font (10.5f, true, 0.2f));

    // Conector vertical
    g.setColour (theme().sideText.withAlpha (0.15f));
    g.drawVerticalLine ((int) r.getCentreX(), 194.0f, 214.0f);

    drawText (g, "TUNING", { r.getX(), 218.0f, r.getWidth(), 14.0f }, theme().sideText.withAlpha (0.85f), EazyLookAndFeel::font (10.5f, true, 0.2f));
    const double refHz = 440.0 * std::pow (2.0, tuningShown / 1200.0);
    EazyLookAndFeel::drawValueBox (g, { r.getCentreX() - 46.0f, 238.0f, 92.0f, 26.0f },
                                   key.valid || key.progress > 0.0f ? String (refHz, 1) + " Hz" : String ("440.0 Hz"));
    drawText (g, "A4  " + String (tuningShown >= 0 ? "+" : "") + String (tuningShown, 1) + " cents",
              { r.getX(), 268.0f, r.getWidth(), 14.0f }, theme().sideText.withAlpha (0.5f), EazyLookAndFeel::font (10.0f));

    // Leyenda de la rueda y el piano
    {
        const float lx = r.getX() + 34.0f;
        float ly = 420.0f;
        drawText (g, "PIANO", { r.getX(), ly - 22.0f, r.getWidth(), 14.0f }, theme().sideText.withAlpha (0.85f), EazyLookAndFeel::font (10.5f, true, 0.2f));
        const std::pair<Colour, const char*> items[] = { { theme().keyScaleWhite, "IN SCALE" }, { theme().pink, "TONIC" },
                                                         { theme().keyWhite.interpolatedWith (theme().textMid, 0.55f), "OUT OF SCALE" }, { theme().cyan, "HEARD NOW" } };
        for (int i = 0; i < 4; ++i)
        {
            auto sw = Rectangle<float> (lx, ly + 2.0f, 12.0f, 12.0f);
            g.setColour (items[i].first);
            if (i == 3) g.fillEllipse (sw.reduced (1.0f)); else g.fillRoundedRectangle (sw, 3.0f);
            drawText (g, items[i].second, { lx + 20.0f, ly, 120.0f, 16.0f }, theme().sideText.withAlpha (0.7f), EazyLookAndFeel::font (9.5f, true, 0.1f), Justification::centredLeft);
            ly += 22.0f;
        }
    }

    drawText (g, "EAZY AUDIO", { r.getX(), r.getBottom() - 38.0f, r.getWidth(), 14.0f }, theme().sideText.withAlpha (0.6f), EazyLookAndFeel::font (10.0f, true, 0.3f));
    drawText (g, "v" JucePlugin_VersionString, { r.getX(), r.getBottom() - 24.0f, r.getWidth(), 12.0f }, theme().sideText.withAlpha (0.35f), EazyLookAndFeel::font (9.0f));
}

//==============================================================================
void EazyKeysPanel::drawSourceBar (Graphics& g, Rectangle<float> r)
{
    const float rad = r.getHeight() * 0.5f;

    // Pista hundida
    g.setColour (theme().cardEdge);
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), rad);
    g.setGradientFill (ColourGradient (theme().bodyBottom.darker (0.12f), 0.0f, r.getY(), theme().bodyTop.darker (0.03f), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, rad);
    g.setColour (Colours::black.withAlpha (0.12f));
    g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);

    const auto& fa = processor.getFileAnalyser();
    const bool fileMode = processor.isShowingFile();
    const auto st = fa.getState();

    auto textArea = r.withTrimmedLeft (14.0f).withTrimmedRight (liveButton.isVisible() ? 216.0f : 156.0f);

    if (fileMode && st == FileAnalyser::State::running)
    {
        auto fill = r.reduced (3.0f);
        fill.setWidth (jmax (fill.getHeight(), fill.getWidth() * fa.getProgress()));
        g.setColour (theme().pink.withAlpha (0.25f));
        g.fillRoundedRectangle (fill, fill.getHeight() * 0.5f);
    }

    // Punto de estado
    const auto dotC = fileMode ? theme().pink : theme().cyan;
    auto dot = textArea.removeFromLeft (10.0f).withSizeKeepingCentre (8.0f, 8.0f);
    g.setColour (dotC.withAlpha (0.3f));
    g.fillEllipse (dot.expanded (3.0f));
    g.setColour (dotC);
    g.fillEllipse (dot);
    textArea.removeFromLeft (8.0f);

    String label, detail;
    if (! fileMode)
    {
        label = "LIVE INPUT";
        detail = "drop an audio file here to analyse it";
    }
    else
    {
        const String name = fa.getFileName();
        if (st == FileAnalyser::State::running)
        {
            label = "ANALYSING";
            detail = name + "  " + String (roundToInt (fa.getProgress() * 100.0f)) + "%";
        }
        else if (st == FileAnalyser::State::failed)
        {
            label = "ERROR";
            detail = "can't read " + name;
        }
        else
        {
            const int secs = roundToInt (fa.getDurationSeconds());
            label = "FILE";
            detail = name + "   " + String (secs / 60) + ":" + String (secs % 60).paddedLeft ('0', 2);
        }
    }

    const auto bold = EazyLookAndFeel::font (10.5f, true, 0.15f);
    const float lw = GlyphArrangement::getStringWidth (bold, label) + 10.0f;
    drawText (g, label, textArea.removeFromLeft (lw), theme().textDark, bold, Justification::centredLeft);
    drawText (g, detail, textArea, theme().textMid, EazyLookAndFeel::font (11.0f), Justification::centredLeft);
}

void EazyKeysPanel::paintOverChildren (Graphics& g)
{
    if (! dragging)
        return;

    auto r = getLocalBounds().toFloat();
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRect (r);

    auto zone = r.reduced (40.0f);
    Path border;
    border.addRoundedRectangle (zone, 18.0f);
    const float dashes[] = { 10.0f, 7.0f };
    Path dashed;
    PathStrokeType (2.5f).createDashedStroke (dashed, border, dashes, 2);
    g.setColour (theme().pink);
    g.fillPath (dashed);

    drawText (g, "DROP TO ANALYSE", zone.withTrimmedBottom (30.0f), Colours::white, EazyLookAndFeel::font (28.0f, true, 0.15f));
    drawText (g, CharPointer_UTF8 ("key  \xc2\xb7  scale  \xc2\xb7  BPM  \xc2\xb7  tuning"), zone.withTrimmedTop (40.0f), Colours::white.withAlpha (0.7f), EazyLookAndFeel::font (13.0f));
}

bool EazyKeysPanel::isInterestedInFileDrag (const StringArray& files)
{
    for (auto& f : files)
        if (FileAnalyser::isSupportedFile (f))
            return true;
    return false;
}

void EazyKeysPanel::filesDropped (const StringArray& files, int, int)
{
    dragging = false;
    for (auto& f : files)
        if (FileAnalyser::isSupportedFile (f))
        {
            processor.analyseFile (File (f));
            break;
        }
    repaint();
}

void EazyKeysPanel::drawChordsCard (Graphics& g, Rectangle<float> r)
{
    const bool flats = key.valid && KeyDetector::keyPrefersFlats (key.tonic, key.minor);
    String title = "MIDI CHORDS";
    if (! chords.empty())
        title << "  " << String (CharPointer_UTF8 ("\xc2\xb7")) << "  " << progressionNames (6).joinIntoString ("  ");
    drawCardTitle (g, r, title);

    auto tl = Rectangle<float> (r.getX() + 12.0f, r.getY() + 32.0f, r.getWidth() - 24.0f, 72.0f);
    g.setColour (theme().screen);
    g.fillRoundedRectangle (tl, 6.0f);

    if (chords.empty())
    {
        drawEmptyHint (g, r, tl, "chords");
        return;
    }

    // Ventana de tiempo: todo el sample (máx. 16 compases)
    double endBeat = 0;
    for (auto& c : chords) endBeat = jmax (endBeat, c.startBeat + c.lengthBeats);
    endBeat = jmin (64.0, std::ceil (endBeat / 4.0) * 4.0);
    const float x0 = tl.getX() + 4.0f, xw = tl.getWidth() - 8.0f;
    auto xAt = [&] (double beat) { return x0 + (float) (beat / endBeat) * xw; };

    for (int b = 0; b <= (int) endBeat; ++b)
    {
        const bool bar = b % 4 == 0;
        g.setColour (Colours::white.withAlpha (bar ? 0.16f : 0.05f));
        g.drawVerticalLine ((int) xAt (b), tl.getY() + 3.0f, tl.getBottom() - 3.0f);
    }

    const Colour cols[2] = { theme().pink, theme().cyan };
    const auto voiced = ChordDetector::voicings (chords);
    int idx = 0;
    for (auto& c : chords)
    {
        const auto& notes = voiced[(size_t) idx];
        if (c.startBeat >= endBeat) break;
        auto blk = Rectangle<float> (xAt (c.startBeat), tl.getY() + 4.0f,
                                     xAt (jmin (endBeat, c.startBeat + c.lengthBeats)) - xAt (c.startBeat), tl.getHeight() - 8.0f).reduced (1.0f, 0.0f);
        const Colour col = cols[idx++ % 2];
        g.setGradientFill (ColourGradient (col.withAlpha (0.42f), blk.getX(), blk.getY(), col.withAlpha (0.16f), blk.getX(), blk.getBottom(), false));
        g.fillRoundedRectangle (blk, 4.0f);
        g.setColour (col.withAlpha (0.85f));
        g.drawRoundedRectangle (blk, 4.0f, 1.0f);

        // Notas del acorde como en un piano roll (de E2 a C6)
        auto notesArea = blk.withTrimmedTop (18.0f).reduced (3.0f, 3.0f);
        for (int n : notes)
        {
            const float y = jmap ((float) n, 38.0f, 80.0f, notesArea.getBottom() - 2.0f, notesArea.getY());
            g.setColour (Colours::white.withAlpha (0.85f));
            g.fillRoundedRectangle (notesArea.getX(), y - 1.4f, notesArea.getWidth(), 2.8f, 1.2f);
        }
        if (blk.getWidth() > 18.0f)
            drawText (g, c.name (flats), blk.withHeight (17.0f).reduced (2.0f, 0.0f), Colours::white,
                      EazyLookAndFeel::font (blk.getWidth() > 44.0f ? 11.0f : 8.5f, true));
    }

    // Información a la derecha de los botones
    double total = 0; for (auto& c : chords) total = jmax (total, c.startBeat + c.lengthBeats);
    const String info = String (chords.size()) + (chords.size() == 1 ? " chord  " : " chords  ") + String (CharPointer_UTF8 ("\xc2\xb7")) + "  "
                        + String (std::ceil (total / 4.0 - 0.01), 0) + " bars  " + String (CharPointer_UTF8 ("\xc2\xb7")) + "  "
                        + String (chordsBpm, 1) + " BPM";
    drawText (g, info, Rectangle<float> (r.getX() + 282.0f, r.getBottom() - 40.0f, r.getWidth() - 292.0f, 30.0f),
              theme().textMid, EazyLookAndFeel::font (9.5f, true), Justification::centredRight);
}

void EazyKeysPanel::setViewMode (int m)
{
    viewMode = jlimit (0, 3, m);
    scaleTab.getProperties().set ("active", viewMode == 0);
    midiTab.getProperties().set ("active", viewMode == 1);
    guitarTab.getProperties().set ("active", viewMode == 2);
    melodyTab.getProperties().set ("active", viewMode == 3);
    for (auto* t : { &scaleTab, &midiTab, &guitarTab, &melodyTab }) t->repaint();
    const bool mel = viewMode == 3;
    dragMidi.setTooltip (String ("Drag the ") + (mel ? "melody" : "chords")
                         + " as MIDI straight into FL Studio's piano roll, an Ableton track, a Logic Pro track or any DAW.");
    exportButton.setTooltip (String ("Save the ") + (mel ? "melody" : "chords") + " as a MIDI file (.mid).");
    repaint();
}

void EazyKeysPanel::drawCardTitle (Graphics& g, Rectangle<float> r, const String& title)
{
    EazyLookAndFeel::drawCard (g, r, {});
    g.setColour (theme().textDark);
    g.setFont (EazyLookAndFeel::font (11.0f, true, 0.16f));
    g.drawText (title, Rectangle<float> (r.getX() + 16.0f, r.getY(), r.getWidth() - 16.0f - 4.0f * tabWidth - 18.0f, 32.0f),
                Justification::centredLeft, true);
}

StringArray EazyKeysPanel::progressionNames (int maxNames) const
{
    const bool flats = key.valid && KeyDetector::keyPrefersFlats (key.tonic, key.minor);
    StringArray names;   // la progresión, sin repetir el loop
    for (auto& c : chords)
    {
        if (names.size() >= maxNames) break;
        const auto n = c.name (flats);
        if (names.size() >= 2 && names[0] == n) break;
        if (names.isEmpty() || names[names.size() - 1] != n) names.add (n);
    }
    return names;
}

void EazyKeysPanel::drawGuitarCard (Graphics& g, Rectangle<float> r)
{
    const bool flats = key.valid && KeyDetector::keyPrefersFlats (key.tonic, key.minor);
    // Acordes distintos, en el orden en que aparecen
    std::vector<const ChordDetector::Chord*> list;
    for (auto& c : chords)
    {
        bool seen = false;
        for (auto* l : list) seen = seen || (l->root == c.root && l->quality == c.quality && l->bass == c.bass);
        if (! seen) list.push_back (&c);
        if (list.size() >= 6) break;
    }
    String title = "GUITAR CHORDS";
    if (! list.empty())
        title << "  " << String (CharPointer_UTF8 ("\xc2\xb7")) << "  " << progressionNames (6).joinIntoString ("  ");
    drawCardTitle (g, r, title);

    auto area = Rectangle<float> (r.getX() + 12.0f, r.getY() + 30.0f, r.getWidth() - 24.0f, r.getHeight() - 38.0f);
    if (list.empty())
    {
        drawText (g, "drop a sample or loop here", area.withTrimmedBottom (40.0f).withTrimmedTop (16.0f), theme().textDark, EazyLookAndFeel::font (13.0f, true));
        drawText (g, "to see its chords as guitar chord diagrams", area.withTrimmedTop (50.0f).withTrimmedBottom (20.0f), theme().textMid, EazyLookAndFeel::font (10.0f));
        return;
    }

    const float slotW = jmin (80.0f, area.getWidth() / (float) list.size());
    auto slots = area.withSizeKeepingCentre (slotW * (float) list.size(), area.getHeight());
    for (auto* c : list)
    {
        auto slot = slots.removeFromLeft (slotW);
        const auto shape = GuitarChords::shapeFor (c->root, c->quality);

        drawText (g, c->name (flats), slot.removeFromTop (16.0f), theme().textDark, EazyLookAndFeel::font (12.0f, true));

        int maxF = 0, minF = 99;
        for (int f : shape.frets) { maxF = jmax (maxF, f); if (f > 0) minF = jmin (minF, f); }
        const int startFret = maxF <= 4 ? 1 : minF;
        const int numFrets = 4;
        const float sx = 11.0f, fy = 18.0f;
        const float gx = slot.getCentreX() - sx * 2.5f + 4.0f, gy = slot.getY() + 11.0f;

        // x / o encima de la cejuela
        for (int s = 0; s < 6; ++s)
        {
            const float x = gx + sx * (float) s;
            const int f = shape.frets[(size_t) s];
            if (f < 0)
                drawText (g, "x", { x - 5.0f, gy - 12.0f, 10.0f, 10.0f }, theme().textMid, EazyLookAndFeel::font (9.0f, true));
            else if (f == 0)
            {
                g.setColour (theme().textMid);
                g.drawEllipse (x - 2.8f, gy - 9.5f, 5.6f, 5.6f, 1.0f);
            }
        }
        // rejilla
        g.setColour (theme().textMid.withAlpha (0.7f));
        for (int s = 0; s < 6; ++s)
            g.fillRect (gx + sx * (float) s - 0.5f, gy, 1.0f, fy * numFrets);
        for (int f = 0; f <= numFrets; ++f)
            g.fillRect (gx, gy + fy * (float) f - 0.5f, sx * 5.0f, 1.0f);
        if (startFret == 1)
        {
            g.setColour (theme().textDark);
            g.fillRect (gx - 0.5f, gy - 2.5f, sx * 5.0f + 1.0f, 3.0f);   // cejuela
        }
        else
            drawText (g, String (startFret) + "fr", { gx - 26.0f, gy + 2.0f, 20.0f, 12.0f }, theme().textMid,
                      EazyLookAndFeel::font (8.5f, true), Justification::centredRight);

        // cejilla
        if (shape.barre > 0)
        {
            const float y = gy + fy * ((float) (shape.barre - startFret) + 0.5f);
            g.setColour (theme().textDark);
            g.fillRoundedRectangle (gx + sx * (float) shape.barreFrom - 4.5f, y - 4.5f,
                                    sx * (float) (shape.barreTo - shape.barreFrom) + 9.0f, 9.0f, 4.5f);
        }
        // dedos (la tónica en color)
        for (int s = 0; s < 6; ++s)
        {
            const int f = shape.frets[(size_t) s];
            if (f <= 0 || f == shape.barre) continue;
            const float x = gx + sx * (float) s, y = gy + fy * ((float) (f - startFret) + 0.5f);
            const bool isRoot = (GuitarChords::openStrings[s] + f) % 12 == c->root;
            g.setColour (isRoot ? theme().pink : theme().textDark);
            g.fillEllipse (x - 4.3f, y - 4.3f, 8.6f, 8.6f);
        }
        // tónica al aire o bajo la cejilla: anillo de color
        for (int s = 0; s < 6; ++s)
        {
            const int f = shape.frets[(size_t) s];
            if (f < 0 || (f > 0 && f != shape.barre)) continue;
            if ((GuitarChords::openStrings[s] + f) % 12 != c->root) continue;
            const float x = gx + sx * (float) s;
            const float y = f == 0 ? gy - 6.7f : gy + fy * ((float) (f - startFret) + 0.5f);
            g.setColour (theme().pink);
            g.drawEllipse (x - 3.6f, y - 3.6f, 7.2f, 7.2f, 1.6f);
        }
    }
}

void EazyKeysPanel::drawEmptyHint (Graphics& g, Rectangle<float> r, Rectangle<float> tl, const String& what)
{
    const auto& fa = processor.getFileAnalyser();
    const bool running = processor.isShowingFile() && fa.getState() == FileAnalyser::State::running;
    const bool analysed = processor.isShowingFile() && fa.getState() == FileAnalyser::State::done;
    Path border;
    border.addRoundedRectangle (tl.reduced (6.0f), 5.0f);
    const float dashes[] = { 6.0f, 5.0f };
    PathStrokeType (1.2f).createDashedStroke (border, border, dashes, 2);
    g.setColour (theme().pink.withAlpha (0.45f));
    g.fillPath (border);
    const String head = running ? "finding the " + what + "..." : analysed ? "no " + what + " found in this file" : "drop a sample or loop here";
    drawText (g, head, tl.withTrimmedBottom (22.0f).withTrimmedTop (8.0f), Colours::white.withAlpha (0.85f), EazyLookAndFeel::font (13.0f, true));
    drawText (g, "get its " + what + " as MIDI for FL Studio, Ableton, Logic Pro or any DAW", tl.withTrimmedTop (36.0f),
              Colours::white.withAlpha (0.5f), EazyLookAndFeel::font (9.5f));
    drawText (g, what.substring (0, 1).toUpperCase() + what.substring (1) + " appear when you analyse a file (OPEN or drag & drop)",
              Rectangle<float> (r.getX(), r.getBottom() - 38.0f, r.getWidth(), 22.0f), theme().textMid, EazyLookAndFeel::font (9.5f, true));
}

void EazyKeysPanel::drawMelodyCard (Graphics& g, Rectangle<float> r)
{
    const bool flats = key.valid && KeyDetector::keyPrefersFlats (key.tonic, key.minor);
    String title = "TOP MELODY";
    if (! melody.empty())
        title << "  " << String (CharPointer_UTF8 ("\xc2\xb7")) << "  " << String (melody.size()) << (melody.size() == 1 ? " note" : " notes");
    drawCardTitle (g, r, title);

    auto tl = Rectangle<float> (r.getX() + 12.0f, r.getY() + 32.0f, r.getWidth() - 24.0f, 72.0f);
    g.setColour (theme().screen);
    g.fillRoundedRectangle (tl, 6.0f);
    if (melody.empty())
    {
        drawEmptyHint (g, r, tl, "notes");
        return;
    }

    // Misma ventana de tiempo que la vista de acordes (todo el sample, máx. 16 compases)
    double endBeat = 0;
    for (auto& c : chords) endBeat = jmax (endBeat, c.startBeat + c.lengthBeats);
    for (auto& n : melody) endBeat = jmax (endBeat, n.startBeat + n.lengthBeats);
    const double totalBeats = endBeat;
    endBeat = jmin (64.0, std::ceil (endBeat / 4.0) * 4.0);
    const float x0 = tl.getX() + 4.0f, xw = tl.getWidth() - 8.0f;
    auto xAt = [&] (double beat) { return x0 + (float) (jmin (beat, endBeat) / endBeat) * xw; };

    for (int b = 0; b <= (int) endBeat; ++b)
    {
        const bool bar = b % 4 == 0;
        g.setColour (Colours::white.withAlpha (bar ? 0.16f : 0.05f));
        g.drawVerticalLine ((int) xAt (b), tl.getY() + 3.0f, tl.getBottom() - 3.0f);
    }

    // Los acordes de fondo, tenues: se ve cómo encaja la melodía con el MIDI de acordes
    const Colour cols[2] = { theme().pink, theme().cyan };
    int idx = 0;
    for (auto& c : chords)
    {
        if (c.startBeat >= endBeat) break;
        auto blk = Rectangle<float> (xAt (c.startBeat), tl.getY() + 4.0f, xAt (c.startBeat + c.lengthBeats) - xAt (c.startBeat), tl.getHeight() - 8.0f).reduced (1.0f, 0.0f);
        const Colour col = cols[idx++ % 2];
        g.setColour (col.withAlpha (0.10f));
        g.fillRoundedRectangle (blk, 4.0f);
        if (blk.getWidth() > 18.0f)
            drawText (g, c.name (flats), blk.withHeight (14.0f).reduced (3.0f, 0.0f), Colours::white.withAlpha (0.38f),
                      EazyLookAndFeel::font (8.5f, true), Justification::centredLeft);
    }

    // Notas de la melodía como en un piano roll
    int lo = 127, hi = 0;
    for (auto& n : melody) { lo = jmin (lo, n.pitch); hi = jmax (hi, n.pitch); }
    if (hi - lo < 12) { const int mid = (lo + hi) / 2; lo = mid - 6; hi = mid + 6; }
    auto area = tl.withTrimmedTop (16.0f).reduced (2.0f, 4.0f);
    const float rowH = area.getHeight() / (float) (hi - lo + 1);
    const float noteH = jlimit (2.0f, 5.0f, rowH * 0.85f);
    for (auto& n : melody)
    {
        if (n.startBeat >= endBeat) break;
        const float y = area.getBottom() - (float) (n.pitch - lo + 0.5f) * rowH;
        const float x = xAt (n.startBeat), w = jmax (2.5f, xAt (n.startBeat + n.lengthBeats) - x - 1.0f);
        const float a = jmap ((float) n.velocity, 40.0f, 120.0f, 0.55f, 1.0f);
        g.setColour (Colours::white.withAlpha (a));
        g.fillRoundedRectangle (x, y - noteH * 0.5f, w, noteH, jmin (1.5f, noteH * 0.5f));
    }

    const String info = String (melody.size()) + " notes  " + String (CharPointer_UTF8 ("\xc2\xb7")) + "  "
                        + String (std::ceil (totalBeats / 4.0 - 0.01), 0) + " bars  " + String (CharPointer_UTF8 ("\xc2\xb7")) + "  "
                        + String (chordsBpm, 1) + " BPM";
    drawText (g, info, Rectangle<float> (r.getX() + 282.0f, r.getBottom() - 40.0f, r.getWidth() - 292.0f, 30.0f),
              theme().textMid, EazyLookAndFeel::font (9.5f, true), Justification::centredRight);
}

void EazyKeysPanel::exportMidi()
{
    const bool mel = viewMode == 3;
    const auto temp = mel ? processor.writeMelodyMidi() : processor.writeChordsMidi();
    if (! temp.existsAsFile())
        return;
    const auto start = File::getSpecialLocation (File::userDocumentsDirectory).getChildFile (temp.getFileName());
    chooser = std::make_unique<FileChooser> (mel ? "Save the melody as MIDI" : "Save the chords as MIDI", start, "*.mid");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                          [this, mel] (const FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f == File()) return;
                              if (! f.hasFileExtension ("mid;midi")) f = f.withFileExtension ("mid");
                              if (mel) processor.writeMelodyMidi (f);
                              else     processor.writeChordsMidi (f);
                          });
}

void MidiDragButton::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float a = active ? 1.0f : 0.35f;
    g.setGradientFill (ColourGradient (theme().pink.withMultipliedAlpha (a), r.getX(), r.getY(),
                                       theme().orange.withMultipliedAlpha (a), r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    if (hover && active)
    {
        g.setColour (Colours::white.withAlpha (0.18f));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    }
    // asa de arrastre (6 puntos)
    g.setColour (Colours::white.withAlpha (0.9f * a));
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 2; ++j)
            g.fillEllipse (r.getX() + 14.0f + (float) j * 5.0f, r.getCentreY() - 7.0f + (float) i * 5.5f, 2.6f, 2.6f);
    g.setFont (EazyLookAndFeel::font (12.0f, true, 0.12f));
    g.drawText ("DRAG MIDI", r.withTrimmedLeft (26.0f), Justification::centred);
}

void MidiDragButton::mouseDrag (const MouseEvent& e)
{
    if (! active || dragStarted || e.getDistanceFromDragStart() < 4 || makeFile == nullptr)
        return;
    dragStarted = true;
    const auto f = makeFile();
    if (f.existsAsFile())
        DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

void EazyKeysPanel::openFileChooser()
{
    chooser = std::make_unique<FileChooser> ("Choose an audio file to analyse", File(),
                                             "*.wav;*.wave;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a;*.aac;*.caf");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [this] (const FileChooser& fc)
                          {
                              const auto file = fc.getResult();
                              if (file.existsAsFile())
                                  processor.analyseFile (file);
                          });
}

//==============================================================================
EazyKeysEditor::EazyKeysEditor (EazyKeysProcessor& p)
    : AudioProcessorEditor (p), panel ((loadThemePreference(), p)),
      trialOverlay ("eazykeys", "Eazy Keys", { 557.0f, 524.0f, 150.0f, 22.0f }, theme().pink)
{
    addAndMakeVisible (panel);
    panel.setSize (EazyKeysPanel::baseWidth, EazyKeysPanel::baseHeight);
    panel.addChildComponent (trialOverlay);
    trialOverlay.setBounds (panel.getLocalBounds());

   #if JucePlugin_Build_Standalone
    // Programa sin DAW: JUCE silencia la entrada por defecto (para evitar acoples), pero Eazy Keys
    // necesita escucharla. La salida ya va en silencio desde el procesador, así que no hay acople.
    if (p.wrapperType == AudioProcessor::wrapperType_Standalone)
        MessageManager::callAsync ([] {
            if (auto* holder = StandalonePluginHolder::getInstance())
                holder->getMuteInputValue().setValue (false);
        });
   #endif

    setResizable (true, true);
    setResizeLimits (EazyKeysPanel::baseWidth * 3 / 4, EazyKeysPanel::baseHeight * 3 / 4,
                     EazyKeysPanel::baseWidth * 2, EazyKeysPanel::baseHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) EazyKeysPanel::baseWidth / EazyKeysPanel::baseHeight);
    setSize (EazyKeysPanel::baseWidth, EazyKeysPanel::baseHeight);
}

void EazyKeysEditor::resized()
{
    panel.setTransform (AffineTransform::scale ((float) getWidth() / (float) EazyKeysPanel::baseWidth));
}
