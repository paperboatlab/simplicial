#!/usr/bin/env bash
# usage: scripts/test_station_module.sh : build the test station (engine/tests/module-station) as station.wasm and
# drive it through the station ABI from a native host on Wasmtime's C API (engine/tests/module-host, #256). The
# pinned toolchain and C API come from scripts/wasm_toolchain.sh. Builds in engine/build/station-module and
# engine/build/module-host. Niced, two jobs (JOBS).
set -euo pipefail
cd "$(dirname "$0")/.."
if [ -z "${WASI_SDK_PREFIX:-}" ] || [ -z "${WASMTIME_C_API:-}" ]; then
  eval "$(WITH_C_API=1 scripts/wasm_toolchain.sh)"
  export WASI_SDK_PREFIX WASMTIME WASMTIME_C_API
fi
module=$(scripts/build_station_module.sh engine/tests/module-station "$PWD/engine/build/station-module")
export CMAKE_GENERATOR=${CMAKE_GENERATOR:-Ninja} CMAKE_BUILD_PARALLEL_LEVEL=${JOBS:-2}
nice -n 15 cmake -S engine/tests/module-host -B engine/build/module-host -DCMAKE_BUILD_TYPE=Release \
  -DWASMTIME_C_API="$WASMTIME_C_API" -DSTATION_MODULE="$module" >/dev/null
nice -n 15 cmake --build engine/build/module-host
nice -n 15 ctest --test-dir engine/build/module-host --output-on-failure
