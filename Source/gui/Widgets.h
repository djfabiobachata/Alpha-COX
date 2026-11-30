#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"
#include "../PluginProcessor.h"

namespace alphacox
{

//==============================================================================
/** Display LED/7-segmenti con testo ambra. */
void drawLedReadout (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, juce::Colour colour, float fontHeight);

//==============================================================================
/** Manopola con etichetta sopra e lettura LED sotto, collegata a un parametro. */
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
/** Gruppo di pulsanti a scelta esclusiva collegato a un AudioParameterChoice. */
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
/** Pulsante on/off collegato a un parametro bool. */
class ToggleParam final : public juce::TextButton
{
public:
    ToggleParam (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& buttonText,
                 bool orangeAccent = false);

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

//==============================================================================
/** Display principale: cronologia livelli in/out + riduzione di guadagno, soglia trascinabile. */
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
/** Curva di trasferimento (ingresso -> uscita). */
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
/** Strumento analogico a lancetta per la riduzione di guadagno (retroilluminato giallo). */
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
/** Barre LED verticali: IN L/R - GR - OUT L/R. */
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
/** Terminale di stato in stile "monitor ambra". */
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
/** Risposta in frequenza dei filtri del sidechain. */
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
/** Griglia di ventilazione decorativa. */
class VentGrille final : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
};

} // namespace alphacox
