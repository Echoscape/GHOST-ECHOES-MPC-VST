# Tests

- `clap_test.cpp` – a minimal CLAP host: parameters, the Preset selector, preset discovery, preset-load, state round
  trip and echo timing at 44.1 / 48 / 96 kHz.
  `g++ -std=c++17 -I<clap>/include clap_test.cpp -ldl -o clap_test && ./clap_test "dist/linux-clap/Ghost Echoes.clap"`
- `preset_probe.cpp` – loads the native VST2 build and renders every preset on a test loop (peak, level against the
  dry loop, tail). `g++ -std=c++17 -I<sdk>/framework preset_probe.cpp -ldl -o preset_probe && ./preset_probe ghost-echoes.so out/`
- The MPC build is tested with the SDK's host simulator: `.sdk-tools/host_sim <native build> test`.
