#pragma once

#include "SeleneDSP.h"
#include <array>

namespace Selene
{

struct Preset
{
    const char* name;
    float decaySec;       // 0.5 .. 35.0 s
    float dampPct;        // 0 .. 100 % (0% bright/open, 100% dark)
    float preDelayMs;     // 0 .. 150 ms
    float swayPct;        // 0 .. 100 %
    int eclipseMode;      // 0 = OFF, 1 = SUB -12, 2 = JUST 5TH, 3 = DEEP OCT
    float eclipsePct;     // 0 .. 100 %
    float tidePct;        // 0 .. 100 %
    float varnishPct;     // 0 .. 100 %
    bool freeze;
    float mixPct;         // 0 .. 100 %
    float outputDb;       // -12 .. +12 dB
};

inline constexpr std::array<Preset, 8> kFactoryPresets = {{
    // Name                     Decay   Damp%   PreD   Sway   EclM  Ecl%   Tide   Varn   Frz    Mix    Out
    { "Moonlit Cavern",          5.2f,  47.7f,  24.0f, 30.0f, 0,     0.0f, 32.0f, 26.0f, false, 42.0f,  0.0f },
    { "Bloodmoon Sway",          8.5f,  54.3f,  32.0f, 88.0f, 0,     0.0f, 24.0f, 40.0f, false, 58.0f,  0.0f },
    { "Black Metal Tremolo",     6.8f,  44.8f,  18.0f, 26.0f, 0,     0.0f, 86.0f, 34.0f, false, 52.0f,  0.5f },
    { "Trip Hop Velvet",         2.1f,  62.8f,  14.0f, 22.0f, 0,     0.0f, 45.0f, 68.0f, false, 36.0f,  0.0f },
    { "Sub-Ocean Eclipse",      11.5f,  68.0f,  40.0f, 46.0f, 1,    68.0f, 38.0f, 48.0f, false, 56.0f,  0.5f },
    { "Just Fifth Cathedral",    9.8f,  52.5f,  48.0f, 38.0f, 2,    62.0f, 30.0f, 32.0f, false, 50.0f,  0.0f },
    { "Infinite Lunar Freeze",  32.0f,  40.9f,  28.0f, 54.0f, 3,    38.0f, 18.0f, 36.0f, false, 64.0f,  0.0f },
    { "Cracked Varnish Tape",    1.4f,  71.9f,   8.0f, 44.0f, 0,     0.0f, 20.0f, 84.0f, false, 38.0f,  0.5f }
}};

} // namespace Selene
