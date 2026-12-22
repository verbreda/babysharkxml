#!/usr/bin/env bash
# AI-assisted: portions of this script were generated or modified with AI
# assistance (OpenCode / Big Pickle) and reviewed by the maintainer.
# Licensed under the MIT License; see LICENSE and AI_USAGE.md.
#
# Generate help.cpp from help.txt. Usage: gen_help_cpp.sh <infile> <outfile>
# XXD_BIN may be set by CMake to override the xxd executable.
set -euo pipefail

if [ "$#" -ne 2 ]; then
    echo "Usage: $0 <infile> <outfile>" >&2
    exit 2
fi

INFILE=$(realpath -- "$1")
OUTFILE=$(realpath -m -- "$2")
XXD=${XXD_BIN:-xxd}

if [ ! -f "$INFILE" ]; then
    echo "Input file not found: $INFILE" >&2
    exit 2
fi

echo "INFILE: ${INFILE}"
echo "OUTFILE: ${OUTFILE}"

# -n fixes the C symbol names, so no error-prone sed rewriting of a
# path-derived symbol is needed. Write via a temporary file so a failed
# generation cannot leave a stale help.cpp behind.
TMPFILE="${OUTFILE}.tmp.$$"
trap 'rm -f "$TMPFILE"' EXIT

"$XXD" -i -n help -- "$INFILE" "$TMPFILE"
mv -f -- "$TMPFILE" "$OUTFILE"
trap - EXIT
