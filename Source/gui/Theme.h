#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace alphacox::theme
{
    // Palette: nero profondo, giallo "hazard", pochi accenti arancioni
    inline const juce::Colour background   { 0xff0a0a0b };
    inline const juce::Colour panelTop     { 0xff1c1c1f };
    inline const juce::Colour panelBottom  { 0xff121214 };
    inline const juce::Colour panelEdge    { 0xff2e2e33 };
    inline const juce::Colour panelShadow  { 0xff000000 };
    inline const juce::Colour yellow       { 0xfff5c518 };
    inline const juce::Colour yellowDim    { 0xff8a7012 };
    inline const juce::Colour yellowDark   { 0xff3d3208 };
    inline const juce::Colour orange       { 0xffff7a1a };
    inline const juce::Colour orangeDim    { 0xff5a2a08 };
    inline const juce::Colour cream        { 0xffe8e2cf };
    inline const juce::Colour muted        { 0xff8c877a };
    inline const juce::Colour lcdBack      { 0xff060604 };
    inline const juce::Colour crtBack      { 0xff120d04 };
    inline const juce::Colour crtGrid      { 0xff3a2b08 };
    inline const juce::Colour crtTrace     { 0xffffc93c };

    inline juce::Font headingFont (float height)
    {
       #if JUCE_MAC
        return juce::Font (juce::FontOptions ("DIN Condensed", height, juce::Font::bold).withFallbacks ({ "Avenir Next Condensed", "Helvetica Neue" }));
       #elif JUCE_WINDOWS
        return juce::Font (juce::FontOptions ("Bahnschrift", height, juce::Font::bold).withFallbacks ({ "Arial Narrow", "Segoe UI" }));
       #else
        return juce::Font (juce::FontOptions (height, juce::Font::bold));
       #endif
    }

    inline juce::Font labelFont (float height)
    {
       #if JUCE_MAC
        return juce::Font (juce::FontOptions ("Avenir Next Condensed", height, juce::Font::bold).withFallbacks ({ "Helvetica Neue" }).withKerningFactor (0.06f));
       #elif JUCE_WINDOWS
        return juce::Font (juce::FontOptions ("Bahnschrift", height, juce::Font::bold).withFallbacks ({ "Segoe UI" }).withKerningFactor (0.06f));
       #else
        return juce::Font (juce::FontOptions (height, juce::Font::bold).withKerningFactor (0.06f));
       #endif
    }

    inline juce::Font monoFont (float height)
    {
       #if JUCE_MAC
        return juce::Font (juce::FontOptions ("Menlo", height, juce::Font::bold));
       #elif JUCE_WINDOWS
        return juce::Font (juce::FontOptions ("Consolas", height, juce::Font::bold));
       #else
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), height, juce::Font::bold));
       #endif
    }

    /** Vite decorativa da pannello. */
    inline void drawScrew (juce::Graphics& g, juce::Point<float> c, float r, float angle = 0.6f)
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (c.x - r, c.y - r + 1.0f, r * 2.0f, r * 2.0f);
        juce::ColourGradient grad (juce::Colour (0xff6a6a70), c.x - r, c.y - r, juce::Colour (0xff1e1e22), c.x + r, c.y + r, false);
        g.setGradientFill (grad);
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (juce::Colour (0xff0c0c0e));
        const float dx = std::cos (angle) * r * 0.75f, dy = std::sin (angle) * r * 0.75f;
        g.drawLine (c.x - dx, c.y - dy, c.x + dx, c.y + dy, juce::jmax (1.0f, r * 0.3f));
    }

    /** Pannello in stile rack con titolo, bordi e viti. */
    inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, bool screws = true)
    {
        g.setColour (panelShadow.withAlpha (0.7f));
        g.fillRoundedRectangle (r.translated (0.0f, 2.0f), 7.0f);

        juce::ColourGradient grad (panelTop, r.getX(), r.getY(), panelBottom, r.getX(), r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r, 7.0f);

        g.setColour (panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.drawHorizontalLine ((int) r.getY() + 2, r.getX() + 8.0f, r.getRight() - 8.0f);

        if (title.isNotEmpty())
        {
            auto strip = r.withHeight (24.0f).reduced (14.0f, 0.0f);
            const auto font = headingFont (17.0f).withExtraKerningFactor (0.18f);
            g.setFont (font);
            const float tw = juce::GlyphArrangement::getStringWidth (font, title) + 14.0f;

            g.setColour (yellow);
            g.drawText (title, strip, juce::Justification::centred, false);

            g.setColour (yellowDim.withAlpha (0.8f));
            const float cy = strip.getCentreY();
            const float half = tw * 0.5f;
            g.fillRect (juce::Rectangle<float> (strip.getX() + 10.0f, cy - 0.5f, strip.getWidth() * 0.5f - half - 14.0f, 1.0f));
            g.fillRect (juce::Rectangle<float> (strip.getCentreX() + half + 4.0f, cy - 0.5f, strip.getWidth() * 0.5f - half - 14.0f, 1.0f));
        }

        if (screws)
        {
            const float s = 4.0f, m = 8.5f;
            drawScrew (g, { r.getX() + m, r.getY() + m }, s, 0.3f);
            drawScrew (g, { r.getRight() - m, r.getY() + m }, s, 1.2f);
            drawScrew (g, { r.getX() + m, r.getBottom() - m }, s, 2.1f);
            drawScrew (g, { r.getRight() - m, r.getBottom() - m }, s, 0.9f);
        }
    }

    /** Riquadro "incassato" (schermi, display). */
    inline void drawInset (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, float corner = 4.0f)
    {
        g.setColour (juce::Colours::black);
        g.fillRoundedRectangle (r.expanded (2.0f), corner + 1.0f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, corner);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (r.expanded (2.5f), corner + 2.0f, 1.0f);
    }
}
