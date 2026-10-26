#pragma once
#include <cstdint>
#include <vector>

#include "Dsp/Adaa.h"
#include "Dsp/Oversampling.h"
#include "Dsp/Rng.h"
#include "Dsp/Stages.h"

#include "Character.h"
#include "Tolerance.h"

namespace eec {

// Signal level treated as "full load" (about -6 dBFS RMS).
inline constexpr double kLoadReference = 0.5;

struct OnePole
{
    double a = 1.0, z = 0.0;
    void setCutoff (double hz, double fs) noexcept;
    void reset() noexcept { z = 0.0; }
    inline double lp (double x) noexcept { z += a * (x - z); return z; }
};

struct Smoother
{
    double coeff = 1.0, value = 0.0, target = 0.0;
    void setTime (double ms, double fs) noexcept;
    void snap() noexcept { value = target; }
    inline double next() noexcept { value += coeff * (target - value); return value; }
};

struct ChannelTargets
{
    double driveDb = 0.0;       // input gain into the line amp (make-up is automatic)
    double interaction = 0.0;   // 0..1, depth of sag (own + external load)
    double outputDb = 0.0;
    double externalLoad = 0.0;  // load contributed by the other channels on the bus
    double noiseExtraDb = 0.0;  // bus: summing noise gain
};

// One mono console path. Real-time safe after prepare(): no allocation, no
// locks. Every continuous parameter is smoothed per sample, so the output is
// independent of the host block partition.
class ChannelCore
{
public:
    void prepare (double sampleRate, int maxBlock);
    void configure (int character, uint32_t channel, int side) noexcept;
    void setNoiseEnabled (bool on) noexcept { noiseOn = on; }
    void setSelfLoadWeight (double w) noexcept { selfWeight = w; }
    void reset() noexcept;

    // In place, n <= maxBlock passed to prepare().
    void process (float* io, int n, const ChannelTargets& t) noexcept;

    int latencySamples() const noexcept;
    double meanSquare() const noexcept { return env; }
    int maxBlock() const noexcept { return os.maxBlockSamples(); }

private:
    void updateFilters() noexcept;

    double fs = 48000.0, fsOs = 96000.0;
    eon::Oversampler os;
    std::vector<float> osBuf;
    std::vector<double> drvBuf, headBuf, outBuf;

    int character = 0;
    uint32_t channel = 0;
    int side = 0;
    CharacterProfile prof = characterProfile (0);
    Tolerance tol {};

    eon::TanhSat amp;
    OnePole xfLp, presLp, hf1, hf2, noiseLp;
    eon::DCBlocker dc;
    eon::Rng rng;
    Smoother drive, output, inter, ext;

    double env = 0.0, envAtt = 1.0, envRel = 1.0;
    double selfWeight = 0.3;
    double humPhase = 0.0, humInc = 0.0;
    bool noiseOn = true;
    bool prepared = false;
    bool primed = false;
};

} // namespace eec
