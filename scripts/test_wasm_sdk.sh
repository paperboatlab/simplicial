#!/usr/bin/env bash
# usage: scripts/test_wasm_sdk.sh : install the run core's WebAssembly SDK (scripts/build_wasm_sdk.sh) and build the
# test station's module (engine/tests/module-station) against it, as paperboat's build image does (paperboat#300):
# no engine sources and no network, from the SDK's own station_module project. Then moves the SDK and the station elsewhere and builds again: the same bytes,
# with no path of this machine in them (offline where unshare -rn works), and the same as the in-tree build's
# (scripts/test_station_module.sh's, when it ran first; INTREE_IN_CI_JOB: another job of CI compares the two). Drives the module through the station ABI (engine/tests/module-host), and
# checks station.wasm.json names the build image it is given (PAPERBOAT_BUILD_IMAGE). With paperboat/sdk.hpp
# precompiled (station_module/make_pch.sh) the module is the same bytes too. Builds under engine/build/sdk-test.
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
for f in PaperboatConfig.cmake StationModule.cmake station_module/CMakeLists.txt station_module/make_pch.sh station_module/with_pch.sh; do
  [ -f "$top/sdk/lib/cmake/Paperboat/$f" ] || { echo "FAIL: no $f in the SDK's lib/cmake/Paperboat" >&2; exit 1; }
done
if find "$top/sdk" -name '*.cpp' | grep -q .; then echo "FAIL: the SDK carries the engine's sources" >&2; exit 1; fi

export PAPERBOAT_BUILD_IMAGE="paperboat-runtime-wasm-build:test"
module=$(PAPERBOAT_SDK="$top/sdk" scripts/build_station_module.sh engine/tests/module-station "$top/one")

# elsewhere: the SDK moved, the station copied, another build tree
mkdir -p "$top/moved"
mv "$top/sdk" "$top/moved/sdk-elsewhere"
cp -r engine/tests/module-station "$top/moved/station"
# with no network where this machine lets an unprivileged user make a namespace without one (CI's runners do)
offline=()
if unshare -rn true 2>/dev/null; then
  offline=(unshare -rn)
elif [ -n "${CI:-}" ]; then  # CI must show it offline (its job allows unprivileged user namespaces)
  echo "FAIL: no unshare -rn under CI: the second build can't be shown offline (sysctl kernel.apparmor_restrict_unprivileged_userns=0)" >&2
  exit 1
else
  echo "note: no unshare -rn here: the second build has the network" >&2
fi
again=$(PAPERBOAT_SDK="$top/moved/sdk-elsewhere" "${offline[@]}" scripts/build_station_module.sh "$top/moved/station" "$top/moved/build")
one=$(sha256sum "$module" | cut -d' ' -f1) two=$(sha256sum "$again" | cut -d' ' -f1)
echo "station.wasm from the SDK: $one, $two moved${offline:+ and offline}"
[ "$one" = "$two" ] || { echo "FAIL: station.wasm differs when the SDK and the station move" >&2; exit 1; }
# the same bytes as the build from the engine's sources (scripts/test_station_module.sh): what lets a module built
# in-tree (Articula's bridge) and one built in paperboat's image give a .pst the same sha256. CI builds the two on two
# machines and compares them in a job of its own (ci.yml, INTREE_IN_CI_JOB)
intree=engine/build/station-module/station.wasm
if [ -f "$intree" ]; then
  three=$(sha256sum "$intree" | cut -d' ' -f1)
  echo "station.wasm from the engine's sources: $three"
  [ "$one" = "$three" ] || { echo "FAIL: station.wasm from the SDK differs from the one built from the engine's sources" >&2; exit 1; }
elif [ -n "${INTREE_IN_CI_JOB:-}" ]; then
  echo "note: station.wasm from the SDK and from the engine's sources are compared by another job"
elif [ -n "${CI:-}" ]; then
  echo "FAIL: no $intree to compare with: run scripts/test_station_module.sh first" >&2; exit 1
else
  echo "note: no $intree (scripts/test_station_module.sh): not compared with the build from the engine's sources" >&2
fi
for path in "$PWD" "$top" "$WASI_SDK_PREFIX"; do
  if grep -qaF "$path" "$module" "$again"; then echo "FAIL: station.wasm holds the path $path" >&2; exit 1; fi
done

# with paperboat/sdk.hpp precompiled, as paperboat's build image has it: the station's files read it, the same bytes
sdk=$top/moved/sdk-elsewhere
nice -n 15 sh "$sdk/lib/cmake/Paperboat/station_module/make_pch.sh" "$sdk"
quick=$(PAPERBOAT_SDK="$sdk" scripts/build_station_module.sh "$top/moved/station" "$top/moved/pch-build")
ninja -C "$top/moved/pch-build" -t deps | grep '/pch/sdk\.hpp$' >/dev/null ||  # all of it read: pipefail
  { echo "FAIL: no file of the station read the precompiled sdk.hpp" >&2; exit 1; }
[ "$(sha256sum "$quick" | cut -d' ' -f1)" = "$one" ] || { echo "FAIL: station.wasm differs with the precompiled sdk.hpp" >&2; exit 1; }
# a header that doesn't fit (here: none at all) is passed over without a word
echo stale >"$sdk/pch/sdk.hpp.pch"
slow=$(PAPERBOAT_SDK="$sdk" scripts/build_station_module.sh "$top/moved/station" "$top/moved/stale-build" 2>"$top/moved/stale.log") ||
  { cat "$top/moved/stale.log" >&2; echo "FAIL: a precompiled header that doesn't fit stopped the build" >&2; exit 1; }
if grep -qE 'error:|sdk\.hpp\.pch' "$top/moved/stale.log"; then
  cat "$top/moved/stale.log" >&2; echo "FAIL: a precompiled header that doesn't fit was spoken of" >&2; exit 1
fi
[ "$(sha256sum "$slow" | cut -d' ' -f1)" = "$one" ] || { echo "FAIL: station.wasm differs beside a header that doesn't fit" >&2; exit 1; }
echo "station.wasm is the same bytes with the precompiled sdk.hpp, and beside one that doesn't fit"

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
assert about["abi"] == 3 and about["build_image"] == "paperboat-runtime-wasm-build:test", about
assert about["sources"] == p.module_sources(pathlib.Path(sys.argv[3])), (about, "pack's hash differs")
print("station.wasm.json:", json.dumps(about))
PY
