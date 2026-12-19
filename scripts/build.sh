#!/usr/bin/env bash
# Build a Randylogue oscillator into a .mnlgxdunit using Korg's logue SDK Docker image.
# Usage: ./scripts/build.sh <oscillator>      e.g. ./scripts/build.sh superrandysaw
#        ./scripts/build.sh <oscillator> clean
set -euo pipefail

REPO="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
IMAGE="logue-sdk-dev-env:latest"
NAME="${1:-}"
ACTION="${2:-install}"

if [ -z "$NAME" ] || [ ! -d "$REPO/oscillators/$NAME" ]; then
  echo "Usage: $0 <oscillator> [clean]" >&2
  echo "Available:" >&2
  ls "$REPO/oscillators" >&2
  exit 1
fi

if ! docker info >/dev/null 2>&1; then
  echo "[Err] Docker isn't running. Start Docker Desktop and try again." >&2
  exit 1
fi

if [ ! -f "$REPO/logue-sdk/docker/build_image.sh" ]; then
  echo ">> Fetching logue-sdk submodule"
  git -C "$REPO" submodule update --init --recursive
fi

if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
  echo ">> Building Korg's logue SDK image (first run only, takes a while)"
  (cd "$REPO/logue-sdk" && ./docker/build_image.sh)
fi

# Mount the whole repo at /workspace and point the oscillator Makefile at the
# submodule's minilogue-xd platform files and the image's stock ARM GCC.
docker run --rm -v "$REPO:/workspace" -h logue-sdk "$IMAGE" /app/cmd_entry \
  bash -c "cd /workspace/oscillators/$NAME && make $ACTION \
    PLATFORMDIR=/workspace/logue-sdk/platform/minilogue-xd \
    EXTDIR=/workspace/logue-sdk/platform/ext \
    TOOLSDIR=/app/minilogue-xd \
    GCC_BIN_PATH=/usr/bin"

if [ "$ACTION" = "install" ]; then
  mkdir -p "$REPO/dist"
  mv "$REPO/oscillators/$NAME/$NAME.mnlgxdunit" "$REPO/dist/"
  echo ">> Built dist/$NAME.mnlgxdunit"
fi
