#pragma once

#include "Parameters.h"

namespace alphacox
{

struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values; // valori "reali" (non normalizzati); gli altri tornano al default
};

inline const std::vector<Preset>& getFactoryPresets()
{
    using namespace ids;
    // style: 0 Clean 1 Classic 2 Opto 3 Vocal 4 Mastering 5 Bus 6 Punch 7 Pumping
    static const std::vector<Preset> presets
    {
        { "Default", {} },

        // --- Voce ---------------------------------------------------------------
        { "Vocal - Smooth Leveler", { { style, 3 }, { threshold, -24 }, { ratio, 3 }, { knee, 18 }, { attack, 8 },
                                      { release, 180 }, { autoRelease, 1 }, { scHighpass, 100 }, { autoGain, 1 } } },
        { "Vocal - Upfront Rap",    { { style, 1 }, { threshold, -22 }, { ratio, 6 }, { knee, 6 }, { attack, 3 },
                                      { release, 80 }, { scHighpass, 120 }, { character, 1 }, { drive, 25 }, { autoGain, 1 } } },
        { "Vocal - Opto Warmth",    { { style, 2 }, { threshold, -20 }, { ratio, 3 }, { attack, 10 }, { release, 300 },
                                      { character, 1 }, { drive, 20 }, { autoGain, 1 } } },
        { "De-Esser (6.5 kHz)",     { { style, 0 }, { threshold, -30 }, { ratio, 6 }, { knee, 3 }, { attack, 0.5f },
                                      { release, 60 }, { range, 8 }, { scHighpass, 2000 }, { scBellFreq, 6500 },
                                      { scBellGain, 12 }, { stereoLink, 100 }, { lookahead, 2 } } },

        // --- Batteria / strumenti -----------------------------------------------
        { "Drums - Bus Glue",       { { style, 5 }, { threshold, -16 }, { ratio, 4 }, { knee, 6 }, { attack, 10 },
                                      { release, 150 }, { autoRelease, 1 }, { scHighpass, 80 }, { autoGain, 1 } } },
        { "Kick - Punch",           { { style, 6 }, { threshold, -18 }, { ratio, 5 }, { knee, 3 }, { attack, 15 },
                                      { release, 70 }, { character, 2 }, { drive, 30 }, { autoGain, 1 } } },
        { "Snare - Snap",           { { style, 6 }, { threshold, -20 }, { ratio, 6 }, { attack, 8 }, { release, 50 },
                                      { hold, 10 }, { autoGain, 1 } } },
        { "Bass - Control",         { { style, 2 }, { threshold, -20 }, { ratio, 4 }, { attack, 20 }, { release, 200 },
                                      { autoGain, 1 } } },
        { "Parallel Crush (NY)",    { { style, 1 }, { threshold, -35 }, { ratio, 20 }, { knee, 0 }, { attack, 1 },
                                      { release, 60 }, { character, 2 }, { drive, 60 }, { mix, 35 }, { autoGain, 1 } } },

        // --- Mix / Master -------------------------------------------------------
        { "Mix Bus - Glue 2:1",     { { style, 5 }, { threshold, -12 }, { ratio, 2 }, { knee, 6 }, { attack, 30 },
                                      { release, 200 }, { autoRelease, 1 }, { scHighpass, 60 }, { autoGain, 1 } } },
        { "Mastering - Gentle",     { { style, 4 }, { threshold, -10 }, { ratio, 1.5f }, { knee, 12 }, { attack, 30 },
                                      { release, 300 }, { lookahead, 5 }, { scHighpass, 40 }, { oversampling, 1 }, { autoGain, 1 } } },
        { "Mastering - M/S Sides",  { { style, 4 }, { threshold, -14 }, { ratio, 2 }, { knee, 12 }, { attack, 20 },
                                      { release, 250 }, { midSide, 1 }, { stereoLink, 0 }, { lookahead, 3 }, { autoGain, 1 } } },
        { "Brickwall Peak Catcher", { { style, 0 }, { threshold, -3 }, { ratio, 100 }, { knee, 0 }, { attack, 0.01f },
                                      { release, 50 }, { lookahead, 5 }, { oversampling, 2 } } },

        // --- EDM / sidechain ----------------------------------------------------
        { "EDM - Sidechain Pump",   { { style, 7 }, { threshold, -30 }, { ratio, 10 }, { knee, 0 }, { attack, 0.5f },
                                      { release, 220 }, { scExternal, 1 }, { scLowpass, 200 }, { range, 24 } } },
        { "Ducking - Music Under VO", { { style, 0 }, { threshold, -40 }, { ratio, 8 }, { knee, 6 }, { attack, 20 },
                                      { release, 500 }, { scExternal, 1 }, { range, 12 }, { scHighpass, 150 } } },

        // --- Video / Podcast ----------------------------------------------------
        { "Video - Dialogue Leveler", { { style, 3 }, { threshold, -26 }, { ratio, 3.5f }, { knee, 18 }, { attack, 10 },
                                      { release, 250 }, { autoRelease, 1 }, { scHighpass, 120 }, { autoGain, 1 } } },
        { "Podcast - Broadcast Voice", { { style, 2 }, { threshold, -24 }, { ratio, 4 }, { attack, 5 }, { release, 200 },
                                      { scHighpass, 100 }, { character, 1 }, { drive, 15 }, { autoGain, 1 } } },
        { "Video - Loudness Tamer", { { style, 4 }, { threshold, -20 }, { ratio, 3 }, { knee, 12 }, { attack, 15 },
                                      { release, 400 }, { autoRelease, 1 }, { lookahead, 5 }, { autoGain, 1 } } },
    };
    return presets;
}

} // namespace alphacox
