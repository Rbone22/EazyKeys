#include "PluginEditor.h"

using namespace juce;

namespace
{
    // Ángulo (horario desde las 12) de cada nota en la rueda de tonalidad: C abajo a la izquierda.
    float noteAngle (int pc) { return MathConstants<float>::pi * (195.0f + 30.0f * (float) pc) / 180.0f; }

    float wrapAngle (float a)
    {
        while (a > MathConstants<float>::pi)  a -= MathConstants<float>::twoPi;
        while (a < -MathConstants<float>::pi) a += MathConstants<float>::twoPi;
        return a;
    }

    void setupKnob (Slider& s, Colour c, const String& tip)
    {
        s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        s.setColour (Slider::rotarySliderFillColourId, c);
        s.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
        s.setTooltip (tip);
    }
}

//==============================================================================
EazyKeysPanel::EazyKeysPanel (EazyKeysProcessor& p)
    : processor (p),
      memoryAttachment (p.apvts, "memory", memoryKnob),
      thresholdAttachment (p.apvts, "threshold", thresholdKnob),
      listenAttachment (p.apvts, "listen", listenSwitch)
{
    setLookAndFeel (&lnf);

    setupKnob (memoryKnob, EazyColours::magenta,
               "MEMORY: how many seconds of audio are taken into account. Short = follows key changes, "
               "long / infinite = most stable result for the whole song.");
    setupKnob (thresholdKnob, EazyColours::blue,
               "THRESHOLD: signals below this level are ignored (silence, reverb tails, noise).");

    memoryKnob.onValueChange = [this] { repaint(); };
    thresholdKnob.onValueChange = [this] { repaint(); };

    listenSwitch.setTooltip ("LISTEN: when on, Eazy Keys analyses the incoming audio. Turn off to freeze the result.");
    resetButton.setTooltip ("Clear the analysis and start listening from scratch.");
    resetButton.onClick = [this] { processor.requestReset(); };

    addAndMakeVisible (memoryKnob);
    addAndMakeVisible (thresholdKnob);
    addAndMakeVisible (listenSwitch);
    addAndMakeVisible (resetButton);

    result = processor.getResult();
    dialAngle = noteAngle (result.tonic);
    startTimerHz (30);
}

EazyKeysPanel::~EazyKeysPanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

Rectangle<float> EazyKeysPanel::rel (float x, float y, float w, float h) const
{
    return { mainPanel.getX() + x, mainPanel.getY() + y, w, h };
}

void EazyKeysPanel::resized()
{
    memoryKnob.setBounds (rel (176, 12, 92, 92).toNearestInt());
    thresholdKnob.setBounds (rel (78, 68, 58, 58).toNearestInt());
    listenSwitch.setBounds (rel (322, 334, 106, 26).toNearestInt());
    resetButton.setBounds (rel (16, 334, 104, 26).toNearestInt());
}

void EazyKeysPanel::timerCallback()
{
    result = processor.getResult();
    inputDb = processor.getInputLevelDb();

    const float target = noteAngle (result.tonic);
    dialAngle += wrapAngle (target - dialAngle) * 0.18f;
    confidenceShown += ((result.valid ? result.confidence : 0.0f) - confidenceShown) * 0.15f;
    tuningShown += (result.tuningCents - tuningShown) * 0.15f;
    ++pulse;

    repaint();
}

//==============================================================================
void EazyKeysPanel::drawCaption (Graphics& g, const String& text, float cx, float y, Colour c, float size, bool bold)
{
    g.setColour (c);
    g.setFont (FontOptions (size, bold ? Font::bold : Font::plain));
    g.drawText (text, Rectangle<float> (cx - 80.0f, y, 160.0f, size + 4.0f), Justification::centred, false);
}

void EazyKeysPanel::drawSubPanel (Graphics& g, Rectangle<float> r, Colour tint)
{
    g.setColour (tint);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (Colours::white.withAlpha (0.04f));
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
}

void EazyKeysPanel::paint (Graphics& g)
{
    g.fillAll (EazyColours::background);

    // Panel principal
    {
        ColourGradient grad (EazyColours::mainPanel.brighter (0.08f), mainPanel.getX(), mainPanel.getY(),
                             EazyColours::mainPanel.darker (0.3f), mainPanel.getRight(), mainPanel.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (mainPanel, 6.0f);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.drawRoundedRectangle (mainPanel, 6.0f, 1.5f);
    }

    const auto blueP   = rel (36, 60, 116, 102);
    const auto redP    = rel (292, 60, 116, 102);
    const auto oliveP  = rel (10, 196, 118, 124);
    const auto orangeP = rel (316, 196, 118, 124);
    const auto greenP  = rel (132, 168, 180, 222);

    drawSubPanel (g, blueP,   Colour (0xff0f2430));
    drawSubPanel (g, redP,    Colour (0xff2e1b19));
    drawSubPanel (g, oliveP,  Colour (0xff231f14));
    drawSubPanel (g, orangeP, Colour (0xff2c1d10));
    drawSubPanel (g, greenP,  Colour (0xff0f2a20));

    // MEMORY
    const float memCx = mainPanel.getX() + 222.0f;
    drawCaption (g, "MEMORY", memCx, mainPanel.getY() + 106.0f, EazyColours::magenta.brighter (0.5f), 13.0f);
    drawCaption (g, memoryKnob.getTextFromValue (memoryKnob.getValue()), memCx, mainPanel.getY() + 122.0f, EazyColours::textDim, 11.0f);

    // THRESHOLD + medidor de entrada
    drawInputMeter (g, rel (46, 70, 10, 56));
    drawCaption (g, "THRESHOLD", blueP.getCentreX() + 8.0f, blueP.getY() + 68.0f, EazyColours::blue.brighter (0.6f), 11.0f);
    drawCaption (g, thresholdKnob.getTextFromValue (thresholdKnob.getValue()), blueP.getCentreX() + 8.0f, blueP.getY() + 82.0f,
                 EazyColours::textDim, 10.0f);

    drawScaleLeds (g, redP);
    drawChroma (g, oliveP);
    drawGauges (g, orangeP);
    drawKeyDial (g);

    drawCaption (g, "LISTEN", rel (322, 334, 106, 26).getCentreX(), mainPanel.getY() + 363.0f, EazyColours::pink, 11.0f);
    drawCaption (g, "clear analysis", rel (16, 334, 104, 26).getCentreX(), mainPanel.getY() + 363.0f, EazyColours::textDim, 10.0f);

    drawBranding (g);
}

void EazyKeysPanel::drawInputMeter (Graphics& g, Rectangle<float> r)
{
    g.setColour (Colour (0xff070707));
    g.fillRoundedRectangle (r, 2.0f);

    auto toY = [r] (float db) { return jmap (jlimit (-80.0f, 0.0f, db), -80.0f, 0.0f, r.getBottom() - 2.0f, r.getY() + 2.0f); };

    const float threshold = (float) thresholdKnob.getValue();
    const bool above = inputDb > threshold;
    const float y = toY (inputDb);
    g.setColour (above ? EazyColours::teal.brighter (0.4f) : EazyColours::navy);
    g.fillRect (Rectangle<float> (r.getX() + 2.0f, y, r.getWidth() - 4.0f, r.getBottom() - 2.0f - y));

    g.setColour (EazyColours::pink);
    g.fillRect (r.getX() - 2.0f, toY (threshold) - 1.0f, r.getWidth() + 4.0f, 2.0f);

    drawCaption (g, "IN", r.getCentreX(), r.getBottom() + 2.0f, EazyColours::textDim, 9.0f);
}

void EazyKeysPanel::drawScaleLeds (Graphics& g, Rectangle<float> p)
{
    drawCaption (g, "SCALE", p.getCentreX(), p.getY() + 8.0f, EazyColours::orange.brighter (0.4f), 11.0f);

    auto led = [&] (float y, const String& name, bool lit, Colour c)
    {
        const Rectangle<float> l (p.getX() + 18.0f, y, 16.0f, 16.0f);
        g.setColour (Colour (0xff050505));
        g.fillEllipse (l.expanded (2.0f));
        if (lit)
        {
            g.setColour (c.withAlpha (0.35f));
            g.fillEllipse (l.expanded (5.0f));
        }
        ColourGradient grad (lit ? c.brighter (0.6f) : Colour (0xff3a2a2a), l.getX(), l.getY(),
                             lit ? c.darker (0.3f) : Colour (0xff1a1212), l.getRight(), l.getBottom(), false);
        g.setGradientFill (grad);
        g.fillEllipse (l);

        g.setColour (lit ? Colours::white : EazyColours::textDim);
        g.setFont (FontOptions (12.0f, lit ? Font::bold : Font::plain));
        g.drawText (name, Rectangle<float> (l.getRight() + 10.0f, y - 1.0f, 60.0f, 18.0f), Justification::centredLeft);
    };

    led (p.getY() + 30.0f, "MAJOR", result.valid && ! result.minor, EazyColours::orange);
    led (p.getY() + 54.0f, "MINOR", result.valid && result.minor, EazyColours::red.brighter (0.3f));

    const double refHz = 440.0 * std::pow (2.0, tuningShown / 1200.0);
    drawCaption (g, "A4 = " + String (refHz, 1) + " Hz", p.getCentreX(), p.getY() + 78.0f, EazyColours::amber, 11.0f);
}

void EazyKeysPanel::drawChroma (Graphics& g, Rectangle<float> p)
{
    drawCaption (g, "CHROMA", p.getCentreX(), p.getBottom() - 18.0f, EazyColours::olive.brighter (0.6f), 11.0f);

    auto area = p.reduced (8.0f).withTrimmedTop (4.0f).withTrimmedBottom (26.0f);
    const float slot = area.getWidth() / 12.0f;

    std::array<bool, 12> inScale {};
    if (result.valid)
        for (auto n : KeyDetector::scaleNotes (result.tonic, result.minor))
            inScale[(size_t) n] = true;

    const bool flats = result.valid && KeyDetector::keyPrefersFlats (result.tonic, result.minor);

    for (int i = 0; i < 12; ++i)
    {
        const float v = jlimit (0.0f, 1.0f, result.chroma[(size_t) i]);
        auto col = area.withX (area.getX() + slot * (float) i).withWidth (slot).reduced (1.5f, 0.0f);
        auto bars = col.withTrimmedBottom (11.0f);

        g.setColour (Colour (0xff0a0806));
        g.fillRoundedRectangle (bars, 1.5f);

        const auto c = (result.valid && i == result.tonic) ? EazyColours::pink
                     : inScale[(size_t) i] ? EazyColours::olive.brighter (0.3f)
                                           : EazyColours::teal.darker (0.3f);
        g.setColour (c);
        g.fillRoundedRectangle (bars.withTrimmedTop (bars.getHeight() * (1.0f - v)), 1.5f);

        g.setColour (inScale[(size_t) i] ? Colours::white.withAlpha (0.85f) : EazyColours::textDim);
        g.setFont (FontOptions (7.5f));
        g.drawText (KeyDetector::noteName (i, flats), col.removeFromBottom (10.0f), Justification::centred, false);
    }
}

void EazyKeysPanel::drawGauges (Graphics& g, Rectangle<float> p)
{
    const float start = MathConstants<float>::pi * 1.2f, end = MathConstants<float>::pi * 2.8f;

    // CONFIDENCE (perilla indicadora, no editable)
    const Rectangle<float> conf (p.getX() + 8.0f, p.getY() + 16.0f, 58.0f, 58.0f);
    {
        Path arc;
        arc.addCentredArc (conf.getCentreX(), conf.getCentreY(), 33.0f, 33.0f, 0.0f, start, start + (end - start) * confidenceShown, true);
        g.setColour (EazyColours::orange.withAlpha (0.8f));
        g.strokePath (arc, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    EazyLookAndFeel::drawKnob (g, conf, EazyColours::orange, start + (end - start) * confidenceShown);
    drawCaption (g, "CONFIDENCE", conf.getCentreX(), p.getY() + 82.0f, EazyColours::orange.brighter (0.4f), 10.0f);
    drawCaption (g, result.valid ? String (roundToInt (confidenceShown * 100.0f)) + " %" : String ("--"),
                 conf.getCentreX(), p.getY() + 96.0f, EazyColours::textDim, 10.0f);

    // TUNING (-50..+50 cents)
    const Rectangle<float> tune (p.getRight() - 46.0f, p.getY() + 26.0f, 38.0f, 38.0f);
    const float tNorm = jlimit (0.0f, 1.0f, (tuningShown + 50.0f) / 100.0f);
    EazyLookAndFeel::drawKnob (g, tune, EazyColours::amber, start + (end - start) * tNorm);
    drawCaption (g, "TUNING", tune.getCentreX(), p.getY() + 82.0f, EazyColours::amber.brighter (0.3f), 10.0f);
    drawCaption (g, (tuningShown >= 0 ? "+" : "") + String (tuningShown, 1) + " c",
                 tune.getCentreX(), p.getY() + 96.0f, EazyColours::textDim, 10.0f);
}

void EazyKeysPanel::drawKeyDial (Graphics& g)
{
    const Point<float> c (mainPanel.getX() + 222.0f, mainPanel.getY() + 266.0f);
    const float knobR = 50.0f, labelR = 74.0f;

    std::array<bool, 12> inScale {};
    if (result.valid)
        for (auto n : KeyDetector::scaleNotes (result.tonic, result.minor))
            inScale[(size_t) n] = true;

    const bool flats = result.valid && KeyDetector::keyPrefersFlats (result.tonic, result.minor);

    for (int i = 0; i < 12; ++i)
    {
        const auto pos = c.getPointOnCircumference (labelR, noteAngle (i));
        const bool isTonic = result.valid && i == result.tonic;
        g.setColour (isTonic ? EazyColours::pink : inScale[(size_t) i] ? Colour (0xff7fe0b8) : Colour (0xff3f6a58));
        g.setFont (FontOptions (isTonic ? 16.0f : 12.0f, isTonic ? Font::bold : Font::plain));
        g.drawText (KeyDetector::noteName (i, flats), Rectangle<float> (28.0f, 18.0f).withCentre (pos), Justification::centred, false);
    }

    // Anillo de progreso mientras se escucha y aún no hay resultado
    if (! result.valid)
    {
        Path ring;
        const float a0 = (float) pulse * 0.08f;
        ring.addCentredArc (c.x, c.y, knobR + 8.0f, knobR + 8.0f, 0.0f, a0,
                            a0 + MathConstants<float>::twoPi * jmax (0.08f, result.progress), true);
        g.setColour (EazyColours::pink.withAlpha (0.7f));
        g.strokePath (ring, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    else
    {
        g.setColour (EazyColours::green.withAlpha (0.25f));
        g.drawEllipse (Rectangle<float> (2.0f * (knobR + 8.0f), 2.0f * (knobR + 8.0f)).withCentre (c), 1.5f);
    }

    EazyLookAndFeel::drawKnob (g, Rectangle<float> (knobR * 2.0f, knobR * 2.0f).withCentre (c),
                               result.valid ? EazyColours::green : EazyColours::green.withSaturation (0.25f).darker (0.4f),
                               dialAngle);

    drawCaption (g, "KEY", c.x, c.y + 80.0f, Colour (0xff5fbf98), 11.0f);

    String name;
    if (result.valid)
        name = KeyDetector::keyName (result.tonic, result.minor).toUpperCase();
    else if (! listenSwitch.getToggleState())
        name = "OFF";
    else
        name = result.progress > 0.0f ? "LISTENING..." : "PLAY AUDIO";

    drawCaption (g, name, c.x, c.y + 94.0f, result.valid ? Colours::white : EazyColours::textDim, 19.0f, true);
}

void EazyKeysPanel::drawMiniKeyboard (Graphics& g, Rectangle<float> r)
{
    static const int whites[7] = { 0, 2, 4, 5, 7, 9, 11 };
    static const int blacks[5] = { 1, 3, 6, 8, 10 };
    static const float blackPos[5] = { 1.0f, 2.0f, 4.0f, 5.0f, 6.0f };

    std::array<bool, 12> inScale {};
    if (result.valid)
        for (auto n : KeyDetector::scaleNotes (result.tonic, result.minor))
            inScale[(size_t) n] = true;

    const float w = r.getWidth() / 7.0f;
    for (int i = 0; i < 7; ++i)
    {
        const int pc = whites[i];
        auto k = Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (0.75f, 0.0f);
        const bool tonic = result.valid && pc == result.tonic;
        g.setColour (tonic ? EazyColours::pink : inScale[(size_t) pc] ? Colour (0xffffc2d2) : Colour (0xff6b6468));
        g.fillRoundedRectangle (k, 2.0f);
    }
    for (int i = 0; i < 5; ++i)
    {
        const int pc = blacks[i];
        auto k = Rectangle<float> (w * 0.6f, r.getHeight() * 0.6f).withPosition (r.getX() + w * blackPos[i] - w * 0.3f, r.getY());
        const bool tonic = result.valid && pc == result.tonic;
        g.setColour (Colour (0xff050505));
        g.fillRoundedRectangle (k.expanded (1.0f, 0.0f), 2.0f);
        g.setColour (tonic ? EazyColours::pink : inScale[(size_t) pc] ? EazyColours::magenta : Colour (0xff1c181b));
        g.fillRoundedRectangle (k.reduced (1.0f, 1.0f), 2.0f);
    }
}

void EazyKeysPanel::drawBranding (Graphics& g)
{
    const float cx = 550.0f;

    // Logo: llave estilizada (círculo + paleta)
    {
        g.setColour (EazyColours::pink);
        const Point<float> head (cx - 16.0f, 64.0f);
        Path key;
        key.addEllipse (Rectangle<float> (34.0f, 34.0f).withCentre (head));
        key.addEllipse (Rectangle<float> (14.0f, 14.0f).withCentre (head));
        key.setUsingNonZeroWinding (false);
        key.addRoundedRectangle (head.x + 15.0f, head.y - 4.0f, 34.0f, 8.0f, 2.0f);
        key.addRectangle (head.x + 38.0f, head.y + 2.0f, 5.0f, 10.0f);
        key.addRectangle (head.x + 28.0f, head.y + 2.0f, 5.0f, 7.0f);
        g.fillPath (key);
    }
    drawCaption (g, "EAZY AUDIO", cx, 92.0f, EazyColours::pink, 11.0f);

    drawCaption (g, "EAZY KEYS", cx, 140.0f, EazyColours::pink, 30.0f);
    drawCaption (g, "Key & Scale Detector", cx, 176.0f, EazyColours::textDim, 11.0f);

    drawMiniKeyboard (g, { 478.0f, 214.0f, 144.0f, 54.0f });

    if (result.valid)
    {
        StringArray notes;
        const bool flats = KeyDetector::keyPrefersFlats (result.tonic, result.minor);
        for (auto n : KeyDetector::scaleNotes (result.tonic, result.minor))
            notes.add (KeyDetector::noteName (n, flats));
        drawCaption (g, notes.joinIntoString ("  "), cx, 278.0f, Colours::white.withAlpha (0.85f), 11.0f);

        // Relativa mayor/menor (útil para elegir escala en el afinador)
        const int rel = result.minor ? (result.tonic + 3) % 12 : (result.tonic + 9) % 12;
        drawCaption (g, "relative: " + KeyDetector::keyName (rel, ! result.minor), cx, 296.0f, EazyColours::textDim, 10.0f);
    }

    drawCaption (g, CharPointer_UTF8 ("\xe2\x80\xa2 Eazy Audio \xe2\x80\xa2"), cx, 374.0f, Colours::white.withAlpha (0.7f), 11.0f);
    drawCaption (g, "v" JucePlugin_VersionString, cx, 390.0f, EazyColours::textDim, 9.0f);
    drawCaption (g, CharPointer_UTF8 ("\xc2\xa9 2026"), cx, 402.0f, EazyColours::textDim, 9.0f);
}

//==============================================================================
EazyKeysEditor::EazyKeysEditor (EazyKeysProcessor& p)
    : AudioProcessorEditor (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.setSize (EazyKeysPanel::baseWidth, EazyKeysPanel::baseHeight);

    setResizable (true, true);
    setResizeLimits (EazyKeysPanel::baseWidth * 3 / 4, EazyKeysPanel::baseHeight * 3 / 4,
                     EazyKeysPanel::baseWidth * 2, EazyKeysPanel::baseHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) EazyKeysPanel::baseWidth / EazyKeysPanel::baseHeight);
    setSize (EazyKeysPanel::baseWidth, EazyKeysPanel::baseHeight);
}

void EazyKeysEditor::resized()
{
    const float scale = (float) getWidth() / (float) EazyKeysPanel::baseWidth;
    panel.setTransform (AffineTransform::scale (scale));
}
