#!/bin/sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PROJECT_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)

ITERATIONS=${ITERATIONS:-100000}
WARMUP=${WARMUP:-1000}
OUTPUT_DIR=${OUTPUT_DIR:-"$SCRIPT_DIR/results"}
IMAGE=${IMAGE:-el-passo-sso-bench:local}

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

mkdir -p "$OUTPUT_DIR"

docker build \
  --file "$SCRIPT_DIR/Dockerfile" \
  --tag "$IMAGE" \
  "$PROJECT_DIR"

docker run --rm \
  --network none \
  --user "$(id -u):$(id -g)" \
  --mount "type=bind,src=$OUTPUT_DIR,dst=/results" \
  "$IMAGE" \
  "$ITERATIONS" "$WARMUP" "/results/el_passo_sso.ndjson"
