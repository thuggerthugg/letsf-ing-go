#include "PluginEditor.h"
#include <cmath>

StickkyChopAudioProcessorEditor::StickkyChopAudioProcessorEditor (StickkyChopAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (1080, 720);
    startTimerHz (60);
}

void StickkyChopAudioProcessorEditor::timerCallback() { repaint(); }

void StickkyChopAudioProcessorEditor::setParamNorm (const juce::String& id, float norm01)
{
    if (auto* p = audioProcessor.apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, norm01));
        p->endChangeGesture();
        audioProcessor.rebuildRenderedSlice();
    }
}

float StickkyChopAudioProcessorEditor::getParamNorm (const juce::String& id) const
{
    if (auto* p = audioProcessor.apvts.getParameter (id))
        return p->getValue();
    return 0.0f;
}

void StickkyChopAudioProcessorEditor::toggleBoolParam (const juce::String& id)
{
    const bool cur = audioProcessor.apvts.getRawParameterValue (id)->load() > 0.5f;
    setParamNorm (id, cur ? 0.0f : 1.0f);
}

void StickkyChopAudioProcessorEditor::resized()
{
    auto r = getLocalBounds().reduced (18);

    auto header = r.removeFromTop (84);
    auto tabRow = header.removeFromLeft (270).translated (0, 48).withHeight (28);
    stutterTabBounds = tabRow.removeFromLeft (125);
    tabRow.removeFromLeft (10);
    riserTabBounds   = tabRow.removeFromLeft (125);

    auto bpmCol = header.removeFromRight (170).reduced (4, 6);
    bpmBoxBounds     = bpmCol.removeFromTop (34);
    bpmCol.removeFromTop (6);
    syncToggleBounds = bpmCol.removeFromTop (28);

    r.removeFromTop (12);

    wfFrameBounds = r.removeFromTop (224);
    auto waveInner = wfFrameBounds.reduced (18, 12);
    waveInner.removeFromTop (18);
    inputLaneBounds  = waveInner.removeFromTop (64);
    waveInner.removeFromTop (20);
    outputLaneBounds = waveInner.removeFromTop (64);
    waveInner.removeFromTop (10);
    auto modeRow = waveInner.removeFromLeft (390);
    for (int i = 0; i < 3; ++i)
        modeBtnBounds[i] = modeRow.removeFromLeft (124).reduced (3, 0);

    r.removeFromTop (14);

    auto transport = r.removeFromTop (44);
    captureBtnBounds = transport.removeFromLeft (150);
    transport.removeFromLeft (10);
    playBtnBounds    = transport.removeFromLeft (150);
    transport.removeFromLeft (10);
    stopBtnBounds    = transport.removeFromLeft (120);
    dragDawBtnBounds = transport.removeFromRight (250);

    r.removeFromTop (20);

    auto mid = r.removeFromTop (132);
    mid.removeFromTop (26);
    auto selectors = mid.removeFromLeft (310);
    repeatsBoxBounds = selectors.removeFromLeft (135).reduced (0, 22);
    selectors.removeFromLeft (20);
    rateBoxBounds    = selectors.removeFromLeft (135).reduced (0, 22);

    amountSliderBounds = mid.removeFromRight (230).reduced (8, 42);
    fadeInKnobBounds   = mid.removeFromLeft (145).reduced (8, 4);
    panKnobBounds      = mid.removeFromLeft (145).reduced (8, 4);

    r.removeFromTop (16);

    auto fxSec = r;
    fxSec.removeFromTop (26);
    const int gap = 14;
    const int w = (fxSec.getWidth() - gap * 2) / 3;

    auto makeCard = [&] (juce::Rectangle<int> c) -> FxCardRects
    {
        FxCardRects out;
        out.card = c;
        auto inner = c.reduced (14, 10);
        auto top = inner.removeFromTop (26);
        out.toggle = top.removeFromRight (50).reduced (0, 3);
        inner.removeFromTop (6);
        out.knob1 = inner.removeFromLeft (inner.getWidth() / 2);
        out.knob2 = inner;
        return out;
    };

    phoneRect   = makeCard (fxSec.removeFromLeft (w)); fxSec.removeFromLeft (gap);
    chorusRect  = makeCard (fxSec.removeFromLeft (w)); fxSec.removeFromLeft (gap);
    thirdFxRect = makeCard (fxSec);
}

void StickkyChopAudioProcessorEditor::drawTogglePill (juce::Graphics& g, juce::Rectangle<int> r, bool on, juce::Colour accent)
{
    auto rf = r.toFloat();
    g.setColour (on ? accent.withAlpha (0.35f) : juce::Colour (0xff19232c));
    g.fillRoundedRectangle (rf, rf.getHeight() * 0.5f);
    g.setColour (on ? accent : juce::Colour (0xff526273));
    g.drawRoundedRectangle (rf, rf.getHeight() * 0.5f, 1.5f);

    const float d = rf.getHeight() - 6.0f;
    const float x = on ? rf.getRight() - d - 3.0f : rf.getX() + 3.0f;
    g.setColour (on ? juce::Colours::white : juce::Colour (0xffa8b6c4));
    g.fillEllipse (x, rf.getY() + 3.0f, d, d);
}

void StickkyChopAudioProcessorEditor::drawKnob (juce::Graphics& g, juce::Rectangle<int> area,
                                               const juce::String& label, const juce::String& valueText,
                                               float norm01, juce::Colour accent, bool bipolar)
{
    g.setColour (juce::Colour (0xffc2d3dc));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (label, area.getX(), area.getY(), area.getWidth(), 16, juce::Justification::centred);

    const float rad = juce::jmin (area.getWidth(), area.getHeight() - 36) * 0.36f;
    const float cx = (float) area.getCentreX();
    const float cy = (float) area.getY() + 20.0f + rad;

    juce::Path bgArc, valArc;
    const float startA = juce::degreesToRadians (-225.0f);
    const float endA   = juce::degreesToRadians (45.0f);
    bgArc.addCentredArc (cx, cy, rad + 6.0f, rad + 6.0f, 0.0f, startA, endA, true);
    g.setColour (juce::Colour (0xff23313b));
    g.strokePath (bgArc, juce::PathStrokeType (3.5f));

    const float a0 = bipolar ? juce::degreesToRadians (-90.0f) : startA;
    const float a1 = startA + (endA - startA) * juce::jlimit (0.0f, 1.0f, norm01);
    valArc.addCentredArc (cx, cy, rad + 6.0f, rad + 6.0f, 0.0f, juce::jmin (a0, a1), juce::jmax (a0, a1), true);
    g.setColour (accent);
    g.strokePath (valArc, juce::PathStrokeType (3.5f));

    g.setColour (juce::Colour (0xff18222c));
    g.fillEllipse (cx - rad, cy - rad, rad * 2.0f, rad * 2.0f);
    g.setColour (accent.withAlpha (0.75f));
    g.drawEllipse (cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, 1.2f);

    const float ang = startA + (endA - startA) * juce::jlimit (0.0f, 1.0f, norm01);
    g.setColour (juce::Colours::white);
    g.drawLine (cx + std::cos (ang) * (rad * 0.25f), cy + std::sin (ang) * (rad * 0.25f),
                cx + std::cos (ang) * (rad * 0.88f), cy + std::sin (ang) * (rad * 0.88f), 2.5f);

    g.setColour (juce::Colour (0xffedf7f4));
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.drawText (valueText, area.getX(), area.getBottom() - 20, area.getWidth(), 18, juce::Justification::centred);
}

void StickkyChopAudioProcessorEditor::drawWaveformLane (juce::Graphics& g, juce::Rectangle<int> lane,
                                                         bool isOutput, juce::Colour accent)
{
    g.setColour (juce::Colour (0xff071318));
    g.fillRoundedRectangle (lane.toFloat(), 6.0f);
    g.setColour (accent.withAlpha (0.28f));
    g.drawHorizontalLine (lane.getCentreY(), (float) lane.getX() + 6.0f, (float) lane.getRight() - 6.0f);

    const int len = audioProcessor.getCapturedLength();
    if (len <= 0)
    {
        if (isOutput)
        {
            g.setColour (juce::Colour (0xff89a4ae));
            g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
            g.drawText ("NO AUDIO CAPTURED - CLICK CAPTURE TO RECORD", lane, juce::Justification::centred);
        }
        return;
    }

    const auto& buf = isOutput ? audioProcessor.getRenderedBuffer() : audioProcessor.getCapturedBuffer();
    const auto* d = buf.getReadPointer (0);
    const float midY = (float) lane.getCentreY();
    const float h = (float) lane.getHeight() * 0.42f;
    g.setColour (isOutput ? accent : juce::Colour (0xffd2e5ea));

    for (int x = 0; x < lane.getWidth(); ++x)
    {
        const int i0 = (int) ((double) x / lane.getWidth() * len);
        const int i1 = juce::jmin (len, (int) ((double) (x + 1) / lane.getWidth() * len) + 1);
        float pk = 0.0f;
        for (int i = i0; i < i1; ++i)
            pk = juce::jmax (pk, std::abs (d[i]));
        g.drawVerticalLine (lane.getX() + x, midY - pk * h, midY + pk * h);
    }

    const int sx = lane.getX() + (int) (audioProcessor.getSelStart() * lane.getWidth());
    const int ex = lane.getX() + (int) (audioProcessor.getSelEnd()   * lane.getWidth());
    const int bw = juce::jmax (6, ex - sx);
    g.setColour (accent.withAlpha (0.22f));
    g.fillRect (sx, lane.getY() + 2, bw, lane.getHeight() - 4);
    g.setColour (accent);
    g.drawRect (sx, lane.getY() + 2, bw, lane.getHeight() - 4, 2);

    if (audioProcessor.isPreviewing())
    {
        const int px = lane.getX() + (int) (audioProcessor.getPlayheadNorm() * lane.getWidth());
        g.setColour (juce::Colours::white);
        g.drawVerticalLine (px, (float) lane.getY(), (float) lane.getBottom());
    }
}

void StickkyChopAudioProcessorEditor::paint (juce::Graphics& g)
{
    const bool isRiser = (audioProcessor.getEngineTab() == StickkyChopAudioProcessor::EngineTab::Riser);
    const juce::Colour accent = isRiser ? juce::Colour (0xffff4fd8) : juce::Colour (0xff49f59d);
    const auto b = getLocalBounds().toFloat();

    juce::ColourGradient bg (isRiser ? juce::Colour (0xff1d1026) : juce::Colour (0xff101b22), 0.0f, 0.0f,
                             isRiser ? juce::Colour (0xff35143b) : juce::Colour (0xff1b152a), b.getWidth(), b.getHeight(), false);
    g.setGradientFill (bg);
    g.fillAll();

    g.setColour (accent.withAlpha (0.55f));
    g.drawRoundedRectangle (b.reduced (6.0f), 18.0f, 2.0f);

    g.setColour (accent);
    g.setFont (juce::FontOptions (40.0f, juce::Font::bold | juce::Font::italic));
    g.drawText ("stickky", 28, 10, 170, 44, juce::Justification::centredLeft);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawText (isRiser ? "CHOP RISER" : "CHOP STUTTER", 204, 23, 180, 24, juce::Justification::centredLeft);

    auto drawTab = [&] (juce::Rectangle<int> tb, const juce::String& txt, bool active)
    {
        g.setColour (active ? accent.withAlpha (0.28f) : juce::Colour (0xff121922));
        g.fillRoundedRectangle (tb.toFloat(), 7.0f);
        g.setColour (active ? accent : juce::Colour (0xff4a5b69));
        g.drawRoundedRectangle (tb.toFloat(), 7.0f, 1.4f);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (txt, tb, juce::Justification::centred);
    };
    drawTab (stutterTabBounds, "STUTTER", ! isRiser);
    drawTab (riserTabBounds,   "RISER",     isRiser);

    g.setColour (juce::Colour (0xff0c141c));
    g.fillRoundedRectangle (bpmBoxBounds.toFloat(), 8.0f);
    g.setColour (accent.withAlpha (0.6f));
    g.drawRoundedRectangle (bpmBoxBounds.toFloat(), 8.0f, 1.2f);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("BPM: " + juce::String ((int) std::round (audioProcessor.getEffectiveBpm())), bpmBoxBounds, juce::Justification::centred);

    const bool autoSync = audioProcessor.apvts.getRawParameterValue ("autoSync")->load() > 0.5f;
    g.setColour (autoSync ? juce::Colour (0xff193b33) : juce::Colour (0xff2b1f38));
    g.fillRoundedRectangle (syncToggleBounds.toFloat(), 8.0f);
    g.setColour (accent);
    g.drawRoundedRectangle (syncToggleBounds.toFloat(), 8.0f, 1.2f);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (autoSync ? "SYNC: AUTO" : "SYNC: MANUAL", syncToggleBounds, juce::Justification::centred);

    g.setColour (juce::Colour (0xff091319).withAlpha (0.94f));
    g.fillRoundedRectangle (wfFrameBounds.toFloat(), 14.0f);
    g.setColour (accent.withAlpha (0.55f));
    g.drawRoundedRectangle (wfFrameBounds.toFloat(), 14.0f, 1.5f);

    g.setColour (juce::Colour (0xffb7ccd4));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("INPUT",  inputLaneBounds.getX(),  inputLaneBounds.getY() - 18, 90, 16, juce::Justification::left);
    g.drawText ("OUTPUT", outputLaneBounds.getX(), outputLaneBounds.getY() - 18, 90, 16, juce::Justification::left);
    g.drawText ("CLICK & DRAG SELECTION - DROP TO YOUR DAW", wfFrameBounds.getX(), wfFrameBounds.getY() + 6, wfFrameBounds.getWidth(), 16, juce::Justification::centred);

    drawWaveformLane (g, inputLaneBounds, false, accent);
    drawWaveformLane (g, outputLaneBounds, true, accent);

    static const char* modeLabels[3] = { "USE ONLY", "WITH BEAT", "BEFORE / AFTER" };
    const int curMode = (int) audioProcessor.apvts.getRawParameterValue ("chopMode")->load();
    for (int i = 0; i < 3; ++i)
    {
        const bool active = (curMode == i);
        g.setColour (active ? accent.withAlpha (0.28f) : juce::Colour (0xff122029));
        g.fillRoundedRectangle (modeBtnBounds[i].toFloat(), 10.0f);
        g.setColour (active ? accent : juce::Colour (0xff435866));
        g.drawRoundedRectangle (modeBtnBounds[i].toFloat(), 10.0f, 1.2f);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (modeLabels[i], modeBtnBounds[i], juce::Justification::centred);
    }

    const bool rec = audioProcessor.isRecording();
    g.setColour (rec ? juce::Colour (0xffff4d6d) : accent);
    g.fillRoundedRectangle (captureBtnBounds.toFloat(), 10.0f);
    g.setColour (juce::Colour (0xff0b1419));
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    g.drawText (rec ? "RECORDING" : "CAPTURE", captureBtnBounds, juce::Justification::centred);

    const bool prev = audioProcessor.isPreviewing();
    g.setColour (prev ? juce::Colour (0xff2b7a5b) : juce::Colour (0xff1b2b38));
    g.fillRoundedRectangle (playBtnBounds.toFloat(), 10.0f);
    g.setColour (accent);
    g.drawRoundedRectangle (playBtnBounds.toFloat(), 10.0f, 1.3f);
    g.setColour (juce::Colours::white);
    g.drawText (prev ? "PLAYING" : "PLAY", playBtnBounds, juce::Justification::centred);

    g.setColour (juce::Colour (0xff283542));
    g.fillRoundedRectangle (stopBtnBounds.toFloat(), 10.0f);
    g.setColour (juce::Colours::white);
    g.drawText ("STOP", stopBtnBounds, juce::Justification::centred);

    g.setColour (juce::Colour (0xff18202b));
    g.fillRoundedRectangle (dragDawBtnBounds.toFloat(), 10.0f);
    g.setColour (accent.withAlpha (0.7f));
    g.drawRoundedRectangle (dragDawBtnBounds.toFloat(), 10.0f, 1.2f);
    g.setColour (audioProcessor.hasCapturedAudio() ? accent : juce::Colour (0xff9aaab5));
    g.drawText ("DRAG TO DAW", dragDawBtnBounds, juce::Justification::centred);

    g.setColour (accent);
    g.drawHorizontalLine (repeatsBoxBounds.getY() - 32, 24.0f, (float) getWidth() - 24.0f);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText (isRiser ? "RISE" : "STUTTER", 24, repeatsBoxBounds.getY() - 50, 140, 18, juce::Justification::left);

    auto drawSelector = [&] (juce::Rectangle<int> box, const juce::String& title, const juce::String& val)
    {
        g.setColour (juce::Colour (0xffb7c8d1));
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (title, box.getX(), box.getY() - 20, box.getWidth(), 18, juce::Justification::centred);
        g.setColour (juce::Colour (0xff0e161f));
        g.fillRoundedRectangle (box.toFloat(), 8.0f);
        g.setColour (accent.withAlpha (0.6f));
        g.drawRoundedRectangle (box.toFloat(), 8.0f, 1.2f);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (val, box, juce::Justification::centred);
    };

    const int reps = (int) audioProcessor.apvts.getRawParameterValue ("repeats")->load();
    drawSelector (repeatsBoxBounds, isRiser ? "STEPS" : "REPEATS", juce::String (reps));
    drawSelector (rateBoxBounds, "RATE", "1/" + juce::String (audioProcessor.getRateDenominator()));

    const float p1Val = isRiser ? audioProcessor.apvts.getRawParameterValue ("riseLen")->load()
                               : audioProcessor.apvts.getRawParameterValue ("fadeIn")->load();
    drawKnob (g, fadeInKnobBounds, isRiser ? "LENGTH" : "FADE IN",
              juce::String ((int) std::round (p1Val * 100.0f)) + " %", p1Val, accent, false);

    const float panVal = audioProcessor.apvts.getRawParameterValue ("pan")->load();
    const juce::String panTxt = std::abs (panVal) < 0.04f ? "CENTER"
                              : (panVal < 0.0f ? juce::String ((int) std::round (-panVal * 100.0f)) + "% L"
                                               : juce::String ((int) std::round (panVal * 100.0f)) + "% R");
    drawKnob (g, panKnobBounds, "PAN", panTxt, (panVal + 1.0f) * 0.5f, accent, true);

    const float amt = isRiser ? audioProcessor.apvts.getRawParameterValue ("riseAmt")->load()
                              : audioProcessor.apvts.getRawParameterValue ("amount")->load();
    g.setColour (juce::Colour (0xffb7c8d1));
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText (isRiser ? "RISE AMOUNT" : "STUTTER AMOUNT", amountSliderBounds.getX() - 20, amountSliderBounds.getY() - 28,
                amountSliderBounds.getWidth() + 40, 24, juce::Justification::centred);
    g.setColour (juce::Colour (0xff263540));
    g.fillRoundedRectangle (amountSliderBounds.toFloat(), 4.0f);
    const float thumbX = amountSliderBounds.getX() + amt * amountSliderBounds.getWidth();
    g.setColour (accent);
    g.fillRoundedRectangle ((float) amountSliderBounds.getX(), (float) amountSliderBounds.getY(),
                            juce::jmax (8.0f, thumbX - amountSliderBounds.getX()), (float) amountSliderBounds.getHeight(), 4.0f);
    g.setColour (juce::Colours::white);
    g.fillRoundedRectangle (thumbX - 6.0f, (float) amountSliderBounds.getY() - 6.0f, 12.0f, (float) amountSliderBounds.getHeight() + 12.0f, 4.0f);

    g.setColour (accent);
    g.drawHorizontalLine (phoneRect.card.getY() - 16, 24.0f, (float) getWidth() - 24.0f);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("EFFECTS", 24, phoneRect.card.getY() - 34, 120, 18, juce::Justification::left);

    auto drawFxCard = [&] (const FxCardRects& fx, const juce::String& name,
                           const juce::String& enId, const juce::String& p1Id, const juce::String& p2Id,
                           const juce::String& l1, const juce::String& l2)
    {
        const bool on = audioProcessor.apvts.getRawParameterValue (enId)->load() > 0.5f;
        g.setColour (juce::Colour (0xff121b24));
        g.fillRoundedRectangle (fx.card.toFloat(), 12.0f);
        g.setColour (on ? accent : juce::Colour (0xff3c4c59));
        g.drawRoundedRectangle (fx.card.toFloat(), 12.0f, on ? 1.8f : 1.2f);

        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (name, fx.card.getX() + 14, fx.card.getY() + 10, 140, 22, juce::Justification::left);
        drawTogglePill (g, fx.toggle, on, accent);

        const float v1 = audioProcessor.apvts.getRawParameterValue (p1Id)->load();
        const float v2 = audioProcessor.apvts.getRawParameterValue (p2Id)->load();
        drawKnob (g, fx.knob1, l1, juce::String ((int) std::round (v1 * 100.0f)) + " %", v1, accent, false);
        drawKnob (g, fx.knob2, l2, juce::String ((int) std::round (v2 * 100.0f)) + " %", v2, accent, false);
    };

    drawFxCard (phoneRect,  "PHONE",  "phoneEn",  "phoneTone",   "phoneMix", "TONE", "MIX");
    drawFxCard (chorusRect, "CHORUS", "chorusEn", "chorusDepth", "chorusMix", "DEPTH", "MIX");
    if (isRiser)
        drawFxCard (thirdFxRect, "TREMOLO", "tremEn", "tremRate", "tremDepth", "RATE", "DEPTH");
    else
        drawFxCard (thirdFxRect, "REVERSE", "revEn",  "revLen",   "revLvl", "LENGTH", "LEVEL");
}

void StickkyChopAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto pt = e.getPosition();
    dragStartY = (float) e.y;

    if (stutterTabBounds.contains (pt)) { audioProcessor.setEngineTab (StickkyChopAudioProcessor::EngineTab::Stutter); repaint(); return; }
    if (riserTabBounds.contains (pt))   { audioProcessor.setEngineTab (StickkyChopAudioProcessor::EngineTab::Riser);   repaint(); return; }

    if (syncToggleBounds.contains (pt)) { toggleBoolParam ("autoSync"); repaint(); return; }
    if (bpmBoxBounds.contains (pt))
    {
        setParamNorm ("autoSync", 0.0f);
        dragTarget = DragTarget::Bpm;
        dragStartVal = getParamNorm ("bpm");
        return;
    }

    for (int i = 0; i < 3; ++i)
    {
        if (modeBtnBounds[i].contains (pt))
        {
            if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (audioProcessor.apvts.getParameter ("chopMode")))
                *p = i;
            audioProcessor.rebuildRenderedSlice();
            repaint();
            return;
        }
    }

    if (captureBtnBounds.contains (pt)) { audioProcessor.setRecording (! audioProcessor.isRecording()); repaint(); return; }
    if (playBtnBounds.contains (pt))    { audioProcessor.setPreviewing (! audioProcessor.isPreviewing()); repaint(); return; }
    if (stopBtnBounds.contains (pt))    { audioProcessor.stopAll(); repaint(); return; }
    if (dragDawBtnBounds.contains (pt))
    {
        auto file = audioProcessor.exportSelectionToTempWav();
        if (file.existsAsFile())
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
        return;
    }

    if (repeatsBoxBounds.contains (pt))
    {
        const int cur = (int) audioProcessor.apvts.getRawParameterValue ("repeats")->load();
        if (auto* p = dynamic_cast<juce::AudioParameterInt*> (audioProcessor.apvts.getParameter ("repeats")))
            *p = (cur % 16) + 1;
        audioProcessor.rebuildRenderedSlice();
        repaint();
        return;
    }
    if (rateBoxBounds.contains (pt))
    {
        const int cur = (int) audioProcessor.apvts.getRawParameterValue ("rate")->load();
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (audioProcessor.apvts.getParameter ("rate")))
            *p = (cur + 1) % 6;
        audioProcessor.rebuildRenderedSlice();
        repaint();
        return;
    }

    const bool isRiser = (audioProcessor.getEngineTab() == StickkyChopAudioProcessor::EngineTab::Riser);
    const juce::String p1Id = isRiser ? "riseLen" : "fadeIn";
    const juce::String amtId = isRiser ? "riseAmt" : "amount";

    if (fadeInKnobBounds.contains (pt)) { dragTarget = DragTarget::FadeIn; dragStartVal = getParamNorm (p1Id); return; }
    if (panKnobBounds.contains (pt))    { dragTarget = DragTarget::Pan;    dragStartVal = getParamNorm ("pan"); return; }
    if (amountSliderBounds.contains (pt))
    {
        dragTarget = DragTarget::Amount;
        const float v = juce::jlimit (0.0f, 1.0f, (float) (e.x - amountSliderBounds.getX()) / (float) amountSliderBounds.getWidth());
        setParamNorm (amtId, v);
        repaint();
        return;
    }

    auto checkFx = [&] (const FxCardRects& fx, const juce::String& enId, const juce::String& k1Id, const juce::String& k2Id,
                        DragTarget t1, DragTarget t2) -> bool
    {
        if (fx.toggle.contains (pt)) { toggleBoolParam (enId); repaint(); return true; }
        if (fx.knob1.contains (pt))  { dragTarget = t1; dragStartVal = getParamNorm (k1Id); return true; }
        if (fx.knob2.contains (pt))  { dragTarget = t2; dragStartVal = getParamNorm (k2Id); return true; }
        return false;
    };

    if (checkFx (phoneRect,  "phoneEn",  "phoneTone",   "phoneMix",  DragTarget::PhoneTone,   DragTarget::PhoneMix)) return;
    if (checkFx (chorusRect, "chorusEn", "chorusDepth", "chorusMix", DragTarget::ChorusDepth, DragTarget::ChorusMix)) return;
    if (isRiser)
    {
        if (checkFx (thirdFxRect, "tremEn", "tremRate", "tremDepth", DragTarget::ThirdP1, DragTarget::ThirdP2)) return;
    }
    else
    {
        if (checkFx (thirdFxRect, "revEn", "revLen", "revLvl", DragTarget::ThirdP1, DragTarget::ThirdP2)) return;
    }

    if (inputLaneBounds.contains (pt) || outputLaneBounds.contains (pt))
    {
        const auto lane = inputLaneBounds.contains (pt) ? inputLaneBounds : outputLaneBounds;
        selAnchor = juce::jlimit (0.0, 1.0, (double) (e.x - lane.getX()) / (double) lane.getWidth());
        audioProcessor.setSelection (selAnchor, selAnchor + 0.16);
        dragTarget = DragTarget::Selection;
        repaint();
    }
}

void StickkyChopAudioProcessorEditor::mouseDrag (const juce::MouseEvent& e)
{
    const float dy = (dragStartY - (float) e.y) * 0.005f;
    const bool isRiser = (audioProcessor.getEngineTab() == StickkyChopAudioProcessor::EngineTab::Riser);

    switch (dragTarget)
    {
        case DragTarget::Bpm:         setParamNorm ("bpm", dragStartVal + dy * 1.4f); break;
        case DragTarget::FadeIn:      setParamNorm (isRiser ? "riseLen" : "fadeIn", dragStartVal + dy); break;
        case DragTarget::Pan:         setParamNorm ("pan", dragStartVal + dy * 1.6f); break;
        case DragTarget::Amount:
        {
            const float v = juce::jlimit (0.0f, 1.0f, (float) (e.x - amountSliderBounds.getX()) / (float) amountSliderBounds.getWidth());
            setParamNorm (isRiser ? "riseAmt" : "amount", v);
            break;
        }
        case DragTarget::PhoneTone:   setParamNorm ("phoneTone",   dragStartVal + dy); break;
        case DragTarget::PhoneMix:    setParamNorm ("phoneMix",    dragStartVal + dy); break;
        case DragTarget::ChorusDepth: setParamNorm ("chorusDepth", dragStartVal + dy); break;
        case DragTarget::ChorusMix:   setParamNorm ("chorusMix",   dragStartVal + dy); break;
        case DragTarget::ThirdP1:     setParamNorm (isRiser ? "tremRate"  : "revLen", dragStartVal + dy); break;
        case DragTarget::ThirdP2:     setParamNorm (isRiser ? "tremDepth" : "revLvl", dragStartVal + dy); break;
        case DragTarget::Selection:
        {
            const double cur = juce::jlimit (0.0, 1.0, (double) (e.x - inputLaneBounds.getX()) / (double) inputLaneBounds.getWidth());
            audioProcessor.setSelection (selAnchor, cur);
            break;
        }
        default: break;
    }
    repaint();
}

void StickkyChopAudioProcessorEditor::mouseUp (const juce::MouseEvent&) { dragTarget = DragTarget::None; }

void StickkyChopAudioProcessorEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const auto pt = e.getPosition();
    const int step = wheel.deltaY > 0.0f ? 1 : -1;
    if (bpmBoxBounds.contains (pt))
    {
        setParamNorm ("autoSync", 0.0f);
        const float cur = audioProcessor.apvts.getRawParameterValue ("bpm")->load();
        if (auto* p = audioProcessor.apvts.getParameter ("bpm"))
            p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (60.0f, 220.0f, cur + step)));
        repaint();
    }
    else if (repeatsBoxBounds.contains (pt))
    {
        const int cur = (int) audioProcessor.apvts.getRawParameterValue ("repeats")->load();
        if (auto* p = dynamic_cast<juce::AudioParameterInt*> (audioProcessor.apvts.getParameter ("repeats")))
            *p = juce::jlimit (1, 32, cur + step);
        audioProcessor.rebuildRenderedSlice();
        repaint();
    }
    else if (rateBoxBounds.contains (pt))
    {
        const int cur = (int) audioProcessor.apvts.getRawParameterValue ("rate")->load();
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (audioProcessor.apvts.getParameter ("rate")))
            *p = juce::jlimit (0, 5, cur + step);
        audioProcessor.rebuildRenderedSlice();
        repaint();
    }
}