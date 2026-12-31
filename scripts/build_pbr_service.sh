#!/usr/bin/env bash
# usage: scripts/build_pbr_service.sh [<cmake configure args>...] : Paperboat's services for the tests, after
# scripts/build.sh: its results service, paperboat-pbr, for the tests of /__paperboat/pbr (#542), and paperboatd, whose
# list of what runs the engine's tests use. From the Paperboat source that build has (engine/cmake/pins.cmake), so the
# services and the engine's own libraries are of one commit. In BUILD_DIR=engine/build, in its pbr-service. Prints their
# paths for `eval` or $GITHUB_ENV:
#   PBR_SERVICE=<checkout>/engine/build/pbr-service/paperboat-pbr
#   PAPERBOATD=<checkout>/engine/build/pbr-service/paperboatd
# Niced, two jobs (JOBS).
set -euo pipefail
cd "$(dirname "$0")/.."
dir=${BUILD_DIR:-engine/build}
export CMAKE_GENERATOR=${CMAKE_GENERATOR:-Ninja} CMAKE_BUILD_PARALLEL_LEVEL=${JOBS:-2}
[ -f "$dir/CMakeCache.txt" ] || { echo "build_pbr_service.sh: no build in $dir: run scripts/build.sh first" >&2; exit 1; }
# a checkout the configure was told to take instead of the pinned one, or the one it unpacked
src=$(sed -n 's/^FETCHCONTENT_SOURCE_DIR_PAPERBOAT_SRC:[A-Z]*=//p' "$dir/CMakeCache.txt")
[ -n "$src" ] || src=$dir/_deps/paperboat_src-src
nice -n 15 cmake -S "$src" -B "$dir/pbr-service" -DCMAKE_BUILD_TYPE=Release -DPAPERBOAT_BUILD_TESTS=OFF "$@" >&2
nice -n 15 cmake --build "$dir/pbr-service" --target paperboat-pbr paperboatd >&2
echo "PBR_SERVICE=$(cd "$dir/pbr-service" && pwd)/paperboat-pbr"
echo "PAPERBOATD=$(cd "$dir/pbr-service" && pwd)/paperboatd"
