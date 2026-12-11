#!/usr/bin/env bash
# Builds the desktop ports of Ghost Echoes with zig (the MPC build uses the SDK's tools/build.py).
#
#   ports/build_ports.sh <path to mpc-plugin-builder-sdk> <path to the CLAP headers repo (github.com/free-audio/clap)>
#
# Output (in dist/):
#   windows-vst2/Ghost Echoes.dll    64-bit Windows VST2
#   linux-clap/Ghost Echoes.clap     64-bit Linux CLAP (glibc 2.28+)
#
# zig: the SDK installs it on first build (.sdk-tools/zigenv); or set ZIG="zig" to use your own.
set -euo pipefail
SDK="$(cd "${1:?SDK path}" && pwd)"
CLAP="$(cd "${2:?CLAP repo path}" && pwd)"
HERE="$(cd "$(dirname "$0")/.." && pwd)"
ZIG="${ZIG:-$SDK/.sdk-tools/zigenv/bin/python -m ziglang}"
OUT="$HERE/dist"
COMMON=(-std=c++17 -shared -O2 -fvisibility=hidden -fvisibility-inlines-hidden -ffunction-sections -fdata-sections
        -Wall -Wextra -I"$SDK/framework" -I"$HERE/src")

mkdir -p "$OUT/windows-vst2" "$OUT/linux-clap"

echo "[windows] VST2 (x86_64)"
$ZIG c++ -target x86_64-windows-gnu "${COMMON[@]}" "$HERE/src/GhostEchoes.cpp" -Wl,--gc-sections -s \
    -o "$OUT/windows-vst2/Ghost Echoes.dll"
rm -f "$OUT/windows-vst2/"*.lib "$OUT/windows-vst2/"*.pdb

echo "[linux] CLAP (x86_64, glibc 2.28)"
$ZIG c++ -target x86_64-linux-gnu.2.28 -fPIC "${COMMON[@]}" -I"$CLAP/include" "$HERE/ports/clap/ghost_echoes_clap.cpp" \
    -Wl,--gc-sections -Wl,--version-script="$HERE/ports/clap/exports.map" -s -o "$OUT/linux-clap/Ghost Echoes.clap"

echo "done: $OUT"
