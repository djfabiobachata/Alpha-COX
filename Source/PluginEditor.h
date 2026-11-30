#pragma once

#include "PluginProcessor.h"
#include "gui/AlphaLookAndFeel.h"
#include "gui/Widgets.h"

//==============================================================================
/** Static background (panels, logo, screws) - cached to an image so it is not redrawn every frame. */
class AlphaBackground final : public juce::Component
{
public:
    struct PanelInfo { juce::Rectangle<float> bounds; juce::String title; };

    AlphaBackground() { setBufferedToImage (true); setInterceptsMouseClicks (false, false); }
    void setPanels (std::vector<PanelInfo> p) { panels = std::move (p); repaint(); }
    void paint (juce::Graphics&) override;

private:
    std::vector<PanelInfo> panels;
};

//==============================================================================
class AlphaCoxAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                           private juce::Timer
{
public:
    explicit AlphaCoxAudioProcessorEditor (AlphaCoxAudioProcessor&);
    ~AlphaCoxAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseWidth = 1120;
    static constexpr int baseHeight = 760;

private:
    void timerCallback() override;
    void layoutContent();
    void selectPreset (int index);

    AlphaCoxAudioProcessor& proc;
    alphacox::AlphaLookAndFeel lnf;

    juce::Component content;
    AlphaBackground background;

    // header
    alphacox::VentGrille grille;
    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" };
    alphacox::ChoiceButtons osButtons;

    // dynamics
    alphacox::Knob threshold, ratio, knee, range;

    // monitor
    alphacox::HistoryDisplay history;
    alphacox::StatusTerminal terminal;
    alphacox::GainReductionMeter grMeter;
    alphacox::TransferDisplay transfer;

    // timing
    alphacox::Knob attack, release, hold, lookahead;
    alphacox::ToggleParam autoRelease;

    // style
    alphacox::ChoiceButtons styleButtons;
    juce::Label styleInfo;

    // sidechain
    alphacox::ToggleParam scExternal, scListen;
    alphacox::Knob scHighpass, scLowpass, scBellFreq, scBellGain;
    alphacox::SidechainCurve scCurve;

    // stereo
    alphacox::Knob stereoLink;
    alphacox::ToggleParam midSide;

    // character
    alphacox::ChoiceButtons characterButtons;
    alphacox::Knob drive;

    // output
    alphacox::Knob inputGain, outputGain, mix;
    alphacox::ToggleParam autoGain, bypass;
    alphacox::LevelMeters meters;

    juce::TooltipWindow tooltips { this, 700 };

    std::vector<HistoryFrame> historyScratch;
    int tickCount = 0;
    int lastStyle = -1;
    float lastThreshold = 1000.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AlphaCoxAudioProcessorEditor)
};
