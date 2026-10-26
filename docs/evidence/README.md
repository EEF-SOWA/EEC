# EEC evidence — 2026-10-27

Machine: macOS 15.7.9 (arm64), cmake 4.4.2, Ninja, JUCE 8.0.9 (sibling
../EON_GOD/JUCE), eon-platform sibling tree (dirty, carries the ADAA /
Oversampler / RtGuard fixes that are not in a tag yet), pluginval 1.0.4.

## Binaries validated

| Product | VST3 binary sha256 |
|---|---|
| EEC | d0ddbc0ed32e915319c374f6483847a950d3746f9adab2d5e368b8f8d2d6be21 |
| EEC Bus | 04c371a7690a7c3986fa28bd6929d61c5c26d2523d3aa9ddf899a64dafa6dc0f |

shasum -a 256 "<bundle>.vst3/Contents/MacOS/<binary>" on the Release build. Both
binaries were rebuilt after the "link off leaves the console" guard, so these
hashes match the committed source (01e6d71 amended).

## What each log is

- eec_tests-FULL.log, eec_tests-DEMO.log — output of ./build/eec_tests and
  ./build-demo/eec_tests (1772 / 1763 checks, 0 failures). Offline DSP and
  registry/link tests; renders at 48 kHz with block sizes 4096/64/997/1.
- pluginval-EEC.log, pluginval-EEC_Bus.log — ~/.local/bin/pluginval
  --strictness-level 10 --validate <bundle>, GUI tests included (no
  --skip-gui-tests). Exit code 0, final line "SUCCESS" for both.

## Not covered by this evidence

- No AU validation: auval and pluginval cannot see an AU that is not
  installed in ~/Library/Audio/Plug-Ins/Components. Installing is a
  tools/deploy.sh action (backs up the old bundle, records sha256 + commit)
  and needs explicit approval before running.
- No host load / A-B / recall test (REAPER or Live) and no listening pass.
- pluginval does not record the sample rate it chose; the DSP logs are the
  only sample-rate-specific evidence here.
- The 2026-10-27 review of bx_console could not be repeated (web search was
  unavailable), so the character profiles remain unverified guesses.
