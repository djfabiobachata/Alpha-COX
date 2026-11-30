#include "AlphaLookAndFeel.h"

namespace alphacox
{
using namespace juce;

AlphaLookAndFeel::AlphaLookAndFeel()
{
    setColour (ResizableWindow::backgroundColourId, theme::background);
    setColour (PopupMenu::backgroundColourId, Colour (0xff111113));
    setColour (PopupMenu::textColourId, theme::cream);
    setColour (PopupMenu::highlightedBackgroundColourId, theme::yellow);
    setColour (PopupMenu::highlightedTextColourId, Colours::black);
    setColour (ComboBox::textColourId, theme::yellow);
    setColour (ComboBox::backgroundColourId, theme::lcdBack);
    setColour (ComboBox::outlineColourId, Colours::black);
    setColour (ComboBox::arrowColourId, theme::yellow);
    setColour (TextButton::textColourOffId, theme::cream);
    setColour (TextButton::textColourOnId, theme::yellow);
    setColour (TooltipWindow::backgroundColourId, Colour (0xff111113));
    setColour (TooltipWindow::textColourId, theme::cream);
    setColour (TooltipWindow::outlineColourId, theme::yellowDim);
    setColour (Label::textColourId, theme::cream);
}

//==============================================================================
void AlphaLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, Slider& s)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat();
    const float diameter = jmin (bounds.getWidth(), bounds.getHeight()) - 2.0f;
    const float outerR = diameter * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool enabled = s.isEnabled();

    // --- scala con tacche ---------------------------------------------------------
    const int ticks = 11;
    for (int i = 0; i < ticks; ++i)
    {
        const float a = startAngle + (float) i / (float) (ticks - 1) * (endAngle - startAngle);
        const bool major = (i == 0 || i == ticks - 1 || i == ticks / 2);
        const float r1 = outerR - (major ? 5.0f : 3.5f);
        const float r2 = outerR;
        const float sx = std::sin (a), cy = -std::cos (a);
        g.setColour ((major ? theme::cream : theme::muted).withAlpha (enabled ? 0.85f : 0.3f));
        g.drawLine (c.x + sx * r1, c.y + cy * r1, c.x + sx * r2, c.y + cy * r2, major ? 1.6f : 1.1f);
    }

    // --- arco del valore --------------------------------------------------------------
    const float arcR = outerR - 8.0f;
    const float arcW = jmax (2.0f, diameter * 0.04f);
    {
        Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (Colour (0xff050505));
        g.strokePath (track, PathStrokeType (arcW + 2.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Colour (0xff2a2a2e));
        g.strokePath (track, PathStrokeType (arcW, PathStrokeType::curved, PathStrokeType::rounded));

        const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
        const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
        if (std::abs (angle - from) > 0.001f)
        {
            Path val;
            val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, jmin (from, angle), jmax (from, angle), true);
            g.setColour (theme::yellow.withAlpha (enabled ? 0.25f : 0.08f));
            g.strokePath (val, PathStrokeType (arcW + 4.0f, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour (enabled ? theme::yellow : theme::yellowDim);
            g.strokePath (val, PathStrokeType (arcW, PathStrokeType::curved, PathStrokeType::rounded));
        }
    }

    // --- corpo della manopola (zigrinato) ------------------------------------------------
    const float kr = arcR - arcW - 4.0f;
    if (kr < 4.0f)
        return;

    g.setColour (Colours::black.withAlpha (0.65f));
    g.fillEllipse (c.x - kr - 1.0f, c.y - kr + 3.0f, (kr + 1.0f) * 2.0f, (kr + 1.0f) * 2.0f);

    {
        ColourGradient grad (Colour (0xff3a3a40), c.x, c.y - kr, Colour (0xff0b0b0d), c.x, c.y + kr, false);
        g.setGradientFill (grad);
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
    }

    const int ridges = jlimit (18, 48, (int) (kr * 1.6f));
    for (int i = 0; i < ridges; ++i)
    {
        const float a = angle + MathConstants<float>::twoPi * (float) i / (float) ridges;
        const float sx = std::sin (a), cy = -std::cos (a);
        const float light = 0.5f + 0.5f * -cy; // luce dall'alto
        g.setColour (Colours::white.withAlpha (0.03f + 0.10f * light));
        g.drawLine (c.x + sx * kr * 0.80f, c.y + cy * kr * 0.80f, c.x + sx * kr * 0.98f, c.y + cy * kr * 0.98f, 1.0f);
    }

    const float capR = kr * 0.76f;
    {
        ColourGradient grad (Colour (0xff2c2c31), c.x - capR * 0.4f, c.y - capR, Colour (0xff0e0e10), c.x + capR * 0.3f, c.y + capR, true);
        g.setGradientFill (grad);
        g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
        g.setColour (Colours::white.withAlpha (0.10f));
        g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);
        g.setColour (Colours::black.withAlpha (0.7f));
        g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.0f);
    }

    // --- indicatore ---------------------------------------------------------------------
    const float sx = std::sin (angle), cy = -std::cos (angle);
    const float pw = jmax (2.0f, kr * 0.12f);
    const Line<float> pointer (c.x + sx * capR * 0.18f, c.y + cy * capR * 0.18f, c.x + sx * kr * 0.93f, c.y + cy * kr * 0.93f);

    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawLine (pointer.withShortenedEnd (-1.0f), pw + 2.0f);
    g.setColour (enabled ? theme::yellow : theme::yellowDim);
    {
        Path p;
        p.addLineSegment (pointer, pw);
        g.strokePath (p, PathStrokeType (pw, PathStrokeType::curved, PathStrokeType::rounded));
    }

    if (s.isMouseButtonDown() || s.isMouseOverOrDragging())
    {
        const float dotR = jmax (1.8f, pw * 0.55f);
        const auto tip = pointer.getEnd();
        g.setColour (theme::orange.withAlpha (0.35f));
        g.fillEllipse (tip.x - dotR * 2.2f, tip.y - dotR * 2.2f, dotR * 4.4f, dotR * 4.4f);
        g.setColour (theme::orange);
        g.fillEllipse (tip.x - dotR, tip.y - dotR, dotR * 2.0f, dotR * 2.0f);
    }

    g.setColour (Colour (0xff060607));
    const float dimple = jmax (1.5f, kr * 0.08f);
    g.fillEllipse (c.x - dimple, c.y - dimple, dimple * 2.0f, dimple * 2.0f);
}

//==============================================================================
void AlphaLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const bool on = b.getToggleState();
    const float corner = jmin (5.0f, r.getHeight() * 0.25f);

    g.setColour (Colours::black);
    g.fillRoundedRectangle (r.translated (0.0f, down ? 0.5f : 1.5f), corner);

    ColourGradient grad (on ? Colour (0xff2b2a24) : Colour (0xff2a2a2e), r.getX(), r.getY(),
                         on ? Colour (0xff15140f) : Colour (0xff151517), r.getX(), r.getBottom(), false);
    if (down)
        grad = ColourGradient (Colour (0xff121214), r.getX(), r.getY(), Colour (0xff1e1e21), r.getX(), r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, corner);

    g.setColour (on ? theme::yellowDim : (highlighted ? Colour (0xff4a4a50) : Colour (0xff36363b)));
    g.drawRoundedRectangle (r, corner, 1.0f);
    g.setColour (Colours::white.withAlpha (0.06f));
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + corner, r.getRight() - corner);

    const bool isToggle = b.getClickingTogglesState() || b.getRadioGroupId() != 0
                          || (bool) b.getProperties().getWithDefault ("led", false);
    if (isToggle)
    {
        const bool orangeLed = b.getProperties().getWithDefault ("accent", "") == var ("orange");
        const auto ledOn = orangeLed ? theme::orange : theme::yellow;
        const float d = jlimit (5.0f, 8.0f, r.getHeight() * 0.28f);
        const Rectangle<float> led (r.getX() + 7.0f, r.getCentreY() - d * 0.5f, d, d);

        if (on)
        {
            g.setColour (ledOn.withAlpha (0.25f));
            g.fillEllipse (led.expanded (d * 0.6f));
        }
        g.setColour (on ? ledOn : (orangeLed ? theme::orangeDim : theme::yellowDark));
        g.fillEllipse (led);
        g.setColour (Colours::white.withAlpha (on ? 0.6f : 0.12f));
        g.fillEllipse (led.reduced (d * 0.3f).translated (-d * 0.12f, -d * 0.12f));
    }
}

juce::Font AlphaLookAndFeel::getTextButtonFont (TextButton&, int h)
{
    return theme::labelFont (jlimit (11.0f, 15.0f, (float) h * 0.48f));
}

void AlphaLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool down)
{
    const bool on = b.getToggleState();
    auto r = b.getLocalBounds().toFloat().reduced (3.0f);
    const bool isToggle = b.getClickingTogglesState() || b.getRadioGroupId() != 0
                          || (bool) b.getProperties().getWithDefault ("led", false);
    if (isToggle)
    {
        r.removeFromLeft (16.0f);
        r.removeFromRight (2.0f);
    }

    g.setFont (getTextButtonFont (b, jmin (b.getHeight(), 30)));
    g.setColour (! b.isEnabled() ? theme::muted.withAlpha (0.5f) : (on ? theme::yellow : theme::cream));
    g.drawFittedText (b.getButtonText(), r.translated (0.0f, down ? 0.5f : 0.0f).toNearestInt(), Justification::centred, 2, 0.75f);
}

//==============================================================================
void AlphaLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (1.0f);
    g.setColour (Colours::black);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (theme::lcdBack);
    g.fillRoundedRectangle (r.reduced (2.0f), 3.0f);
    g.setColour (theme::yellow.withAlpha (0.05f));
    g.fillRoundedRectangle (r.reduced (2.0f).removeFromTop (r.getHeight() * 0.45f), 3.0f);
    g.setColour (box.hasKeyboardFocus (true) ? theme::yellowDim : Colour (0xff2c2c30));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);

    const float as = (float) h * 0.22f;
    const float ax = (float) w - (float) h * 0.55f, ay = (float) h * 0.5f;
    Path arrow;
    arrow.addTriangle (ax - as, ay - as * 0.5f, ax + as, ay - as * 0.5f, ax, ay + as * 0.6f);
    g.setColour (theme::yellow.withAlpha (box.isEnabled() ? 0.9f : 0.3f));
    g.fillPath (arrow);
}

juce::Font AlphaLookAndFeel::getComboBoxFont (ComboBox& b)
{
    return theme::monoFont (jlimit (11.0f, 16.0f, (float) b.getHeight() * 0.48f));
}

void AlphaLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (8, 1, box.getWidth() - box.getHeight() - 8, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (Justification::centredLeft);
}

//==============================================================================
void AlphaLookAndFeel::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (Colour (0xff111113));
    g.setColour (theme::yellowDim);
    g.drawRect (0, 0, w, h, 1);
}

void AlphaLookAndFeel::drawPopupMenuItem (Graphics& g, const Rectangle<int>& area, bool isSeparator, bool isActive,
                                          bool isHighlighted, bool isTicked, bool, const String& text,
                                          const String&, const Drawable*, const Colour*)
{
    if (isSeparator)
    {
        g.setColour (theme::yellowDark);
        g.fillRect (area.reduced (6, 0).withHeight (1).withY (area.getCentreY()));
        return;
    }

    auto r = area.reduced (2, 1);
    if (isHighlighted && isActive)
    {
        g.setColour (theme::yellow);
        g.fillRoundedRectangle (r.toFloat(), 3.0f);
    }

    g.setColour (isHighlighted ? Colours::black : (isTicked ? theme::yellow : theme::cream.withAlpha (isActive ? 1.0f : 0.4f)));
    g.setFont (getPopupMenuFont());
    auto tr = r.reduced (10, 0);
    if (isTicked)
    {
        g.fillEllipse ((float) tr.getX(), (float) r.getCentreY() - 3.0f, 6.0f, 6.0f);
    }
    g.drawFittedText (text, tr.withTrimmedLeft (14), Justification::centredLeft, 1);
}

juce::Font AlphaLookAndFeel::getPopupMenuFont()
{
    return theme::labelFont (15.0f);
}

void AlphaLookAndFeel::drawTooltip (Graphics& g, const String& text, int w, int h)
{
    g.fillAll (Colour (0xff111113));
    g.setColour (theme::yellowDim);
    g.drawRect (0, 0, w, h, 1);
    g.setColour (theme::cream);
    g.setFont (theme::labelFont (14.0f));
    g.drawFittedText (text, Rectangle<int> (w, h).reduced (6, 3), Justification::centredLeft, 4);
}

void AlphaLookAndFeel::drawCornerResizer (Graphics& g, int w, int h, bool over, bool drag)
{
    g.setColour ((over || drag) ? theme::yellow : theme::yellowDim);
    for (float i = 0.0f; i < 1.0f; i += 0.33f)
        g.drawLine ((float) w * i, (float) h, (float) w, (float) h * i, 1.5f);
}

} // namespace alphacox
