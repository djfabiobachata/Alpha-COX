#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"
#include "../PluginProcessor.h"

namespace alphacox
{

//==============================================================================
/** LED / 7-segment style readout with amber text. */
void drawLedReadout (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, juce::Colour colour, float fontHeight);

//==============================================================================
/** Knob with a label above and an LED readout below, attached to a parameter. */
class Knob final : public juce::Component
{
public:
    enum class Size { Small, Medium, Large };

    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& label,
          Size size = Size::Medium, bool bipolar = false);

    void paint (juce::Graphics&) override;
    void resized() override;

    juce::Slider slider;

private:
    juce::String label;
    Size size;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::Rectangle<int> labelArea, readoutArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Knob)
};

//==============================================================================
/** Group of mutually exclusive buttons attached to an AudioParameterChoice. */
class ChoiceButtons final : public juce::Component
{
public:
    ChoiceButtons (juce::AudioProcessorValueTreeState& state, const juce::String& paramId,
                   const juce::StringArray& labels, int columns);

    void resized() override;
    void setTooltips (const juce::StringArray& tips);

private:
    void update (float value);

    juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int columns = 1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoiceButtons)
};

//==============================================================================
/** On/off button attached to a boolean parameter. */
class ToggleParam final : public juce::TextButton
{
public:
    ToggleParam (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& buttonText,
                 bool orangeAccent = false);

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

//==============================================================================
/** Child component whose drawing is cached in an image (re-rendered only on repaint()). */
class StaticLayer final : public juce::Component
{
public:
    StaticLayer() { setBufferedToImage (true); setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override { if (painter) painter (g); }
    std::function<void (juce::Graphics&)> painter;
};

//==============================================================================
/** Main display: in/out level history + gain reduction, draggable threshold. */
class HistoryDisplay final : public juce::Component,
                             public juce::SettableTooltipClient
{
public:
    explicit HistoryDisplay (AlphaCoxAudioProcessor& p);

    void push (const HistoryFrame* frames, int num);
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    float getLatestInputDb() const noexcept { return latestInDb; }

private:
    float dbToY (float db) const noexcept;
    float yToDb (float y) const noexcept;
    float grToY (float gr) const noexcept;
    bool nearThreshold (float y) const noexcept;
    void paintStatic (juce::Graphics&);

    StaticLayer staticLayer;

    AlphaCoxAudioProcessor& proc;
    juce::RangedAudioParameter* thresholdParam = nullptr;

    static constexpr int numFrames = 420;
    std::array<HistoryFrame, numFrames> ring {};
    int writeIndex = 0;
    float latestInDb = -100.0f;

    juce::Rectangle<float> plot;
    bool dragging = false, hoverThreshold = false;
    float dragStartDb = 0.0f;
};

//==============================================================================
/** Transfer curve (input -> output). */
class TransferDisplay final : public juce::Component
{
public:
    explicit TransferDisplay (AlphaCoxAudioProcessor& p);
    /** Called by the editor timer: repaints only what actually changed. */
    void refresh (float inputDb);
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;

private:
    struct Curve
    {
        float thr = 1000.0f, ratio = 0.0f, knee = 0.0f, range = 0.0f;
        float out (float in) const noexcept;
    };

    Curve readCurve() const;
    void paintStatic (juce::Graphics&);

    AlphaCoxAudioProcessor& proc;
    StaticLayer staticLayer;
    Curve curve;
    juce::Rectangle<float> plot;
    float inputDb = -100.0f;
};

//==============================================================================
/** Analogue needle meter for gain reduction (yellow backlit). */
class GainReductionMeter final : public juce::Component
{
public:
    GainReductionMeter();
    void setGainReduction (float grDb);
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;

private:
    static float grToPos (float gr);
    void paintFace (juce::Graphics&);

    struct Geometry
    {
        juce::Rectangle<float> face;
        juce::Point<float> pivot;
        float h = 0.0f, R = 0.0f;
        static constexpr float maxA = 0.66f;
        float angleFor (float pos) const noexcept { return -maxA + pos * 2.0f * maxA; }
        juce::Point<float> pt (float a, float r) const noexcept { return { pivot.x + std::sin (a) * r, pivot.y - std::cos (a) * r }; }
    } geo;

    StaticLayer face;
    float needlePos = 1.0f;
};

//==============================================================================
/** Vertical LED bars: IN L/R - GR - OUT L/R. Unlit segments are cached; only lit
    segments are drawn, and only when the visible state changes. */
class LevelMeters final : public juce::Component
{
public:
    LevelMeters();
    void setLevels (float inL, float inR, float gr, float outL, float outR);
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;

private:
    void paintStatic (juce::Graphics&);
    juce::Rectangle<float> barRect (int i) const;
    int numSegments() const;

    StaticLayer staticLayer;
    float levels[5] { -100.0f, -100.0f, 0.0f, -100.0f, -100.0f };
    float peaks[5]  { -100.0f, -100.0f, 0.0f, -100.0f, -100.0f };
    int peakHold[5] {};
    int litShown[5] {}, peakShown[5] {};
    juce::Rectangle<float> bars;
    float xs[5] {}, bw = 8.0f;
};

//==============================================================================
/** Status terminal in "amber monitor" style. */
class StatusTerminal final : public juce::Component
{
public:
    void setLines (const juce::StringArray& newLines);
    void tick();
    void paint (juce::Graphics&) override;

private:
    juce::StringArray lines;
    int blink = 0;
};

//==============================================================================
/** Frequency response of the sidechain filters. */
class SidechainCurve final : public juce::Component
{
public:
    explicit SidechainCurve (juce::AudioProcessorValueTreeState& s) : state (s) {}
    void paint (juce::Graphics&) override;
    void refreshIfChanged();

private:
    juce::AudioProcessorValueTreeState& state;
    float last[4] {};
};

//==============================================================================
/** Decorative vent grille. */
class VentGrille final : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
};

} // namespace alphacox
