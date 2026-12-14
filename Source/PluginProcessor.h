#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "dsp/CompressorEngine.h"
#include "Parameters.h"

//==============================================================================
/** One frame of the history shown in the display (linear levels, GR in dB). */
struct HistoryFrame
{
    float inPeak = 0.0f;
    float outPeak = 0.0f;
    float grDb = 0.0f;
};

//==============================================================================
class AlphaCoxAudioProcessor final : public juce::AudioProcessor
{
public:
   #if ALPHA_TEST_BUILD
    /** Tests only: puts a NaN straight into the detector, as a numerical accident would. */
    void debugPoisonDspState() noexcept { engine.debugPoison(); }
   #endif
    AlphaCoxAudioProcessor();
    ~AlphaCoxAudioProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    juce::AudioProcessorValueTreeState apvts;

    // Metering (written by the audio thread, read by the GUI)
    std::atomic<float> inLevel[2] { 0.0f, 0.0f }, outLevel[2] { 0.0f, 0.0f };
    std::atomic<float> currentGrDb { 0.0f };
    std::atomic<int>   latencyReport { 0 };
    std::atomic<bool>  sidechainConnected { false };

    /** Reads the history from the GUI. Returns the number of frames read. */
    int readHistory (HistoryFrame* dest, int maxFrames);

    /** Automatic makeup gain (dB) computed from the current curve. */
    float computeAutoGainDb() const;

private:
    //==========================================================================
    void processChunk (juce::AudioBuffer<float>& buffer, int start, int num);
    void updateEngineSettings();
    void updateLatency (bool force);
    void pushHistory (float inPk, float outPk, float gr);
    void delayOnly (juce::AudioBuffer<float>& buffer, int start, int num);
    /** Clears every DSP state after a NaN / Inf (real-time safe). */
    void resetDspState() noexcept;

    alphacox::BoolParam* bypassParam = nullptr;

    struct P
    {
        std::atomic<float>* inputGain, *threshold, *ratio, *knee, *range, *attack, *release, *autoRelease,
                          *hold, *lookahead, *style, *character, *drive, *scExternal, *scHighpass, *scLowpass,
                          *scBellFreq, *scBellGain, *scListen, *stereoLink, *midSide, *oversampling,
                          *autoGain, *outputGain, *mix;
    } p {};

    alphacox::CompressorEngine engine;
    std::unique_ptr<juce::dsp::Oversampling<float>> osMain[3];
    alphacox::Saturator osSaturator;

    juce::AudioBuffer<float> scBuffer, dryBuffer, grBuffer, dryDelay, gainBuffer, gainDelay;
    static constexpr int gainDelayLength = 256;
    int gainDelayPos = 0, gainDelaySamples = 0;
    float prevGain[2] { 1.0f, 1.0f };
    int dryWritePos = 0;

    double baseRate = 44100.0;
    int maxBlock = 512;
    int osIndex = -1;
    int lookaheadBaseSamples = -1;
    int totalLatency = 0;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inGainSm, outGainSm;
    juce::SmoothedValue<float> mixSm;

    // history
    juce::AbstractFifo historyFifo { 2048 };
    std::array<HistoryFrame, 2048> historyData {};
    int samplesPerFrame = 512, frameCounter = 0;
    float accIn = 0.0f, accOut = 0.0f, accGr = 0.0f;

    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AlphaCoxAudioProcessor)
};
