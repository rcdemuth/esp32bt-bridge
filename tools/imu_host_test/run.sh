#!/usr/bin/env bash
# Compile and run the host-side unit tests for the IMU module (g++ or clang++).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
out="${TMPDIR:-/tmp}/imu_host_test"
${CXX:-g++} -std=c++17 -Wall -Wextra -O1 -o "$out" "$here/test_imu.cpp" -lm
"$out"
