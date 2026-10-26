#include "Tolerance.h"
#include "Dsp/Rng.h"
#include <algorithm>
#include <cmath>

namespace eec {
namespace {

constexpr double kTwoPi = 6.283185307179586;

// Box-Muller, clamped to +-3 sigma so no unit is ever absurd.
double gauss (eon::Rng& r) noexcept
{
    const double u1 = 1.0 - r.next();   // (0, 1]
    const double u2 = r.next();
    const double g = std::sqrt (-2.0 * std::log (u1)) * std::cos (kTwoPi * u2);
    return std::clamp (g, -3.0, 3.0);
}

} // namespace

Tolerance makeTolerance (uint32_t channel, int side, int character) noexcept
{
    Tolerance t;
    if (channel == 0)
        return t;

    const uint64_t seed = 0xEEC0000000000000ull
                        ^ (uint64_t) channel
                        ^ ((uint64_t) (side & 1) << 20)
                        ^ ((uint64_t) (character & 0xff) << 24);
    eon::Rng r (seed);

    t.gain           = std::pow (10.0, 0.08 * gauss (r) / 20.0);
    t.hfScale        = 1.0 + 0.04 * gauss (r);
    t.lfScale        = 1.0 + 0.10 * gauss (r);
    t.asymOffset     = 0.02 * gauss (r);
    t.headroomScale  = 1.0 + 0.04 * gauss (r);
    t.xfmrScale      = 1.0 + 0.08 * gauss (r);
    t.noiseDb        = 1.0 * gauss (r);
    t.presenceOffset = 0.01 * gauss (r);
    t.humPhase       = kTwoPi * r.next();
    t.leakDb         = 1.5 * gauss (r);   // drawn last so earlier spreads stay put
    return t;
}

} // namespace eec
