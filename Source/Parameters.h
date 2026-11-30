#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace alphacox::ids
{
    // Gli ID non devono MAI cambiare: le DAW li usano per salvare progetti e automazioni.
    inline constexpr const char* inputGain   = "inputGain";
    inline constexpr const char* threshold   = "threshold";
    inline constexpr const char* ratio       = "ratio";
    inline constexpr const char* knee        = "knee";
    inline constexpr const char* range       = "range";
    inline constexpr const char* attack      = "attack";
    inline constexpr const char* release     = "release";
    inline constexpr const char* autoRelease = "autoRelease";
    inline constexpr const char* hold        = "hold";
    inline constexpr const char* lookahead   = "lookahead";
    inline constexpr const char* style       = "style";
    inline constexpr const char* character   = "character";
    inline constexpr const char* drive       = "drive";
    inline constexpr const char* scExternal  = "scExternal";
    inline constexpr const char* scHighpass  = "scHighpass";
    inline constexpr const char* scLowpass   = "scLowpass";
    inline constexpr const char* scBellFreq  = "scBellFreq";
    inline constexpr const char* scBellGain  = "scBellGain";
    inline constexpr const char* scListen    = "scListen";
    inline constexpr const char* stereoLink  = "stereoLink";
    inline constexpr const char* midSide     = "midSide";
    inline constexpr const char* oversampling = "oversampling";
    inline constexpr const char* autoGain    = "autoGain";
    inline constexpr const char* outputGain  = "outputGain";
    inline constexpr const char* mix         = "mix";
    inline constexpr const char* bypass      = "bypass";
}

namespace alphacox
{

/** Parametro on/off che memorizza sempre 0 o 1 (AudioParameterBool conserva il valore grezzo,
    cosa che fa fallire il ripristino dello stato in alcuni host e in pluginval). */
class BoolParam final : public juce::RangedAudioParameter
{
public:
    BoolParam (const juce::ParameterID& id, const juce::String& paramName, bool defaultValue)
        : RangedAudioParameter (id, paramName), value (defaultValue ? 1.0f : 0.0f), defaultVal (defaultValue ? 1.0f : 0.0f) {}

    float getValue() const override                  { return value.load(); }
    void setValue (float v) override                 { value = v >= 0.5f ? 1.0f : 0.0f; }
    float getDefaultValue() const override           { return defaultVal; }
    int getNumSteps() const override                 { return 2; }
    bool isDiscrete() const override                 { return true; }
    bool isBoolean() const override                  { return true; }
    juce::String getText (float v, int) const override { return v >= 0.5f ? "On" : "Off"; }
    float getValueForText (const juce::String& t) const override
    {
        const auto s = t.trim().toLowerCase();
        return (s == "on" || s == "1" || s == "true" || s == "yes") ? 1.0f : 0.0f;
    }
    const juce::NormalisableRange<float>& getNormalisableRange() const override { return range; }
    bool get() const noexcept { return value.load() >= 0.5f; }

private:
    std::atomic<float> value;
    const float defaultVal;
    const juce::NormalisableRange<float> range { 0.0f, 1.0f, 1.0f };
};

inline juce::String formatDb (float v, int)          { return juce::String (v, std::abs (v) < 10.0f ? 1 : 0) + " dB"; }
inline juce::String formatMs (float v, int)
{
    if (v < 1.0f)    return juce::String (v, 2) + " ms";
    if (v < 100.0f)  return juce::String (v, 1) + " ms";
    if (v < 1000.0f) return juce::String (juce::roundToInt (v)) + " ms";
    return juce::String (v / 1000.0f, 2) + " s";
}
inline juce::String formatHz (float v, int)
{
    if (v < 1000.0f) return juce::String (juce::roundToInt (v)) + " Hz";
    return juce::String (v / 1000.0f, v < 10000.0f ? 2 : 1) + " kHz";
}
inline juce::String formatRatio (float v, int)
{
    if (v >= 99.5f) return juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x9e:1"));
    return juce::String (v, v < 10.0f ? 1 : 0) + ":1";
}
inline juce::String formatPercent (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; }

inline juce::NormalisableRange<float> skewedRange (float lo, float hi, float centre, float step = 0.0f)
{
    juce::NormalisableRange<float> r (lo, hi, step);
    r.setSkewForCentre (centre);
    return r;
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    using F = AudioParameterFloat;
    using C = AudioParameterChoice;
    using B = BoolParam;
    using A = AudioParameterFloatAttributes;

    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto addF = [&] (const char* id, const char* name, NormalisableRange<float> r, float def,
                     std::function<String (float, int)> fmt, const char* unit)
    {
        p.push_back (std::make_unique<F> (ParameterID { id, 1 }, name, r, def,
                                          A().withStringFromValueFunction (std::move (fmt)).withLabel (unit)));
    };

    addF (ids::inputGain,  "Input Gain",  { -24.0f, 24.0f, 0.01f }, 0.0f, formatDb, "dB");
    addF (ids::threshold,  "Threshold",   { -60.0f, 0.0f, 0.01f }, -18.0f, formatDb, "dB");
    addF (ids::ratio,      "Ratio",       skewedRange (1.0f, 100.0f, 4.0f, 0.01f), 4.0f, formatRatio, "");
    addF (ids::knee,       "Knee",        { 0.0f, 72.0f, 0.01f }, 6.0f, formatDb, "dB");
    addF (ids::range,      "Range",       { 0.0f, 60.0f, 0.01f }, 60.0f, formatDb, "dB");
    addF (ids::attack,     "Attack",      skewedRange (0.01f, 250.0f, 10.0f), 10.0f, formatMs, "ms");
    addF (ids::release,    "Release",     skewedRange (5.0f, 2500.0f, 150.0f), 120.0f, formatMs, "ms");
    p.push_back (std::make_unique<B> (ParameterID { ids::autoRelease, 1 }, "Auto Release", false));
    addF (ids::hold,       "Hold",        skewedRange (0.0f, 500.0f, 50.0f), 0.0f, formatMs, "ms");
    addF (ids::lookahead,  "Lookahead",   { 0.0f, 20.0f, 0.01f }, 0.0f, formatMs, "ms");

    p.push_back (std::make_unique<C> (ParameterID { ids::style, 1 }, "Style",
        StringArray { "Clean", "Classic", "Opto", "Vocal", "Mastering", "Bus", "Punch", "Pumping" }, 0));
    p.push_back (std::make_unique<C> (ParameterID { ids::character, 1 }, "Character",
        StringArray { "Off", "Warm", "Punch" }, 0));
    addF (ids::drive,      "Drive",       { 0.0f, 100.0f, 0.1f }, 30.0f, formatPercent, "%");

    p.push_back (std::make_unique<B> (ParameterID { ids::scExternal, 1 }, "External Sidechain", false));
    addF (ids::scHighpass, "SC Highpass", skewedRange (20.0f, 2000.0f, 150.0f, 0.1f), 20.0f, formatHz, "Hz");
    addF (ids::scLowpass,  "SC Lowpass",  skewedRange (1000.0f, 20000.0f, 6000.0f, 1.0f), 20000.0f, formatHz, "Hz");
    addF (ids::scBellFreq, "SC Bell Freq", skewedRange (40.0f, 16000.0f, 1500.0f, 1.0f), 3000.0f, formatHz, "Hz");
    addF (ids::scBellGain, "SC Bell Gain", { -24.0f, 24.0f, 0.01f }, 0.0f, formatDb, "dB");
    p.push_back (std::make_unique<B> (ParameterID { ids::scListen, 1 }, "SC Listen", false));

    addF (ids::stereoLink, "Stereo Link", { 0.0f, 100.0f, 0.1f }, 100.0f, formatPercent, "%");
    p.push_back (std::make_unique<B> (ParameterID { ids::midSide, 1 }, "Mid/Side", false));
    p.push_back (std::make_unique<C> (ParameterID { ids::oversampling, 1 }, "Oversampling",
        StringArray { "Off", "2x", "4x" }, 0));

    p.push_back (std::make_unique<B> (ParameterID { ids::autoGain, 1 }, "Auto Gain", false));
    addF (ids::outputGain, "Output Gain", { -24.0f, 24.0f, 0.01f }, 0.0f, formatDb, "dB");
    addF (ids::mix,        "Dry/Wet",     { 0.0f, 100.0f, 0.1f }, 100.0f, formatPercent, "%");
    p.push_back (std::make_unique<B> (ParameterID { ids::bypass, 1 }, "Bypass", false));

    return { p.begin(), p.end() };
}

} // namespace alphacox
