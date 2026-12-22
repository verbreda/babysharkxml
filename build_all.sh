#!/usr/bin/bash

set -euo pipefail

SCRIPT=$(realpath "$0")
SCRIPTPATH=$(dirname "$SCRIPT")

mkdir -p "${SCRIPTPATH}/build/debug"
mkdir -p "${SCRIPTPATH}/build/release"

cmake -S "${SCRIPTPATH}" -B "${SCRIPTPATH}/build/debug" \
    -DCMAKE_BUILD_TYPE=Debug
cmake --build "${SCRIPTPATH}/build/debug" --parallel

cmake -S "${SCRIPTPATH}" -B "${SCRIPTPATH}/build/release" \
    -DCMAKE_BUILD_TYPE=Release
cmake --build "${SCRIPTPATH}/build/release" --parallel
cpack --config "${SCRIPTPATH}/build/release/CPackConfig.cmake" -G DEB
