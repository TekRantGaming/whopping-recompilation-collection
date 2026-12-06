#!/usr/bin/env bash
# Builds the three games and the launcher for Linux (in WSL Ubuntu 24.04, or any Linux with clang-20, cmake and ninja).
# Everything stays inside the repository: games/*/out/build/*-linux-release and build-linux.
#
#   wsl -d Ubuntu-24.04 -- bash "/mnt/d/.../repo/tools/linux/build_linux.sh"
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
JOBS="${JOBS:-$(nproc)}"

for g in sneak_king:bk big_bumpin:bb pocketbike_racer:pr; do
  name="${g%%:*}" preset="${g##*:}-linux-release"
  echo "== $name"
  cd "$ROOT/games/$name"
  mkdir -p out
  cmake --preset "$preset" > "out/linux-configure.log" 2>&1 || { tail -30 "out/linux-configure.log"; exit 1; }
  cmake --build "out/build/$preset" -j "$JOBS" > "out/linux-build.log" 2>&1 || { tail -30 "out/linux-build.log"; exit 1; }
  ls -la "out/build/$preset/$name"
done

echo "== launcher"
cmake -S "$ROOT" -B "$ROOT/build-linux" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=clang-20 -DCMAKE_CXX_COMPILER=clang++-20 > "$ROOT/build-linux-configure.log" 2>&1 ||
  { tail -30 "$ROOT/build-linux-configure.log"; exit 1; }
cmake --build "$ROOT/build-linux" -j "$JOBS" 2>&1 | tail -5
ls -la "$ROOT/build-linux/whopping_launcher"
