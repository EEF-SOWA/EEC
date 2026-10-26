#pragma once
#include <algorithm>
#include <array>

namespace eec {

// ---------------------------------------------------------------------------
// Console characters. Each one is a nominal unit; per-channel component
// tolerances (Tolerance.h) are applied on top of it.
//
//   headroom      linear clip level of the line amp (1.0 = 0 dBFS)
//   asym          bias as a fraction of headroom -> even harmonics
//   xfmrAmount    low-frequency transformer saturation depth (0 = no iron)
//   xfmrCornerHz  band that saturates in the transformer
//   hfCornerHz    output bandwidth (two one-poles; 0 = unlimited)
//   lfCornerHz    coupling-cap high-pass
//   presence      gain above ~3 kHz (+ = brighter)
//   noiseDbfs     noise floor at drive 0
//   humDbfs       mains hum level
//   sag           how strongly load (own + bus) pulls the headroom down
//   driveDbMax    input gain at Drive = 10
//   leakDb        how much of this channel leaks into its console neighbours
//                 (stray capacitance: HF-weighted, so it is decimated to
//                 ~1/4 rate before it crosses the link)
// ---------------------------------------------------------------------------
struct CharacterProfile
{
    const char* name;
    double headroom, asym, xfmrAmount, xfmrCornerHz, hfCornerHz, lfCornerHz;
    double presence, noiseDbfs, humDbfs, sag, driveDbMax, leakDb;
};

inline constexpr int kNumCharacters = 5;

#if EEC_DEMO
inline constexpr int kAvailableCharacters = 2;
#else
inline constexpr int kAvailableCharacters = kNumCharacters;
#endif

inline const CharacterProfile& characterProfile (int index) noexcept
{
    static constexpr std::array<CharacterProfile, kNumCharacters> table {{
        //  name        head  asym  xfmr  xfHz   hfHz     lfHz  pres    noise    hum     sag   drv   leak
        { "Pure",       4.0,  0.00, 0.00, 100.0, 0.0,     5.0,  0.00,  -110.0, -130.0, 0.15, 12.0, -96.0 },
        { "E-Series",   2.2,  0.03, 0.00, 100.0, 40000.0, 8.0,  0.04,   -98.0, -118.0, 0.35, 18.0, -74.0 },
        { "Iron",       2.6,  0.12, 0.60, 140.0, 22000.0, 12.0, -0.03, -100.0, -112.0, 0.45, 18.0, -70.0 },
        { "Punch",      2.0,  0.08, 0.30,  90.0, 30000.0, 10.0, 0.06,   -99.0, -120.0, 0.55, 18.0, -72.0 },
        { "Tube",       1.8,  0.25, 0.25, 100.0, 18000.0, 15.0, -0.05,  -94.0, -108.0, 0.80, 15.0, -76.0 },
    }};
    return table[(size_t) std::clamp (index, 0, kAvailableCharacters - 1)];
}

} // namespace eec
