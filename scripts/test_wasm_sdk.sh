#!/usr/bin/env bash
# usage: scripts/test_wasm_sdk.sh : install the run core's WebAssembly SDK (scripts/build_wasm_sdk.sh) and build the
# test station's module (engine/tests/module-station) against it, as paperboat's build image does (paperboat#300):
# no engine sources and no network, from the SDK's own station_module project. Then moves the SDK and the station elsewhere and builds again: the same bytes,
# with no path of this machine in them. Drives the module through the station ABI (engine/tests/module-host), and
# checks station.wasm.json names the build image it is given (PAPERBOAT_BUILD_IMAGE). Builds under engine/build/sdk-test.
# Niced, two jobs (JOBS).
set -euo pipefail
cd "$(dirname "$0")/.."
if [ -z "${WASI_SDK_PREFIX:-}" ] || [ -z "${WASMTIME_C_API:-}" ]; then
  eval "$(WITH_C_API=1 scripts/wasm_toolchain.sh)"
  export WASI_SDK_PREFIX WASMTIME WASMTIME_C_API
fi
top=$PWD/engine/build/sdk-test
rm -rf "$top/sdk" "$top/one" "$top/moved"
scripts/build_wasm_sdk.sh "$top/sdk"
for f in PaperboatConfig.cmake StationModule.cmake station_module/CMakeLists.txt; do
  [ -f "$top/sdk/lib/cmake/Paperboat/$f" ] || { echo "FAIL: no $f in the SDK's lib/cmake/Paperboat" >&2; exit 1; }
done
if find "$top/sdk" -name '*.cpp' | grep -q .; then echo "FAIL: the SDK carries the engine's sources" >&2; exit 1; fi

export PAPERBOAT_BUILD_IMAGE="paperboat-runtime-wasm-build:test"
module=$(PAPERBOAT_SDK="$top/sdk" scripts/build_station_module.sh engine/tests/module-station "$top/one")

# elsewhere: the SDK moved, the station copied, another build tree
mkdir -p "$top/moved"
mv "$top/sdk" "$top/moved/sdk-elsewhere"
cp -r engine/tests/module-station "$top/moved/station"
again=$(PAPERBOAT_SDK="$top/moved/sdk-elsewhere" scripts/build_station_module.sh "$top/moved/station" "$top/moved/build")
one=$(sha256sum "$module" | cut -d' ' -f1) two=$(sha256sum "$again" | cut -d' ' -f1)
echo "station.wasm from the SDK: $one, $two moved"
[ "$one" = "$two" ] || { echo "FAIL: station.wasm differs when the SDK and the station move" >&2; exit 1; }
for path in "$PWD" "$top" "$WASI_SDK_PREFIX"; do
  if grep -qaF "$path" "$module" "$again"; then echo "FAIL: station.wasm holds the path $path" >&2; exit 1; fi
done

export CMAKE_GENERATOR=${CMAKE_GENERATOR:-Ninja} CMAKE_BUILD_PARALLEL_LEVEL=${JOBS:-2}
nice -n 15 cmake -S engine/tests/module-host -B "$top/module-host" -DCMAKE_BUILD_TYPE=Release \
  -DWASMTIME_C_API="$WASMTIME_C_API" -DSTATION_MODULE="$module" >/dev/null
nice -n 15 cmake --build "$top/module-host"
nice -n 15 ctest --test-dir "$top/module-host" --output-on-failure

python3 -I - "$module" "$PWD/scripts" "$PWD/engine/tests/module-station" <<'PY'
import json, pathlib, sys
sys.path.insert(0, sys.argv[2])
import package_station as p
about = json.loads(pathlib.Path(sys.argv[1]).with_name("station.wasm.json").read_text())
assert about["abi"] == 1 and about["build_image"] == "paperboat-runtime-wasm-build:test", about
assert about["sources"] == p.module_sources(pathlib.Path(sys.argv[3])), (about, "pack's hash differs")
print("station.wasm.json:", json.dumps(about))
PY
