#!/usr/bin/env bash

set -euo pipefail

SCRIPT=$(realpath "$0")
SCRIPTPATH=$(dirname "$SCRIPT")
ROOT_PATH=$(dirname "${SCRIPTPATH}")
ROOT_PATH=$(realpath "${ROOT_PATH}")
echo "Root path: ${ROOT_PATH}"

CXX_BIN=${CXX:-c++}
if ! command -v "${CXX_BIN}" >/dev/null 2>&1; then
    echo "C++ compiler not found: ${CXX_BIN}" >&2
    exit 2
fi

# Ask the active compiler where its standard headers live instead of
# hardcoding a distribution- and version-specific include path.
mapfile -t COMPILER_INCLUDES < <(
    echo | "${CXX_BIN}" -E -x c++ - -v 2>&1 |
        awk '/#include <...> search starts here:/{show=1; next}
             /End of search list\./{show=0}
             show {print "-I" $0}'
)
if [ "${#COMPILER_INCLUDES[@]}" -eq 0 ]; then
    echo "Unable to determine compiler include paths for ${CXX_BIN}" >&2
    exit 2
fi

cppcheck src \
    pages/src \
    -Isrc \
    -Ipages/src \
    -Ithird_party/pcap_iface_mgr/include \
    "${COMPILER_INCLUDES[@]}" \
    --relative-paths="${ROOT_PATH}" \
    -DVERSION=\"${BABYSHARK_VERSION:-1.0}\" \
    -D__linux__ \
    -q \
    --check-level=exhaustive \
    --enable=style,performance,warning,portability,missingInclude \
    -i "${SCRIPTPATH}/../src/tinyxml2.cpp" \
    --suppressions-list="${SCRIPTPATH}/cppcheck_suppress.txt" \
    --template=gcc \
    --error-exitcode=2
