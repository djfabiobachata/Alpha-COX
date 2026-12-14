/*
  ==============================================================================
    Alpha COX - Compressor engine
    JUCE-independent compression engine (plain C++17) so it can be tested
    in isolation. Runs at whatever sample rate it is given (including oversampled).
  ==============================================================================
*/
#pragma once
#include <cmath>
#include <limits>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace alphacox
{

//==============================================================================
enum class Style : int
{
    Clean = 0,   // transparent feed-forward, peak detector
    Classic,     // feedback, 70s "VCA" character
    Opto,        // feedback, release depends on the amount of reduction
    Vocal,       // very wide knee, fast RMS detector
    Mastering,   // smooth RMS + adaptive release, very transparent
    Bus,         // "glue" for groups and mix bus, adaptive release
    Punch,       // feedback, lets transients through
    Pumping,     // linear-in-dB release: obvious pumping (EDM)
    NumStyles
};

enum class Character : int
{
    Off = 0,
    Warm,   // soft asymmetric saturation (even harmonics)
    Punch   // harder symmetric soft-clip (odd harmonics)
};

inline const char* styleName (int s)
{
    static const char* names[] = { "CLEAN", "CLASSIC", "OPTO", "VOCAL", "MASTER", "BUS", "PUNCH", "PUMP" };
    return names[std::clamp (s, 0, (int) Style::NumStyles - 1)];
}

struct CompressorSettings
{
    float thresholdDb  = -18.0f;
    float ratio        = 4.0f;
    float kneeDb       = 6.0f;
    float rangeDb      = 60.0f;
    float attackMs     = 10.0f;
    float releaseMs    = 120.0f;
    float holdMs       = 0.0f;
    bool  autoRelease  = false;
    Style style        = Style::Clean;
    Character character = Character::Off;
    float drive        = 0.0f;   // 0..1
    float stereoLink   = 1.0f;   // 0..1

    float scHighpassHz = 20.0f;
    float scLowpassHz  = 20000.0f;
    float scBellHz     = 3000.0f;
    float scBellGainDb = 0.0f;
    bool  scListen     = false;
};

//==============================================================================
/** TPT state-variable filter (Simper/Zavalishin) - stable under modulation. */
struct SvfFilter
{
    void reset() noexcept { ic1 = ic2 = 0.0f; }
    bool isFinite() const noexcept { return std::isfinite (ic1) && std::isfinite (ic2); }
   #if ALPHA_TEST_BUILD
    void debugPoison() noexcept { ic1 = ic2 = std::numeric_limits<float>::quiet_NaN(); }
   #endif

    void setLowpass (double fs, double f, double q) noexcept
    {
        calc (fs, f, 1.0 / q);
        m0 = 0.0f; m1 = 0.0f; m2 = 1.0f;
    }

    void setHighpass (double fs, double f, double q) noexcept
    {
        calc (fs, f, 1.0 / q);
        m0 = 1.0f; m1 = (float) -k; m2 = -1.0f;
    }

    void setBell (double fs, double f, double q, double gainDb) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        calc (fs, f, 1.0 / (q * A));
        m0 = 1.0f; m1 = (float) (k * (A * A - 1.0)); m2 = 0.0f;
    }

    inline float process (float v0) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return m0 * v0 + m1 * v1 + m2 * v2;
    }

private:
    void calc (double fs, double f, double kk) noexcept
    {
        f = std::clamp (f, 5.0, fs * 0.49);
        const double g = std::tan (3.14159265358979323846 * f / fs);
        k = kk;
        const double A1 = 1.0 / (1.0 + g * (g + k));
        a1 = (float) A1;
        a2 = (float) (g * A1);
        a3 = (float) (g * g * A1);
    }

    double k = 1.0;
    float a1 = 0, a2 = 0, a3 = 0, m0 = 0, m1 = 0, m2 = 1;
    float ic1 = 0, ic2 = 0;
};

//==============================================================================
/** Character saturation (Warm / Punch). Kept separate so it can also run at the
    oversampled rate while the gain computer runs at the base rate. */
class Saturator
{
public:
    void prepare (double sampleRate) noexcept
    {
        dcCoef = (float) std::exp (-2.0 * 3.14159265358979323846 * 8.0 / sampleRate);
        reset();
    }

    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c) dc[c] = dcIn[c] = 0.0f;
    }

    static bool isActive (Character ch, float drive) noexcept
    {
        return ch != Character::Off && drive > 0.0001f;
    }

    inline float process (float x, int c, Character ch, float drive) noexcept
    {
        const float d = 1.0f + 5.0f * drive;

        if (ch == Character::Warm)
        {
            const float xa = x + 0.18f * drive * x * x;
            const float y = std::tanh (d * xa) / d;
            // DC blocker (asymmetry -> DC offset)
            const float out = y - dcIn[c] + dcCoef * dc[c];
            dcIn[c] = y;
            dc[c] = out;
            return out;
        }

        // Punch: cubic soft clip
        const float v = d * x;
        float y;
        if (v > 1.0f)       y = 2.0f / 3.0f;
        else if (v < -1.0f) y = -2.0f / 3.0f;
        else                y = v - v * v * v / 3.0f;
        return y / d;
    }

private:
    float dcCoef = 0.999f;
    float dc[2] {}, dcIn[2] {};
};

//==============================================================================
class CompressorEngine
{
public:
    static constexpr int maxChannels = 2;

    /** Static curve (input dB -> gain dB, <= 0). Also used by the GUI. */
    static float staticGainDb (float inDb, float thresholdDb, float ratio, float kneeDb) noexcept
    {
        return staticGainDbSlope (inDb, thresholdDb, 1.0f / std::max (ratio, 1.0f) - 1.0f, kneeDb);
    }

    static float staticGainDbSlope (float inDb, float thresholdDb, float slope, float kneeDb) noexcept
    {
        const float over = inDb - thresholdDb;

        if (kneeDb > 0.0f && 2.0f * std::abs (over) <= kneeDb)
        {
            const float x = over + kneeDb * 0.5f;
            return slope * x * x / (2.0f * kneeDb);
        }

        return over > 0.0f ? slope * over : 0.0f;
    }

    /** Effective knee for the chosen style (some styles widen the knee). */
    static float effectiveKnee (Style s, float kneeDb) noexcept
    {
        if (s == Style::Vocal)     return std::max (kneeDb, 18.0f);
        if (s == Style::Opto)      return std::max (kneeDb, 9.0f);
        if (s == Style::Mastering) return std::max (kneeDb, 6.0f);
        if (s == Style::Bus)       return std::max (kneeDb, 4.0f);
        return kneeDb;
    }

    /** Allocates everything for the maximum sample rate: no allocations afterwards. */
    void prepare (double maxSampleRate, float maxLookaheadMs)
    {
        const int maxLa = (int) std::ceil (maxSampleRate * maxLookaheadMs * 0.001) + 4;
        for (auto& d : delay)
            d.assign ((size_t) maxLa + 1, 0.0f);
        reset();
    }

    void setSampleRate (double newFs) noexcept
    {
        fs = newFs;
        updateCoefficients();
    }

    static bool sameSettings (const CompressorSettings& a, const CompressorSettings& b) noexcept
    {
        return a.thresholdDb == b.thresholdDb && a.ratio == b.ratio && a.kneeDb == b.kneeDb && a.rangeDb == b.rangeDb
            && a.attackMs == b.attackMs && a.releaseMs == b.releaseMs && a.holdMs == b.holdMs
            && a.autoRelease == b.autoRelease && a.style == b.style && a.character == b.character && a.drive == b.drive
            && a.stereoLink == b.stereoLink && a.scHighpassHz == b.scHighpassHz && a.scLowpassHz == b.scLowpassHz
            && a.scBellHz == b.scBellHz && a.scBellGainDb == b.scBellGainDb && a.scListen == b.scListen;
    }

    void setLookaheadSamples (int n) noexcept
    {
        const int maxN = delay[0].empty() ? 0 : (int) delay[0].size() - 1;
        lookahead = std::clamp (n, 0, maxN);
    }

    int getLookaheadSamples() const noexcept { return lookahead; }

    void reset() noexcept
    {
        for (int c = 0; c < maxChannels; ++c)
        {
            std::fill (delay[(size_t) c].begin(), delay[(size_t) c].end(), 0.0f);
            gr[c] = 0.0f; avgGr[c] = 0.0f; ms[c] = 0.0f; hold[c] = 0;
            hp[c].reset(); lp[c].reset(); bell[c].reset();
        }
        saturator.reset();
        writePos = 0;
    }

    /** False when a NaN / Inf got into the detector. The gain computer turns a NaN gain into
        "no reduction", so the compressor would silently stop working: the caller resets it. */
    bool isHealthy() const noexcept
    {
        for (int c = 0; c < maxChannels; ++c)
            if (! std::isfinite (gr[c]) || ! std::isfinite (avgGr[c]) || ! std::isfinite (ms[c])
                || ! hp[c].isFinite() || ! lp[c].isFinite() || ! bell[c].isFinite())
                return false;
        return true;
    }

   #if ALPHA_TEST_BUILD
    /** Tests only: a NaN in the detector, as a numerical accident would leave. */
    void debugPoison() noexcept
    {
        for (int c = 0; c < maxChannels; ++c) { hp[c].debugPoison(); ms[c] = std::numeric_limits<float>::quiet_NaN(); }
    }
   #endif

    void setSettings (const CompressorSettings& s) noexcept
    {
        if (hasSettings && sameSettings (s, set))
            return;
        set = s;
        hasSettings = true;
        updateCoefficients();
    }

    const CompressorSettings& getSettings() const noexcept { return set; }

    /** main: audio to compress (in place). sc: detection signal (filtered in place).
        grOut (optional): per-sample gain reduction (minimum across channels, dB <= 0).
        gainOut (optional): if given, the linear gain per channel is written there and main only
        receives the lookahead-delayed audio (gain and saturation are then applied by the caller,
        e.g. at the oversampled rate). */
    void process (float* const* main, float* const* sc, int numChannels, int numSamples, float* grOut,
                  float* const* gainOut = nullptr) noexcept
    {
        const bool saturate = gainOut == nullptr && Saturator::isActive (set.character, set.drive);
        numChannels = std::clamp (numChannels, 1, maxChannels);
        const int bufSize = (int) delay[0].size();

        const bool feedback = (set.style == Style::Classic || set.style == Style::Opto || set.style == Style::Punch);
        const bool programDependent = set.autoRelease || set.style == Style::Mastering || set.style == Style::Bus;
        const bool useRms = rmsCoef > 0.0f;
        const float link = std::clamp (set.stereoLink, 0.0f, 1.0f);
        const float range = -std::abs (set.rangeDb);

        for (int i = 0; i < numSamples; ++i)
        {
            float level[maxChannels] {};
            float maxLevel = -200.0f;

            // --- detection --------------------------------------------------
            for (int c = 0; c < numChannels; ++c)
            {
                float s = sc[c][i];
                s = hp[c].process (s);
                s = lp[c].process (s);
                if (bellActive)
                    s = bell[c].process (s);
                sc[c][i] = s;

                float e;
                if (useRms)
                {
                    ms[c] += (1.0f - rmsCoef) * (s * s - ms[c]);
                    e = std::sqrt (std::max (2.0f * ms[c], 0.0f)); // scale so RMS == peak for a sine wave
                }
                else
                {
                    e = std::abs (s);
                }

                float l = 20.0f * std::log10 (e + 1.0e-9f);
                if (feedback)
                    l += feedbackAmount * gr[c];

                level[c] = l;
                maxLevel = std::max (maxLevel, l);
            }

            float minGr = 0.0f;

            // --- gain computer + ballistics ----------------------------------
            for (int c = 0; c < numChannels; ++c)
            {
                const float l = link * maxLevel + (1.0f - link) * level[c];
                float target = staticGainDbSlope (l, set.thresholdDb, feedback ? fbSlope : ffSlope, knee);
                target = std::max (target, range);

                float g = gr[c];

                if (target < g) // attacco
                {
                    g = target + attackCoef * (g - target);
                    hold[c] = holdSamples;
                }
                else if (hold[c] > 0)
                {
                    --hold[c];
                }
                else // release
                {
                    if (set.style == Style::Pumping)
                    {
                        g = std::min (target, g + linearReleaseStep);
                    }
                    else
                    {
                        float coef = releaseCoef;

                        if (set.style == Style::Opto)
                        {
                            // more reduction = slower release (like an optical cell)
                            const float t = releaseMsEff * (1.0f + 0.12f * std::abs (g));
                            coef = msToCoef (t);
                        }
                        else if (programDependent)
                        {
                            // sustained compression -> slow release; transients -> fast
                            const float sustain = g < -0.05f ? std::clamp (avgGr[c] / g, 0.0f, 1.0f) : 1.0f;
                            const float t = releaseMsEff * (0.25f + 1.5f * sustain);
                            coef = msToCoef (t);
                        }

                        g = target + coef * (g - target);
                    }
                }

                if (! std::isfinite (g))
                    g = 0.0f;

                gr[c] = g;
                avgGr[c] = g + avgCoef * (avgGr[c] - g);
                minGr = std::min (minGr, g);
            }

            if (grOut != nullptr)
                grOut[i] = minGr;

            // --- lookahead + apply gain --------------------------------------
            int readPos = writePos - lookahead;
            if (readPos < 0)
                readPos += bufSize;

            for (int c = 0; c < numChannels; ++c)
            {
                auto& d = delay[(size_t) c];
                d[(size_t) writePos] = main[c][i];
                const float x = d[(size_t) readPos];

                if (set.scListen)
                {
                    main[c][i] = sc[c][i];
                    if (gainOut != nullptr)
                        gainOut[c][i] = 1.0f;
                    continue;
                }

                const float gain = dbToGain (gr[c]);

                if (gainOut != nullptr)
                {
                    gainOut[c][i] = gain;
                    main[c][i] = x;
                    continue;
                }

                float y = x * gain;
                if (saturate)
                    y = saturator.process (y, c, set.character, set.drive);
                main[c][i] = y;
            }

            if (++writePos >= bufSize)
                writePos = 0;
        }
    }

    float getCurrentGrDb() const noexcept { return std::min (gr[0], gr[1]); }

private:
    static inline float dbToGain (float db) noexcept { return std::exp (db * 0.11512925464970228f); }

    float msToCoef (float timeMs) const noexcept
    {
        const double samples = std::max (0.001, (double) timeMs) * 0.001 * fs;
        return (float) std::exp (-1.0 / samples);
    }

    void updateCoefficients() noexcept
    {
        knee = effectiveKnee (set.style, set.kneeDb);

        // In feedback styles the detector "sees" the output: correct the slope
        // so that the resulting static ratio matches the one that was set.
        ffSlope = 1.0f / std::max (set.ratio, 1.0f) - 1.0f;
        fbSlope = ffSlope / (1.0f + feedbackAmount * ffSlope);

        float atk = set.attackMs;
        float rel = set.releaseMs;
        float rmsMs = 0.0f;

        switch ((int) set.style)
        {
            case (int) Style::Classic:   rel *= 0.9f; break;
            case (int) Style::Opto:      atk = std::max (atk, 2.0f); rmsMs = 5.0f; break;
            case (int) Style::Vocal:     rmsMs = 3.0f; break;
            case (int) Style::Mastering: rmsMs = 8.0f; atk = std::max (atk, 0.5f); break;
            case (int) Style::Bus:       rmsMs = 1.5f; break;
            case (int) Style::Punch:     atk *= 2.0f; rel *= 0.7f; break;
            default: break; // Clean, Pumping
        }

        releaseMsEff = rel;
        attackCoef  = msToCoef (atk);
        releaseCoef = msToCoef (rel);
        rmsCoef     = rmsMs > 0.0f ? msToCoef (rmsMs) : 0.0f;
        avgCoef     = msToCoef (400.0f);
        holdSamples = (int) std::round (set.holdMs * 0.001 * fs);
        linearReleaseStep = (float) (30.0 / std::max (1.0, rel * 0.001 * fs)); // 30 dB per "release" time
        saturator.prepare (fs);

        bellActive = std::abs (set.scBellGainDb) > 0.01f;
        for (int c = 0; c < maxChannels; ++c)
        {
            hp[c].setHighpass (fs, set.scHighpassHz, 0.7071);
            lp[c].setLowpass (fs, set.scLowpassHz, 0.7071);
            bell[c].setBell (fs, set.scBellHz, 1.2, set.scBellGainDb);
        }
    }

    CompressorSettings set;
    double fs = 44100.0;

    static constexpr float feedbackAmount = 0.4f;
    float ffSlope = -0.75f, fbSlope = -0.75f;
    float knee = 6.0f, attackCoef = 0.0f, releaseCoef = 0.0f, rmsCoef = 0.0f, avgCoef = 0.0f;
    float releaseMsEff = 100.0f, linearReleaseStep = 0.0f;
    int holdSamples = 0, lookahead = 0, writePos = 0;
    bool bellActive = false, hasSettings = false;

    std::array<std::vector<float>, maxChannels> delay;
    float gr[maxChannels] {}, avgGr[maxChannels] {}, ms[maxChannels] {};
    Saturator saturator;
    int hold[maxChannels] {};
    SvfFilter hp[maxChannels], lp[maxChannels], bell[maxChannels];
};

} // namespace alphacox
