#!/bin/bash
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
docker build -t a6000-soviet-lens -f "$ROOT/SovietLensApp/Dockerfile" "$ROOT/SovietLensApp"
docker run --rm \
    -e HOME=/tmp \
    -u "$(id -u):$(id -g)" \
    -v "$ROOT":/src \
    -w /src \
    a6000-soviet-lens
