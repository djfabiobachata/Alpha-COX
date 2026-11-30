#include "Widgets.h"
#include "../Parameters.h"
#include <juce_dsp/juce_dsp.h>
#include <cstring>

namespace alphacox
{
using namespace juce;

//==============================================================================
void drawLedReadout (Graphics& g, Rectangle<float> r, const String& text, Colour colour, float fontHeight)
{
    g.setColour (Colours::black);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (theme::lcdBack);
    g.fillRoundedRectangle (r.reduced (1.5f), 2.5f);
    g.setColour (Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (r.expanded (0.5f), 3.5f, 1.0f);

    const auto font = theme::monoFont (fontHeight);
    g.setFont (font);
    // glow
    g.setColour (colour.withAlpha (0.22f));
    g.drawText (text, r.translated (0.0f, 0.6f).toNearestInt(), Justification::centred, false);
    g.setColour (colour);
    g.drawText (text, r.toNearestInt(), Justification::centred, false);

    g.setColour (Colours::white.withAlpha (0.035f));
    g.fillRoundedRectangle (r.reduced (1.5f).removeFromTop (r.getHeight() * 0.45f), 2.5f);
}

//==============================================================================
Knob::Knob (AudioProcessorValueTreeState& state, const String& paramId, const String& labelText, Size s, bool bipolar)
    : label (labelText), size (s)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.22f, MathConstants<float>::pi * 2.78f, true);
    slider.setMouseDragSensitivity (s == Size::Large ? 320 : 240);
    slider.setVelocityModeParameters (0.6, 1, 0.08, true, ModifierKeys::shiftModifier); // SHIFT = fine adjust
    slider.getProperties().set ("bipolar", bipolar);
    addAndMakeVisible (slider);

    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);

    if (auto* param = state.getParameter (paramId))
    {
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        slider.setTooltip (param->getName (64) + "  -  double-click: default value, SHIFT: fine adjust");
    }

    slider.onValueChange = [this] { repaint (readoutArea); };
}

void Knob::paint (Graphics& g)
{
    const float labelH = size == Size::Large ? 16.0f : (size == Size::Medium ? 14.5f : 13.0f);
    g.setFont (theme::labelFont (labelH).withExtraKerningFactor (0.1f));
    g.setColour (theme::cream);
    g.drawText (label.toUpperCase(), labelArea, Justification::centred, false);

    const float fh = size == Size::Large ? 14.0f : 12.0f;
    drawLedReadout (g, readoutArea.toFloat(), slider.getTextFromValue (slider.getValue()), theme::crtTrace, fh);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    const int labelH = size == Size::Large ? 20 : 17;
    const int readH  = size == Size::Large ? 20 : 17;
    labelArea = r.removeFromTop (labelH);
    auto bottom = r.removeFromBottom (readH);
    const int rw = jmin (bottom.getWidth(), size == Size::Large ? 92 : 74);
    readoutArea = bottom.withSizeKeepingCentre (rw, readH);
    r.removeFromBottom (2);
    slider.setBounds (r);
}

//==============================================================================
ChoiceButtons::ChoiceButtons (AudioProcessorValueTreeState& state, const String& paramId,
                              const StringArray& labels, int cols)
    : columns (jmax (1, cols))
{
    static int groupCounter = 4200;
    const int group = ++groupCounter;

    for (int i = 0; i < labels.size(); ++i)
    {
        auto* b = buttons.add (new TextButton (labels[i]));
        b->setRadioGroupId (group, dontSendNotification);
        b->getProperties().set ("led", true);
        b->onClick = [this, i]
        {
            if (attachment != nullptr)
                attachment->setValueAsCompleteGesture ((float) i);
        };
        addAndMakeVisible (b);
    }

    if (auto* param = state.getParameter (paramId))
    {
        attachment = std::make_unique<ParameterAttachment> (*param, [this] (float v) { update (v); }, nullptr);
        attachment->sendInitialUpdate();
    }
}

void ChoiceButtons::setTooltips (const StringArray& tips)
{
    for (int i = 0; i < jmin (tips.size(), buttons.size()); ++i)
        buttons[i]->setTooltip (tips[i]);
}

void ChoiceButtons::update (float v)
{
    const int idx = roundToInt (v);
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setToggleState (i == idx, dontSendNotification);
}

void ChoiceButtons::resized()
{
    const int n = buttons.size();
    if (n == 0)
        return;

    const int rows = (n + columns - 1) / columns;
    const int gap = 5;
    const float bw = (float) (getWidth() - gap * (columns - 1)) / (float) columns;
    const float bh = (float) (getHeight() - gap * (rows - 1)) / (float) rows;

    for (int i = 0; i < n; ++i)
    {
        const int col = i % columns, row = i / columns;
        buttons[i]->setBounds (roundToInt ((float) col * (bw + (float) gap)), roundToInt ((float) row * (bh + (float) gap)),
                               roundToInt (bw), roundToInt (bh));
    }
}

//==============================================================================
ToggleParam::ToggleParam (AudioProcessorValueTreeState& state, const String& paramId, const String& buttonText, bool orangeAccent)
    : TextButton (buttonText)
{
    setClickingTogglesState (true);
    getProperties().set ("led", true);
    if (orangeAccent)
        getProperties().set ("accent", "orange");
    attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (state, paramId, *this);
}

//==============================================================================
HistoryDisplay::HistoryDisplay (AlphaCoxAudioProcessor& p) : proc (p)
{
    thresholdParam = proc.apvts.getParameter (ids::threshold);
    for (auto& f : ring)
        f = { -100.0f, -100.0f, 0.0f };
    staticLayer.painter = [this] (Graphics& g) { paintStatic (g); };
    addAndMakeVisible (staticLayer);
    setTooltip ("Drag the yellow line to set the threshold (double-click = default)");
}

void HistoryDisplay::push (const HistoryFrame* frames, int num)
{
    for (int i = 0; i < num; ++i)
    {
        const float inDb = Decibels::gainToDecibels (frames[i].inPeak, -100.0f);
        ring[(size_t) writeIndex] = { inDb, Decibels::gainToDecibels (frames[i].outPeak, -100.0f), frames[i].grDb };
        writeIndex = (writeIndex + 1) % numFrames;
        latestInDb = inDb;
    }
}

void HistoryDisplay::resized()
{
    staticLayer.setBounds (getLocalBounds());
    plot = getLocalBounds().toFloat().reduced (4.0f);
    plot.removeFromLeft (30.0f);
    plot.removeFromRight (30.0f);
    plot.removeFromTop (22.0f);
    plot.removeFromBottom (8.0f);
}

float HistoryDisplay::dbToY (float db) const noexcept
{
    db = jlimit (-60.0f, 0.0f, db);
    return plot.getY() + (-db / 60.0f) * plot.getHeight();
}

float HistoryDisplay::yToDb (float y) const noexcept
{
    return jlimit (-60.0f, 0.0f, -((y - plot.getY()) / plot.getHeight()) * 60.0f);
}

float HistoryDisplay::grToY (float gr) const noexcept
{
    gr = jlimit (-30.0f, 0.0f, gr);
    return plot.getY() + (-gr / 30.0f) * plot.getHeight();
}

bool HistoryDisplay::nearThreshold (float y) const noexcept
{
    return thresholdParam != nullptr && std::abs (y - dbToY (proc.apvts.getRawParameterValue (ids::threshold)->load())) < 7.0f;
}

void HistoryDisplay::paintStatic (Graphics& g)
{
    // Everything that does not move: cached into an image by the StaticLayer child.
    const auto b = getLocalBounds().toFloat().reduced (2.0f);
    theme::drawInset (g, b, theme::crtBack, 6.0f);

    {
        ColourGradient vignette (theme::crtBack.brighter (0.25f), b.getCentreX(), b.getCentreY(),
                                 theme::crtBack.darker (0.8f), b.getX(), b.getY(), true);
        g.setGradientFill (vignette);
        g.fillRoundedRectangle (b, 6.0f);
    }

    const auto monoSmall = theme::monoFont (10.5f);
    g.setFont (monoSmall);

    for (int db = 0; db >= -60; db -= 12)
    {
        const float y = dbToY ((float) db);
        g.setColour (theme::crtGrid.withAlpha (db == 0 ? 0.9f : 0.6f));
        g.drawHorizontalLine (roundToInt (y), plot.getX(), plot.getRight());
        g.setColour (theme::crtTrace.withAlpha (0.45f));
        g.drawText (String (db), Rectangle<float> (b.getX() + 2.0f, y - 7.0f, 28.0f, 14.0f), Justification::centredRight, false);
    }
    for (int gr = 0; gr >= -24; gr -= 6)
    {
        const float y = grToY ((float) gr);
        g.setColour (theme::orange.withAlpha (0.55f));
        g.drawText (String (gr), Rectangle<float> (plot.getRight() + 3.0f, y - 7.0f, 26.0f, 14.0f), Justification::centredLeft, false);
    }
    for (int i = 1; i < 6; ++i)
    {
        const float x = plot.getX() + plot.getWidth() * (float) i / 6.0f;
        g.setColour (theme::crtGrid.withAlpha (0.35f));
        g.drawVerticalLine (roundToInt (x), plot.getY(), plot.getBottom());
    }

    {
        auto lg = Rectangle<float> (plot.getX(), b.getY() + 4.0f, plot.getWidth(), 16.0f);
        g.setFont (theme::labelFont (13.0f));
        auto item = [&] (const String& name, Colour c, float alpha)
        {
            auto r = lg.removeFromLeft (name.length() > 4 ? 76.0f : 54.0f);
            g.setColour (c.withAlpha (alpha));
            g.fillRect (r.removeFromLeft (14.0f).withSizeKeepingCentre (12.0f, 4.0f));
            g.setColour (theme::cream.withAlpha (0.75f));
            g.drawText (name, r.withTrimmedLeft (4.0f), Justification::centredLeft, false);
        };
        item ("INPUT", theme::crtTrace, 0.45f);
        item ("OUTPUT", theme::crtTrace, 1.0f);
        item ("G.R.", theme::orange, 1.0f);

        g.setColour (theme::crtTrace.withAlpha (0.5f));
        g.setFont (monoSmall);
        g.drawText ("dB", Rectangle<float> (b.getX() + 2.0f, b.getY() + 4.0f, 28.0f, 14.0f), Justification::centredRight, false);
        g.setColour (theme::orange.withAlpha (0.6f));
        g.drawText ("GR", Rectangle<float> (plot.getRight() + 3.0f, b.getY() + 4.0f, 26.0f, 14.0f), Justification::centredLeft, false);
    }

    g.setColour (Colours::black.withAlpha (0.10f));
    for (float y = b.getY(); y < b.getBottom(); y += 3.0f)
        g.fillRect (b.getX(), y, b.getWidth(), 1.0f);

    ColourGradient glass (Colours::white.withAlpha (0.07f), b.getX(), b.getY(), Colours::transparentWhite, b.getX(), b.getCentreY(), false);
    g.setGradientFill (glass);
    g.fillRoundedRectangle (b, 6.0f);
}

void HistoryDisplay::paintOverChildren (Graphics& g)
{
    // Only the moving traces are drawn every frame: simple paths, no gradients or glows.
    Path inPath, outPath, grPath;
    inPath.preallocateSpace (numFrames * 3 + 8);
    outPath.preallocateSpace (numFrames * 3 + 8);
    grPath.preallocateSpace (numFrames * 3 + 8);

    const float dx = plot.getWidth() / (float) (numFrames - 1);
    inPath.startNewSubPath (plot.getX(), plot.getBottom());

    for (int k = 0; k < numFrames; ++k)
    {
        const auto& f = ring[(size_t) ((writeIndex + k) % numFrames)];
        const float x = plot.getX() + (float) k * dx;
        const float yi = dbToY (f.inPeak);   // ring stores dB values
        const float yo = dbToY (f.outPeak);
        const float yg = grToY (f.grDb);

        inPath.lineTo (x, yi);
        if (k == 0) { outPath.startNewSubPath (x, yo); grPath.startNewSubPath (x, yg); }
        else        { outPath.lineTo (x, yo);          grPath.lineTo (x, yg); }
    }
    inPath.lineTo (plot.getRight(), plot.getBottom());
    inPath.closeSubPath();

    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (plot.toNearestInt());

        g.setColour (theme::crtTrace.withAlpha (0.16f));
        g.fillPath (inPath);
        g.setColour (theme::crtTrace);
        g.strokePath (outPath, PathStrokeType (1.5f));
        g.setColour (theme::orange);
        g.strokePath (grPath, PathStrokeType (2.0f));
    }

    const float thr = proc.apvts.getRawParameterValue (ids::threshold)->load();
    const float ty = dbToY (thr);
    const float dashes[] = { 7.0f, 4.0f };
    g.setColour (theme::yellow.withAlpha (hoverThreshold || dragging ? 1.0f : 0.8f));
    g.drawDashedLine ({ plot.getX(), ty, plot.getRight(), ty }, dashes, 2, hoverThreshold || dragging ? 2.0f : 1.4f);

    const Rectangle<float> tag (plot.getX() + 6.0f, ty - 17.0f, 92.0f, 14.0f);
    g.setColour (Colours::black.withAlpha (0.7f));
    g.fillRoundedRectangle (tag, 2.0f);
    g.setColour (theme::yellow);
    g.setFont (theme::monoFont (10.5f));
    g.drawText ("THR " + String (thr, 1) + " dB", tag, Justification::centred, false);
}

void HistoryDisplay::mouseMove (const MouseEvent& e)
{
    const bool near = nearThreshold (e.position.y);
    if (near != hoverThreshold)
    {
        hoverThreshold = near;
        setMouseCursor (near ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor);
        repaint();
    }
}

void HistoryDisplay::mouseDown (const MouseEvent& e)
{
    if (thresholdParam != nullptr && nearThreshold (e.position.y))
    {
        dragging = true;
        thresholdParam->beginChangeGesture();
    }
}

void HistoryDisplay::mouseDrag (const MouseEvent& e)
{
    if (! dragging || thresholdParam == nullptr)
        return;
    thresholdParam->setValueNotifyingHost (thresholdParam->convertTo0to1 (yToDb (e.position.y)));
    repaint();
}

void HistoryDisplay::mouseUp (const MouseEvent&)
{
    if (dragging && thresholdParam != nullptr)
        thresholdParam->endChangeGesture();
    dragging = false;
}

void HistoryDisplay::mouseDoubleClick (const MouseEvent& e)
{
    if (thresholdParam != nullptr && nearThreshold (e.position.y))
    {
        thresholdParam->beginChangeGesture();
        thresholdParam->setValueNotifyingHost (thresholdParam->getDefaultValue());
        thresholdParam->endChangeGesture();
    }
}

//==============================================================================
TransferDisplay::TransferDisplay (AlphaCoxAudioProcessor& p) : proc (p)
{
    staticLayer.painter = [this] (Graphics& g) { paintStatic (g); };
    addAndMakeVisible (staticLayer);
}

void TransferDisplay::resized()
{
    staticLayer.setBounds (getLocalBounds());
    auto area = getLocalBounds().toFloat().reduced (2.0f).reduced (8.0f);
    area.removeFromTop (12.0f);
    const float side = jmin (area.getWidth(), area.getHeight());
    plot = area.withSizeKeepingCentre (side, side);
}

TransferDisplay::Curve TransferDisplay::readCurve() const
{
    auto& s = proc.apvts;
    const auto style = (Style) jlimit (0, (int) Style::NumStyles - 1, (int) s.getRawParameterValue (ids::style)->load());
    return { s.getRawParameterValue (ids::threshold)->load(), s.getRawParameterValue (ids::ratio)->load(),
             CompressorEngine::effectiveKnee (style, s.getRawParameterValue (ids::knee)->load()),
             s.getRawParameterValue (ids::range)->load() };
}

float TransferDisplay::Curve::out (float in) const noexcept
{
    return in + jmax (CompressorEngine::staticGainDb (in, thr, ratio, knee), -range);
}

void TransferDisplay::refresh (float newInputDb)
{
    const auto c = readCurve();
    if (c.thr != curve.thr || c.ratio != curve.ratio || c.knee != curve.knee || c.range != curve.range)
    {
        curve = c;
        staticLayer.repaint();
        repaint();
    }

    newInputDb = jmax (-61.0f, newInputDb);
    if (std::abs (newInputDb - inputDb) > 0.3f)
    {
        inputDb = newInputDb;
        repaint (plot.expanded (10.0f).toNearestInt());
    }
}

void TransferDisplay::paintStatic (Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (2.0f);
    theme::drawInset (g, b, theme::crtBack, 5.0f);

    auto toX = [&] (float db) { return plot.getX() + (jlimit (-60.0f, 0.0f, db) + 60.0f) / 60.0f * plot.getWidth(); };
    auto toY = [&] (float db) { return plot.getBottom() - (jlimit (-60.0f, 0.0f, db) + 60.0f) / 60.0f * plot.getHeight(); };

    for (int db = -48; db < 0; db += 12)
    {
        g.setColour (theme::crtGrid.withAlpha (0.5f));
        g.drawHorizontalLine (roundToInt (toY ((float) db)), plot.getX(), plot.getRight());
        g.drawVerticalLine (roundToInt (toX ((float) db)), plot.getY(), plot.getBottom());
    }
    g.setColour (theme::crtGrid);
    g.drawRect (plot, 1.0f);

    const float dashes[] = { 3.0f, 3.0f };
    g.setColour (theme::crtTrace.withAlpha (0.25f));
    g.drawDashedLine ({ plot.getX(), plot.getBottom(), plot.getRight(), plot.getY() }, dashes, 2, 1.0f);

    Path p;
    for (float in = -60.0f; in <= 0.001f; in += 0.5f)
    {
        const float x = toX (in), y = toY (curve.out (in));
        if (in <= -60.0f) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }

    g.setColour (theme::crtTrace.withAlpha (0.2f));
    g.strokePath (p, PathStrokeType (4.5f));
    g.setColour (theme::crtTrace);
    g.strokePath (p, PathStrokeType (1.8f));

    g.setColour (theme::yellow.withAlpha (0.35f));
    g.drawVerticalLine (roundToInt (toX (curve.thr)), plot.getY(), plot.getBottom());

    g.setFont (theme::labelFont (12.5f));
    g.setColour (theme::cream.withAlpha (0.8f));
    g.drawText ("TRANSFER", Rectangle<float> (b.getX() + 8.0f, b.getY() + 3.0f, 80.0f, 14.0f), Justification::centredLeft, false);
    g.setColour (theme::crtTrace);
    g.setFont (theme::monoFont (11.0f));
    g.drawText (formatRatio (curve.ratio, 0), Rectangle<float> (b.getRight() - 68.0f, b.getY() + 3.0f, 60.0f, 14.0f), Justification::centredRight, false);

    g.setColour (Colours::black.withAlpha (0.10f));
    for (float y = b.getY(); y < b.getBottom(); y += 3.0f)
        g.fillRect (b.getX(), y, b.getWidth(), 1.0f);
}

void TransferDisplay::paintOverChildren (Graphics& g)
{
    if (inputDb <= -60.0f)
        return;

    const float x = plot.getX() + (jlimit (-60.0f, 0.0f, inputDb) + 60.0f) / 60.0f * plot.getWidth();
    const float y = plot.getBottom() - (jlimit (-60.0f, 0.0f, curve.out (inputDb)) + 60.0f) / 60.0f * plot.getHeight();
    g.setColour (theme::orange.withAlpha (0.3f));
    g.fillEllipse (x - 7.0f, y - 7.0f, 14.0f, 14.0f);
    g.setColour (theme::orange);
    g.fillEllipse (x - 3.5f, y - 3.5f, 7.0f, 7.0f);
}

//==============================================================================
float GainReductionMeter::grToPos (float gr)
{
    gr = jlimit (-20.0f, 0.0f, gr);
    return 1.0f - std::log10 (1.0f + 9.0f * (-gr / 20.0f));
}

GainReductionMeter::GainReductionMeter()
{
    face.painter = [this] (Graphics& g) { paintFace (g); };
    addAndMakeVisible (face);
}

void GainReductionMeter::resized()
{
    face.setBounds (getLocalBounds());
    geo.face = getLocalBounds().toFloat().reduced (2.0f).reduced (5.0f);
    geo.h = geo.face.getHeight();
    geo.R = geo.h * 0.78f;
    geo.pivot = { geo.face.getCentreX(), geo.face.getBottom() + geo.h * 0.14f };
}

void GainReductionMeter::setGainReduction (float grDb)
{
    const float target = grToPos (grDb);
    const float k = target < needlePos ? 0.6f : 0.15f;
    const float newPos = needlePos + (target - needlePos) * k;
    if (std::abs (newPos - needlePos) > 0.002f)
    {
        needlePos = newPos;
        repaint (geo.face.toNearestInt());
    }
}

void GainReductionMeter::paintFace (Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (2.0f);
    theme::drawInset (g, b, Colours::black, 5.0f);
    const auto& f = geo.face;
    const float h = geo.h, R = geo.R;

    {
        ColourGradient grad (Colour (0xfff9dc6a), f.getCentreX(), f.getY() + h * 0.35f,
                             Colour (0xffc99512), f.getX(), f.getBottom(), true);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (f, 3.0f);
    }

    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (f.toNearestInt());

    {
        Path zone;
        zone.addCentredArc (geo.pivot.x, geo.pivot.y, R - 3.0f, R - 3.0f, 0.0f,
                            geo.angleFor (grToPos (-20.0f)), geo.angleFor (grToPos (-10.0f)), true);
        g.setColour (theme::orange);
        g.strokePath (zone, PathStrokeType (5.0f));
    }

    Path arc;
    arc.addCentredArc (geo.pivot.x, geo.pivot.y, R, R, 0.0f, -Geometry::maxA, Geometry::maxA, true);
    g.setColour (Colour (0xff1a1408));
    g.strokePath (arc, PathStrokeType (1.2f));

    const float marks[] = { 0.0f, -1.0f, -2.0f, -3.0f, -5.0f, -7.0f, -10.0f, -15.0f, -20.0f };
    g.setFont (theme::labelFont (jlimit (9.0f, 13.0f, h * 0.11f)));
    for (float m : marks)
    {
        const float a = geo.angleFor (grToPos (m));
        g.setColour (Colour (0xff1a1408));
        g.drawLine (Line<float> (geo.pt (a, R), geo.pt (a, R + 6.0f)), 1.4f);
        const auto tp = geo.pt (a, R + 14.0f);
        g.drawText (String ((int) std::abs (m)), Rectangle<float> (tp.x - 12.0f, tp.y - 7.0f, 24.0f, 14.0f), Justification::centred, false);
    }
    for (float m = -1.0f; m > -20.0f; m -= 1.0f)
    {
        const float a = geo.angleFor (grToPos (m));
        g.setColour (Colour (0xff1a1408).withAlpha (0.6f));
        g.drawLine (Line<float> (geo.pt (a, R), geo.pt (a, R + 3.0f)), 0.8f);
    }

    g.setColour (Colour (0xff1a1408));
    g.setFont (theme::headingFont (jlimit (9.0f, 14.0f, h * 0.12f)).withExtraKerningFactor (0.12f));
    g.drawText ("GAIN REDUCTION", Rectangle<float> (f.getX(), f.getBottom() - h * 0.44f, f.getWidth(), h * 0.14f), Justification::centred, false);

    ColourGradient glassGrad (Colours::white.withAlpha (0.22f), f.getX(), f.getY(), Colours::transparentWhite, f.getX(), f.getY() + h * 0.5f, false);
    g.setGradientFill (glassGrad);
    g.fillRect (f.withHeight (h * 0.5f));

    // cover plate (the needle pivot hides behind it; redrawn over the needle below)
    const auto plate = Rectangle<float> (f.getX(), f.getBottom() - h * 0.20f, f.getWidth(), h * 0.20f + 2.0f);
    g.setColour (Colour (0xff0c0c0d));
    g.fillRect (plate);
    g.setColour (theme::yellow);
    g.setFont (theme::labelFont (jlimit (8.5f, 12.0f, h * 0.10f)).withExtraKerningFactor (0.2f));
    g.drawText (String (CharPointer_UTF8 ("ALPHA  \xc2\xb7  dB")), plate, Justification::centred, false);
}

void GainReductionMeter::paintOverChildren (Graphics& g)
{
    const auto& f = geo.face;
    // the needle stops at the cover plate, so the plate never needs redrawing
    const float plateTop = f.getBottom() - geo.h * 0.20f;

    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (f.withBottom (plateTop).toNearestInt());

    const float a = geo.angleFor (needlePos);
    const auto tip = geo.pt (a, geo.R + 8.0f);
    g.setColour (Colours::black.withAlpha (0.25f));
    g.drawLine (Line<float> (geo.pivot.translated (2.0f, 1.0f), tip.translated (2.0f, 1.0f)), 2.0f);
    g.setColour (Colour (0xff111111));
    g.drawLine (Line<float> (geo.pivot, tip), 1.6f);
}

//==============================================================================
LevelMeters::LevelMeters()
{
    staticLayer.painter = [this] (Graphics& g) { paintStatic (g); };
    addAndMakeVisible (staticLayer);
}

void LevelMeters::resized()
{
    staticLayer.setBounds (getLocalBounds());
    auto b = getLocalBounds().toFloat();
    b.removeFromBottom (16.0f);
    b.removeFromTop (2.0f);
    bars = b;

    const float w = b.getWidth();
    bw = jmin (9.0f, w / 9.0f);
    const float x[5] = { w * 0.08f, w * 0.08f + bw + 3.0f, w * 0.5f - bw * 0.5f, w * 0.92f - bw * 2.0f - 3.0f, w * 0.92f - bw };
    for (int i = 0; i < 5; ++i)
        xs[i] = x[i];
}

int LevelMeters::numSegments() const
{
    return jmax (4, (int) ((bars.getHeight() + 1.0f) / 4.0f));
}

Rectangle<float> LevelMeters::barRect (int i) const
{
    return { bars.getX() + xs[i], bars.getY(), bw, bars.getHeight() };
}

void LevelMeters::setLevels (float inL, float inR, float gr, float outL, float outR)
{
    const float target[5] = { Decibels::gainToDecibels (inL, -100.0f), Decibels::gainToDecibels (inR, -100.0f), gr,
                              Decibels::gainToDecibels (outL, -100.0f), Decibels::gainToDecibels (outR, -100.0f) };
    const int n = numSegments();
    bool changed = false;

    for (int i = 0; i < 5; ++i)
    {
        int lit, pk = -1;
        if (i == 2)
        {
            levels[i] = target[i] < levels[i] ? target[i] : jmin (0.0f, levels[i] + 1.5f);
            lit = jlimit (0, n, (int) (-levels[i] / 30.0f * (float) n + 0.5f));
        }
        else
        {
            levels[i] = jmax (target[i], levels[i] - 2.4f);
            if (levels[i] >= peaks[i]) { peaks[i] = levels[i]; peakHold[i] = 25; }
            else if (--peakHold[i] < 0) peaks[i] = jmax (-100.0f, peaks[i] - 1.6f);
            lit = jlimit (0, n, (int) ((levels[i] + 60.0f) / 66.0f * (float) n + 0.5f));
            pk = peaks[i] > -60.0f ? jlimit (0, n, (int) ((peaks[i] + 60.0f) / 66.0f * (float) n)) : -1;
        }

        if (lit != litShown[i] || pk != peakShown[i])
        {
            litShown[i] = lit;
            peakShown[i] = pk;
            changed = true;
        }
    }

    if (changed)
        repaint (bars.toNearestInt());
}

void LevelMeters::paintStatic (Graphics& g)
{
    const int n = numSegments();
    for (int i = 0; i < 5; ++i)
    {
        const auto r = barRect (i);
        g.setColour (Colours::black);
        g.fillRoundedRectangle (r.expanded (1.5f), 2.0f);

        for (int k = 0; k < n; ++k)
        {
            Colour col = theme::orange;
            if (i != 2)
            {
                const float segDb = -60.0f + ((float) k + 0.5f) / (float) n * 66.0f;
                col = segDb > 0.0f ? theme::orange : (segDb > -6.0f ? Colour (0xffffa63a) : theme::yellow);
            }
            g.setColour (col.withAlpha (0.08f));
            g.fillRect (r.getX(), r.getBottom() - (float) (k + 1) * 4.0f + 1.0f, r.getWidth(), 3.0f);
        }
    }

    auto labels = getLocalBounds().toFloat().removeFromBottom (16.0f);
    g.setFont (theme::labelFont (10.5f));
    g.setColour (theme::cream);
    g.drawText ("IN",  Rectangle<float> (bars.getX() + xs[0] - 2.0f, labels.getY(), xs[1] - xs[0] + bw + 4.0f, 16.0f), Justification::centred, false);
    g.setColour (theme::orange);
    g.drawText ("GR",  Rectangle<float> (bars.getX() + xs[2] - 5.0f, labels.getY(), bw + 10.0f, 16.0f), Justification::centred, false);
    g.setColour (theme::cream);
    g.drawText ("OUT", Rectangle<float> (bars.getX() + xs[3] - 4.0f, labels.getY(), xs[4] - xs[3] + bw + 8.0f, 16.0f), Justification::centred, false);
}

void LevelMeters::paintOverChildren (Graphics& g)
{
    const int n = numSegments();
    for (int i = 0; i < 5; ++i)
    {
        const auto r = barRect (i);
        if (i == 2)
        {
            // gain reduction grows downwards from the top
            g.setColour (theme::orange);
            for (int k = 0; k < litShown[i]; ++k)
                g.fillRect (r.getX(), r.getY() + (float) k * 4.0f, r.getWidth(), 3.0f);
            continue;
        }

        for (int k = 0; k < litShown[i]; ++k)
        {
            const float segDb = -60.0f + ((float) k + 0.5f) / (float) n * 66.0f;
            g.setColour (segDb > 0.0f ? theme::orange : (segDb > -6.0f ? Colour (0xffffa63a) : theme::yellow));
            g.fillRect (r.getX(), r.getBottom() - (float) (k + 1) * 4.0f + 1.0f, r.getWidth(), 3.0f);
        }

        if (peakShown[i] >= 0)
        {
            const float y = r.getBottom() - (float) peakShown[i] * 4.0f;
            g.setColour (peaks[i] > 0.0f ? theme::orange : theme::cream);
            g.fillRect (r.getX(), jlimit (r.getY(), r.getBottom() - 1.5f, y), r.getWidth(), 1.5f);
        }
    }
}

//==============================================================================
void StatusTerminal::setLines (const StringArray& newLines)
{
    if (newLines != lines)
    {
        lines = newLines;
        repaint();
    }
}

void StatusTerminal::tick()
{
    if (++blink % 15 == 0)
        repaint();
}

void StatusTerminal::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (2.0f);
    theme::drawInset (g, b, theme::lcdBack, 4.0f);

    const auto font = theme::monoFont (11.5f);
    g.setFont (font);
    auto r = b.reduced (8.0f, 5.0f);
    const float lh = 14.5f;

    for (int i = 0; i < lines.size(); ++i)
    {
        const auto line = r.removeFromTop (lh);
        g.setColour (theme::crtTrace.withAlpha (i == 0 ? 1.0f : 0.82f));
        g.drawText (lines[i], line, Justification::centredLeft, true);

        if (i == lines.size() - 1 && (blink / 15) % 2 == 0)
        {
            const float tw = GlyphArrangement::getStringWidth (font, lines[i]);
            g.fillRect (line.getX() + tw + 3.0f, line.getY() + 2.0f, 7.0f, lh - 4.0f);
        }
    }

    g.setColour (Colours::black.withAlpha (0.12f));
    for (float y = b.getY(); y < b.getBottom(); y += 3.0f)
        g.fillRect (b.getX(), y, b.getWidth(), 1.0f);
}

//==============================================================================
void SidechainCurve::refreshIfChanged()
{
    const float now[4] = { state.getRawParameterValue (ids::scHighpass)->load(), state.getRawParameterValue (ids::scLowpass)->load(),
                           state.getRawParameterValue (ids::scBellFreq)->load(), state.getRawParameterValue (ids::scBellGain)->load() };
    if (std::memcmp (now, last, sizeof (now)) != 0)
    {
        std::memcpy (last, now, sizeof (now));
        repaint();
    }
}

void SidechainCurve::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (2.0f);
    theme::drawInset (g, b, theme::crtBack, 4.0f);
    const auto plot = b.reduced (6.0f, 6.0f);

    const double sr = 48000.0;
    const float hpF = state.getRawParameterValue (ids::scHighpass)->load();
    const float lpF = state.getRawParameterValue (ids::scLowpass)->load();
    const float bf  = state.getRawParameterValue (ids::scBellFreq)->load();
    const float bg  = state.getRawParameterValue (ids::scBellGain)->load();

    auto hp = dsp::IIR::Coefficients<float>::makeHighPass (sr, jlimit (10.0f, 20000.0f, hpF), 0.7071f);
    auto lp = dsp::IIR::Coefficients<float>::makeLowPass (sr, jlimit (10.0f, 23000.0f, lpF), 0.7071f);
    auto pk = dsp::IIR::Coefficients<float>::makePeakFilter (sr, jlimit (20.0f, 20000.0f, bf), 1.2f, Decibels::decibelsToGain (bg));

    auto freqToX = [&] (double f) { return plot.getX() + (float) (std::log (f / 20.0) / std::log (1000.0)) * plot.getWidth(); };
    auto dbToY = [&] (float db) { return plot.getCentreY() - jlimit (-30.0f, 30.0f, db) / 30.0f * plot.getHeight() * 0.5f; };

    for (double f : { 100.0, 1000.0, 10000.0 })
    {
        g.setColour (theme::crtGrid.withAlpha (0.7f));
        g.drawVerticalLine (roundToInt (freqToX (f)), plot.getY(), plot.getBottom());
    }
    g.setColour (theme::crtGrid);
    g.drawHorizontalLine (roundToInt (plot.getCentreY()), plot.getX(), plot.getRight());

    Path p;
    const int n = jmax (32, (int) plot.getWidth());
    for (int i = 0; i <= n; ++i)
    {
        const double f = 20.0 * std::pow (1000.0, (double) i / n);
        double mag = hp->getMagnitudeForFrequency (f, sr) * lp->getMagnitudeForFrequency (f, sr);
        if (std::abs (bg) > 0.01f)
            mag *= pk->getMagnitudeForFrequency (f, sr);
        const float y = dbToY ((float) Decibels::gainToDecibels (mag, -60.0));
        if (i == 0) p.startNewSubPath (freqToX (f), y); else p.lineTo (freqToX (f), y);
    }

    g.setColour (theme::crtTrace.withAlpha (0.2f));
    g.strokePath (p, PathStrokeType (4.0f));
    g.setColour (theme::crtTrace);
    g.strokePath (p, PathStrokeType (1.5f));

    g.setFont (theme::monoFont (9.5f));
    g.setColour (theme::crtTrace.withAlpha (0.5f));
    g.drawText ("100", Rectangle<float> (freqToX (100.0) + 2.0f, plot.getBottom() - 11.0f, 30.0f, 10.0f), Justification::centredLeft, false);
    g.drawText ("1k", Rectangle<float> (freqToX (1000.0) + 2.0f, plot.getBottom() - 11.0f, 30.0f, 10.0f), Justification::centredLeft, false);
    g.drawText ("10k", Rectangle<float> (freqToX (10000.0) + 2.0f, plot.getBottom() - 11.0f, 30.0f, 10.0f), Justification::centredLeft, false);
    g.setFont (theme::labelFont (11.0f));
    g.setColour (theme::cream.withAlpha (0.7f));
    g.drawText ("SC EQ", Rectangle<float> (plot.getX() + 2.0f, plot.getY(), 60.0f, 12.0f), Justification::centredLeft, false);

    g.setColour (Colours::black.withAlpha (0.10f));
    for (float y = b.getY(); y < b.getBottom(); y += 3.0f)
        g.fillRect (b.getX(), y, b.getWidth(), 1.0f);
}

//==============================================================================
void VentGrille::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (Colour (0xff18181b));
    g.fillRoundedRectangle (b, 4.0f);
    g.setColour (Colour (0xff2e2e33));
    g.drawRoundedRectangle (b, 4.0f, 1.0f);

    const auto inner = b.reduced (6.0f, 7.0f);
    const int slots = jmax (3, (int) (inner.getWidth() / 7.0f));
    const float sw = inner.getWidth() / (float) slots;
    for (int i = 0; i < slots; ++i)
    {
        const auto s = Rectangle<float> (inner.getX() + (float) i * sw + sw * 0.25f, inner.getY(), sw * 0.5f, inner.getHeight());
        g.setColour (Colours::black);
        g.fillRoundedRectangle (s, sw * 0.25f);
        g.setColour (theme::yellow.withAlpha (0.10f));
        g.drawHorizontalLine (roundToInt (s.getBottom()), s.getX(), s.getRight());
    }
}

} // namespace alphacox
