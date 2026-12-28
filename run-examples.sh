#!/bin/sh
# Build nudlc and run every example; fail if any example fails.
set -e
cd "$(dirname "$0")"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build -j4 >/dev/null
ctest --test-dir build --output-on-failure
for f in examples/*.nudl 05-standard-library/stdlib.nudl; do
  echo "== $f"
  ./build/nudlc "$f" --run
done
echo "ALL EXAMPLES PASS"
