#include "BusLink.h"

#include <algorithm>
#include <cmath>

namespace eec::link {

void BusLink::setCutoff (double sampleRate)
{
    // TPT state-variable low-pass (Cytomic form), Q = 1/sqrt(2).
    const double fs = sampleRate > 0.0 ? sampleRate : 48000.0;
    const double g = std::tan (3.14159265358979323846 * kLeakCutoffHz / fs);
    const double k = 1.4142135623730951;
    a1 = 1.0 / (1.0 + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}

float BusLink::filter (float x) noexcept
{
    // Two cascaded 2-pole sections: 24 dB/oct, so nothing folds into the lane.
    double v3 = (double) x - ic2;
    double v1 = a1 * ic1 + a2 * v3;
    double v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.0 * v1 - ic1;
    ic2 = 2.0 * v2 - ic2;

    v3 = v2 - ic4;
    v1 = a1 * ic3 + a2 * v3;
    v2 = ic4 + a2 * ic3 + a3 * v3;
    ic3 = 2.0 * v1 - ic3;
    ic4 = 2.0 * v2 - ic4;
    return (float) v2;
}

void BusLink::reset() noexcept
{
    prepared = false;
    resetFilter();
}

void BusLink::prepare (double sampleRate, int maxBlock)
{
    const size_t worst = (size_t) std::max (1, maxBlock / decim) + 2u;
    dec.assign (worst, 0.0f);
    lane.assign (worst, 0.0f);
    mono.assign ((size_t) std::max (1, maxBlock) + 2u, 0.0f);
    setCutoff (sampleRate);
    resetFilter();
    prepared = true;
}

int BusLink::process (float* const* channels, int numChannels, int n, Client& client,
                      int channel, int distance, double leakGain, int64_t now) noexcept
{
    if (! prepared || channels == nullptr || n <= 0 || numChannels <= 0)
        return 0;
    if (! client.isConnected())
        return 0;

    const int capacity = (int) dec.size();
    const int count = std::min (capacity, std::max (1, n / decim));

    // 1. What the neighbours put on the rail during their previous block.
    const int contributors = client.readLeak (channel, distance, lane.data(), count, now);

    // 2. Our own output, decimated with a boxcar (mild low-pass, HF weighted).
    const int usable = std::min (count, n / decim);
    if (usable > 0)
    {
        const int offset = n - usable * decim;
        const int span = usable * decim;
        // Anti-alias low-pass at the base rate, then decimate.
        for (int i = 0; i < span; ++i)
        {
            float acc = 0.0f;
            for (int c = 0; c < numChannels; ++c)
                acc += channels[c][offset + i];
            mono[(size_t) i] = filter (acc / (float) numChannels);
        }
        for (int i = 0; i < usable; ++i)
            dec[(size_t) i] = mono[(size_t) (i * decim + decim / 2)];
        client.writeLeak (dec.data(), usable);
    }

    // 3. Mix the leakage in, zero-order hold over the decimation period.
    if (contributors > 0 && leakGain > 0.0)
    {
        const float g = (float) leakGain;
        for (int i = 0; i < n; ++i)
        {
            const int idx = std::min (count - 1, i / decim);
            const float v = g * lane[(size_t) idx];
            for (int c = 0; c < numChannels; ++c)
                channels[c][i] += v;
        }
    }
    return contributors;
}

} // namespace eec::link
