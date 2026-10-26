# EEC — tuning and crosstalk report (2026-10-27)

Every number below is printed by `eec_tests` (`cmake --build build --target eec_tests
&& ./build/eec_tests`); none of it is estimated. Nothing here has been compared
against real hardware or against bx_console, and no listening test has been run.

## Character table (THD @ -12 dBFS, 1 kHz, 48 kHz, 2x oversampled)

| Character | Drive 0 | Drive 5 | Drive 10 |
|---|---|---|---|
| Pure (4.0 headroom, asym 0) | -69.8 dB | -57.8 dB | -45.9 dB |
| E-Series (2.2, 0.03, no transformer) | -53.9 dB | -40.4 dB | -24.7 dB |
| Iron (2.6, 0.12, transformer 0.60) | -44.9 dB | -35.6 dB | -25.3 dB |
| Punch (2.0, 0.08, transformer 0.30) | -45.7 dB | -35.5 dB | -22.8 dB |
| Tube (1.8, 0.25, transformer 0.25) | -35.6 dB | -28.3 dB | -21.5 dB |

Each character is monotonic in both drive and level (asserted per character
within 3 dB). Pure is the transparency reference: at Drive 0 it must stay
within 0.05 dB of unity and below -70 dB THD.

## Per-channel tolerance spread (TMT idea)

Seeded from (channel number, side, character): channels 1-72 with the E-Series
profile, 1 kHz, tolerance only (no drive) gives a gain spread of
**-0.203 .. +0.205 dB**, left and right of the same channel differ, and the
result is deterministic across runs. This is the "no two strips are identical"
part of the console character; it is audible as image width on a full mix, not
as a level offset.

## Shared load (channels pulling on each other)

Headroom is divided by `1 + sag * interaction * (0.3 * ownLoad + 0.7 * otherChannelsLoad)`,
where the other-channel term is the live aggregate RSS of every linked class
channel in the registry divided by `kLoadReference = 0.5`. Iron at load 0 vs
load 2: **THD -35.1 -> -29.1 dB**, i.e. 8 channels of programme material running
the console closer to its rails. This is the interaction the first pass already
had; it is what makes the sum behave differently from N independent plugins.

## Crosstalk (Phase 4b, new)

Each channel strip publishes a mono, 4x-decimated, 4th-order-low-passed copy of
its own output into its registry slot (512-sample ring, ~43 ms at 48 kHz), and
each strip adds the lanes of its immediate neighbours (|channel - self| <= 1)
at the character's `leakDb` scaled by the Interaction knob:

| Character | Crosstalk, one neighbour |
|---|---|
| Pure | -96 dB (+/-1.5 dB trim) |
| E-Series | -74 dB |
| Iron | -70 dB |
| Punch | -72 dB |
| Tube | -76 dB |

Measured in `LinkTests` at a -60 dB test gain: one neighbour arrives at
**-60.0 dB** relative to the source, eight coherent neighbours sum to
**-42.0 dB** (per-neighbour floor -60.0 dB, so +18 dB of coherent addition).
Scaling to the product values: a strip only hears the channels that sit next to
it (|channel - self| = 1, as on a physical console), so an Iron strip's two
neighbour lanes add coherently to about **-64 dB**. The eight-neighbour number
above measures the lane, not the reach: the global "many channels" interaction
is the shared load model, and crosstalk is the local one.

Lane transfer relative to 1 kHz: 100 Hz +0.0 dB, 5 kHz -6.0 dB, 10 kHz -28.6 dB.
The lane is band-limited on purpose: it is published 4x decimated, so a
4th-order 5 kHz low-pass runs at the base rate before the decimation (without
it, a 10 kHz component folded down to 2 kHz and the leak was no longer a
plausible transformer coupling). The leak is added *after* the strip's own
processing, so crosstalk does not feed back into the strip that produced it,
and it never reaches the strip itself (a strip cannot hear its own lane).

Timing: each direction carries one block of delay (the reader sees the
neighbours' previous block). No feedback path exists, so an offline render with
Link on is deterministic for a fixed block size, but block size changes can
move the leak by one block.

## Latency and invariants

- Latency: **35 samples** at 48 kHz (0.73 ms), reported to the host.
- Block-partition invariance: blocks of 4096 / 64 / 997 / 1 sample produce
  bit-identical output (all parameters are smoothed per sample, not per block).
- Non-finite input (NaN, Inf, 1e30) and NaN load reach the output as finite
  audio; a blow-up resets the strip.
- Noise floor stays between -80 and -130 dBFS with noise enabled.

## What this does NOT establish

- No measurement against a real console or against bx_console; all profile
  values are first-pass guesses.
- No DAW listening test yet, so "sums like a console" is a measurement claim
  about the model, not a listening claim.
- The bus product uses the same core with its own seed; its summing-amp
  character has not been tuned separately.
- Pluginval/AU host validation status is tracked in docs/PLAN-EEC-2026-10-27.md.
