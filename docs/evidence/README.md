# EEC evidence — 2026-10-27

Machine: macOS 15.7.9 (arm64), cmake 4.4.2, Ninja, JUCE 8.0.9 (sibling
../EON_GOD/JUCE), eon-platform sibling tree (dirty, carries the ADAA /
Oversampler / RtGuard fixes that are not in a tag yet), pluginval 1.0.4.

## Binaries validated

| Product | VST3 binary sha256 |
|---|---|
| EEC | 3925154dc65724bfa76661e0911f34b591b8818ebdf5b71ab5f309521e93d44c |
| EEC Bus | dfd0e1febfd6a469490adf48aa7acb31834e13ca79b4187f4fd5cd5b8d812b93 |

shasum -a 256 "<bundle>.vst3/Contents/MacOS/<binary>" on the Release build. Both
binaries were rebuilt after the 900x400 console panel rework (the DSP code is
unchanged since the crosstalk work), so these hashes match the committed
source of this build.

## What each log is

- eec_tests-FULL.log, eec_tests-DEMO.log — output of ./build/eec_tests and
  ./build-demo/eec_tests (1772 / 1763 checks, 0 failures). Offline DSP and
  registry/link tests; renders at 48 kHz with block sizes 4096/64/997/1.
- pluginval-EEC.log, pluginval-EEC_Bus.log — ~/.local/bin/pluginval
  --strictness-level 10 --validate <bundle>, GUI tests included (no
  --skip-gui-tests). Exit code 0, final line "SUCCESS" for both. The GUI
  tests open the new console editor, so these runs also cover "the editor
  constructs and paints inside a host".
- eec-ui-channel.png, eec-ui-bus.png and eec-ui-demo-channel.png (all
  1800x800) — 2x offscreen renders of the real editor via
  ./build/eec_preview_channel_artefacts/Release/eec_preview_channel <png>.
  The tool prints the per-region ink audit it used and exits non-zero on a
  blank panel. These are renders, not screenshots from a host.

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
- No human visual review of the panel: the PNGs above are the only evidence,
  and no reference faceplate (bx_console or hardware) was compared side by
  side. The 900x400 rework answers four written notes (type size, knob/bank
  proportions, empty bottom band, meter/load-bar width); it has not been
  checked against those notes by eye.
