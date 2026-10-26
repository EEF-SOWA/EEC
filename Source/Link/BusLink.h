#pragma once
#include <cstdint>
#include <vector>

#include "SharedRegistry.h"

namespace eec::link {

// ---------------------------------------------------------------------------
// One instance's side of the console link.
//
//  1. Read the neighbouring strips' leak lanes (their previous block).
//  2. Publish this instance's own output, decimated by kLeakDecim.
//  3. Add the neighbours' leakage into the block.
//
// Publishing happens before the mix, so a strip never hears itself and the
// link has no feedback path: each direction carries exactly one block of
// delay, which at -70 dB is inaudible.
//
// Audio thread safe after prepare(): no allocation, no locks.
// ---------------------------------------------------------------------------
class BusLink
{
public:
    // The published lane is 4x decimated, so the mono leak signal is low-passed
    // first: without it a 10 kHz component folds down to 2 kHz and the leak
    // stops being a plausible transformer coupling.
    static constexpr double kLeakCutoffHz = 5000.0;

    void prepare (double sampleRate, int maxBlock);
    void reset() noexcept;

    // channels: 1 or 2 non-interleaved buffers of n samples. Returns the
    // number of neighbour lanes that contributed.
    int process (float* const* channels, int numChannels, int n, Client& client,
                 int channel, int distance, double leakGain, int64_t now) noexcept;

    void resetFilter() noexcept { ic1 = ic2 = ic3 = ic4 = 0.0; }

private:
    void setCutoff (double sampleRate);
    float filter (float x) noexcept;

    std::vector<float> dec, lane, mono;
    int decim = kLeakDecim;
    bool prepared = false;

    double a1 = 0.0, a2 = 0.0, a3 = 0.0, ic1 = 0.0, ic2 = 0.0, ic3 = 0.0, ic4 = 0.0;
};

} // namespace eec::link
