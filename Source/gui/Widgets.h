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
/** Main display: in/out level history + gain reduction, draggable threshold. */
class HistoryDisplay final : public juce::Component,
                             public juce::SettableTooltipClient
{
public:
    explicit HistoryDisplay (AlphaCoxAudioProcessor& p);

    void push (const HistoryFrame* frames, int num);
    void paint (juce::Graphics&) override;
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
    explicit TransferDisplay (AlphaCoxAudioProcessor& p) : proc (p) {}
    void setInputLevel (float db) { inputDb = db; }
    void paint (juce::Graphics&) override;

private:
    AlphaCoxAudioProcessor& proc;
    float inputDb = -100.0f;
};

//==============================================================================
/** Analogue needle meter for gain reduction (yellow backlit). */
class GainReductionMeter final : public juce::Component
{
public:
    void setGainReduction (float grDb);
    void paint (juce::Graphics&) override;

private:
    static float grToPos (float gr);
    float needlePos = 1.0f;
    float peakGr = 0.0f;
};

//==============================================================================
/** Vertical LED bars: IN L/R - GR - OUT L/R. */
class LevelMeters final : public juce::Component
{
public:
    void setLevels (float inL, float inR, float gr, float outL, float outR);
    void paint (juce::Graphics&) override;

private:
    void drawBar (juce::Graphics& g, juce::Rectangle<float> r, float db, bool gr);
    float levels[5] { -100.0f, -100.0f, 0.0f, -100.0f, -100.0f };
    float peaks[5]  { -100.0f, -100.0f, 0.0f, -100.0f, -100.0f };
    int peakHold[5] {};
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
