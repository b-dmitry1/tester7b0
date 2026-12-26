#!/usr/bin/env bash
set -e

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

if [ $# -lt 1 ]; then
    echo "Usage: $0 <target-dir> [make arguments...]"
    echo "  e.g. $0 loader"
    echo "       $0 apps/ls"
    exit 1
fi

TARGET="$1"
shift

if [ ! -d "$REPO_ROOT/$TARGET" ]; then
    echo "No such target directory: $TARGET"
    exit 1
fi

if ! docker image inspect libstm32-builder >/dev/null 2>&1; then
    echo "[Docker] Building image libstm32-builder..."
    docker build -t libstm32-builder "$REPO_ROOT/stm32"
fi

docker run --rm \
    --user "$(id -u):$(id -g)" \
    -v "$REPO_ROOT/stm32:/libstm32:ro" \
    -v "$REPO_ROOT:/project" \
    -e REPO_ROOT=/project \
    -w "/project/$TARGET" \
    libstm32-builder make "$@"
