#include "ChannelCore.h"
#include <algorithm>
#include <cmath>

namespace eec {
namespace {

constexpr double kTwoPi = 6.283185307179586;
constexpr double kHumHz = 50.0;
constexpr double kPresenceHz = 3000.0;

inline double dbToGain (double db) noexcept { return std::pow (10.0, db / 20.0); }

} // namespace

void OnePole::setCutoff (double hz, double fs) noexcept
{
    const double fc = std::clamp (hz, 1.0, 0.45 * fs);
    a = 1.0 - std::exp (-kTwoPi * fc / fs);
}

void Smoother::setTime (double ms, double fs) noexcept
{
    coeff = 1.0 - std::exp (-1.0 / (0.001 * ms * fs));
}

void ChannelCore::prepare (double sampleRate, int maxBlockSize)
{
    fs = (std::isfinite (sampleRate) && sampleRate > 0.0) ? sampleRate : 48000.0;
    const int mb = std::max (1, maxBlockSize);

    os.setStages (1);                       // 2x: enough for tanh at these drive levels
    os.prepare (mb);
    fsOs = fs * os.factor();

    osBuf.assign ((size_t) mb * (size_t) os.factor(), 0.0f);
    drvBuf.assign ((size_t) mb, 1.0);
    headBuf.assign ((size_t) mb, 1.0);
    outBuf.assign ((size_t) mb, 1.0);

    for (auto* s : { &drive, &output, &inter, &ext })
        s->setTime (20.0, fs);

    envAtt = 1.0 - std::exp (-1.0 / (0.010 * fs));
    envRel = 1.0 - std::exp (-1.0 / (0.250 * fs));
    humInc = kTwoPi * kHumHz / fs;

    prepared = true;
    updateFilters();
    reset();
}

void ChannelCore::configure (int newCharacter, uint32_t newChannel, int newSide) noexcept
{
    character = std::clamp (newCharacter, 0, kAvailableCharacters - 1);
    channel = newChannel;
    side = newSide & 1;
    prof = characterProfile (character);
    tol = makeTolerance (channel, side, character);
    rng.reseed (0x5EED000000000000ull ^ ((uint64_t) channel << 8) ^ (uint64_t) side);
    if (prepared)
        updateFilters();
}

void ChannelCore::updateFilters() noexcept
{
    xfLp.setCutoff (prof.xfmrCornerHz, fsOs);
    presLp.setCutoff (kPresenceHz, fsOs);
    if (prof.hfCornerHz > 0.0)
    {
        hf1.setCutoff (prof.hfCornerHz * tol.hfScale, fsOs);
        hf2.setCutoff (prof.hfCornerHz * tol.hfScale, fsOs);
    }
    noiseLp.setCutoff (12000.0, fs);
    dc.prepare (fs, prof.lfCornerHz * tol.lfScale);
}

void ChannelCore::reset() noexcept
{
    os.reset();
    amp.reset();
    for (auto* f : { &xfLp, &presLp, &hf1, &hf2, &noiseLp })
        f->reset();
    dc.reset();
    env = 0.0;
    humPhase = tol.humPhase;
    primed = false;
}

int ChannelCore::latencySamples() const noexcept
{
    return (int) std::lround (os.latencySamples());
}

void ChannelCore::process (float* io, int n, const ChannelTargets& t) noexcept
{
    if (! prepared || io == nullptr || n <= 0)
        return;
    n = std::min (n, os.maxBlockSamples());

    drive.target  = dbToGain (std::clamp (t.driveDb, 0.0, 30.0));
    output.target = dbToGain (std::clamp (t.outputDb, -60.0, 24.0)) * tol.gain;
    inter.target  = std::clamp (t.interaction, 0.0, 1.0);
    ext.target    = std::clamp (std::isfinite (t.externalLoad) ? t.externalLoad : 0.0, 0.0, 4.0);
    if (! primed)
    {
        drive.snap(); output.snap(); inter.snap(); ext.snap();
        primed = true;
    }

    // --- base rate: sanitize, envelope, per-sample parameter tracks --------
    const double H = prof.headroom * tol.headroomScale;
    for (int i = 0; i < n; ++i)
    {
        float x = io[i];
        if (! std::isfinite (x))
            x = 0.0f;
        x = std::clamp (x, -64.0f, 64.0f);
        io[i] = x;

        const double p = (double) x * (double) x;
        env += (p > env ? envAtt : envRel) * (p - env);

        const double g  = drive.next();
        const double li = inter.next();
        const double le = ext.next();
        const double load = selfWeight * std::sqrt (env) / kLoadReference + le;

        drvBuf[(size_t) i]  = g;
        headBuf[(size_t) i] = H / (1.0 + prof.sag * li * load);
        outBuf[(size_t) i]  = output.next();
    }

    // --- oversampled nonlinear section ------------------------------------
    os.up (io, n, osBuf.data());

    const int factor = os.factor();
    const double asym = prof.asym + tol.asymOffset;
    const double xf = prof.xfmrAmount * tol.xfmrScale;
    const double Hx = 0.9 * H;
    const double pres = prof.presence + tol.presenceOffset;
    const bool hfOn = prof.hfCornerHz > 0.0;

    for (int j = 0; j < n * factor; ++j)
    {
        const size_t i = (size_t) (j / factor);
        const double g  = drvBuf[i];
        const double He = headBuf[i];

        double x = (double) osBuf[(size_t) j] * g;

        // Transformer: only the low band saturates (flux ~ 1/f).
        if (xf > 0.0)
        {
            const double lp = xfLp.lp (x);
            x += xf * (Hx * std::tanh (lp / Hx) - lp);
        }

        // Line amp: biased tanh (ADAA1) -> odd + even harmonics; headroom
        // shrinks with load, which is where channels interact.
        const double b = asym * He;
        const double u = (x + b) / He;
        double y = He * ((double) amp.process ((float) u) - std::tanh (b / He));

        const double pl = presLp.lp (y);
        y += pres * (y - pl);

        if (hfOn)
            y = hf2.lp (hf1.lp (y));

        osBuf[(size_t) j] = (float) (y / g);   // automatic make-up: Drive changes colour, not level
    }

    os.down (osBuf.data(), io, n);

    // --- base rate: coupling cap, noise, hum, output ------------------------
    const double noiseGain = noiseOn ? dbToGain (prof.noiseDbfs + tol.noiseDb + t.noiseExtraDb) : 0.0;
    const double humGain   = noiseOn ? dbToGain (prof.humDbfs + tol.noiseDb) : 0.0;

    bool blewUp = false;
    for (int i = 0; i < n; ++i)
    {
        double y = (double) dc.process (io[i]);

        if (noiseOn)
        {
            const double w = (rng.next() * 2.0 - 1.0) * 1.7320508075688772;   // unit variance
            y += noiseGain * std::sqrt (drvBuf[(size_t) i]) * 1.5 * noiseLp.lp (w);
            y += humGain * (std::sin (humPhase) + 0.4 * std::sin (3.0 * humPhase + 0.7));
            humPhase += humInc;
            if (humPhase > kTwoPi)
                humPhase -= kTwoPi;
        }

        y *= outBuf[(size_t) i];
        if (! std::isfinite (y))
        {
            y = 0.0;
            blewUp = true;
        }
        io[i] = (float) y;
    }

    if (blewUp)
        reset();
}

} // namespace eec
