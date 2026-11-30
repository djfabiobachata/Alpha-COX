/*
  ==============================================================================
    Alpha COX - Compressor engine
    Motore di compressione indipendente da JUCE (C++17 puro) per poterlo
    testare in isolamento. Lavora al sample-rate che riceve (anche sovracampionato).
  ==============================================================================
*/
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace alphacox
{

//==============================================================================
enum class Style : int
{
    Clean = 0,   // feed-forward trasparente, rilevatore di picco
    Classic,     // feedback, carattere "VCA" anni '70
    Opto,        // feedback, release dipendente dalla quantita' di riduzione
    Vocal,       // knee molto ampio, rilevatore RMS veloce
    Mastering,   // RMS morbido + release adattivo, molto trasparente
    Bus,         // "glue" per gruppi e mix bus, release adattivo
    Punch,       // feedback, lascia passare i transienti
    Pumping,     // release lineare in dB: pompaggio evidente (EDM)
    NumStyles
};

enum class Character : int
{
    Off = 0,
    Warm,   // saturazione asimmetrica morbida (armoniche pari)
    Punch   // soft-clip simmetrico piu' duro (armoniche dispari)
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
/** Filtro di stato TPT (Simper/Zavalishin) - stabile anche con modulazione. */
struct SvfFilter
{
    void reset() noexcept { ic1 = ic2 = 0.0f; }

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
class CompressorEngine
{
public:
    static constexpr int maxChannels = 2;

    /** Curva statica (dB in -> dB di guadagno, <= 0). Usata anche dalla GUI. */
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

    /** Knee effettivo per lo stile scelto (alcuni stili allargano il knee). */
    static float effectiveKnee (Style s, float kneeDb) noexcept
    {
        if (s == Style::Vocal)     return std::max (kneeDb, 18.0f);
        if (s == Style::Opto)      return std::max (kneeDb, 9.0f);
        if (s == Style::Mastering) return std::max (kneeDb, 6.0f);
        if (s == Style::Bus)       return std::max (kneeDb, 4.0f);
        return kneeDb;
    }

    /** Alloca tutto per il sample-rate massimo: dopo non alloca piu'. */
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
            gr[c] = 0.0f; avgGr[c] = 0.0f; ms[c] = 0.0f; hold[c] = 0; dc[c] = 0.0f; dcIn[c] = 0.0f;
            hp[c].reset(); lp[c].reset(); bell[c].reset();
        }
        writePos = 0;
    }

    void setSettings (const CompressorSettings& s) noexcept
    {
        set = s;
        updateCoefficients();
    }

    const CompressorSettings& getSettings() const noexcept { return set; }

    /** main: audio da comprimere (in-place). sc: segnale di detection (viene filtrato in-place).
        grOut (opzionale): riduzione di guadagno per campione (min tra i canali, dB <= 0). */
    void process (float* const* main, float* const* sc, int numChannels, int numSamples, float* grOut) noexcept
    {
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

            // --- rilevamento -------------------------------------------------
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
                    e = std::sqrt (std::max (2.0f * ms[c], 0.0f)); // scala RMS = picco per una sinusoide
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

            // --- calcolo guadagno + balistica --------------------------------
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
                            // piu' riduzione = release piu' lento (come una cella ottica)
                            const float t = releaseMsEff * (1.0f + 0.12f * std::abs (g));
                            coef = msToCoef (t);
                        }
                        else if (programDependent)
                        {
                            // compressione sostenuta -> release lento; transienti -> veloce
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

            // --- lookahead + applicazione ------------------------------------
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
                    continue;
                }

                float y = x * dbToGain (gr[c]);
                y = saturate (y, c);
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

    inline float saturate (float x, int c) noexcept
    {
        if (set.character == Character::Off || set.drive <= 0.0001f)
            return x;

        const float d = 1.0f + 5.0f * set.drive;

        if (set.character == Character::Warm)
        {
            const float xa = x + 0.18f * set.drive * x * x;
            float y = std::tanh (d * xa) / d;
            // DC blocker (asimmetria -> componente continua)
            const float out = y - dcIn[c] + dcCoef * dc[c];
            dcIn[c] = y;
            dc[c] = out;
            return out;
        }

        // Punch: soft clip cubico
        const float v = d * x;
        float y;
        if (v > 1.0f)       y = 2.0f / 3.0f;
        else if (v < -1.0f) y = -2.0f / 3.0f;
        else                y = v - v * v * v / 3.0f;
        return y / d;
    }

    void updateCoefficients() noexcept
    {
        knee = effectiveKnee (set.style, set.kneeDb);

        // Negli stili in feedback il detector "vede" l'uscita: correggiamo la pendenza
        // cosi' che il rapporto statico risultante coincida con quello impostato.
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
        linearReleaseStep = (float) (30.0 / std::max (1.0, rel * 0.001 * fs)); // 30 dB per "release"
        dcCoef = (float) std::exp (-2.0 * 3.14159265358979323846 * 8.0 / fs);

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
    float releaseMsEff = 100.0f, linearReleaseStep = 0.0f, dcCoef = 0.999f;
    int holdSamples = 0, lookahead = 0, writePos = 0;
    bool bellActive = false;

    std::array<std::vector<float>, maxChannels> delay;
    float gr[maxChannels] {}, avgGr[maxChannels] {}, ms[maxChannels] {}, dc[maxChannels] {}, dcIn[maxChannels] {};
    int hold[maxChannels] {};
    SvfFilter hp[maxChannels], lp[maxChannels], bell[maxChannels];
};

} // namespace alphacox
