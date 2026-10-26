#include "Check.h"
#include "Link/BusLink.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>

using namespace eec::link;

namespace {

constexpr double kTwoPi = 6.283185307179586;

void testLeakLane()
{
    auto reg = Registry::createLocal();
    const int64_t now = Registry::nowMs();

    const int a = reg->claim (SlotKind::channel, 1, now);
    const int b = reg->claim (SlotKind::channel, 2, now);
    const int far = reg->claim (SlotKind::channel, 3, now);
    reg->setChannel (a, 10);
    reg->setChannel (b, 11);
    reg->setChannel (far, 20);

    const float data[8] = { 0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.8f };
    reg->writeLeak (a, data, 8);

    float out[8] = {};
    EEC_CHECK (reg->readLeak (b, 11, 1, out, 8, now) == 1, "neighbour lane not found");
    for (int i = 0; i < 8; ++i)
        EEC_CHECK (std::abs (out[i] - data[i]) < 1e-6f, "leak sample %d = %f", i, out[i]);

    // distance 0 and a channel two strips away must not receive anything.
    EEC_CHECK (reg->readLeak (b, 11, 0, out, 8, now) == 0, "distance 0 still leaked");
    EEC_CHECK (reg->readLeak (far, 20, 1, out, 8, now) == 0, "channel 20 heard channel 10");

    // Asking for more history than the lane holds yields nothing (start-up).
    EEC_CHECK (reg->readLeak (b, 11, 1, out, 64, now) == 0, "partial lane accepted");
}

void testLeakSumAndStaleness()
{
    auto reg = Registry::createLocal();
    const int64_t now = Registry::nowMs();
    const int a = reg->claim (SlotKind::channel, 1, now);
    const int b = reg->claim (SlotKind::channel, 2, now);
    const int c = reg->claim (SlotKind::channel, 3, now);
    reg->setChannel (a, 5);
    reg->setChannel (b, 6);
    reg->setChannel (c, 7);

    const float one[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
    reg->writeLeak (a, one, 4);
    reg->writeLeak (c, one, 4);

    float out[4] = {};
    EEC_CHECK (reg->readLeak (b, 6, 1, out, 4, now) == 2, "two neighbours not summed");
    EEC_CHECK (std::abs (out[0] - 1.0f) < 1e-6f, "sum = %f", out[0]);

    // A lane that stopped publishing is ignored while its heartbeat is alive.
    EEC_CHECK (reg->readLeak (b, 6, 1, out, 4, now + kFreshMs + 1) == 0, "stale lane still leaked");
}

double rms (const float* x, int n, int start = 0)
{
    double s = 0.0;
    for (int i = start; i < n; ++i)
        s += (double) x[i] * x[i];
    return std::sqrt (s / (double) (n - start));
}

void testBusLinkEndToEnd()
{
    auto reg = Registry::createLocal();
    Client ca (*reg, SlotKind::channel);
    Client cb (*reg, SlotKind::channel);
    const int64_t now = Registry::nowMs();
    EEC_CHECK (ca.assignAutoChannel (now) == 1, "client A channel");
    EEC_CHECK (cb.assignAutoChannel (now) == 2, "client B channel");

    BusLink la, lb;
    la.prepare (48000.0, 512);
    lb.prepare (48000.0, 512);

    float aL[512] = {}, aR[512] = {}, bL[512] = {}, bR[512] = {};
    for (int i = 0; i < 512; ++i)
    {
        aL[i] = aR[i] = (float) (0.5 * std::sin (kTwoPi * 1000.0 * i / 48000.0));
    }

    float* aa[2] = { aL, aR };
    float* bb[2] = { bL, bR };

    const double gain = 0.001;                       // -60 dB, loud enough to measure
    EEC_CHECK (la.process (aa, 2, 512, ca, 1, 1, gain, now) == 0, "A heard itself on the first block");
    const int contributors = lb.process (bb, 2, 512, cb, 2, 1, gain, now);
    EEC_CHECK (contributors == 1, "B did not hear A (%d)", contributors);

    const double in = rms (aL, 512), out = rms (bL, 512);
    EEC_CHECK (out > 0.0, "no leakage reached B");
    const double ratio = out / in;
    EEC_CHECK (std::abs (ratio / gain - 1.0) < 0.05, "leak gain %.5f vs %.5f", ratio, gain);
    std::printf ("  crosstalk 1 neighbour: %.1f dB relative to the source\n",
                 20.0 * std::log10 (std::max (ratio, 1e-12)));
    EEC_CHECK (std::abs (bL[100] - bR[100]) < 1e-9f, "leak not applied equally to L/R");

    // Channel 1 and channel 2 are two strips apart only for distance >= 2.
    float farL[512] = {}, farR[512] = {};
    Client cf (*reg, SlotKind::channel);
    EEC_CHECK (cf.assignAutoChannel (now) == 3, "client C channel");
    BusLink lf;
    lf.prepare (48000.0, 512);
    float* ff[2] = { farL, farR };
    EEC_CHECK (lf.process (ff, 2, 512, cf, 3, 1, gain, now) == 1, "C should hear B only");
    for (float v : farL)
        EEC_CHECK (std::abs (v) < 1e-9f, "C received silence from B, got %f", v);
}

void testBusLinkNoSelfFeedback()
{
    auto reg = Registry::createLocal();
    Client c (*reg, SlotKind::channel);
    const int64_t now = Registry::nowMs();
    c.assignAutoChannel (now);

    BusLink l;
    l.prepare (48000.0, 256);
    float buf[256];
    for (int i = 0; i < 256; ++i)
        buf[i] = 0.25f;
    float* ch[1] = { buf };

    for (int block = 0; block < 4; ++block)
    {
        const int contributors = l.process (ch, 1, 256, c, 1, 1, 0.5, now);
        EEC_CHECK (contributors == 0, "self leaked into block %d", block);
        for (int i = 0; i < 256; ++i)
            EEC_CHECK (buf[i] == 0.25f, "block %d sample %d altered by own leak: %f", block, i, buf[i]);
    }
}

// What the leak lane actually does to the spectrum. The lane is published 4x
// decimated (boxcar + zero-order hold), so crosstalk is band-limited: it is
// meant to sound like transformer coupling, not like a capacitor.
double leakResponseDb (double freqHz)
{
    constexpr int kBlock = 512;
    auto reg = Registry::createLocal();
    Client a (*reg, SlotKind::channel), b (*reg, SlotKind::channel);
    const int64_t now = Registry::nowMs();
    const int ca = a.assignAutoChannel (now);
    b.assignAutoChannel (now);
    BusLink la, lb;
    la.prepare (48000.0, kBlock);
    lb.prepare (48000.0, kBlock);

    const double gain = 0.001;
    double srcEnergy = 0.0, outEnergy = 0.0;
    for (int block = 0; block < 8; ++block)
    {
        float src[kBlock] = {}, outBuf[kBlock] = {};
        for (int i = 0; i < kBlock; ++i)
        {
            const int n = block * kBlock + i;
            src[i] = (float) (0.5 * std::sin (kTwoPi * freqHz * n / 48000.0));
        }
        float* sp[1] = { src };
        float* op[1] = { outBuf };
        la.process (sp, 1, kBlock, a, ca, 1, 0.0, now);
        lb.process (op, 1, kBlock, b, ca + 1, 1, gain, now);
        if (block == 7)                       // steady state only
        {
            for (int i = 0; i < kBlock; ++i)
            {
                srcEnergy += (double) src[i] * src[i];
                outEnergy += (double) outBuf[i] * outBuf[i];
            }
        }
    }
    return 10.0 * std::log10 (std::max (outEnergy / std::max (srcEnergy, 1e-30), 1e-30) / (gain * gain));
}

void testCrosstalkSpectrum()
{
    const double at1k = leakResponseDb (1000.0);
    const double at100 = leakResponseDb (100.0);
    const double at5k = leakResponseDb (5000.0);
    const double at10k = leakResponseDb (10000.0);
    std::printf ("  leak transfer vs 1 kHz: 100 Hz %+.1f dB, 5 kHz %+.1f dB, 10 kHz %+.1f dB\n",
                 at100 - at1k, at5k - at1k, at10k - at1k);
    EEC_CHECK (std::abs (at1k) < 1.0, "1 kHz leak transfer %+.2f dB", at1k);
    EEC_CHECK (at100 > at1k - 1.0, "100 Hz should not be attenuated (%+.1f)", at100 - at1k);
    EEC_CHECK (at5k < at1k - 1.5, "5 kHz should sit near the corner (%+.1f)", at5k - at1k);
    EEC_CHECK (at10k < at1k - 18.0, "10 kHz leak not band-limited (%+.1f)", at10k - at1k);
}

// Eight strips of the same programme material bleed into one listener: the
// leaks are correlated, so they add coherently (that is the whole point — a
// console does not just add level, it adds *shared* level).
void testCrosstalkAcrossNeighbours()
{
    constexpr int kNeighbours = 8;
    auto reg = Registry::createLocal();
    const int64_t now = Registry::nowMs();

    std::array<std::unique_ptr<Client>, kNeighbours> clients;
    std::array<BusLink, kNeighbours> publishers;
    float src[512];
    for (int i = 0; i < 512; ++i)
        src[i] = (float) (0.5 * std::sin (kTwoPi * 1000.0 * i / 48000.0));

    for (int i = 0; i < kNeighbours; ++i)
    {
        clients[(size_t) i] = std::make_unique<Client> (*reg, SlotKind::channel);
        const int ch = clients[(size_t) i]->assignAutoChannel (now);
        EEC_CHECK (ch == i + 1, "neighbour %d got channel %d", i, ch);
        publishers[(size_t) i].prepare (48000.0, 512);
        float buf[512];
        std::memcpy (buf, src, sizeof (buf));
        float* ptr[1] = { buf };
        publishers[(size_t) i].process (ptr, 1, 512, *clients[(size_t) i], ch, 1, 0.0, now);
    }

    Client listener (*reg, SlotKind::channel);
    EEC_CHECK (listener.assignAutoChannel (now) == kNeighbours + 1, "listener channel");
    BusLink l;
    l.prepare (48000.0, 512);
    float out[512] = {};
    float* optr[1] = { out };
    const double gain = 0.001;
    const int contributors = l.process (optr, 1, 512, listener, kNeighbours + 1, kNeighbours, gain, now);
    EEC_CHECK (contributors == kNeighbours, "heard %d of %d neighbours", contributors, kNeighbours);

    const double expected = 8.0 * gain;
    const double ratio = rms (out, 512) / rms (src, 512);
    EEC_CHECK (std::abs (ratio / expected - 1.0) < 0.05,
               "eight neighbours summed to %.6f, expected %.6f", ratio, expected);
    std::printf ("  crosstalk 8 neighbours (coherent): %.1f dB, per-neighbour floor %.1f dB\n",
                 20.0 * std::log10 (std::max (ratio, 1e-12)),
                 20.0 * std::log10 (std::max (ratio / 8.0, 1e-12)));
}

} // namespace

void runLinkTests()
{
    testLeakLane();
    testLeakSumAndStaleness();
    testBusLinkEndToEnd();
    testBusLinkNoSelfFeedback();
    testCrosstalkAcrossNeighbours();
    testCrosstalkSpectrum();
}
