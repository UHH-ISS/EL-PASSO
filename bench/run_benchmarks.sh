#!/bin/sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PROJECT_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)

ITERATIONS=${ITERATIONS:-100000}
WARMUP=${WARMUP:-1000}
OUTPUT_DIR=${OUTPUT_DIR:-"$SCRIPT_DIR/results"}
CXX=${CXX:-c++}

case $OUTPUT_DIR in
  /*) ;;
  *) OUTPUT_DIR=$PWD/$OUTPUT_DIR ;;
esac

case $ITERATIONS in
  ''|*[!0-9]*|0)
    echo "ITERATIONS must be a positive decimal integer" >&2
    exit 2
    ;;
esac
case $WARMUP in
  ''|*[!0-9]*)
    echo "WARMUP must be a non-negative decimal integer" >&2
    exit 2
    ;;
esac

BUILD_DIR=$SCRIPT_DIR/build
mkdir -p "$BUILD_DIR" "$OUTPUT_DIR"

COMMON_FLAGS="-std=c++17 -O3 -DNDEBUG -Wall -Wextra -DMCL_DONT_USE_XBYAK -DMCL_DONT_USE_OPENSSL -DMCL_USE_VINT -DMCL_SIZEOF_UNIT=8 -DMCL_VINT_64BIT_PORTABLE -DMCL_VINT_FIXED_BUFFER -DMCL_MAX_BIT_SIZE=384"

# Compile the original sources directly. All native build artifacts stay in
# bench/build; no system-wide dependency installation is needed.
# shellcheck disable=SC2086
"$CXX" $COMMON_FLAGS \
  -I"$PROJECT_DIR/src" \
  -I"$PROJECT_DIR/third-parties/mcl/include" \
  "$SCRIPT_DIR/sso_benchmark.cc" \
  "$PROJECT_DIR/src/ps-encoding.cc" \
  "$PROJECT_DIR/src/ps-requester.cc" \
  "$PROJECT_DIR/src/ps-signer.cc" \
  "$PROJECT_DIR/src/ps-verifier.cc" \
  "$PROJECT_DIR/third-parties/mcl/src/fp.cpp" \
  -o "$BUILD_DIR/sso_benchmark"

"$BUILD_DIR/sso_benchmark" "$ITERATIONS" "$WARMUP" "$OUTPUT_DIR/el_passo_sso.ndjson"
