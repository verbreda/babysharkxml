#!/usr/bin/env bash
#
# Build with gcov instrumentation, run the test suite, and print a line
# coverage summary. Requires gcov (GCC/Clang) and, for the summary report,
# gcovr (https://gcovr.com). The report is written next to the build directory
# so CI can upload it as an artifact.
#
# Usage: scripts/coverage.sh [build-dir]
set -euo pipefail

build_dir="${1:-build/coverage}"
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

cmake -S "$repo_root" -B "$repo_root/$build_dir" \
    -DCMAKE_BUILD_TYPE=Debug \
    -DBUILD_TESTING=ON \
    -DBABYSHARK_COVERAGE=ON
cmake --build "$repo_root/$build_dir" --parallel
ctest --test-dir "$repo_root/$build_dir" --output-on-failure

if ! command -v gcovr >/dev/null 2>&1; then
    echo "gcovr not found; skipping coverage report" >&2
    exit 0
fi

report_args=(
    --root "$repo_root"
    --object-directory "$repo_root/$build_dir"
    --filter 'src/'
    --filter 'pages/src/'
    --filter 'third_party/pcap_iface_mgr/src/'
    --exclude '.*tinyxml2.*'
)

gcovr "${report_args[@]}" \
    --xml-pretty \
    --output "$repo_root/$build_dir/coverage.xml"
gcovr "${report_args[@]}" --print-summary
