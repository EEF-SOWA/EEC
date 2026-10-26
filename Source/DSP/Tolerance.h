#pragma once
#include <cstdint>

namespace eec {

// Per-channel component tolerance (the TMT idea): a console channel number,
// a side (L/R) and a character deterministically pick one "physical unit".
// Channel 0 is the ideal nominal unit (used by tests and as a reference).
struct Tolerance
{
    double gain = 1.0;          // linear make-up error
    double hfScale = 1.0;       // bandwidth corner multiplier
    double lfScale = 1.0;       // coupling-cap corner multiplier
    double asymOffset = 0.0;    // added to the character's asym
    double headroomScale = 1.0;
    double xfmrScale = 1.0;
    double noiseDb = 0.0;       // noise/hum offset
    double presenceOffset = 0.0;
    double humPhase = 0.0;
    double leakDb = 0.0;        // crosstalk trim: no two units leak equally
};

Tolerance makeTolerance (uint32_t channel, int side, int character) noexcept;

} // namespace eec
