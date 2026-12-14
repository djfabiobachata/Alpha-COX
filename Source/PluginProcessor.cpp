#include "PluginProcessor.h"
#include "AlphaSafety.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace alphacox;

//==============================================================================
AlphaCoxAudioProcessor::AlphaCoxAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AlphaCOX", createParameterLayout())
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };

    p.inputGain   = get (ids::inputGain);
    p.threshold   = get (ids::threshold);
    p.ratio       = get (ids::ratio);
    p.knee        = get (ids::knee);
    p.range       = get (ids::range);
    p.attack      = get (ids::attack);
    p.release     = get (ids::release);
    p.autoRelease = get (ids::autoRelease);
    p.hold        = get (ids::hold);
    p.lookahead   = get (ids::lookahead);
    p.style       = get (ids::style);
    p.character   = get (ids::character);
    p.drive       = get (ids::drive);
    p.scExternal  = get (ids::scExternal);
    p.scHighpass  = get (ids::scHighpass);
    p.scLowpass   = get (ids::scLowpass);
    p.scBellFreq  = get (ids::scBellFreq);
    p.scBellGain  = get (ids::scBellGain);
    p.scListen    = get (ids::scListen);
    p.stereoLink  = get (ids::stereoLink);
    p.midSide     = get (ids::midSide);
    p.oversampling = get (ids::oversampling);
    p.autoGain    = get (ids::autoGain);
    p.outputGain  = get (ids::outputGain);
    p.mix         = get (ids::mix);

    bypassParam = dynamic_cast<BoolParam*> (apvts.getParameter (ids::bypass));
    jassert (bypassParam != nullptr);
}

//==============================================================================
bool AlphaCoxAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();

    if (in != out)
        return false;

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }

    return true;
}

//==============================================================================
void AlphaCoxAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    baseRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    maxBlock = juce::jmax (32, samplesPerBlock);

    for (int i = 0; i < 3; ++i)
    {
        using OS = juce::dsp::Oversampling<float>;
        osMain[i] = std::make_unique<OS> (2, (size_t) i, OS::filterHalfBandFIREquiripple, false, true);
        osMain[i]->initProcessing ((size_t) maxBlock);
    }

    // The gain computer always runs at the base rate; only the audio path is oversampled.
    engine.prepare (baseRate, 20.0f);
    engine.setSampleRate (baseRate);

    scBuffer.setSize (2, maxBlock, false, true, false);
    dryBuffer.setSize (2, maxBlock, false, true, false);
    grBuffer.setSize (1, maxBlock, false, true, false);
    gainBuffer.setSize (2, maxBlock, false, true, false);
    gainDelay.setSize (2, gainDelayLength, false, true, false);
    gainDelay.clear();
    for (int c = 0; c < 2; ++c)
    {
        for (int i = 0; i < gainDelayLength; ++i)
            gainDelay.setSample (c, i, 1.0f);
        prevGain[c] = 1.0f;
    }
    gainDelayPos = 0;

    const int maxOsLatency = (int) std::ceil (osMain[2]->getLatencyInSamples());
    const int maxLatency = (int) std::ceil (baseRate * 0.020) + maxOsLatency + 8;
    dryDelay.setSize (2, maxLatency + 1, false, true, false);
    dryDelay.clear();
    dryWritePos = 0;

    inGainSm.reset (baseRate, 0.03);
    outGainSm.reset (baseRate, 0.03);
    mixSm.reset (baseRate, 0.03);
    inGainSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p.inputGain->load()));
    outGainSm.setCurrentAndTargetValue (1.0f);
    mixSm.setCurrentAndTargetValue (p.mix->load() * 0.01f);

    samplesPerFrame = juce::jmax (16, (int) (baseRate * 0.01));
    frameCounter = 0;
    accIn = accOut = accGr = 0.0f;

    osIndex = -1;
    lookaheadBaseSamples = -1;
    updateLatency (true);
    updateEngineSettings();
    engine.reset();
}

//==============================================================================
void AlphaCoxAudioProcessor::updateLatency (bool force)
{
    const int newOs = juce::jlimit (0, 2, (int) p.oversampling->load());
    const int newLa = juce::roundToInt (juce::jlimit (0.0f, 20.0f, p.lookahead->load()) * baseRate * 0.001);

    if (! force && newOs == osIndex && newLa == lookaheadBaseSamples)
        return;

    if (newOs != osIndex)
    {
        osIndex = newOs;
        osMain[osIndex]->reset();
        osSaturator.prepare (baseRate * (double) (1 << osIndex));
    }

    lookaheadBaseSamples = newLa;
    engine.setLookaheadSamples (newLa);

    const int osLatency = juce::roundToInt (osMain[osIndex]->getLatencyInSamples());
    // the gain curve is delayed by the up-sampling filter latency (about half of the total)
    gainDelaySamples = juce::jlimit (0, gainDelayLength - 1, osLatency / 2);
    totalLatency = newLa + osLatency;
    totalLatency = juce::jlimit (0, dryDelay.getNumSamples() - 1, totalLatency);
    latencyReport = totalLatency;
    setLatencySamples (totalLatency);
}

void AlphaCoxAudioProcessor::updateEngineSettings()
{
    CompressorSettings s;
    s.thresholdDb  = p.threshold->load();
    s.ratio        = p.ratio->load();
    s.kneeDb       = p.knee->load();
    s.rangeDb      = p.range->load();
    s.attackMs     = p.attack->load();
    s.releaseMs    = p.release->load();
    s.holdMs       = p.hold->load();
    s.autoRelease  = p.autoRelease->load() > 0.5f;
    s.style        = (Style) juce::jlimit (0, (int) Style::NumStyles - 1, (int) p.style->load());
    s.character    = (Character) juce::jlimit (0, 2, (int) p.character->load());
    s.drive        = p.drive->load() * 0.01f;
    s.stereoLink   = p.stereoLink->load() * 0.01f;
    s.scHighpassHz = p.scHighpass->load();
    s.scLowpassHz  = p.scLowpass->load();
    s.scBellHz     = p.scBellFreq->load();
    s.scBellGainDb = p.scBellGain->load();
    s.scListen     = p.scListen->load() > 0.5f;
    engine.setSettings (s);
}

float AlphaCoxAudioProcessor::computeAutoGainDb() const
{
    const auto style = (Style) juce::jlimit (0, (int) Style::NumStyles - 1, (int) p.style->load());
    const float knee = CompressorEngine::effectiveKnee (style, p.knee->load());
    float g0 = CompressorEngine::staticGainDb (0.0f, p.threshold->load(), p.ratio->load(), knee);
    g0 = juce::jmax (g0, -p.range->load());
    return -0.5f * g0;
}

//==============================================================================
void AlphaCoxAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0)
        return;

    // output channels with no matching input -> silence
    for (int ch = getMainBusNumInputChannels(); ch < getMainBusNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    // hosts and other plug-ins can send NaN / Inf / absurd values (main input and sidechain)
    alpha_safety::sanitizeInput (buffer.getArrayOfWritePointers(),
                                 juce::jmin (getTotalNumInputChannels(), buffer.getNumChannels()), numSamples);

    updateLatency (false);

    if (bypassParam != nullptr && bypassParam->get())
    {
        delayOnly (buffer, 0, numSamples);
        return;
    }

    for (int start = 0; start < numSamples; start += maxBlock)
        processChunk (buffer, start, juce::jmin (maxBlock, numSamples - start));

    // self-healing: a NaN in the detector / oversampler / saturator state would feed itself
    // forever (silence, or a compressor that silently stops compressing) until re-insertion
    const int outCh = juce::jmin (getMainBusNumOutputChannels(), buffer.getNumChannels());
    if (! engine.isHealthy() || ! alpha_safety::isClean (buffer.getArrayOfReadPointers(), outCh, numSamples))
    {
        for (int ch = 0; ch < outCh; ++ch)
            buffer.clear (ch, 0, numSamples);
        resetDspState();
    }
}

void AlphaCoxAudioProcessor::resetDspState() noexcept
{
    engine.reset();
    for (auto& os : osMain)
        if (os != nullptr)
            os->reset();
    osSaturator.reset();
    dryDelay.clear();
    gainDelay.clear();
    for (auto& g : prevGain)
        g = 1.0f;
}

void AlphaCoxAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    updateLatency (false);
    delayOnly (buffer, 0, buffer.getNumSamples());
}

void AlphaCoxAudioProcessor::delayOnly (juce::AudioBuffer<float>& buffer, int start, int num)
{
    auto mainBus = getBusBuffer (buffer, true, 0);
    const int nCh = juce::jmin (2, mainBus.getNumChannels());
    const int len = dryDelay.getNumSamples();
    if (nCh == 0 || len <= 0)
        return;

    float pk[2] { 0.0f, 0.0f };
    int w = dryWritePos;

    for (int c = 0; c < nCh; ++c)
    {
        auto* x = mainBus.getWritePointer (c, start);
        auto* d = dryDelay.getWritePointer (c);
        w = dryWritePos;

        for (int i = 0; i < num; ++i)
        {
            d[w] = x[i];
            int r = w - totalLatency;
            if (r < 0) r += len;
            x[i] = d[r];
            pk[c] = juce::jmax (pk[c], std::abs (x[i]));
            if (++w >= len) w = 0;
        }
    }
    dryWritePos = w;

    for (int c = 0; c < 2; ++c)
    {
        const float v = pk[nCh == 1 ? 0 : c];
        inLevel[c] = juce::jmax (v, inLevel[c].load() * 0.9f);
        outLevel[c] = juce::jmax (v, outLevel[c].load() * 0.9f);
    }
    currentGrDb = 0.0f;
}

//==============================================================================
void AlphaCoxAudioProcessor::processChunk (juce::AudioBuffer<float>& buffer, int start, int num)
{
    auto mainBus = getBusBuffer (buffer, true, 0);
    const int nCh = juce::jmin (2, mainBus.getNumChannels());
    if (nCh == 0)
        return;

    float* ch[2] = { mainBus.getWritePointer (0, start), mainBus.getWritePointer (nCh > 1 ? 1 : 0, start) };

    updateEngineSettings();

    // --- input gain + input meter ---------------------------------------------
    inGainSm.setTargetValue (juce::Decibels::decibelsToGain (p.inputGain->load()));
    float inPk[2] { 0.0f, 0.0f };
    for (int i = 0; i < num; ++i)
    {
        const float g = inGainSm.getNextValue();
        for (int c = 0; c < nCh; ++c)
        {
            ch[c][i] *= g;
            inPk[c] = juce::jmax (inPk[c], std::abs (ch[c][i]));
        }
    }

    // --- delayed dry path (latency-aligned) ----------------------------------------
    {
        const int len = dryDelay.getNumSamples();
        int w = dryWritePos;
        for (int c = 0; c < nCh; ++c)
        {
            auto* d = dryDelay.getWritePointer (c);
            auto* dry = dryBuffer.getWritePointer (c);
            w = dryWritePos;
            for (int i = 0; i < num; ++i)
            {
                d[w] = ch[c][i];
                int r = w - totalLatency;
                if (r < 0) r += len;
                dry[i] = d[r];
                if (++w >= len) w = 0;
            }
        }
        dryWritePos = w;
    }

    // --- sidechain ----------------------------------------------------------------
    const bool wantExternal = p.scExternal->load() > 0.5f;
    const bool hasScBus = getBusCount (true) > 1 && getBus (true, 1) != nullptr
                          && getBus (true, 1)->isEnabled() && getChannelCountOfBus (true, 1) > 0;
    sidechainConnected = hasScBus;

    if (wantExternal && hasScBus)
    {
        auto scBus = getBusBuffer (buffer, true, 1);
        const int nSc = scBus.getNumChannels();
        if (nCh == 1 && nSc >= 2)
        {
            auto* l = scBus.getReadPointer (0, start);
            auto* r = scBus.getReadPointer (1, start);
            auto* o = scBuffer.getWritePointer (0);
            for (int i = 0; i < num; ++i)
                o[i] = 0.5f * (l[i] + r[i]);
        }
        else
        {
            for (int c = 0; c < nCh; ++c)
                scBuffer.copyFrom (c, 0, scBus, juce::jmin (c, nSc - 1), start, num);
        }
    }
    else
    {
        for (int c = 0; c < nCh; ++c)
            scBuffer.copyFrom (c, 0, ch[c], num);
    }

    // --- Mid/Side encode ------------------------------------------------------------
    const bool midSide = nCh == 2 && p.midSide->load() > 0.5f;
    auto encodeMs = [num] (float* l, float* r)
    {
        for (int i = 0; i < num; ++i)
        {
            const float m = 0.5f * (l[i] + r[i]);
            const float s = 0.5f * (l[i] - r[i]);
            l[i] = m; r[i] = s;
        }
    };

    if (midSide)
    {
        encodeMs (ch[0], ch[1]);
        encodeMs (scBuffer.getWritePointer (0), scBuffer.getWritePointer (1));
    }

    // --- compression --------------------------------------------------------------------
    // The detector / gain computer runs at the base rate (cheap). With oversampling on, only the
    // audio is up-sampled: the gain curve is interpolated and applied (with the saturation) at
    // the higher rate, then the audio is down-sampled again.
    float* gr = grBuffer.getWritePointer (0);
    float* scPtr[2] = { scBuffer.getWritePointer (0), scBuffer.getWritePointer (nCh > 1 ? 1 : 0) };

    if (osIndex == 0)
    {
        engine.process (ch, scPtr, nCh, num, gr);
    }
    else
    {
        float* gainPtr[2] = { gainBuffer.getWritePointer (0), gainBuffer.getWritePointer (1) };
        engine.process (ch, scPtr, nCh, num, gr, gainPtr);

        // align the gain curve with the up-sampled audio
        const int len = gainDelay.getNumSamples();
        int w = gainDelayPos;
        for (int c = 0; c < nCh; ++c)
        {
            auto* d = gainDelay.getWritePointer (c);
            w = gainDelayPos;
            for (int i = 0; i < num; ++i)
            {
                d[w] = gainPtr[c][i];
                int r = w - gainDelaySamples;
                if (r < 0) r += len;
                gainPtr[c][i] = d[r];
                if (++w >= len) w = 0;
            }
        }
        gainDelayPos = w;

        juce::dsp::AudioBlock<float> mainBlock (ch, (size_t) nCh, (size_t) num);
        auto up = osMain[osIndex]->processSamplesUp (mainBlock);

        const int factor = 1 << osIndex;
        const float invF = 1.0f / (float) factor;
        const auto character = (Character) juce::jlimit (0, 2, (int) p.character->load());
        const float drive = p.drive->load() * 0.01f;
        const bool saturate = p.scListen->load() < 0.5f && Saturator::isActive (character, drive);

        for (int c = 0; c < nCh; ++c)
        {
            float* x = up.getChannelPointer ((size_t) c);
            const float* gc = gainPtr[c];
            float g0 = prevGain[c];

            for (int i = 0; i < num; ++i)
            {
                const float g1 = gc[i];
                const float step = (g1 - g0) * invF;
                float g = g0;
                for (int k = 0; k < factor; ++k)
                {
                    g += step;
                    float y = x[i * factor + k] * g;
                    if (saturate)
                        y = osSaturator.process (y, c, character, drive);
                    x[i * factor + k] = y;
                }
                g0 = g1;
            }
            prevGain[c] = g0;
        }

        osMain[osIndex]->processSamplesDown (mainBlock);
    }

    // --- Mid/Side decode --------------------------------------------------------------
    if (midSide)
    {
        for (int i = 0; i < num; ++i)
        {
            const float m = ch[0][i], s = ch[1][i];
            ch[0][i] = m + s;
            ch[1][i] = m - s;
        }
    }

    // --- output gain, auto gain, mix -----------------------------------------------------
    const bool listen = p.scListen->load() > 0.5f;
    float outDb = p.outputGain->load();
    if (! listen && p.autoGain->load() > 0.5f)
        outDb += computeAutoGainDb();

    outGainSm.setTargetValue (listen ? 1.0f : juce::Decibels::decibelsToGain (outDb));
    mixSm.setTargetValue (listen ? 1.0f : p.mix->load() * 0.01f);

    float outPk[2] { 0.0f, 0.0f };
    float minGr = 0.0f;

    for (int i = 0; i < num; ++i)
    {
        const float g = outGainSm.getNextValue();
        const float m = mixSm.getNextValue();

        float sIn = 0.0f, sOut = 0.0f;
        for (int c = 0; c < nCh; ++c)
        {
            const float dry = dryBuffer.getSample (c, i);
            const float y = dry * (1.0f - m) + ch[c][i] * g * m;
            ch[c][i] = y;
            outPk[c] = juce::jmax (outPk[c], std::abs (y));
            sIn = juce::jmax (sIn, std::abs (dry));
            sOut = juce::jmax (sOut, std::abs (y));
        }

        const float sGr = gr[i];
        minGr = juce::jmin (minGr, sGr);

        accIn = juce::jmax (accIn, sIn);
        accOut = juce::jmax (accOut, sOut);
        accGr = juce::jmin (accGr, sGr);

        if (++frameCounter >= samplesPerFrame)
        {
            pushHistory (accIn, accOut, accGr);
            frameCounter = 0;
            accIn = accOut = accGr = 0.0f;
        }
    }

    // --- meter -------------------------------------------------------------------------
    for (int c = 0; c < 2; ++c)
    {
        const int src = nCh == 1 ? 0 : c;
        inLevel[c]  = juce::jmax (inPk[src],  inLevel[c].load());
        outLevel[c] = juce::jmax (outPk[src], outLevel[c].load());
    }
    currentGrDb = juce::jmin (minGr, currentGrDb.load());
}

//==============================================================================
void AlphaCoxAudioProcessor::pushHistory (float inPk, float outPk, float gr)
{
    const auto scope = historyFifo.write (1);
    if (scope.blockSize1 > 0)
        historyData[(size_t) scope.startIndex1] = { inPk, outPk, gr };
    else if (scope.blockSize2 > 0)
        historyData[(size_t) scope.startIndex2] = { inPk, outPk, gr };
}

int AlphaCoxAudioProcessor::readHistory (HistoryFrame* dest, int maxFrames)
{
    const auto scope = historyFifo.read (juce::jmin (maxFrames, historyFifo.getNumReady()));
    int n = 0;
    for (int i = 0; i < scope.blockSize1; ++i) dest[n++] = historyData[(size_t) (scope.startIndex1 + i)];
    for (int i = 0; i < scope.blockSize2; ++i) dest[n++] = historyData[(size_t) (scope.startIndex2 + i)];
    return n;
}

//==============================================================================
int AlphaCoxAudioProcessor::getNumPrograms()
{
    return (int) getFactoryPresets().size();
}

const juce::String AlphaCoxAudioProcessor::getProgramName (int index)
{
    const auto& presets = getFactoryPresets();
    if (juce::isPositiveAndBelow (index, (int) presets.size()))
        return presets[(size_t) index].name;
    return {};
}

void AlphaCoxAudioProcessor::setCurrentProgram (int index)
{
    const auto& presets = getFactoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size()))
        return;

    currentProgram = index;

    for (auto* param : getParameters())
    {
        if (param == bypassParam)
            continue;
        param->setValueNotifyingHost (param->getDefaultValue());
    }

    for (const auto& [id, value] : presets[(size_t) index].values)
        if (auto* param = apvts.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
}

//==============================================================================
void AlphaCoxAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("version", JucePlugin_VersionString, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void AlphaCoxAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = (int) tree.getProperty ("program", 0);
            apvts.replaceState (tree);
        }
    }
}

//==============================================================================
juce::AudioProcessorEditor* AlphaCoxAudioProcessor::createEditor()
{
    return new AlphaCoxAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AlphaCoxAudioProcessor();
}
