#!/usr/bin/env bash
# Runs a command in the build image, as the current user, on this source tree.
set -euo pipefail
cd "$(dirname "$0")/../.."
exec docker run --rm -i --init -u "$(id -u):$(id -g)" -e HOME=/tmp -v "$PWD":/src -w /src "${IMAGE:-kalky-build}" "$@"
