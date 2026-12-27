# EEC 0.1.0

[한국어](README.md) | **English**

EEC is an analog console summing emulation for macOS. It is two plug-ins: put
`EEC` on every track and `EEC Bus` on the mix bus. Linked instances share one
virtual console, so the level of each channel changes the headroom of the
others and neighbouring strips bleed into each other.

The character profiles are original first-pass designs. They have not been
measured against a hardware console.

![EEC channel strip](docs/eec-ui-channel.png)

![EEC Bus](docs/eec-ui-bus.png)

The images are offscreen renders of the real editor with seven simulated
channels on the link.

## Download

**[Download the latest release](https://github.com/EEF-SOWA/EEC/releases/latest)**

| Platform | File | Formats |
| --- | --- | --- |
| macOS (Apple silicon, macOS 15 or later) | `EEC-macOS.zip` | VST3, AU, Standalone |
| Windows x64 | `EEC-Windows-x64.zip` | VST3, Standalone |

See `INSTALL.txt` in the ZIP for install steps. The macOS build is ad-hoc signed and not notarized, so macOS may block it the first time. The Windows build comes from GitHub Actions and has not been tested in a DAW.

## Formats and requirements

- VST3, AU, and Standalone
- macOS 11 or later (deployment target). A default build targets the
  architecture of the build machine.
- Mono or stereo, with matching input and output
- 35 samples of latency at 48 kHz, reported to the host

## Signal path

1. **Drive** gain, with automatic make-up so Drive changes colour more than level
2. **Transformer** saturation of the low band (Iron, Punch, and Tube)
3. **Line amp**: a biased tanh stage with antiderivative antialiasing. Its
   headroom falls as this channel and the linked channels get louder
4. **Presence and bandwidth** filters, which end the 2x oversampled section
5. **Coupling capacitor** high-pass, noise, hum, and output trim
6. **Crosstalk** from the two adjacent channel numbers (`EEC` only)

The channel number seeds small component tolerances, so each strip is a
slightly different unit: about +/-0.2 dB of gain spread across 72 channels.
`EEC Bus` uses the same core, raises its noise floor with the number of linked
channels, and does not take part in crosstalk.

## Controls

| Control | Function |
| --- | --- |
| CHARACTER | Pure, E-Series, Iron, Punch, or Tube |
| DRIVE | Input gain into the line amp, up to 12, 15, or 18 dB by character |
| INTERACTION | How strongly load and crosstalk affect this strip, 0 to 100 % |
| OUTPUT | Output trim, -12 to +12 dB |
| CHANNEL | Auto or 1 to 72. Auto takes the lowest free number and saves it with the session |
| LINK | Connects this instance to the shared console |

| Readout | Meaning |
| --- | --- |
| CONSOLE LOAD | `EEC`: load from the other channels. `EEC Bus`: 100 % at eight linked channels |
| POSITION | This strip (amber), the two strips that can bleed into it (green), and the link counts |
| CHANNELS | `EEC Bus` only: number of linked channels |
| OUT dBFS | Output peak with peak hold. The clip lamp stays lit until you click the meter |

Hold Shift for fine adjustment. Double-click a knob to restore its default.

## Build and test

You need CMake 3.22 or later, Ninja, and the Xcode command line tools. CMake
downloads JUCE 8.0.9 and eon-platform.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

The plug-ins are written to `build/EEC_artefacts/Release` and
`build/EEC_Bus_artefacts/Release`. The build does not install them.

- `-DEEC_EDITION=DEMO` builds the demo edition with two characters. It has its
  own names and plug-in codes.
- `-DEEC_BUILD_PLUGINS=OFF` builds only the DSP core and its tests, without JUCE.

To render the panel without a host:

```sh
./build/eec_preview_channel_artefacts/Release/eec_preview_channel panel.png
```

## Validation

Checked on 2026-12-27 on an Apple silicon Mac:

- DSP, registry, and link tests, and the two offscreen UI checks
- `pluginval` strictness 10 on both VST3 plug-ins, including editor tests

`auval`, host sessions, and listening tests have not been done for this build.

## Known limitations

- Pre-release software. Not signed with a Developer ID and not notarized.
- With LINK on, crosstalk arrives one block late and depends on the host's
  processing order, so two renders can differ slightly. Turn LINK off for
  repeatable renders.
- Duplicating a track copies its channel number, which gives two identical strips.
- `EEC Bus` has no summing-amp tuning of its own yet.
- The UI uses the system font.
- Windows is untested.

## License

EEC is licensed under the GNU Affero General Public License v3.0 (AGPLv3). See
[LICENSE](LICENSE) for the full text. EEC builds on JUCE 8 (used under AGPLv3)
and eon-platform (MIT).
