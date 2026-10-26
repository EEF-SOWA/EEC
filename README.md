# EEC — EEF LABs analog console summing

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release            # FULL edition
cmake -S . -B build-demo -G Ninja -DCMAKE_BUILD_TYPE=Release -DEEC_EDITION=DEMO
cmake --build build && ctest --test-dir build --output-on-failure
```

Put `EEC` on every track and `EEC Bus` on the mix bus. See docs/PLAN-EEC-2026-10-27.md.
