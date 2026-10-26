# EEC — EEF LABs analog console summing

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release            # FULL edition
cmake -S . -B build-demo -G Ninja -DCMAKE_BUILD_TYPE=Release -DEEC_EDITION=DEMO
cmake --build build && ctest --test-dir build --output-on-failure
```

Put `EEC` on every track and `EEC Bus` on the mix bus. See docs/PLAN-EEC-2026-10-27.md.

## What the link does

Every instance owns one console channel number (Auto assigns the lowest free
one and it is saved with the session). Linked instances share a lock-free
registry in named shared memory: each strip's input power raises the others'
load, the bus reads the live channel count for its summing noise gain, and
each strip adds the crosstalk of its immediate neighbours after its own
processing.

- **Drive** — saturation into the character's line amp; make-up is automatic,
  so it changes colour, not level.
- **Character** — one of five strips (Pure / E-Series / Iron / Punch / Tube).
  The demo build ships the first two.
- **Interaction** — how much the other channels and the crosstalk reach this
  strip. At 0 the strips are independent.
- **Channel** — Auto or 1-72; the number seeds the component tolerances, so
  every strip in a session is a slightly different physical unit.
- **Link** — master switch for the shared console. Off means fully
  deterministic offline renders.

## The panel

One painted console faceplate per product on an 820x312 design grid: the
character bank, Drive / Interaction / Output, the channel number, LINK, a real
peak meter and the live console-load bar. Values that have no knob (assigned
channel, neighbours, latency, console size) are printed as instrumentation
instead of being invented as controls. Design notes:
docs/UI-EEC-2026-10-27.md.

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DEEC_BUILD_UI_PREVIEW=ON
./build/eec_preview_channel_artefacts/Release/eec_preview_channel panel.png
```

The preview renders the real editor offscreen at 2x, writes a PNG and prints a
per-region ink audit; it exits non-zero if the panel is blank.

Measured behaviour: docs/TUNING-EEC-2026-10-27.md.
