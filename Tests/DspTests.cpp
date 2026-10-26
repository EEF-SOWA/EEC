#include "Check.h"
#include "DSP/ChannelCore.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

namespace {

constexpr double kFs = 48000.0;
constexpr double kTwoPi = 6.283185307179586;

std::vector<float> sine (int n, double freq, double amp)
{
    std::vector<float> v ((size_t) n);
    for (int i = 0; i < n; ++i)
        v[(size_t) i] = (float) (amp * std::sin (kTwoPi * freq * i / kFs));
    return v;
}

struct Rig
{
    eec::ChannelCore core;
    Rig (int character, uint32_t channel, int side, int maxBlock = 4096, bool noise = false)
    {
        core.prepare (kFs, maxBlock);
        core.configure (character, channel, side);
        core.setNoiseEnabled (noise);
        core.reset();
    }
};

std::vector<float> run (eec::ChannelCore& core, std::vector<float> x, int block, const eec::ChannelTargets& t)
{
    for (size_t s = 0; s < x.size(); s += (size_t) block)
    {
        const int len = (int) std::min ((size_t) block, x.size() - s);
        core.process (x.data() + s, len, t);
    }
    return x;
}

// Amplitude of harmonic k*f over an integer number of periods.
double harmonic (const std::vector<float>& y, int start, int len, double f)
{
    double re = 0.0, im = 0.0;
    for (int i = 0; i < len; ++i)
    {
        const double ph = kTwoPi * f * (start + i) / kFs;
        re += y[(size_t) (start + i)] * std::cos (ph);
        im += y[(size_t) (start + i)] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / len;
}

struct Thd { double fundamental, thd; };

Thd measure (int character, uint32_t channel, double driveDb, double amp,
             double interaction = 0.0, double extLoad = 0.0, double freq = 1000.0)
{
    Rig r (character, channel, 0);
    eec::ChannelTargets t;
    t.driveDb = driveDb;
    t.interaction = interaction;
    t.externalLoad = extLoad;
    const auto y = run (r.core, sine (48000, freq, amp), 512, t);
    const int start = 12000, len = 24000;          // whole periods for 1 kHz / 100 Hz
    const double h1 = harmonic (y, start, len, freq);
    double hs = 0.0;
    for (int k = 2; k <= 9; ++k)
        if (k * freq < 0.45 * kFs)
        {
            const double h = harmonic (y, start, len, k * freq);
            hs += h * h;
        }
    return { h1, std::sqrt (hs) / std::max (h1, 1e-12) };
}

double db (double x) { return 20.0 * std::log10 (std::max (x, 1e-12)); }

void testDeterminismAndBlockInvariance()
{
    eec::ChannelTargets t;
    t.driveDb = 9.0;
    t.interaction = 0.7;
    const auto x = sine (20000, 220.0, 0.6);

    std::vector<float> ref;
    for (int block : { 4096, 64, 997, 1 })
    {
        Rig r (2, 7, 1, 4096, true);
        const auto y = run (r.core, x, block, t);
        if (ref.empty())
        {
            ref = y;
            continue;
        }
        double maxDiff = 0.0;
        for (size_t i = 0; i < y.size(); ++i)
            maxDiff = std::max (maxDiff, (double) std::abs (y[i] - ref[i]));
        EEC_CHECK (maxDiff == 0.0, "block %d differs from block 4096 by %g", block, maxDiff);
    }
}

void testLatency()
{
    Rig r (0, 0, 0);
    EEC_CHECK (r.core.latencySamples() == 35, "latency %d", r.core.latencySamples());
}

void testPureTransparency()
{
    const auto m = measure (0, 0, 0.0, 0.125);   // -18 dBFS peak
    EEC_CHECK (std::abs (db (m.fundamental / 0.125)) < 0.05, "Pure gain error %.4f dB", db (m.fundamental / 0.125));
    EEC_CHECK (db (m.thd) < -70.0, "Pure THD %.1f dB", db (m.thd));
}

void testDriveRaisesThd()
{
    for (int c = 0; c < eec::kAvailableCharacters; ++c)
    {
        const double maxDb = eec::characterProfile (c).driveDbMax;
        const auto lo  = measure (c, 0, 0.0, 0.25);
        const auto mid = measure (c, 0, 0.5 * maxDb, 0.25);
        const auto hi  = measure (c, 0, maxDb, 0.25);
        EEC_CHECK (lo.thd < mid.thd && mid.thd < hi.thd,
                   "%s THD not monotonic: %.1f / %.1f / %.1f dB", eec::characterProfile (c).name,
                   db (lo.thd), db (mid.thd), db (hi.thd));
        // make-up keeps the level within a few dB even at full drive
        EEC_CHECK (std::abs (db (hi.fundamental / 0.25)) < 3.0, "%s level at full drive %.2f dB",
                   eec::characterProfile (c).name, db (hi.fundamental / 0.25));
        std::printf ("  %-9s THD @-12dBFS: drive0 %6.1f dB  mid %6.1f dB  max %6.1f dB\n",
                     eec::characterProfile (c).name, db (lo.thd), db (mid.thd), db (hi.thd));
    }
}

void testTolerances()
{
    // Every channel is a slightly different unit, but never far off nominal.
    const int c = std::min (1, eec::kAvailableCharacters - 1);
    const double nominal = measure (c, 0, 0.0, 0.125).fundamental;
    double minDb = 1e9, maxDb = -1e9;
    for (uint32_t ch = 1; ch <= 72; ++ch)
    {
        const double d = db (measure (c, ch, 0.0, 0.125).fundamental / nominal);
        minDb = std::min (minDb, d);
        maxDb = std::max (maxDb, d);
    }
    EEC_CHECK (maxDb - minDb > 0.05, "channels are not distinct (spread %.3f dB)", maxDb - minDb);
    EEC_CHECK (minDb > -0.5 && maxDb < 0.5, "channel spread out of range %.3f..%.3f dB", minDb, maxDb);
    std::printf ("  channel gain spread 1..72: %+.3f .. %+.3f dB\n", minDb, maxDb);

    const auto L = eec::makeTolerance (5, 0, c);
    const auto R = eec::makeTolerance (5, 1, c);
    EEC_CHECK (L.gain != R.gain && L.hfScale != R.hfScale, "L and R share one unit");
    const auto L2 = eec::makeTolerance (5, 0, c);
    EEC_CHECK (L.gain == L2.gain && L.asymOffset == L2.asymOffset, "tolerance not deterministic");
}

void testInteractionAddsDistortion()
{
    const int c = std::min (2, eec::kAvailableCharacters - 1);
    const double drv = eec::characterProfile (c).driveDbMax * 0.5;
    const auto quiet = measure (c, 0, drv, 0.25, 1.0, 0.0);
    const auto loaded = measure (c, 0, drv, 0.25, 1.0, 2.0);
    const auto off = measure (c, 0, drv, 0.25, 0.0, 2.0);
    EEC_CHECK (loaded.thd > quiet.thd * 1.2, "bus load had no effect: %.1f vs %.1f dB", db (loaded.thd), db (quiet.thd));
    EEC_CHECK (std::abs (db (off.thd) - db (measure (c, 0, drv, 0.25, 0.0, 0.0).thd)) < 0.01,
               "interaction 0 must ignore external load");
    std::printf ("  %s bus load 0 -> 2: THD %.1f -> %.1f dB\n", eec::characterProfile (c).name,
                 db (quiet.thd), db (loaded.thd));
}

void testNonFinite()
{
    Rig r (eec::kAvailableCharacters - 1, 3, 0, 512, true);
    auto x = sine (4096, 440.0, 0.5);
    x[100] = std::numeric_limits<float>::quiet_NaN();
    x[2000] = std::numeric_limits<float>::infinity();
    x[3000] = 1.0e30f;
    eec::ChannelTargets t;
    t.driveDb = 18.0;
    t.externalLoad = std::numeric_limits<double>::quiet_NaN();
    const auto y = run (r.core, x, 512, t);
    bool finite = true;
    for (float v : y)
        finite = finite && std::isfinite (v) && std::abs (v) < 16.0f;
    EEC_CHECK (finite, "non-finite or runaway output");
}

void testNoiseFloor()
{
    for (int c = 0; c < eec::kAvailableCharacters; ++c)
    {
        Rig r (c, 1, 0, 4096, true);
        eec::ChannelTargets t;
        auto y = run (r.core, std::vector<float> (48000, 0.0f), 4096, t);
        double ms = 0.0;
        for (size_t i = 24000; i < y.size(); ++i)
            ms += (double) y[i] * y[i];
        const double rms = db (std::sqrt (ms / 24000.0));
        EEC_CHECK (rms < -80.0 && rms > -130.0, "%s noise floor %.1f dBFS", eec::characterProfile (c).name, rms);
    }
}

} // namespace

void runDspTests()
{
    std::printf ("[dsp] edition characters: %d\n", eec::kAvailableCharacters);
    testLatency();
    testDeterminismAndBlockInvariance();
    testPureTransparency();
    testDriveRaisesThd();
    testTolerances();
    testInteractionAddsDistortion();
    testNonFinite();
    testNoiseFloor();
}
